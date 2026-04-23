# Zomato Restaurant Search System

A terminal-based restaurant search application built in C++17 for a Data Structures & Algorithms capstone project.

## Features

- **Fuzzy name search** via a Trie with Levenshtein edit-distance DFS
- **Geospatial filtering** via a 2D KD-Tree using Haversine distance
- **Ranked results** via a max-heap priority queue
- **Custom CSV parser** — no external libraries
- **Interactive CLI** — search repeatedly without restarting

---

## Project Structure

```
zomato_search/
├── main.cpp
├── CMakeLists.txt
├── Makefile
├── README.md
├── include/
│   ├── Restaurant.h     — Data structure for one restaurant record
│   ├── CSVParser.h      — CSV file loader (header auto-detection)
│   ├── Trie.h           — Trie with fuzzy/prefix search
│   ├── KDTree.h         — 2D KD-Tree for nearest-neighbor search
│   ├── SearchEngine.h   — Orchestrates all components
│   └── Utils.h          — String helpers, Levenshtein, formatting
└── src/
    ├── CSVParser.cpp
    ├── Trie.cpp
    ├── KDTree.cpp
    ├── SearchEngine.cpp
    └── Utils.cpp
```

---

## Dataset Setup

1. Go to https://www.kaggle.com/datasets/shrutimehta/zomato-restaurants-data
2. Download the dataset (you'll get a ZIP with one or more CSV files).
3. Place the main CSV file (usually `zomato.csv`) in the same directory as the compiled binary, **or** supply its path at startup.

The parser auto-detects these column names (case-insensitive):
| Field            | Detected column names |
|------------------|-----------------------|
| Restaurant name  | `Restaurant Name`, `name` |
| City             | `City` |
| Locality / Area  | `Locality`, `Location`, `Address` |
| Cuisines         | `Cuisines` |
| Latitude         | `Latitude`, `lat` |
| Longitude        | `Longitude`, `lon`, `long` |
| Rating           | `Aggregate rating`, `Rating` |
| Rating text      | `Rating text` |
| Price range      | `Price range`, `Average Cost for two` |

---

## Build Instructions

### Option A — Makefile (Linux / macOS / Git Bash on Windows)

```bash
cd zomato_search
make
```

The binary `ZomatoSearch` will be created in the project root.

### Option B — CMake

```bash
cd zomato_search
mkdir build && cd build
cmake ..
cmake --build .
```

Binary will be `build/ZomatoSearch` (or `build/ZomatoSearch.exe` on Windows).

### Option C — Single g++ command

```bash
g++ -std=c++17 -Wall -O2 -Iinclude \
    main.cpp src/CSVParser.cpp src/Trie.cpp \
    src/KDTree.cpp src/SearchEngine.cpp src/Utils.cpp \
    -o ZomatoSearch
```

---

## Run Instructions

```bash
# With CSV in current directory
./ZomatoSearch

# Or pass path as argument
./ZomatoSearch /path/to/zomato.csv
```

---

## Example Terminal Session

```
------------------------------------------------------------
            ZOMATO RESTAURANT SEARCH SYSTEM
              Trie + KD-Tree + Priority Queue
------------------------------------------------------------

Enter path to Zomato CSV file [default: zomato.csv]:
[*] Loading dataset from: zomato.csv
[CSVParser] Columns mapped — name:2 city:3 lat:10 lon:11
[CSVParser] Loaded 9551 restaurants.
[SearchEngine] Trie built with 9551 entries.
[SearchEngine] KD-Tree built with 9438 geo-tagged restaurants.
[✓] Dataset loaded successfully.

----------------------------------------
  1. Search restaurant
  2. Show dataset stats
  3. Rebuild indexes
  4. Exit
----------------------------------------
Choice: 1

------------------------------------------------------------
                   RESTAURANT SEARCH
------------------------------------------------------------
Restaurant name (or part of it): dominos
Use your location for distance ranking? [y/n, default y]: y
Your latitude  (e.g. 28.6139): 28.6139
Your longitude (e.g. 77.2090): 77.2090
Number of results [default 5]: 3
Typo tolerance (0=exact, 1=1 typo, 2=2 typos) [default 2]:

[*] Searching for "dominos"...
------------------------------------------------------------
  Found 3 result(s):

  #1 Domino's Pizza
      City     : New Delhi
      Area     : Connaught Place
      Cuisines : Pizza, Fast Food
      Rating   : 3.9 (Good)
      Distance : 1.24 km
      Match    : edit distance = 1

  #2 Domino's Pizza
      City     : New Delhi
      Area     : Karol Bagh
      Cuisines : Pizza, Fast Food
      Rating   : 3.6 (Good)
      Distance : 5.81 km
      Match    : edit distance = 1

  #3 Domino's Pizza
      City     : Gurgaon
      Area     : DLF Cyber City
      Cuisines : Pizza, Fast Food
      Rating   : 3.5 (Good)
      Distance : 14.30 km
      Match    : edit distance = 1
------------------------------------------------------------
```

---

## Architecture Overview

```
User Input
    │
    ▼
SearchEngine.search()
    │
    ├─ 1. Normalize query (lowercase, strip punctuation)
    │
    ├─ 2. Trie.fuzzySearch()
    │       DFS over Trie nodes
    │       Levenshtein DP row per level
    │       Prune if min row value > maxDist
    │       → candidate restaurant IDs + edit distances
    │
    ├─ 3. KDTree.knn()
    │       Filter by candidate ID set
    │       Haversine distance
    │       → distances in km for each candidate
    │
    └─ 4. Priority Queue (max-heap, size K)
            Rank by: distance → edit distance → name
            → Top-K SearchResult objects
```

---

## Assumptions

- The Kaggle dataset has a header row with the column names listed above.
- Rows with missing restaurant names are skipped.
- Rows where latitude/longitude cannot be parsed or are `0,0` are treated as having no coordinates — they are still searchable by name but excluded from distance ranking.
- Duplicate restaurant IDs in the CSV are re-assigned unique IDs automatically.
- The typo threshold `maxDist=2` means up to 2 insertions, deletions, or substitutions.

---

## Requirements

- **C++17** or later
- **g++ 7+**, **clang++ 5+**, or **MSVC 2019+**
- Standard library only — no Boost, no external packages