# Soft Heap — Implementación (Kaplan 2009)

**Integrantes:**
- Marcelo Chincha
- Adrian Cespedes
- Lenin Chavez

**Curso / Asignatura:** EDA 

**Fecha:** 4/10/2026

**Resumen**
- **Objetivo del repo:** implementar un Soft Heap fiel al planteamiento de Kaplan & Zwick (2009) y **medir** su comportamiento con diferentes valores de $\epsilon$ en benchmarks controlados.
- **Descripción:** un soft heap permite corromper algunas claves (aumentarlas) para acelerar operaciones amortizadas como `meld` y `extract_min`.
- **API principal:** `set_R`, `insert`, `find_min`, `extract_min`, `meld_heaps`, `corrupted_count`, `print_heap`, `clear_heap`.
- **Implementación** basada en la propuesta hecha en *A simpler implementation and analysis of Chazelle's Soft Heaps* por Haim Kaplan y Uri Zwick en el 2009.

**Lógica del Soft Heap (explicación clara y corta)**
- **Idea central:** se permite que algunas claves se “inflen” (corrompan) para lograr mejores tiempos amortizados. El heap sigue dando mínimos aproximados, pero controla la fracción de corruptos por $\epsilon$.
- **Nodo (`soft_node`):** cada nodo almacena una lista de valores (`elements`) y un `ckey` (clave corrupta) que resume el mínimo aproximado del nodo.
- **Estructura tipo binomial:** el heap es una lista de árboles por `rank`. Al combinar heaps (`meld_heaps`), se unen árboles de igual `rank`, similar a un heap binomial.
- **Sift:** cuando un nodo queda sin elementos, extrae elementos de su hijo con menor `ckey` y actualiza su propio `ckey`. Esto propaga la corrupción de forma controlada.
- **Garantía:** el número de corruptos se mantiene en orden de $\epsilon n$ (ver `corrupted_count`).

**Estructura del repositorio**
- [src/soft_heap.cpp](src/soft_heap.cpp): implementación principal del soft heap.
- [include/soft_heap.hpp](include/soft_heap.hpp): interfaz pública.
- [ui_engine/soft_heap.cpp](ui_engine/soft_heap.cpp) y [ui_engine/soft_heap.hpp](ui_engine/soft_heap.hpp): versión alternativa usada por el engine/UI (solo se incluye el src sin el framework grafico).
- [src/main.cpp](src/main.cpp): ejecuta demos y benchmarks.
- [presentation.pdf](presentation.pdf): presentación usada en clase.

**Parámetros de configuración**
- Ajustar la tolerancia `epsilon` con `set_R(float eps, int m)`. Valores mayores de $\epsilon$ permiten más corrupción y tienden a ser más rápidos en escenarios con muchas mezclas.
- `m` controla el desplazamiento base del `rank`. Mantenerlo fijo hace comparables los benchmarks.

**Cómo compilar y ejecutar**
- En Windows con `Makefile` disponible (desde la raíz del repo):

```powershell
make
./soft_heap    # o el binario que genere el Makefile
```

**Comandos de benchmark**
- `make run` ejecuta el pipeline de evaluación: demo de inserciones, comparación con `std::priority_queue`, conteo de corruptos y benchmarks sintéticos.

**Demo**
- [Ver demo](https://drive.google.com/file/d/13sWOAvuGjAb9BEOmtdb8k1EKCPqZSB1M/view?usp=sharing)

Estado inicial:
![ss1](images/ss1.png)

Despues de insertar 1024 elementos con ε=5 (exagerado):
![ss2](images/ss2.png)

---


**Benchmarks**

**Demo pequeño** (1024 elementos, ε=0.5):
- Elementos corruptos: **129**

**Comparación `find_min`:**
| Estructura | Valor retornado |
|---:|---:|
| soft_heap | -1023 |
| std::priority_queue | -1023 |

**Extracción de 5 elementos:**

| Iteración | soft_heap | std::priority_queue |
|---:|---:|---:|
| 1 | -1023 | -1023 |
| 2 | -1010 | -1023 |
| 3 | -997 | -1014 |
| 4 | -992 | -1014 |
| 5 | -1013  | -1013 |

**Interpretación:** El soft heap corrompe claves (las aumenta) para lograr mejor rendimiento amortizado. Los valores extraídos son aproximados al mínimo real, pero la estructura garantiza que la fracción de elementos corruptos se mantiene en O(ε·n).

**Build-only (prefijos idénticos, ε=0.5):**

| n | soft_heap (ms) | priority_queue (ms) |
|---:|---:|---:|
| 10_000  | 3   | 0  |
| 50_000  | 15  | 0  |
| 100_000 | 31  | 1  |
| 500_000 | 172 | 5  |
| 1_000_000 | 345 | 10 |

**Prueba de ε vs conteo de errores (ejemplo):**

| ε | Size | Corrupted count | Corrupted % |
|---:|---:|---:|---:|
| 0.10 | 10_000  | 135  | 1.35% |
| 0.20 | 10_000  | 344  | 3.44% |
| 0.30 | 10_000  | 840  | 8.40% |
| 0.50 | 10_000  | 1_988 | 19.88% |

**Benchmark estilo MST (meld-heavy frontier updates):**

components=2048, candidates/component=128, extracts/merge=2, inserts/merge=2

| ε | soft_heap (ms) | binary_heap baseline (ms) | gain_vs_binary |
|---:|---:|---:|---:|
| 0.05 | 3  | 66  | 95.45% |
| 0.10 | 5  | 66  | 92.42% |
| 0.20 | 7  | 66  | 89.39% |
| 0.30 | 11 | 66  | 83.33% |
| 0.50 | 15 | 66  | 77.27% |

**Cómo interpretar los benchmarks**
- **Build-only:** mide costo de construcción del heap con prefijos idénticos de datos.
- **ε vs errores:** valida empíricamente cómo crece la fracción de corruptos cuando aumenta $\epsilon$.
- **MST-like:** simula actualizaciones de frontera con muchas mezclas (`meld`), donde el soft heap suele superar a montículos exactos.

Estos resultados muestran que, en escenarios con muchos `meld` y topes de frontera (similares a pasos en algoritmos MST), el `soft_heap` puede ofrecer ganancias significativas frente a montículos binarios tradicionales, con la salvedad de introducir claves "corruptas" controladas por $\epsilon$.

---
