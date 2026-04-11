# Soft Heap — Implementación (Kaplan 2009)

**Integrantes:**
- Marcelo Chincha
- Adrian Cespedes
- Lenin Chavez

**Curso / Asignatura:** EDA 

**Fecha:** 4/10/2026

**Resumen**
- **Descripción:** Implementación en C++ de la estructura de datos Soft Heap siguiendo las ideas de Kaplan & Zwick (2009). Un soft heap sacrifica la exactitud de algunas claves (las marca como "corruptas") para optimizar la complejidad amortizada de operaciones como `meld` y `extract_min`.
- **API principal:** `set_R`, `insert`, `find_min`, `extract_min`, `meld_heaps`, `corrupted_count`, `print_heap`, `clear_heap`.

**Principio de funcionamiento (breve)**
- **Nodo (`soft_node`):** almacena una lista de elementos, un `ckey` (clave corrupta), grado/`rank` y punteros a hijos/vecinos.
- **Parámetro R / ε:** el parámetro `R` (derivado de `epsilon` y `m`) controla a partir de qué `rank` los nodos pueden almacenar más elementos antes de propagar (y por tanto cuántas claves pueden quedar corruptas). Ajustando `epsilon` aumentamos/reducimos la fracción máxima de elementos corruptos.
- **Sift / Meld:** los árboles se combinan por grado (rank) al estilo de montículos binomiales; `sift` agota elementos de hijos cuando es necesario y actualiza `ckey`.

**Estructura del repositorio**
- **Código fuente:** `src/soft_heap.cpp`  
- **Interfaz pública / includes:** `include/soft_heap.hpp`  
- **Versión para UI/engine:** `ui_engine/soft_heap.cpp` y `ui_engine/soft_heap.hpp`

**Parámetros de configuración**
- Ajustar la tolerancia `epsilon` llamando a `set_R(float eps, int m)`. En este repositorio `set_R` tiene implementación compatible con la fórmula usada para calcular `R` a partir de `eps` y `m` — revisar `include/soft_heap.hpp` para valores por defecto.

**Cómo compilar y ejecutar**
- En Windows con `Makefile` disponible (desde la raíz del repo):

```powershell
make
./soft_heap    # o el binario que genere el Makefile
```

**Comandos de benchmark (ejemplo del repo)**
- Para ejecutar la batería de pruebas y benchmarks usar `make run` (si existe el objetivo). Los scripts de prueba imprimen: demo, conteo de corruptos, comparaciones frente a `std::priority_queue` y benchmarks sintéticos.

**Resultados (salida de ejemplo del experimento que acompaña al repo)**
- Demo pequeño (insert con 1024 elementos): el heap resultante imprime la raíz con `CKey: -892` y estructura anidada (se muestra truncado en el log).
- Conteo de elementos corruptos tras la demo: **129**.
- Comparación `find_min` con `std::priority_queue`: ambos devuelven `-1023` para la extracción mínima en ese prefijo.

**Benchmarks resumidos (salida del experimento)**
**Benchmarks resumidos (salida del experimento)**

Build-only (prefijos idénticos):

| n | soft_heap (ms) | priority_queue (ms) |
|---:|---:|---:|
| 10_000  | 3   | 0  |
| 50_000  | 15  | 0  |
| 100_000 | 31  | 1  |
| 500_000 | 172 | 5  |
| 1_000_000 | 345 | 10 |

Prueba de ε vs conteo de errores (ejemplo):

| ε | Size | Corrupted count | Corrupted % |
|---:|---:|---:|---:|
| 0.10 | 10_000  | 135  | 1.35% |
| 0.20 | 10_000  | 344  | 3.44% |
| 0.30 | 10_000  | 840  | 8.40% |
| 0.50 | 10_000  | 1_988 | 19.88% |

Benchmark estilo MST (meld-heavy frontier updates):

components=2048, candidates/component=128, extracts/merge=2, inserts/merge=2

| ε | soft_heap (ms) | binary_heap baseline (ms) | gain_vs_binary |
|---:|---:|---:|---:|
| 0.05 | 3  | 66  | 95.45% |
| 0.10 | 5  | 66  | 92.42% |
| 0.20 | 7  | 66  | 89.39% |
| 0.30 | 11 | 66  | 83.33% |
| 0.50 | 15 | 66  | 77.27% |

Estos resultados muestran que, en escenarios con muchos `meld` y topes de frontera (similares a pasos en algoritmos MST), el `soft_heap` puede ofrecer ganancias significativas frente a montículos binarios tradicionales, con la salvedad de introducir claves "corruptas" controladas por ε.

**Recomendaciones para el trabajo práctico**
- Registrar la semilla aleatoria y los parámetros (n, ε, m) en cada corrida para reproducibilidad.
- Usar `corrupted_count()` tras cada experimento para cuantificar la aproximación.
- Añadir un objetivo `make test` con casos unitarios que verifiquen invariantes (p. ej. que el número de corruptos ≤ ε·n en promedio).

**Contribución y licencia**
- Para mejoras: abrir issues o PRs.  
- Añadir una licencia en `LICENSE` si se va a publicar fuera del curso.

---

_Archivo generado automáticamente para entrega de trabajo grupal. Completar los campos con nombre del proyecto, integrantes, fecha y URL del repositorio antes de la entrega._
