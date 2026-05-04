# Zomato Restaurant Search System

## 1. Project Title and Short Overview

The **Zomato Restaurant Search System** is a terminal-based restaurant search engine written in **C++17** using only the C++ standard library. It loads restaurant records from a CSV dataset, builds multiple in-memory indexes, and provides interactive search, filtering, ranking, analytics, and clustering features through a command-line interface.

The system solves the problem of quickly finding relevant restaurants from a large CSV dataset when the user may only know part of a restaurant name, may make spelling mistakes, may want nearby restaurants, or may want structured filters such as city, rating, or price range. Instead of scanning the CSV file for every query, the program preprocesses the records into specialized data structures.

The selected data structures are suitable because each one solves a different part of the problem:

| Requirement | Data structure used | Reason |
|---|---|---|
| Fast restaurant-name lookup with spelling tolerance | Compressed Trie / Radix Trie | Stores shared prefixes compactly and supports DFS-based fuzzy matching |
| Nearby restaurant search | KD-Tree | Organizes latitude/longitude points for nearest-neighbor queries |
| Top-K result ranking | Priority queue / heap | Keeps only the best K results efficiently |
| Structured filtering by city/rating/price | B+ Tree indexes | Supports exact and range lookups over secondary attributes |
| Rating statistics | Segment Tree | Supports fast range aggregation over rating buckets |
| Restaurant chain clusters | Disjoint Set Union | Merges related restaurants into connected components |

The project is modular: parsing, utility functions, data structures, search orchestration, and CLI logic are separated into different files.

---

## 2. Features

### CSV Data Loading

- Loads restaurant data from a CSV file.
- Handles quoted CSV fields, embedded commas, and escaped double quotes.
- Detects important columns using flexible, case-insensitive header matching.
- Skips malformed rows and rows with missing restaurant names.
- Treats invalid coordinates as unavailable instead of rejecting the full record.

### Fuzzy Restaurant-Name Search

- Searches restaurant names even when the user types partial or misspelled input.
- Uses a compressed Trie / radix Trie for name indexing.
- Uses Levenshtein edit distance during DFS to support typo tolerance.
- The typo tolerance is configurable from the CLI.

### Prefix Search Support

- The `Trie` module supports exact prefix search through `prefixSearch()`.
- Prefix search returns all restaurant IDs under a prefix.
- The implementation supports prefixes that end in the middle of a compressed radix edge.
- This capability is implemented in the data structure even though the current CLI focuses on fuzzy search.

### Location-Based Search

- Uses latitude and longitude when valid coordinates are available.
- Builds a 2D KD-Tree from geo-tagged restaurants.
- Uses Haversine distance to compute real-world distance in kilometers.
- Can rank fuzzy-name candidates by distance from the user's location.
- If location ranking is disabled or invalid input is given, search still works by name/filter ranking.

### Ranked Search Results

- Uses a priority queue as a bounded max-heap.
- Keeps only the top K best results instead of sorting every candidate.
- Ranking considers distance, edit distance, and restaurant name as tie-breakers.
- Displays restaurant name, city, locality, cuisines, rating, distance, and match distance when available.

### Advanced Structured Filtering

The advanced search menu supports optional filters:

- City filter
- Rating bucket range filter
- Price bucket range filter
- Optional restaurant-name query
- Optional location-based ranking

The structured filters use B+ Tree indexes built during data loading.

### Dataset Statistics

The program can display:

- Total restaurant count
- Number of restaurants with valid coordinates
- Number of unique cities
- Number of Trie entries
- Number of KD-Tree points
- Number of B+ Tree keys for city, rating, and price indexes
- Number of rated restaurants included in Segment Tree analytics
- Number of DSU clusters

### Rating Analytics

The analytics menu uses a Segment Tree to answer rating range questions:

- Count restaurants in a rating range
- Average rating in a rating range
- Top rating buckets within the selected range
- Optional city-prefix filtered analytics

For city-prefix analytics, the program rebuilds a temporary Segment Tree from the matching subset.

### Restaurant Clustering

The clustering feature uses Disjoint Set Union / Union-Find.

Current default clustering rule:

- Restaurants with the same normalized chain name are joined into the same cluster.

The `ClusterConfig` structure also supports optional experimental rules:

- Same city/locality and primary cuisine
- Geographic proximity within a configurable distance
- Same city/locality and close rating band

The CLI can show cluster summary statistics and list cluster members for a restaurant ID.

### Interactive CLI

- Provides a menu-driven terminal interface.
- Allows repeated searches without restarting the program.
- Allows index rebuilding after data load.
- Keeps all data in memory while the program runs.

---

## 3. Problem Statement

The objective of this project is to design and implement a C++17 restaurant search engine that can load restaurant data from a CSV file and answer user queries efficiently using appropriate data structures.

The system must support approximate restaurant-name lookup, location-aware ranking, structured filtering, dataset statistics, rating analytics, and restaurant clustering. The implementation should demonstrate how multiple data structures can work together in one practical application while remaining modular, explainable, and suitable for a Data Structures and Algorithms project viva.

---

## 4. Dataset Information

### Dataset Used

The project is designed for the Zomato restaurants dataset, commonly available from Kaggle:

```text
https://www.kaggle.com/datasets/shrutimehta/zomato-restaurants-data
```

The repository also expects a CSV file such as:

```text
zomato.csv
```

The CSV path can be supplied at startup, or the program can use `zomato.csv` as the default file name.

### Restaurant Record Model

Each row is converted into a `Restaurant` object defined in `include/Restaurant.h`.

| Field in `Restaurant` | Purpose |
|---|---|
| `id` | Unique restaurant identifier |
| `name` | Original restaurant name |
| `nameNorm` | Normalized name used by the Trie |
| `city` | City name |
| `locality` | Area, address, or locality |
| `cuisines` | Cuisine description |
| `priceRange` | Price range or average cost field |
| `ratingText` | Text label for rating, if present |
| `rating` | Numeric rating |
| `lat` | Latitude |
| `lon` | Longitude |
| `hasCoords` | Whether coordinates are valid and usable |

### Required and Optional Columns

Only the restaurant name column is strictly required. Other fields are loaded if the parser can detect them.

| Logical field | Header names detected by the parser |
|---|---|
| Restaurant ID | `Restaurant ID`, `id`, `res_id` |
| Restaurant name | headers containing `restaurant name`, or exactly `name` |
| City | `City` |
| Locality / area | headers containing `locality`, `location`, or `address` |
| Cuisines | headers containing `cuisines` |
| Latitude | `Latitude`, `lat` |
| Longitude | `Longitude`, `lon`, `long` |
| Price | headers containing `price range`, `average cost`, or `cost for two` |
| Rating text | headers containing `rating text` |
| Numeric rating | headers containing `aggregate rating` or `rating` |

### Missing and Invalid Data Handling

The parser is intentionally tolerant:

- If the CSV file cannot be opened, loading fails and the program exits.
- If the header row is missing, loading fails.
- If no restaurant-name column is found, loading fails.
- Rows with missing names are skipped.
- Rows with too few fields are skipped.
- Invalid or missing IDs are replaced by automatically generated IDs.
- Duplicate IDs are later adjusted in `SearchEngine::loadData()` to keep IDs unique.
- Invalid ratings remain at the default value `0.0`.
- Coordinates are accepted only if:
  - both latitude and longitude parse as doubles,
  - neither is `0.0`,
  - latitude is between `-90` and `90`,
  - longitude is between `-180` and `180`.
- Invalid coordinates do not remove the restaurant from the dataset; they only exclude it from KD-Tree distance ranking.

### CSV Parsing Details

`CSVParser::parseLine()` handles:

- comma-separated fields,
- quoted fields,
- embedded commas inside quotes,
- escaped double quotes written as `""`,
- whitespace trimming.

This avoids the need for external CSV libraries.

---

## 5. Project Structure

```text
zomato_search/
├── main.cpp
├── CMakeLists.txt
├── Makefile
├── README.md
├── zomato.csv
├── include/
│   ├── Restaurant.h
│   ├── CSVParser.h
│   ├── Trie.h
│   ├── KDTree.h
│   ├── BPlusTree.h
│   ├── SegmentTree.h
│   ├── DSU.h
│   ├── SearchEngine.h
│   └── Utils.h
└── src/
    ├── CSVParser.cpp
    ├── Trie.cpp
    ├── KDTree.cpp
    ├── BPlusTree.cpp
    ├── SegmentTree.cpp
    ├── DSU.cpp
    ├── SearchEngine.cpp
    └── Utils.cpp
```

### File Responsibilities

| File | Responsibility |
|---|---|
| `main.cpp` | Interactive CLI, menu handling, user input, formatted output |
| `include/Restaurant.h` | Defines the `Restaurant` record structure |
| `include/CSVParser.h`, `src/CSVParser.cpp` | CSV line parsing, header detection, row-to-restaurant conversion |
| `include/Trie.h`, `src/Trie.cpp` | Compressed Trie / radix Trie for prefix and fuzzy name search |
| `include/KDTree.h`, `src/KDTree.cpp` | 2D KD-Tree for latitude/longitude nearest-neighbor search |
| `include/BPlusTree.h`, `src/BPlusTree.cpp` | B+ Tree template used for city/rating/price indexes |
| `include/SegmentTree.h`, `src/SegmentTree.cpp` | Segment Tree for rating range analytics |
| `include/DSU.h`, `src/DSU.cpp` | Disjoint Set Union for restaurant clustering |
| `include/SearchEngine.h`, `src/SearchEngine.cpp` | Central coordinator that owns data and indexes |
| `include/Utils.h`, `src/Utils.cpp` | String normalization, trimming, parsing, formatting, edit distance |
| `Makefile` | Make-based build configuration |
| `CMakeLists.txt` | CMake-based build configuration |

---

## 6. Data Structures Used

### 6.1 Compressed Trie / Radix Trie

#### What It Is

A Trie stores strings by sharing common prefixes. A compressed Trie, also called a radix Trie, reduces memory usage by compressing chains of single-child nodes into one edge label.

Instead of storing one node for every character, this implementation stores a string label on each edge:

```cpp
struct TrieNode {
    std::string edge;
    std::unordered_map<char, std::unique_ptr<TrieNode>> children;
    bool isEnd;
    std::vector<int> restaurantIds;
};
```

#### Why It Is Used

Restaurant names often share prefixes and repeated words. A Trie is suitable for prefix lookup and fuzzy DFS. Compression reduces node-heavy storage while preserving the ability to traverse names character by character when needed for edit-distance computation.

#### Where It Is Implemented

- Header: `include/Trie.h`
- Source: `src/Trie.cpp`

#### How It Is Used

`SearchEngine::buildTrie()` inserts:

- the full normalized restaurant name,
- each individual word in the normalized name.

This allows searches such as `dominos` to match `Domino's Pizza` because the word `dominos` is indexed separately.

#### Interaction With Other Modules

- `CSVParser` loads `Restaurant::name`.
- `Utils::normalize()` creates `Restaurant::nameNorm`.
- `SearchEngine` inserts normalized names into `Trie`.
- `SearchEngine::searchAdvanced()` calls `Trie::fuzzySearch()`.
- The returned restaurant IDs become candidates for filtering and ranking.

#### Operations and Complexity

Let:

- `L` be the length of a restaurant name,
- `Q` be the length of a query,
- `N` be the number of indexed strings,
- `E` be the number of compressed edges visited.

| Operation | Complexity |
|---|---|
| Insert | `O(L)` character comparisons, with occasional edge split |
| Prefix search | `O(P + M)`, where `P` is prefix length and `M` is output size |
| Fuzzy search | Worst case `O(E * Q * average_edge_length)`, pruned by edit-distance rows |
| Space | Less than ordinary Trie in practice due to compressed paths |

### 6.2 Levenshtein Dynamic Programming Rows

#### What It Is

Levenshtein edit distance measures how many insertions, deletions, or substitutions are needed to convert one string into another.

The Trie fuzzy search uses a dynamic programming row at each traversal step rather than computing full edit-distance tables from scratch.

#### Why It Is Used

It supports typo-tolerant search. If the user types `dominos`, `domino`, or a slightly misspelled name, the system can still find matching restaurants.

#### Where It Is Implemented

- Trie fuzzy traversal: `src/Trie.cpp`
- General edit-distance utility: `Utils::editDistance()` in `src/Utils.cpp`

#### Workflow

During DFS:

1. The root starts with the edit distance from the empty string to every query prefix.
2. For each character in a compressed edge, a new DP row is computed.
3. If the minimum value in a row exceeds the typo threshold, the subtree is pruned.
4. If a word-ending node has final distance within threshold, its restaurant IDs are returned.

### 6.3 KD-Tree

#### What It Is

A KD-Tree is a binary space-partitioning tree for multidimensional points. This project uses a 2D KD-Tree where:

- `x` is latitude,
- `y` is longitude.

#### Why It Is Used

Location search needs nearest restaurants to a user-provided latitude and longitude. A KD-Tree avoids checking every coordinate in many practical cases.

#### Where It Is Implemented

- Header: `include/KDTree.h`
- Source: `src/KDTree.cpp`

#### How It Is Built

`SearchEngine::buildKDTree()` collects only restaurants with valid coordinates and builds a balanced KD-Tree. The tree alternates splitting axes:

- even depth: latitude,
- odd depth: longitude.

The median point is selected using `std::nth_element()`.

#### How It Is Used

During search, after name matching and filtering produce candidate restaurant IDs, `KDTree::knn()` finds the nearest eligible candidates.

The KD-Tree accepts an optional `unordered_set<int>` candidate filter. This allows location ranking to be applied only to restaurants that already match the name/filter conditions.

#### Distance Formula

The project uses the Haversine formula to compute distance on the Earth's surface in kilometers.

#### Complexity

| Operation | Expected complexity | Worst case |
|---|---:|---:|
| Build | `O(n log n)` average due to recursive median selection |
| KNN search | Approximately `O(log n + k log k)` for balanced data | `O(n)` |
| Space | `O(n)` | `O(n)` |

### 6.4 Heap / Priority Queue

#### What It Is

A heap is a tree-like structure that quickly gives access to the largest or smallest priority element. In this project, `std::priority_queue` is used as a bounded max-heap for ranking search results.

#### Why It Is Used

The program usually needs only the top K results. A heap avoids sorting all candidates.

#### Where It Is Used

- In `SearchEngine::searchAdvanced()`
- In `KDTree::knn()` internally as a vector heap

#### Ranking Criteria

`SearchEngine` ranks candidates by:

1. smaller distance,
2. smaller edit distance,
3. restaurant name as a deterministic tie-breaker.

#### Complexity

If `C` candidates are considered and only `K` results are needed:

| Operation | Complexity |
|---|---:|
| Insert candidate into bounded heap | `O(log K)` |
| Rank all candidates | `O(C log K)` |
| Extract final results | `O(K log K)` plus reversal |

### 6.5 B+ Tree

#### What It Is

A B+ Tree is a balanced search tree optimized for range queries. In this project, it is implemented as a C++ template and stores multiple restaurant IDs for the same key.

#### Why It Is Used

Advanced filters need efficient lookup by secondary attributes:

- city,
- rating bucket,
- price bucket.

B+ Trees are appropriate because they support exact search and range search.

#### Where It Is Implemented

- Header: `include/BPlusTree.h`
- Source file included in build: `src/BPlusTree.cpp`

The main implementation is template-based in the header.

#### How It Is Used

`SearchEngine` owns:

```cpp
BPlusTree<std::string> m_cityIndex;
BPlusTree<int>         m_ratingIndex;
BPlusTree<int>         m_priceIndex;
```

`SearchEngine::buildBPlusTrees()` inserts:

- normalized city key to restaurant ID,
- rating bucket to restaurant ID,
- price bucket to restaurant ID.

`collectFilterIds()` retrieves ID sets from these indexes and intersects them when multiple filters are active.

#### Complexity

Let `B` be the branching factor/order and `n` the number of indexed entries.

| Operation | Complexity |
|---|---:|
| Insert | `O(log_B n)` |
| Exact search | `O(log_B n + output)` |
| Range search | `O(log_B n + output)` |
| Space | `O(n)` |

### 6.6 Segment Tree

#### What It Is

A Segment Tree stores aggregate information over numeric ranges. This project uses a compact iterative Segment Tree over rating buckets.

Ratings are scaled by 10:

- `0.1` becomes bucket `1`,
- `5.0` becomes bucket `50`.

Each tree node stores:

```cpp
struct RatingStats {
    int count;
    double sum;
};
```

#### Why It Is Used

The analytics feature asks range questions such as:

- How many restaurants have ratings from `3.5` to `4.5`?
- What is the average rating in that interval?
- Which rating buckets are strongest?

A Segment Tree answers these efficiently after preprocessing.

#### Where It Is Implemented

- Header: `include/SegmentTree.h`
- Source: `src/SegmentTree.cpp`

#### How It Is Used

`SearchEngine::buildRatingSegmentTree()` collects all positive ratings and builds the tree after CSV loading.

For city-prefix analytics:

1. `SearchEngine` filters restaurants whose normalized city begins with the given prefix.
2. It builds a temporary Segment Tree from that subset.
3. It queries the temporary tree.

#### Complexity

The number of rating buckets is fixed at 50, so operations are very fast in practice.

| Operation | General complexity | In this project |
|---|---:|---:|
| Build | `O(n + B)` | `B = 50` buckets |
| Range query | `O(log B)` | small constant |
| Top bucket summary | `O(B)` | at most 50 buckets |
| Space | `O(B)` | fixed small array |

### 6.7 Disjoint Set Union / Union-Find

#### What It Is

Disjoint Set Union stores a partition of elements into groups. It supports:

- `find(x)`: get the representative of x's group,
- `unite(a, b)`: merge two groups.

This implementation uses:

- path compression,
- union by size.

#### Why It Is Used

Restaurant clustering can be expressed as repeated merge operations. If two restaurants belong to the same chain, they should be in the same component. DSU is ideal for this because it merges relationships quickly and produces connected components.

#### Where It Is Implemented

- Header: `include/DSU.h`
- Source: `src/DSU.cpp`

#### How It Is Used

`SearchEngine::buildClusters()` creates a DSU with one element per restaurant. The default rule joins restaurants that share the same normalized chain name.

The `ClusterConfig` structure also contains optional rules for experiments:

- same city/locality and primary cuisine,
- geographic proximity,
- city/locality and rating band.

The current default keeps these optional rules disabled so chain clusters remain easy to interpret.

#### Complexity

With path compression and union by size:

| Operation | Complexity |
|---|---:|
| `find` | Almost constant, `O(alpha(n))` |
| `unite` | Almost constant, `O(alpha(n))` |
| Build default chain clusters | `O(n)` expected with hash maps |
| Space | `O(n)` |

Here `alpha(n)` is the inverse Ackermann function, which is effectively constant for realistic input sizes.

### 6.8 Hash-Based Containers

The project also uses standard-library hash containers:

- `std::unordered_map<int, size_t>` for restaurant ID to vector index mapping.
- `std::unordered_set<int>` for candidate ID sets and filter intersections.
- `std::unordered_map<std::string, size_t>` for cluster leader lookup.

These are not custom data structures, but they are important for connecting the major indexes efficiently.

---

## 7. Code Architecture and Module Interaction

### Main Modules

The system has three major layers:

1. **Input and CLI layer**
   - Implemented in `main.cpp`.
   - Reads menu choices and user parameters.
   - Prints formatted results.

2. **Application logic layer**
   - Implemented in `SearchEngine`.
   - Owns restaurant records and all indexes.
   - Exposes search, analytics, stats, and clustering methods.

3. **Data structure and utility layer**
   - Implemented by `Trie`, `KDTree`, `BPlusTree`, `SegmentTree`, `DSU`, `CSVParser`, and `Utils`.

### Startup Control Flow

At program startup:

1. `main.cpp` prints the banner.
2. It determines the CSV path.
3. It creates a `SearchEngine` object.
4. It calls `engine.loadData(csvPath)`.
5. `SearchEngine` calls `CSVParser::load()`.
6. The returned vector of restaurants is stored in `m_restaurants`.
7. Duplicate IDs are adjusted.
8. The `m_idToIndex` map is built.
9. All indexes are built.

### Index Building Flow

After CSV load, `SearchEngine` builds:

| Method | Structure built |
|---|---|
| `buildTrie()` | compressed Trie for names and name words |
| `buildKDTree()` | KD-Tree for valid coordinates |
| `buildBPlusTrees()` | city, rating, and price B+ Tree indexes |
| `buildRatingSegmentTree()` | Segment Tree for rating analytics |
| `buildClusters()` | DSU restaurant clusters |

### Query Execution Flow

The main search method is:

```cpp
SearchEngine::searchAdvanced(...)
```

It performs:

1. Query normalization.
2. Fuzzy Trie search if a name query is present.
3. B+ Tree filtering if structured filters are enabled.
4. Candidate set intersection.
5. KD-Tree distance ranking if coordinates are enabled.
6. Priority queue ranking.
7. Conversion from internal `Restaurant` records to `SearchResult` objects.

### How Restaurant Records Move Through the System

```text
CSV row
  -> CSVParser::parseLine()
  -> Restaurant object
  -> SearchEngine::m_restaurants
  -> indexes built from selected fields
  -> query returns restaurant IDs
  -> IDs map back through m_idToIndex
  -> SearchResult objects
  -> printed by main.cpp
```

---

## 8. How Each Feature Works Internally

### 8.1 Name Search

The simple search menu asks for a restaurant name or part of a name. The input is normalized using `Utils::normalize()`.

Normalization:

- converts letters to lowercase,
- removes punctuation,
- keeps alphanumeric characters,
- collapses whitespace,
- treats `-` and `_` as separators.

The normalized query is sent to the Trie. The Trie returns restaurant IDs whose indexed names or indexed name words are within the allowed edit distance.

### 8.2 Fuzzy Search

Fuzzy search is implemented in `Trie::fuzzySearch()`.

Internally:

1. The query is converted to an ASCII key.
2. An initial Levenshtein DP row is created.
3. DFS begins from the root's children.
4. For each character on a compressed edge, a new DP row is computed.
5. If the row minimum exceeds `maxDist`, that branch is stopped.
6. If the traversal reaches a word-ending node and the final distance is acceptable, all restaurant IDs stored at that node are returned.
7. Results are deduplicated by restaurant ID.

This preserves fuzzy search while reducing Trie node count through compression.

### 8.3 Prefix Search

Prefix search is implemented in `Trie::prefixSearch()`.

It walks through compressed edges. If the prefix ends in the middle of an edge, the subtree below that edge is still valid and all restaurant IDs below it are collected.

Current use:

- Available in the `Trie` module.
- Useful for autocomplete-style extensions.
- Not exposed as a separate CLI option in the current version.

### 8.4 Location Search

When the user enables location ranking:

1. The CLI asks for latitude and longitude.
2. If either value is invalid or both are `0.0`, location ranking is disabled.
3. Otherwise, the search candidates are sent to `KDTree::knn()`.
4. The KD-Tree computes Haversine distance from the user location.
5. Only candidate IDs from the name/filter stage are considered.

Restaurants without valid coordinates are not inserted into the KD-Tree. If they are candidates, they can still appear with no distance when appropriate.

### 8.5 Ranking

Ranking happens in `SearchEngine::searchAdvanced()`.

Each candidate is represented as a `RankEntry`:

```cpp
struct RankEntry {
    double distKm;
    int editDist;
    std::string name;
    int id;
};
```

The priority queue keeps the best `topK` entries. Better results have:

1. smaller distance,
2. smaller edit distance,
3. lexicographically earlier name when needed as a tie-breaker.

### 8.6 Advanced Filtering

Advanced filtering is controlled by `StructuredFilter`.

Supported filters:

| Filter | Index used |
|---|---|
| City | `BPlusTree<std::string>` |
| Rating bucket | `BPlusTree<int>` |
| Price bucket | `BPlusTree<int>` |

The filter logic:

1. Query each active B+ Tree.
2. Convert returned IDs into sets.
3. Intersect the sets when multiple filters are active.
4. Combine the filter candidates with fuzzy-name candidates if a name query is also present.

Rating filter buckets use integer buckets from `1` to `5`. Price buckets use values from `1` to `4`, with larger numeric cost values mapped into approximate ranges.

### 8.7 Dataset Statistics

The dataset statistics option calls `SearchEngine::printStats()`.

It computes:

- total number of restaurants,
- number with valid coordinates,
- unique city count,
- Trie entry count,
- KD-Tree point count,
- city, rating, and price B+ Tree key counts,
- Segment Tree analytics record count,
- DSU cluster count.

### 8.8 Rating Analytics

The analytics option calls:

- `SearchEngine::ratingStats()`,
- `SearchEngine::ratingBucketSummaries()`.

For full-dataset analytics, the existing Segment Tree is queried.

For city-prefix analytics:

1. The city prefix is normalized.
2. Restaurants whose normalized city begins with that prefix are selected.
3. A temporary Segment Tree is built from their ratings.
4. The temporary tree is queried.

The output includes count, average rating, and top rating buckets.

### 8.9 Clustering

The clustering option uses the DSU built after loading.

Default behavior:

- Each restaurant starts in its own set.
- Restaurants with the same normalized name are merged.
- The result is a chain-style cluster, such as all `Domino's Pizza` entries.

The CLI displays:

- total cluster count,
- singleton cluster count,
- largest cluster size,
- average cluster size,
- largest cluster samples.

If the user enters a restaurant ID, the program displays members from that restaurant's cluster.

### 8.10 Index Rebuilding

The rebuild option calls:

```cpp
SearchEngine::rebuildIndexes()
```

This rebuilds:

- Trie,
- KD-Tree,
- B+ Trees,
- Segment Tree,
- DSU clusters.

It does not reload the CSV file; it rebuilds from the already loaded `m_restaurants` vector.

---

## 9. End-to-End Working Flow

### Step 1: Program Startup

The program starts in `main.cpp`, prints a banner, and asks for the CSV path if one was not passed as a command-line argument.

### Step 2: CSV Loading

`SearchEngine::loadData()` calls `CSVParser::load()`.

The parser:

- reads the header,
- maps relevant columns,
- parses each row,
- constructs `Restaurant` objects,
- returns a vector of restaurants.

### Step 3: Index Building

After loading:

1. Duplicate IDs are corrected.
2. `m_idToIndex` is built.
3. The compressed Trie is built from restaurant names and words.
4. The KD-Tree is built from valid coordinates.
5. B+ Tree indexes are built for city, rating, and price.
6. The Segment Tree is built from positive ratings.
7. DSU clusters are built.

### Step 4: User Query Input

The menu allows the user to choose:

- normal search,
- advanced filter search,
- dataset stats,
- rating analytics,
- restaurant clusters,
- rebuild indexes,
- exit.

### Step 5: Search Execution

For search:

1. User input is normalized.
2. Trie fuzzy search returns candidate IDs.
3. Advanced filters may add or reduce candidates through B+ Trees.
4. KD-Tree distance ranking is applied when enabled.

### Step 6: Result Ranking and Display

The priority queue keeps the top K results. Each result is converted into a `SearchResult` and printed by `main.cpp`.

### Step 7: Loop Until Exit

After each operation, the menu is shown again. The program exits when the user selects exit or enters `q`/`Q`.

---

## 10. Build Instructions

### Option A: Makefile

From the project folder:

```bash
cd zomato_search
make
```

This creates:

```text
ZomatoSearch
```

On Windows, depending on the compiler environment, the output may be:

```text
ZomatoSearch.exe
```

To clean object files and the binary:

```bash
make clean
```

### Option B: CMake

```bash
cd zomato_search
mkdir build
cd build
cmake ..
cmake --build .
```

The executable will be created inside the `build` directory.

### Option C: Single g++ Command

```bash
cd zomato_search
g++ -std=c++17 -Wall -Wextra -O2 -Iinclude \
    main.cpp src/CSVParser.cpp src/Trie.cpp \
    src/KDTree.cpp src/BPlusTree.cpp src/SegmentTree.cpp src/DSU.cpp \
    src/SearchEngine.cpp src/Utils.cpp \
    -o ZomatoSearch
```

On Windows, you may use:

```bash
g++ -std=c++17 -Wall -Wextra -O2 -Iinclude main.cpp src/CSVParser.cpp src/Trie.cpp src/KDTree.cpp src/BPlusTree.cpp src/SegmentTree.cpp src/DSU.cpp src/SearchEngine.cpp src/Utils.cpp -o ZomatoSearch.exe
```

---

## 11. Run Instructions

### Run With Default CSV

If `zomato.csv` is in the same folder as the executable:

```bash
./ZomatoSearch
```

On Windows:

```bash
.\ZomatoSearch.exe
```

When prompted, press Enter to use the default:

```text
Enter path to Zomato CSV file [default: zomato.csv]:
```

### Run With Custom CSV Path

You can pass the CSV path as the first command-line argument:

```bash
./ZomatoSearch /path/to/zomato.csv
```

On Windows:

```bash
.\ZomatoSearch.exe C:\path\to\zomato.csv
```

### Command-Line Arguments

| Argument | Meaning |
|---|---|
| none | Program asks for CSV path and defaults to `zomato.csv` |
| first argument | Path to CSV file |

No other command-line arguments are currently supported.

---

## 12. CLI Usage / Menu Guide

After loading the dataset, the program displays:

```text
----------------------------------------
  1. Search restaurant
  2. Advanced filter search
  3. Show dataset stats
  4. Rating analytics
  5. Restaurant clusters
  6. Rebuild indexes
  7. Exit
----------------------------------------
Choice:
```

### Option 1: Search Restaurant

This option performs fuzzy restaurant-name search.

Inputs:

| Input | Meaning |
|---|---|
| Restaurant name | Full or partial name |
| Use location | Whether to rank by distance |
| Latitude | User latitude if location is enabled |
| Longitude | User longitude if location is enabled |
| Number of results | Top K results to display |
| Typo tolerance | Maximum edit distance |

### Option 2: Advanced Filter Search

This option supports optional name search plus structured filters.

Inputs:

| Input | Meaning |
|---|---|
| Restaurant name | Blank means any name |
| City | Blank means any city |
| Min rating bucket | Integer 1 to 5 |
| Max rating bucket | Integer 1 to 5 |
| Min price bucket | Integer 1 to 4 |
| Max price bucket | Integer 1 to 4 |
| Use location | Whether to rank by distance |
| Number of results | Top K results |
| Typo tolerance | Asked only when name is provided |

### Option 3: Show Dataset Stats

Displays high-level information about the loaded dataset and indexes.

### Option 4: Rating Analytics

Inputs:

| Input | Meaning |
|---|---|
| Min rating | Lower rating bound |
| Max rating | Upper rating bound |
| City prefix | Optional prefix such as `New` |
| Top rating buckets | Number of rating buckets to display |

Output includes count, average rating, and top bucket summaries.

### Option 5: Restaurant Clusters

Displays cluster statistics based on DSU components.

Optional input:

| Input | Meaning |
|---|---|
| Restaurant ID | If provided, shows members from that restaurant's cluster |

### Option 6: Rebuild Indexes

Rebuilds all indexes and analytics structures from already loaded data:

- Trie,
- KD-Tree,
- B+ Trees,
- Segment Tree,
- DSU clusters.

### Option 7: Exit

Exits the program. The user may also enter `q` or `Q`.

### Sample Terminal Session

```text
------------------------------------------------------------
              ZOMATO RESTAURANT SEARCH SYSTEM
              Trie + KD-Tree + Priority Queue
------------------------------------------------------------

[*] Loading dataset from: zomato.csv

[CSVParser] Columns mapped — name:1 city:3 lat:8 lon:7
[CSVParser] Loaded 9551 restaurants.
[SearchEngine] Trie built with 31851 entries.
[SearchEngine] KD-Tree built with 9052 geo-tagged restaurants.
[SearchEngine] B+ Tree indexes built for city/rating/price.
[SearchEngine] Segment Tree built with 7403 rated restaurants.
[SearchEngine] DSU clusters built with 7405 components.

[✓] Dataset loaded successfully.
------------------------------------------------------------

----------------------------------------
  1. Search restaurant
  2. Advanced filter search
  3. Show dataset stats
  4. Rating analytics
  5. Restaurant clusters
  6. Rebuild indexes
  7. Exit
----------------------------------------
Choice: 1

------------------------------------------------------------
                     RESTAURANT SEARCH
------------------------------------------------------------
Restaurant name (or part of it): dominos
Use your location for distance ranking? [y/n, default y]: n
Number of results [default 5]: 3
Typo tolerance (0=exact, 1=1 typo, 2=2 typos) [default 2]: 2

[*] Searching for "dominos"...
------------------------------------------------------------
  Found 3 result(s):

  #1 Domino's Pizza
      City     : New Delhi
      Area     : 1st Floor, Unity One Mall, Janakpuri, New Delhi
      Cuisines : Pizza, Fast Food
      Rating   : 3.6 (Good)
      Match    : edit distance = 0
```

---

## 13. Complexity Analysis

Let:

- `n` be the number of restaurants,
- `g` be the number of restaurants with valid coordinates,
- `L` be average restaurant-name length,
- `Q` be query length,
- `C` be the number of candidates after name/filter matching,
- `K` be the requested number of results.

### Loading and Index Building

| Stage | Complexity | Notes |
|---|---:|---|
| CSV parsing | `O(total file size)` | Each line is scanned once |
| ID map construction | `O(n)` expected | Uses `unordered_map` |
| Trie build | `O(nL)` | Includes full names and name words |
| KD-Tree build | `O(g log g)` average | Recursive median splits |
| B+ Tree index build | `O(n log n)` | Three indexes are built |
| Segment Tree build | `O(n + 50)` | Rating bucket count is fixed |
| DSU cluster build | `O(n alpha(n))` expected | Default chain clustering |

### Search

| Operation | Complexity | Notes |
|---|---:|---|
| Query normalization | `O(Q)` | String cleanup |
| Trie fuzzy search | Worst case proportional to visited edge characters times `Q` | Pruned by edit-distance threshold |
| B+ Tree city/rating/price lookup | `O(log n + output)` | Range filters include output size |
| Filter set intersection | `O(candidate output)` | Uses hash sets |
| KD-Tree KNN | Expected sublinear, worst `O(g)` | Candidate filter may reduce eligible results |
| Priority queue ranking | `O(C log K)` | Maintains top K only |

### Analytics

| Operation | Complexity |
|---|---:|
| Full rating range query | `O(log 50)`, effectively constant |
| City-prefix analytics | `O(n + log 50)` because subset is rebuilt |
| Top rating buckets | `O(50)` |

### Clustering

| Operation | Complexity |
|---|---:|
| Find cluster ID | `O(alpha(n))` after ID lookup |
| List cluster members | `O(n)` because restaurants are scanned for matching root |
| Cluster summary | `O(n)` |

---

## 14. Assumptions and Limitations

### Assumptions

- The CSV has a header row.
- At least one column can be detected as the restaurant name.
- Restaurant names are meaningful enough for fuzzy matching.
- Coordinates, when valid, represent restaurant locations.
- Ratings are numeric values on a scale compatible with `0.1` to `5.0`.
- Price values can be interpreted either as buckets or approximate cost values.

### Limitations

- Rows with missing restaurant names are skipped.
- Invalid coordinates are ignored for location ranking.
- The KD-Tree uses latitude/longitude splitting and Haversine distance; pruning uses an approximate kilometers-per-degree conversion.
- Fuzzy search cost increases with query length and the number of Trie branches that survive pruning.
- Advanced rating filters use integer buckets from `1` to `5`, while analytics uses rating tenths.
- Prefix search exists in the Trie module but is not currently exposed as a separate CLI menu option.
- DSU default clustering is based on normalized restaurant name; this is useful for chain clustering but may group unrelated restaurants if they share exactly the same normalized name.
- Cluster member listing scans all restaurants in the current implementation.
- The program stores all data and indexes in memory.
- No external libraries are used, so CSV parsing is custom and focused on the dataset format.

### Typo Tolerance

The typo tolerance parameter is the maximum Levenshtein edit distance:

- `0` means exact match only,
- `1` allows one insertion, deletion, or substitution,
- `2` allows two edits,
- larger values are accepted only up to the CLI's configured limit.

---

## 15. Troubleshooting

### Build Issue: `g++` Not Found

Install a C++ compiler:

- Linux: `sudo apt install g++`
- macOS: install Xcode Command Line Tools
- Windows: install MinGW-w64, MSYS2, or use a CMake-compatible compiler

Then confirm:

```bash
g++ --version
```

### Build Issue: C++17 Errors

Make sure the compile command includes:

```bash
-std=c++17
```

The Makefile and CMake configuration already request C++17.

### Build Issue: Header Not Found

Make sure the include path is present:

```bash
-Iinclude
```

Also make sure the command is run from the `zomato_search` folder.

### Missing CSV File

If the program prints:

```text
[CSVParser] Cannot open file
```

then the CSV path is wrong or the file is not in the current working directory.

Fix by either:

```bash
./ZomatoSearch /full/path/to/zomato.csv
```

or place `zomato.csv` beside the executable and use the default prompt.

### Invalid Column Headers

If the parser cannot find the restaurant-name column, it prints detected headers. Rename the column or ensure it matches one of:

- `Restaurant Name`
- `name`

The parser is case-insensitive for its checks.

### No Location Ranking

Location ranking will not work if:

- user latitude/longitude are invalid,
- both user coordinates are entered as `0`,
- restaurant coordinates are missing or invalid in the CSV.

The program will still perform non-location search.

### No Search Results

Possible causes:

- typo tolerance is too low,
- query is too different from indexed names,
- advanced filters are too restrictive,
- city/rating/price ranges do not match the dataset.

Try increasing typo tolerance or removing some filters.

### Runtime Input Issues

Most prompts accept blank input for defaults. If an invalid number is entered, the program either falls back to a default or ignores that filter depending on the prompt.

---

## 16. Future Scope

The current architecture can be extended without rewriting the full system. Practical improvements include:

1. **Expose Prefix Autocomplete in the CLI**
   - The Trie already supports `prefixSearch()`.
   - A menu option could show restaurant suggestions as the user types a prefix.

2. **Configurable Clustering Menu**
   - The `ClusterConfig` structure already supports optional clustering rules.
   - A CLI screen could allow enabling geography, cuisine, or rating-band clustering interactively.

3. **Persistent Index Storage**
   - The program currently rebuilds indexes every run.
   - Index serialization could reduce startup time for large datasets.

4. **Improved Ranking Formula**
   - Current ranking prioritizes distance and edit distance.
   - Rating, price, cuisine match, or popularity could be added as weighted factors.

5. **Pagination for Large Cluster Results**
   - Cluster member listing currently shows a limited number of members.
   - Pagination would improve exploration of large restaurant chains.

6. **Better Geospatial Filtering**
   - KD-Tree KNN is implemented.
   - Radius queries could be added for "show all restaurants within X kilometers".

7. **More Detailed Analytics**
   - Segment Tree analytics could be extended by city, cuisine, or price category.
   - Multiple prebuilt Segment Trees could avoid rebuilding for subset queries.

8. **Unit Tests**
   - Tests could be added for CSV parsing, Trie fuzzy search, KD-Tree distance ordering, B+ Tree range queries, Segment Tree ranges, and DSU clustering.

9. **Export Search Results**
   - Results could be exported to CSV or JSON using standard-library file output.

10. **Improved Input Validation**
   - The CLI already handles common invalid input.
   - More detailed validation messages could improve usability.

---

## Summary

This project demonstrates how several data structures can work together in a realistic search engine:

- the compressed Trie finds approximate name matches,
- the KD-Tree ranks valid geographic candidates,
- B+ Trees support structured filters,
- heaps maintain top-K results,
- the Segment Tree answers rating analytics queries,
- DSU builds restaurant clusters.

The `SearchEngine` class connects these structures into one workflow, while `main.cpp` provides an interactive terminal interface for using the system.
