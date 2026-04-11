#include <engine/sr_engine.hpp>
#ifdef TYPE_A

#include <engine/soft_heap.hpp>
#include <renderer/sr_renderer.hpp>

#include <algorithm>
#include <climits>
#include <cmath>
#include <cstring>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>


#define EPSILON 5.0F

static constexpr float kLayoutUnit = 180.0f;
static constexpr float kLevelGap = 150.0f;
static constexpr float kRootGap = 90.0f;
static constexpr float kNodeWidth = 90.0f;
static constexpr float kNodeHeight = 76.0f;
static constexpr float kNodeMinScale = 0.15f;
static constexpr float kTopMargin = 96.0f;
static constexpr float kPi = 3.14159265358979323846f;
static constexpr float kSpringStiffness = 42.0f;
static constexpr float kSpringDamping = 11.0f;
static constexpr float kScaleStiffness = 52.0f;
static constexpr float kScaleDamping = 12.0f;
static constexpr float kLatentSpeed = 0.55f;
static constexpr float kLatentAmpX = 2.20f;
static constexpr float kLatentAmpY = 1.85f;
static constexpr int kBatchRangeMin = -256;
static constexpr int kBatchRangeMax = 8192;

enum Side
{
    LEFT,
    RIGHT
};

struct NodeMotion
{
    float x = 0.0f;
    float y = 0.0f;
    float vx = 0.0f;
    float vy = 0.0f;
    float scale = 0.0f;
    float vscale = 0.0f;
    float targetX = 0.0f;
    float targetY = 0.0f;
    float targetScale = 1.0f;
    int missingFrames = 0;
    bool initialized = false;
};

struct VisualNode
{
    soft_node *source = nullptr;
    float wx = 0.0f;
    float wy = 0.0f;
    int depth = 0;
};

struct Engine
{
    framebuffer fb;
    camera cam;

    soft_heap heap;
    std::string inputBuffer;
    std::string statusLine;
    int lastExtracted = 0;
    bool hasLastExtracted = false;

    float panX = 0.0f;
    float panY = 0.0f;
    float panTargetX = 0.0f;
    float panTargetY = 0.0f;
    bool isLocatingMin = false;
    float zoom = 1.0f;

    bool layoutDirty = true;
    std::vector<VisualNode> nodes;
    std::vector<std::pair<int, int>> treeEdges;
    std::vector<std::pair<int, int>> rootLinks;
    std::unordered_map<const soft_node *, int> nodeIndex;
    std::unordered_map<const soft_node *, NodeMotion> motion;
    float motionClock = 0.0f;
    float animationSpeed = 1.0f;

    int batchRemaining = 0;
    float batchInterval = 0.07f;
    float batchTimer = 0.0f;
    uint32_t rngState = 0xA341316Cu;
    int R_current = 0;

    Engine(int width, int height)
        : fb(width, height),
          cam(vec3(0.0f, 0.0f, 0.0f), vec3(0.0f, 0.0f, 0.0f), 90.0f, float(width) / float(height), 0.1f, 100.0f)
    {
    }

    ~Engine()
    {
        clear_heap(heap);
    }
};

static float pointer_phase(const soft_node *ptr)
{
    const uintptr_t v = reinterpret_cast<uintptr_t>(ptr);
    const float t = float((v ^ (v >> 7) ^ (v >> 13)) & 1023u) / 1023.0f;
    return t * 6.2831853f;
}

static float pointer_jitter(const soft_node *ptr)
{
    const uintptr_t v = reinterpret_cast<uintptr_t>(ptr);
    return float((v ^ (v >> 9)) & 255u) / 255.0f;
}

static float noise(float x)
{
    return std::sin(2.0f * x) + std::sin(kPi * x);
}

static float latent_noise(const soft_node *ptr, float t, Side side)
{
    const float phase = pointer_phase(ptr);
    const float sideShift = (side == LEFT) ? 0.0f : 1.37f;
    return 0.5f * noise(t * kLatentSpeed + phase + sideShift);
}

static float speed_from_input_value(int value)
{
    const float normalized = std::clamp(float(value), 1.0f, 200.0f);
    return std::clamp(0.25f + normalized / 70.0f, 0.25f, 3.2f);
}

static int lcg_rand(uint32_t &state)
{
    state = state * 1664525u + 1013904223u;
    return int((state >> 8) & 0x7fffffff);
}

static int random_in_range(uint32_t &state, int lo, int hi)
{
    if (hi <= lo)
        return lo;
    const int span = hi - lo + 1;
    const int value = lcg_rand(state) % span;
    return lo + value;
}

static int to_digit_key(SDL_Keycode key)
{
    if (key >= SDLK_0 && key <= SDLK_9)
        return int(key - SDLK_0);
    if (key >= SDLK_KP_0 && key <= SDLK_KP_9)
        return int(key - SDLK_KP_0);
    return -1;
}

static bool parse_non_negative_i32(const std::string &text, int &out)
{
    if (text.empty())
        return false;

    long long value = 0;
    for (char c : text)
    {
        if (c < '0' || c > '9')
            return false;
        value = value * 10 + (c - '0');
        if (value > INT_MAX)
            return false;
    }
    out = static_cast<int>(value);
    return true;
}

static float edge_function(float ax, float ay, float bx, float by, float px, float py)
{
    return (px - ax) * (by - ay) - (py - ay) * (bx - ax);
}

static void fill_triangle_2d(framebuffer &fb, int x0, int y0, int x1, int y1, int x2, int y2, uint32_t color)
{
    const int minX = std::max(0, std::min({x0, x1, x2}));
    const int maxX = std::min(fb.width - 1, std::max({x0, x1, x2}));
    const int minY = std::max(0, std::min({y0, y1, y2}));
    const int maxY = std::min(fb.height - 1, std::max({y0, y1, y2}));

    if (minX > maxX || minY > maxY)
        return;

    for (int y = minY; y <= maxY; ++y)
    {
        for (int x = minX; x <= maxX; ++x)
        {
            const float px = float(x) + 0.5f;
            const float py = float(y) + 0.5f;

            const float w0 = edge_function(float(x0), float(y0), float(x1), float(y1), px, py);
            const float w1 = edge_function(float(x1), float(y1), float(x2), float(y2), px, py);
            const float w2 = edge_function(float(x2), float(y2), float(x0), float(y0), px, py);

            const bool hasNeg = (w0 < 0.0f) || (w1 < 0.0f) || (w2 < 0.0f);
            const bool hasPos = (w0 > 0.0f) || (w1 > 0.0f) || (w2 > 0.0f);
            if (!(hasNeg && hasPos))
                fb.colorBuffer[y * fb.width + x] = color;
        }
    }
}

static void draw_rect_2tri(framebuffer &fb, int x, int y, int w, int h, uint32_t color)
{
    fill_triangle_2d(fb, x, y, x + w, y, x + w, y + h, color);
    fill_triangle_2d(fb, x, y, x + w, y + h, x, y + h, color);
}

static int compute_span_units(soft_node *node, std::unordered_map<const soft_node *, int> &spans)
{
    if (!node)
        return 0;

    const int left = compute_span_units(node->left, spans);
    const int right = compute_span_units(node->right, spans);
    const int span = std::max(1, left + right);
    spans[node] = span;
    return span;
}

static int layout_tree_recursive(Engine *e,
                                 soft_node *node,
                                 int depth,
                                 float xLeft,
                                 float width,
                                 const std::unordered_map<const soft_node *, int> &spans)
{
    if (!node)
        return -1;

    const float nodeX = xLeft + width * 0.5f;
    const float nodeY = depth * kLevelGap;

    const int index = static_cast<int>(e->nodes.size());
    e->nodes.push_back(VisualNode{node, nodeX, nodeY, depth});
    e->nodeIndex[node] = index;

    const int leftSpan = node->left ? spans.at(node->left) : 0;
    const int rightSpan = node->right ? spans.at(node->right) : 0;
    const float leftWidth = float(leftSpan) * kLayoutUnit;
    const float rightWidth = float(rightSpan) * kLayoutUnit;

    if (node->left)
    {
        const int child = layout_tree_recursive(e, node->left, depth + 1, xLeft, leftWidth, spans);
        if (child >= 0)
            e->treeEdges.push_back({index, child});
    }
    if (node->right)
    {
        const int child = layout_tree_recursive(e, node->right, depth + 1, xLeft + leftWidth, rightWidth, spans);
        if (child >= 0)
            e->treeEdges.push_back({index, child});
    }

    return index;
}

static void rebuild_layout(Engine *e)
{
    e->nodes.clear();
    e->treeEdges.clear();
    e->rootLinks.clear();
    e->nodeIndex.clear();

    if (!e->heap.first)
    {
        e->layoutDirty = false;
        return;
    }

    std::unordered_map<const soft_node *, int> spans;
    std::vector<soft_node *> roots;
    for (soft_node *root = e->heap.first; root; root = root->next)
    {
        roots.push_back(root);
        compute_span_units(root, spans);
    }

    float xCursor = 0.0f;
    for (soft_node *root : roots)
    {
        const float width = float(spans[root]) * kLayoutUnit;
        layout_tree_recursive(e, root, 0, xCursor, width, spans);
        xCursor += width + kRootGap;
    }

    const float totalWidth = std::max(0.0f, xCursor - kRootGap);
    const float centerShift = totalWidth * 0.5f;
    for (VisualNode &node : e->nodes)
        node.wx -= centerShift;

    for (soft_node *root = e->heap.first; root && root->next; root = root->next)
    {
        auto itA = e->nodeIndex.find(root);
        auto itB = e->nodeIndex.find(root->next);
        if (itA != e->nodeIndex.end() && itB != e->nodeIndex.end())
            e->rootLinks.push_back({itA->second, itB->second});
    }

    std::unordered_set<const soft_node *> liveSet;
    liveSet.reserve(e->nodes.size() * 2 + 1);
    for (const VisualNode &node : e->nodes)
    {
        liveSet.insert(node.source);
        NodeMotion &m = e->motion[node.source];
        m.targetX = node.wx;
        m.targetY = node.wy;
        m.targetScale = 1.0f;
        m.missingFrames = 0;
        if (!m.initialized)
        {
            const float phase = pointer_phase(node.source);
            const float spawnKick = 12.0f + 8.0f * pointer_jitter(node.source);
            m.x = node.wx + std::cos(phase) * spawnKick;
            m.y = node.wy + std::sin(phase) * spawnKick;
            m.scale = 0.70f;
            m.vx = 0.0f;
            m.vy = 0.0f;
            m.vscale = 0.0f;
            m.initialized = true;
        }
    }

    for (auto &entry : e->motion)
    {
        if (liveSet.find(entry.first) == liveSet.end())
        {
            NodeMotion &m = entry.second;
            m.targetScale = 0.0f;
            m.missingFrames += 1;
        }
    }

    e->layoutDirty = false;
}

static int world_to_screen_x(const Engine *e, float worldX)
{
    return int(std::lround((worldX - e->panX) * e->zoom + float(e->fb.width) * 0.5f));
}

static int world_to_screen_y(const Engine *e, float worldY)
{
    return int(std::lround((worldY - e->panY) * e->zoom + kTopMargin));
}

static int root_count(const soft_heap &heap)
{
    int count = 0;
    for (soft_node *root = heap.first; root; root = root->next)
        ++count;
    return count;
}

static bool locate_min_node(Engine *e)
{
    if (!e->heap.min_root)
        e->heap.min_root = find_min_root(e->heap);
    if (!e->heap.min_root)
        return false;

    if (e->layoutDirty)
        rebuild_layout(e);

    const auto it = e->nodeIndex.find(e->heap.min_root);
    if (it == e->nodeIndex.end())
        return false;

    const VisualNode &minNode = e->nodes[it->second];
    e->panTargetX = minNode.wx;

    // Keep min node near vertical center of the viewport.
    const float halfViewWorld = (float(e->fb.height) * 0.5f - kTopMargin) / std::max(0.25f, e->zoom);
    e->panTargetY = minNode.wy - halfViewWorld;
    e->isLocatingMin = true;
    return true;
}

static void draw_node_elements(framebuffer &fb,
                               const soft_node *node,
                               int left,
                               int y,
                               int nodeWidth,
                               float zoom)
{
    if (!node)
        return;

    const int chipH = std::max(10, int(std::lround(12.0f * zoom)));
    const int gap = 2;
    const int total = static_cast<int>(node->elements.size());

    int usedWidth = 0;
    int shown = 0;
    auto it = node->elements.begin();
    for (; it != node->elements.end(); ++it)
    {
        char valueText[24];
        std::snprintf(valueText, sizeof(valueText), "%d", *it);
        const int textW = int(std::strlen(valueText)) * 8;
        const int chipW = std::max(12, textW + 4);
        if (usedWidth + chipW > nodeWidth)
            break;

        const int x = left + usedWidth;
        draw_rect_2tri(fb, x, y, chipW, chipH, 0xFF242933);
        draw_line(fb, x, y, x + chipW, y, 0xFF7688A5);
        draw_line(fb, x + chipW, y, x + chipW, y + chipH, 0xFF7688A5);
        draw_line(fb, x + chipW, y + chipH, x, y + chipH, 0xFF7688A5);
        draw_line(fb, x, y + chipH, x, y, 0xFF7688A5);
        draw_text(fb, x + 2, y + 1, valueText, 0xFFEDEDED, 0xFF000000);

        usedWidth += chipW + gap;
        shown += 1;
    }

    const int hidden = total - shown;
    if (hidden > 0)
    {
        char more[24];
        std::snprintf(more, sizeof(more), "+%d", hidden);
        const int moreX = left + std::min(usedWidth, std::max(0, nodeWidth - 24));
        draw_text(fb, moreX, y, more, 0xFFD7B24D, 0xFF000000);
    }
}

static void render_hud(Engine *e)
{
    int minValue = 0;
    const bool hasMin = (find_min(e->heap, minValue) == 0);

    char lineA[256];
    std::snprintf(lineA,
                  sizeof(lineA),
                  "ENLEC SOFT HEAP RENDERER  | size:%d roots:%d zoom:%.2f epsilon: %.2f R:%d",
                  e->heap.size,
                  root_count(e->heap),
                  e->zoom,
                  EPSILON,
                  e->R_current);
    draw_text(e->fb, 12, 12, lineA, 0xFFFFFFFF, 0xFF000000);

    char lineB[256];
    std::snprintf(lineB,
                  sizeof(lineB),
                  "Input:%s | Enter=insert | Delete=extract-min | L=batch N | F=speed | M=locate min | +/-=zoom",
                  e->inputBuffer.empty() ? "<empty>" : e->inputBuffer.c_str());
    draw_text(e->fb, 12, 28, lineB, 0xFFDDE6FF, 0xFF000000);

    char lineC[256];
    if (hasMin)
    {
        std::snprintf(lineC,
                      sizeof(lineC),
                      "Min ckey:%d | Last extract:%s%d | %s",
                      minValue,
                      e->hasLastExtracted ? "" : "N/A",
                      e->hasLastExtracted ? e->lastExtracted : 0,
                      e->statusLine.c_str());
    }
    else
    {
        std::snprintf(lineC,
                      sizeof(lineC),
                      "Min ckey:N/A | Last extract:%s%d | %s",
                      e->hasLastExtracted ? "" : "N/A",
                      e->hasLastExtracted ? e->lastExtracted : 0,
                      e->statusLine.c_str());
    }
    draw_text(e->fb, 12, 44, lineC, 0xFFBCCCDD, 0xFF000000);

    char lineD[256];
    std::snprintf(lineD,
                  sizeof(lineD),
                  "Batch rem:%d interval:%.3fs range:[%d..%d] animSpeed:%.2f",
                  e->batchRemaining,
                  e->batchInterval,
                  kBatchRangeMin,
                  kBatchRangeMax,
                  e->animationSpeed);
    draw_text(e->fb, 12, 60, lineD, 0xFF95B7D8, 0xFF000000);


    //Draw small cursor at the center of the viewport. 
    const int cursorSize = 4;
    const int centerX =  e->fb.width / 2; //
    const int centerY = e->fb.height / 2; //

    draw_line(e->fb, centerX - cursorSize, centerY, centerX + cursorSize, centerY, 0xFFFF0000);
    draw_line(e->fb, centerX, centerY - cursorSize, centerX, centerY + cursorSize, 0xFFFF0000);

}

Engine *engine_create(int width, int height)
{
    return new Engine(width, height);
}

void engine_init(Engine *e)
{
    // Force R=1 in visual mode so rank-1+ grouping is visible in the graph.
    e->R_current = set_R(EPSILON);
    const int demoData[] = {34, 8, 90, 12, 5, 64, 27, 71, 19, 2, 43, 58, 11, 6};
    for (int value : demoData)
        insert(e->heap, value);

    e->panTargetX = e->panX;
    e->panTargetY = e->panY;
    e->statusLine = "Ready";
    e->layoutDirty = true;
}

void engine_update(Engine *e, float dt)
{
    e->motionClock += dt * e->animationSpeed;

    const Uint8 *keys = SDL_GetKeyboardState(nullptr);

    const float worldStep = (360.0f * 2 * dt) / std::max(0.25f, e->zoom);
    bool movedByUser = false;
    if (keys[SDL_SCANCODE_LEFT])
    {
        e->panX -= worldStep;
        movedByUser = true;
    }
    if (keys[SDL_SCANCODE_RIGHT])
    {
        e->panX += worldStep;
        movedByUser = true;
    }
    if (keys[SDL_SCANCODE_UP])
    {
        e->panY -= worldStep;
        movedByUser = true;
    }
    if (keys[SDL_SCANCODE_DOWN])
    {
        e->panY += worldStep;
        movedByUser = true;
    }

    if (movedByUser)
    {
        e->isLocatingMin = false;
        e->panTargetX = e->panX;
        e->panTargetY = e->panY;
    }

    const bool zoomIn = keys[SDL_SCANCODE_EQUALS] || keys[SDL_SCANCODE_KP_PLUS];
    const bool zoomOut = keys[SDL_SCANCODE_MINUS] || keys[SDL_SCANCODE_KP_MINUS];
    const float zoomRate = 1.6f;
    const float zoomFactor = 1.0f + zoomRate * dt;

    const float oldZoom = e->zoom;
    float newZoom = oldZoom;
    if (zoomIn)
        newZoom = oldZoom * zoomFactor;
    if (zoomOut)
        newZoom = oldZoom / zoomFactor;

    newZoom = std::clamp(newZoom, 0.1f, 3.4f);

    if (newZoom != oldZoom)
    {
        // Keep the world point that is currently at the viewport center
        // fixed while zooming. Note: world_to_screen_x/y use different
        // screen anchors (x uses fb.width*0.5f, y uses kTopMargin), so
        // compute world coords under the visual center and adjust pan.
        const float centerScreenX = float(e->fb.width) * 0.5f;
        const float centerScreenY = float(e->fb.height) * 0.5f;

        const float worldCX = (centerScreenX - float(e->fb.width) * 0.5f) / oldZoom + e->panX;
        const float worldCY = (centerScreenY - kTopMargin) / oldZoom + e->panY;

        e->panX = worldCX - (centerScreenX - float(e->fb.width) * 0.5f) / newZoom;
        e->panY = worldCY - (centerScreenY - kTopMargin) / newZoom;

        e->zoom = newZoom;
    }

    if (e->batchRemaining > 0)
    {
        e->batchTimer -= dt;
        while (e->batchRemaining > 0 && e->batchTimer <= 0.0f)
        {
            const int value = random_in_range(e->rngState, kBatchRangeMin, kBatchRangeMax);
            insert(e->heap, value);
            e->layoutDirty = true;
            e->batchRemaining -= 1;
            e->batchTimer += e->batchInterval;
        }

        if (e->batchRemaining == 0)
            e->statusLine = "Batch insert complete";
    }

    if (e->isLocatingMin)
    {
        const float follow = 1.0f - std::exp(-8.0f * dt * std::max(0.25f, e->animationSpeed));
        e->panX += (e->panTargetX - e->panX) * follow;
        e->panY += (e->panTargetY - e->panY) * follow;

        const float dx = e->panTargetX - e->panX;
        const float dy = e->panTargetY - e->panY;
        if (dx * dx + dy * dy < 0.0025f)
        {
            e->panX = e->panTargetX;
            e->panY = e->panTargetY;
            e->isLocatingMin = false;
        }
    }

    const float speedScale = std::clamp(e->animationSpeed, 0.25f, 3.2f);
    const float springStiffness = kSpringStiffness * speedScale;
    const float springDamping = kSpringDamping * (0.85f + 0.15f * speedScale);
    const float scaleStiffness = kScaleStiffness * speedScale;
    const float scaleDamping = kScaleDamping * (0.85f + 0.15f * speedScale);

    const float stepDt = std::min(0.033f, std::max(0.0f, dt));
    for (auto &entry : e->motion)
    {
        NodeMotion &m = entry.second;

        m.vx += (m.targetX - m.x) * (springStiffness * stepDt);
        m.vy += (m.targetY - m.y) * (springStiffness * stepDt);
        m.vx *= std::exp(-springDamping * stepDt);
        m.vy *= std::exp(-springDamping * stepDt);
        m.x += m.vx * stepDt;
        m.y += m.vy * stepDt;

        m.vscale += (m.targetScale - m.scale) * (scaleStiffness * stepDt);
        m.vscale *= std::exp(-scaleDamping * stepDt);
        m.scale += m.vscale * stepDt;
        m.scale = std::clamp(m.scale, 0.0f, 1.08f);
    }

    for (auto it = e->motion.begin(); it != e->motion.end();)
    {
        const NodeMotion &m = it->second;
        const bool stale = (m.missingFrames > 10 && m.scale < 0.02f && std::fabs(m.vscale) < 0.02f);
        if (stale)
            it = e->motion.erase(it);
        else
            ++it;
    }
}

void engine_render(Engine *e, SDL_Texture *sdl_fb_texture, float dt)
{
    (void)dt;
    e->fb.clear(0xFF222222);

    if (e->layoutDirty)
        rebuild_layout(e);

    const int nodeW = std::max(int(kNodeWidth * kNodeMinScale), int(std::lround(kNodeWidth * e->zoom)));
    const int nodeH = std::max(int(kNodeHeight * kNodeMinScale), int(std::lround(kNodeHeight * e->zoom)));

    for (const auto &edge : e->treeEdges)
    {
        const VisualNode &a = e->nodes[edge.first];
        const VisualNode &b = e->nodes[edge.second];

        const auto itA = e->motion.find(a.source);
        const auto itB = e->motion.find(b.source);
        if (itA == e->motion.end() || itB == e->motion.end())
            continue;

        const float wobAX = latent_noise(a.source, e->motionClock, LEFT) * kLatentAmpX;
        const float wobAY = latent_noise(a.source, e->motionClock, RIGHT) * kLatentAmpY;
        const float wobBX = latent_noise(b.source, e->motionClock, LEFT) * kLatentAmpX;
        const float wobBY = latent_noise(b.source, e->motionClock, RIGHT) * kLatentAmpY;

        const int x0 = world_to_screen_x(e, itA->second.x + wobAX);
        const int y0 = world_to_screen_y(e, itA->second.y + wobAY) + nodeH / 2;
        const int x1 = world_to_screen_x(e, itB->second.x + wobBX);
        const int y1 = world_to_screen_y(e, itB->second.y + wobBY) - nodeH / 2;
        draw_line(e->fb, x0, y0, x1, y1, 0xFF93A8C1);
    }

    for (const auto &edge : e->rootLinks)
    {
        const VisualNode &a = e->nodes[edge.first];
        const VisualNode &b = e->nodes[edge.second];

        const auto itA = e->motion.find(a.source);
        const auto itB = e->motion.find(b.source);
        if (itA == e->motion.end() || itB == e->motion.end())
            continue;

        const float wobAX = latent_noise(a.source, e->motionClock, LEFT) * kLatentAmpX;
        const float wobAY = latent_noise(a.source, e->motionClock, RIGHT) * kLatentAmpY;
        const float wobBX = latent_noise(b.source, e->motionClock, LEFT) * kLatentAmpX;
        const float wobBY = latent_noise(b.source, e->motionClock, RIGHT) * kLatentAmpY;

        const int x0 = world_to_screen_x(e, itA->second.x + wobAX) + nodeW / 2;
        const int y0 = world_to_screen_y(e, itA->second.y + wobAY) - nodeH / 3;
        const int x1 = world_to_screen_x(e, itB->second.x + wobBX) - nodeW / 2;
        const int y1 = world_to_screen_y(e, itB->second.y + wobBY) - nodeH / 3;
        draw_line(e->fb, x0, y0, x1, y1, 0xFFF1A851);
    }

    for (const VisualNode &node : e->nodes)
    {
        const auto itM = e->motion.find(node.source);
        if (itM == e->motion.end())
            continue;

        const NodeMotion &motion = itM->second;
        const float latentX = latent_noise(node.source, e->motionClock, LEFT) * kLatentAmpX;
        const float latentY = latent_noise(node.source, e->motionClock, RIGHT) * kLatentAmpY;
        const float organicScale = motion.scale * (1.0f + 0.015f * latent_noise(node.source, e->motionClock, LEFT));

        const int nodeWAnim = std::max(12, int(std::lround(float(nodeW) * organicScale)));
        const int nodeHAnim = std::max(10, int(std::lround(float(nodeH) * organicScale)));

        const int cx = world_to_screen_x(e, motion.x + latentX);
        const int cy = world_to_screen_y(e, motion.y + latentY);
        const int left = cx - nodeWAnim / 2;
        const int top = cy - nodeHAnim / 2;

        const bool isMinRoot = (node.source == e->heap.min_root);
        const uint32_t fillColor = isMinRoot ? 0xFF385A34 : 0xFF2C313D;
        const uint32_t borderColor = isMinRoot ? 0xFFA3E478 : 0xFF8FA3BF;

        draw_rect_2tri(e->fb, left, top, nodeWAnim, nodeHAnim, fillColor);
        draw_line(e->fb, left, top, left + nodeWAnim, top, borderColor);
        draw_line(e->fb, left + nodeWAnim, top, left + nodeWAnim, top + nodeHAnim, borderColor);
        draw_line(e->fb, left + nodeWAnim, top + nodeHAnim, left, top + nodeHAnim, borderColor);
        draw_line(e->fb, left, top + nodeHAnim, left, top, borderColor);

        if (e->zoom > 0.48f && motion.scale > 0.45f)
        {
            char line1[64];
            char line2[64];
            if (node.source->ckey == INT_MAX)
                std::snprintf(line1, sizeof(line1), "k:INF");
            else
                std::snprintf(line1, sizeof(line1), "k:%d", node.source->ckey);

            std::snprintf(line2,
                          sizeof(line2),
                          "r:%d n:%d",
                          node.source->rank,
                          static_cast<int>(node.source->elements.size()));

            draw_text(e->fb, left + 4, top + 3, line1, 0xFFFFFFFF, 0xFF000000);
            draw_text(e->fb, left + 4, top + 13, line2, 0xFFDDE8FF, 0xFF000000);
        }

        draw_node_elements(e->fb, node.source, left + 2, top + nodeHAnim + 2, nodeWAnim - 4, e->zoom * std::max(0.6f, motion.scale));
    }

    for (const auto &entry : e->motion)
    {
        const soft_node *nodePtr = entry.first;
        if (e->nodeIndex.find(nodePtr) != e->nodeIndex.end())
            continue;

        const NodeMotion &m = entry.second;
        if (m.scale <= 0.01f)
            continue;

        const int ghostW = std::max(8, int(std::lround(float(nodeW) * m.scale)));
        const int ghostH = std::max(6, int(std::lround(float(nodeH) * m.scale)));
        const int gx = world_to_screen_x(e, m.x) - ghostW / 2;
        const int gy = world_to_screen_y(e, m.y) - ghostH / 2;

        draw_rect_2tri(e->fb, gx, gy, ghostW, ghostH, 0x66384254);
        draw_line(e->fb, gx, gy, gx + ghostW, gy, 0x889AB0CB);
        draw_line(e->fb, gx + ghostW, gy, gx + ghostW, gy + ghostH, 0x889AB0CB);
        draw_line(e->fb, gx + ghostW, gy + ghostH, gx, gy + ghostH, 0x889AB0CB);
        draw_line(e->fb, gx, gy + ghostH, gx, gy, 0x889AB0CB);
    }

    render_hud(e);

    SDL_UpdateTexture(sdl_fb_texture, NULL, e->fb.colorBuffer, e->fb.width * sizeof(uint32_t));
}

void engine_handle_events(Engine *e, SDL_Event &event, bool &running)
{
    if (event.type == SDL_QUIT)
    {
        running = false;
        return;
    }

    if (event.type != SDL_KEYDOWN)
        return;

    const SDL_Keycode key = event.key.keysym.sym;

    if (key == SDLK_BACKSPACE)
    {
        if (!e->inputBuffer.empty())
            e->inputBuffer.pop_back();
        e->statusLine = "Editing input";
        return;
    }

    if (key == SDLK_RETURN || key == SDLK_KP_ENTER)
    {
        int value = 0;
        if (parse_non_negative_i32(e->inputBuffer, value))
        {
            insert(e->heap, value);
            e->layoutDirty = true;
            e->statusLine = "Inserted " + std::to_string(value);
            e->inputBuffer.clear();
        }
        else
        {
            e->statusLine = "Invalid input";
        }
        return;
    }

    if (key == SDLK_DELETE)
    {
        int minValue = 0;
        if (extract_min(e->heap, minValue) == 0)
        {
            e->lastExtracted = minValue;
            e->hasLastExtracted = true;
            e->layoutDirty = true;
            e->statusLine = "Extracted min " + std::to_string(minValue);
        }
        else
        {
            e->statusLine = "Heap is empty";
        }
        return;
    }

    if (key == SDLK_l)
    {
        int count = 0;
        if (!parse_non_negative_i32(e->inputBuffer, count))
            count = 24;

        count = std::clamp(count, 1, 1000);
        e->batchRemaining = count;
        e->batchInterval = std::clamp(1.0f / (8.0f + float(count) * 0.28f), 0.015f, 0.25f);
        e->batchTimer = 0.0f;
        e->animationSpeed = speed_from_input_value(count);

        e->statusLine = "Batch start N=" + std::to_string(count) + " speed=" + std::to_string(e->animationSpeed);
        e->inputBuffer.clear();
        return;
    }

    if (key == SDLK_f)
    {
        int value = 0;
        if (parse_non_negative_i32(e->inputBuffer, value))
        {
            e->animationSpeed = speed_from_input_value(value);
            e->statusLine = "Anim speed set to " + std::to_string(e->animationSpeed);
            e->inputBuffer.clear();
        }
        else
        {
            e->statusLine = "Put a number first, then press F";
        }
        return;
    }

    if (key == SDLK_m)
    {
        if (locate_min_node(e))
            e->statusLine = "Locator: animating to min node";
        else
            e->statusLine = "Locator: min node not available";
        return;
    }

    const int digit = to_digit_key(key);
    if (digit >= 0)
    {
        if (e->inputBuffer.size() < 10)
        {
            e->inputBuffer.push_back(char('0' + digit));
            e->statusLine = "Typing...";
        }
        else
        {
            e->statusLine = "Input max length reached";
        }
    }
}

#endif