#include "SearchEngine.h"
#include "CSVParser.h"
#include "Utils.h"
#include <algorithm>
#include <iostream>
#include <unordered_set>
#include <queue>
#include <iomanip>
#include <sstream>

// ---------------------------------------------------------------------------
// loadData
// ---------------------------------------------------------------------------
bool SearchEngine::loadData(const std::string& filepath) {
    m_restaurants = CSVParser::load(filepath);
    if (m_restaurants.empty()) return false;

    // Build ID → index map (use array index as ID if not unique)
    m_idToIndex.clear();
    for (size_t i = 0; i < m_restaurants.size(); ++i) {
        // Ensure IDs are unique — if collision, re-assign
        while (m_idToIndex.count(m_restaurants[i].id))
            ++m_restaurants[i].id;
        m_idToIndex[m_restaurants[i].id] = i;
    }

    buildTrie();
    buildKDTree();
    return true;
}

void SearchEngine::buildTrie() {
    m_trie = Trie();
    for (auto& r : m_restaurants) {
        // Insert full normalized name
        m_trie.insert(r.nameNorm, r.id);
        // Also index each whitespace-separated word so "dominos" can hit
        // the first token of "dominos pizza"
        std::istringstream ss(r.nameNorm);
        std::string word;
        while (ss >> word) {
            if (word != r.nameNorm) // avoid double-inserting single-word names
                m_trie.insert(word, r.id);
        }
    }
    std::cout << "[SearchEngine] Trie built with " << m_trie.size()
              << " entries.\n";
}

void SearchEngine::buildKDTree() {
    std::vector<Point2D> pts;
    pts.reserve(m_restaurants.size());
    for (auto& r : m_restaurants) {
        if (r.hasCoords)
            pts.push_back({r.lat, r.lon, r.id});
    }
    m_kdtree.build(pts);
    std::cout << "[SearchEngine] KD-Tree built with " << pts.size()
              << " geo-tagged restaurants.\n";
}

void SearchEngine::rebuildIndexes() {
    buildTrie();
    buildKDTree();
}

// ---------------------------------------------------------------------------
// printStats
// ---------------------------------------------------------------------------
void SearchEngine::printStats() const {
    int withCoords = 0;
    std::unordered_set<std::string> cities;
    for (auto& r : m_restaurants) {
        if (r.hasCoords) ++withCoords;
        if (!r.city.empty()) cities.insert(r.city);
    }
    Utils::printSeparator();
    std::cout << "  Total restaurants : " << m_restaurants.size() << '\n';
    std::cout << "  With coordinates  : " << withCoords << '\n';
    std::cout << "  Unique cities     : " << cities.size() << '\n';
    std::cout << "  Trie entries      : " << m_trie.size() << '\n';
    Utils::printSeparator();
}

// ---------------------------------------------------------------------------
// search: fuzzy name + spatial ranking
// ---------------------------------------------------------------------------
std::vector<SearchResult> SearchEngine::search(
        const std::string& query,
        double userLat, double userLon,
        int topK, int maxDist, bool useCoords) const {

    std::string normQuery = Utils::normalize(query);
    if (normQuery.empty()) return {};

    // ---- Step 1: Fuzzy Trie search ----
    auto fuzzyMatches = m_trie.fuzzySearch(normQuery, maxDist);

    if (fuzzyMatches.empty()) return {};

    // Build a candidate ID set and a map: id → editDistance
    std::unordered_set<int> candidateIds;
    std::unordered_map<int,int> editDistMap;
    for (auto& fm : fuzzyMatches) {
        candidateIds.insert(fm.restaurantId);
        // Keep best (lowest) edit distance
        auto it = editDistMap.find(fm.restaurantId);
        if (it == editDistMap.end() || fm.editDistance < it->second)
            editDistMap[fm.restaurantId] = fm.editDistance;
    }

    // ---- Step 2: Spatial ranking ----
    // Priority queue: (score, SearchResult)
    // We rank by: distance (primary), editDistance (secondary), name (tertiary)
    // max-heap → we negate distance for min-heap behaviour via comparator

    struct RankEntry {
        double      distKm;
        int         editDist;
        std::string name;
        int         id;
    };
    auto cmp = [](const RankEntry& a, const RankEntry& b) {
        // max-heap so worst at top → we keep the best topK
        if (a.distKm != b.distKm) return a.distKm < b.distKm; // farther = worse
        if (a.editDist != b.editDist) return a.editDist < b.editDist;
        return a.name > b.name; // alphabetically smaller = better
    };
    // We use a max-heap (so we can pop the worst when size > topK)
    std::priority_queue<RankEntry, std::vector<RankEntry>, decltype(cmp)> pq(cmp);

    if (useCoords && !m_kdtree.empty()) {
        // Use KD-Tree to get distances for candidates
        auto kdResults = m_kdtree.knn(userLat, userLon,
                                       static_cast<int>(candidateIds.size()),
                                       &candidateIds);

        // KD-Tree may not return all candidates (those without coords)
        std::unordered_set<int> kdFound;
        for (auto& kr : kdResults) {
            kdFound.insert(kr.restaurantId);
            auto idxIt = m_idToIndex.find(kr.restaurantId);
            if (idxIt == m_idToIndex.end()) continue;
            const auto& r = m_restaurants[idxIt->second];

            int ed = editDistMap.count(r.id) ? editDistMap.at(r.id) : maxDist;
            RankEntry entry{kr.distanceKm, ed, r.name, r.id};

            if (static_cast<int>(pq.size()) < topK) {
                pq.push(entry);
            } else if (cmp(entry, pq.top())) {
                pq.pop();
                pq.push(entry);
            }
        }

        // For candidates without coords, assign a large distance
        for (int cid : candidateIds) {
            if (kdFound.count(cid)) continue;
            auto idxIt = m_idToIndex.find(cid);
            if (idxIt == m_idToIndex.end()) continue;
            const auto& r = m_restaurants[idxIt->second];
            if (r.hasCoords) continue; // was filtered for other reason

            int ed = editDistMap.count(r.id) ? editDistMap.at(r.id) : maxDist;
            constexpr double BIG = 1e9;
            RankEntry entry{BIG, ed, r.name, r.id};
            if (static_cast<int>(pq.size()) < topK) {
                pq.push(entry);
            } else if (cmp(entry, pq.top())) {
                pq.pop();
                pq.push(entry);
            }
        }
    } else {
        // No spatial info: rank purely by edit distance
        for (int cid : candidateIds) {
            auto idxIt = m_idToIndex.find(cid);
            if (idxIt == m_idToIndex.end()) continue;
            const auto& r = m_restaurants[idxIt->second];
            int ed = editDistMap.count(r.id) ? editDistMap.at(r.id) : maxDist;
            RankEntry entry{static_cast<double>(ed), ed, r.name, r.id};
            if (static_cast<int>(pq.size()) < topK) {
                pq.push(entry);
            } else if (cmp(entry, pq.top())) {
                pq.pop();
                pq.push(entry);
            }
        }
    }

    // ---- Step 3: Extract results (best first) ----
    std::vector<SearchResult> results;
    results.reserve(pq.size());
    while (!pq.empty()) {
        auto& top = pq.top();
        auto idxIt = m_idToIndex.find(top.id);
        if (idxIt != m_idToIndex.end()) {
            const auto& r = m_restaurants[idxIt->second];
            SearchResult sr;
            sr.restaurantId = r.id;
            sr.name         = r.name;
            sr.city         = r.city;
            sr.locality     = r.locality;
            sr.cuisines     = r.cuisines;
            sr.distanceKm   = top.distKm >= 1e8 ? -1.0 : top.distKm;
            sr.editDistance = top.editDist;
            sr.rating       = r.rating;
            sr.ratingText   = r.ratingText;
            results.push_back(sr);
        }
        pq.pop();
    }
    // Results came out of max-heap (worst-first), reverse for best-first
    std::reverse(results.begin(), results.end());
    return results;
}