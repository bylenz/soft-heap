#pragma once

#include <vector>

struct Edge { int to, weight; };
using Graph = std::vector<std::vector<Edge>>;
