#include "SearchEngine.h"
#include "CSVParser.h"
#include "Utils.h"
#include <algorithm>
#include <iostream>
#include <unordered_set>
#include <queue>
#include <iomanip>
#include <sstream>
#include <cmath>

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

    buildAllIndexes();
    return true;
}

void SearchEngine::buildAllIndexes(const ClusterConfig& config) {
    buildTrie();
    buildKDTree();
    buildBPlusTrees();
    buildRatingSegmentTree();
    buildClusters(config);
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

void SearchEngine::buildBPlusTrees() {
    m_cityIndex.clear();
    m_ratingIndex.clear();
    m_priceIndex.clear();

    for (const auto& r : m_restaurants) {
        std::string cityKey = Utils::normalize(r.city);
        if (!cityKey.empty())
            m_cityIndex.insert(cityKey, r.id);

        int rb = ratingBucket(r.rating);
        if (rb >= 1)
            m_ratingIndex.insert(rb, r.id);

        int pb = priceBucket(r.priceRange);
        if (pb >= 1)
            m_priceIndex.insert(pb, r.id);
    }
    std::cout << "[SearchEngine] B+ Tree indexes built for city/rating/price.\n";
}

void SearchEngine::buildRatingSegmentTree() {
    std::vector<double> ratings;
    ratings.reserve(m_restaurants.size());
    for (const auto& r : m_restaurants) {
        if (r.rating > 0.0) ratings.push_back(r.rating);
    }
    m_ratingSegmentTree.build(ratings);
    std::cout << "[SearchEngine] Segment Tree built with "
              << ratings.size() << " rated restaurants.\n";
}

void SearchEngine::rebuildIndexes() {
    buildAllIndexes(m_clusterConfig);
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
    std::cout << "  KD-Tree points    : " << m_kdtree.size() << '\n';
    std::cout << "  City index keys   : " << m_cityIndex.keyCount() << '\n';
    std::cout << "  Rating index keys : " << m_ratingIndex.keyCount() << '\n';
    std::cout << "  Price index keys  : " << m_priceIndex.keyCount() << '\n';
    std::cout << "  Rated analytics   : " << m_ratingSegmentTree.totalCount() << '\n';
    std::cout << "  DSU clusters      : " << clusterStats().totalClusters << '\n';
    Utils::printSeparator();
}

void SearchEngine::buildClusters(const ClusterConfig& config) {
    m_clusterConfig = config;
    m_clusters.reset(m_restaurants.size());

    std::unordered_map<std::string, size_t> chainLeader;
    std::unordered_map<std::string, size_t> cuisineLeader;
    std::unordered_map<std::string, size_t> ratingLeader;

    for (size_t i = 0; i < m_restaurants.size(); ++i) {
        const auto& r = m_restaurants[i];
        std::string cityKey = Utils::normalize(r.city);
        std::string localityKey = Utils::normalize(r.locality);

        // Same normalized name is treated as one chain across cities.
        if (config.useSameChain && r.nameNorm.size() >= 3) {
            auto it = chainLeader.find(r.nameNorm);
            if (it == chainLeader.end()) chainLeader[r.nameNorm] = i;
            else m_clusters.unite(static_cast<int>(i), static_cast<int>(it->second));
        }

        // Cuisine and rating rules stay local to avoid city-wide mega-clusters.
        std::string cuisineKey = primaryCuisineKey(r.cuisines);
        if (config.useCuisineCity && !cityKey.empty() &&
                !localityKey.empty() && !cuisineKey.empty()) {
            std::string key = cityKey + "|" + localityKey + "|" + cuisineKey;
            auto it = cuisineLeader.find(key);
            if (it == cuisineLeader.end()) cuisineLeader[key] = i;
            else m_clusters.unite(static_cast<int>(i), static_cast<int>(it->second));
        }

        // City, locality and rating band links nearby similarly-rated places.
        int band = ratingBand(r.rating, config.ratingBandWidth);
        if (config.useCityRatingBand && !cityKey.empty() &&
                !localityKey.empty() && band >= 0) {
            std::string key = cityKey + "|" + localityKey + "|" +
                              std::to_string(band);
            auto it = ratingLeader.find(key);
            if (it == ratingLeader.end()) ratingLeader[key] = i;
            else m_clusters.unite(static_cast<int>(i), static_cast<int>(it->second));
        }
    }

    if (config.useGeoProximity && config.geoThresholdKm > 0.0) {
        std::unordered_map<std::string, std::vector<size_t>> grid;
        double cellDeg = config.geoThresholdKm / 111.0;
        if (cellDeg <= 0.0) cellDeg = 0.01;

        for (size_t i = 0; i < m_restaurants.size(); ++i) {
            const auto& r = m_restaurants[i];
            if (!r.hasCoords) continue;

            int latCell = static_cast<int>(std::floor(r.lat / cellDeg));
            int lonCell = static_cast<int>(std::floor(r.lon / cellDeg));
            for (int dx = -2; dx <= 2; ++dx) {
                for (int dy = -2; dy <= 2; ++dy) {
                    std::string key = std::to_string(latCell + dx) + "|" +
                                      std::to_string(lonCell + dy);
                    auto it = grid.find(key);
                    if (it == grid.end()) continue;

                    for (size_t j : it->second) {
                        const auto& other = m_restaurants[j];
                        if (haversineKm(r.lat, r.lon, other.lat, other.lon)
                                <= config.geoThresholdKm) {
                            m_clusters.unite(static_cast<int>(i),
                                             static_cast<int>(j));
                        }
                    }
                }
            }

            std::string ownKey = std::to_string(latCell) + "|" +
                                 std::to_string(lonCell);
            grid[ownKey].push_back(i);
        }
    }

    std::cout << "[SearchEngine] DSU clusters built with "
              << clusterStats().totalClusters << " components.\n";
}

int SearchEngine::clusterIdForRestaurant(int restaurantId) const {
    auto it = m_idToIndex.find(restaurantId);
    if (it == m_idToIndex.end() || m_clusters.count() == 0) return -1;
    int root = m_clusters.find(static_cast<int>(it->second));
    return m_restaurants[static_cast<size_t>(root)].id;
}

std::vector<ClusterMember> SearchEngine::clusterMembers(int restaurantId,
                                                        int limit) const {
    std::vector<ClusterMember> out;
    auto it = m_idToIndex.find(restaurantId);
    if (it == m_idToIndex.end() || m_clusters.count() == 0) return out;

    int root = m_clusters.find(static_cast<int>(it->second));
    for (size_t i = 0; i < m_restaurants.size(); ++i) {
        if (m_clusters.find(static_cast<int>(i)) != root) continue;
        const auto& r = m_restaurants[i];
        out.push_back({r.id, r.name, r.city, r.locality, r.cuisines, r.rating});
        if (limit > 0 && static_cast<int>(out.size()) >= limit) break;
    }
    return out;
}

ClusterStats SearchEngine::clusterStats() const {
    ClusterStats stats;
    if (m_clusters.count() == 0) return stats;

    std::unordered_map<int, int> sizes;
    for (size_t i = 0; i < m_restaurants.size(); ++i) {
        ++sizes[m_clusters.find(static_cast<int>(i))];
    }

    stats.totalClusters = static_cast<int>(sizes.size());
    for (const auto& kv : sizes) {
        if (kv.second == 1) ++stats.singletonClusters;
        if (kv.second > stats.largestClusterSize)
            stats.largestClusterSize = kv.second;
    }
    if (stats.totalClusters > 0) {
        stats.averageClusterSize =
            static_cast<double>(m_restaurants.size()) / stats.totalClusters;
    }
    return stats;
}

std::vector<ClusterSummary> SearchEngine::largestClusters(int limit) const {
    std::vector<ClusterSummary> summaries;
    if (m_clusters.count() == 0 || limit <= 0) return summaries;

    std::unordered_map<int, int> sizes;
    for (size_t i = 0; i < m_restaurants.size(); ++i) {
        ++sizes[m_clusters.find(static_cast<int>(i))];
    }

    summaries.reserve(sizes.size());
    for (const auto& kv : sizes) {
        const auto& sample = m_restaurants[static_cast<size_t>(kv.first)];
        summaries.push_back({sample.id, kv.second, sample.name, sample.city});
    }

    std::sort(summaries.begin(), summaries.end(),
              [](const ClusterSummary& a, const ClusterSummary& b) {
                  if (a.size != b.size) return a.size > b.size;
                  return a.sampleName < b.sampleName;
              });
    if (static_cast<int>(summaries.size()) > limit)
        summaries.resize(static_cast<size_t>(limit));
    return summaries;
}

RatingStats SearchEngine::ratingStats(double minRating,
                                      double maxRating,
                                      const std::string& cityPrefix) const {
    if (Utils::normalize(cityPrefix).empty())
        return m_ratingSegmentTree.query(minRating, maxRating);

    SegmentTree cityTree = buildRatingSegmentTreeForCityPrefix(cityPrefix);
    return cityTree.query(minRating, maxRating);
}

std::vector<RatingBucketSummary> SearchEngine::ratingBucketSummaries(
        double minRating,
        double maxRating,
        int limit,
        const std::string& cityPrefix) const {
    if (Utils::normalize(cityPrefix).empty())
        return m_ratingSegmentTree.topBuckets(minRating, maxRating, limit);

    SegmentTree cityTree = buildRatingSegmentTreeForCityPrefix(cityPrefix);
    return cityTree.topBuckets(minRating, maxRating, limit);
}

SegmentTree SearchEngine::buildRatingSegmentTreeForCityPrefix(
        const std::string& cityPrefix) const {
    std::string cityNorm = Utils::normalize(cityPrefix);
    std::vector<double> ratings;
    ratings.reserve(m_restaurants.size());

    for (const auto& r : m_restaurants) {
        std::string restaurantCity = Utils::normalize(r.city);
        if (r.rating > 0.0 &&
            restaurantCity.compare(0, cityNorm.size(), cityNorm) == 0) {
            ratings.push_back(r.rating);
        }
    }

    SegmentTree tree;
    tree.build(ratings);
    return tree;
}

// ---------------------------------------------------------------------------
// search: fuzzy name + spatial ranking
// ---------------------------------------------------------------------------
std::vector<SearchResult> SearchEngine::search(
        const std::string& query,
        double userLat, double userLon,
        int topK, int maxDist, bool useCoords) const {
    StructuredFilter noFilter;
    return searchAdvanced(query, userLat, userLon, topK, maxDist, useCoords, noFilter);
}

std::unordered_set<int> SearchEngine::collectFilterIds(
        const StructuredFilter& filter) const {
    std::unordered_set<int> result;
    bool initialized = false;

    auto apply = [&](const std::vector<int>& ids) {
        if (!initialized) {
            result.insert(ids.begin(), ids.end());
            initialized = true;
            return;
        }
        std::unordered_set<int> next;
        for (int id : ids) {
            if (result.count(id)) next.insert(id);
        }
        result.swap(next);
    };

    if (filter.useCity)
        apply(m_cityIndex.search(filter.cityNorm));
    if (filter.useRating)
        apply(m_ratingIndex.rangeSearch(filter.ratingMin, filter.ratingMax));
    if (filter.usePrice)
        apply(m_priceIndex.rangeSearch(filter.priceMin, filter.priceMax));

    if (!initialized) result.clear();
    return result;
}

int SearchEngine::ratingBucket(double rating) {
    if (rating <= 0.0) return -1;
    int bucket = static_cast<int>(rating);
    if (bucket == 0 && rating > 0.0) bucket = 1;
    if (bucket > 5) bucket = 5;
    return bucket;
}

int SearchEngine::priceBucket(const std::string& priceRange) {
    int val = 0;
    if (!Utils::parseInt(priceRange, val) || val <= 0) return -1;
    if (val <= 4) return val;
    if (val <= 300) return 1;
    if (val <= 700) return 2;
    if (val <= 1200) return 3;
    return 4;
}

std::string SearchEngine::primaryCuisineKey(const std::string& cuisines) {
    size_t comma = cuisines.find(',');
    std::string first = comma == std::string::npos
        ? cuisines
        : cuisines.substr(0, comma);
    return Utils::normalize(first);
}

int SearchEngine::ratingBand(double rating, double bandWidth) {
    if (rating <= 0.0 || bandWidth <= 0.0) return -1;
    return static_cast<int>(std::floor(rating / bandWidth));
}

double SearchEngine::haversineKm(double lat1, double lon1,
                                 double lat2, double lon2) {
    static constexpr double PI = 3.14159265358979323846;
    static constexpr double EARTH_KM = 6371.0;
    auto toRad = [](double deg) { return deg * PI / 180.0; };

    double dLat = toRad(lat2 - lat1);
    double dLon = toRad(lon2 - lon1);
    double rLat1 = toRad(lat1);
    double rLat2 = toRad(lat2);

    double a = std::sin(dLat / 2.0) * std::sin(dLat / 2.0) +
               std::cos(rLat1) * std::cos(rLat2) *
               std::sin(dLon / 2.0) * std::sin(dLon / 2.0);
    double c = 2.0 * std::atan2(std::sqrt(a), std::sqrt(1.0 - a));
    return EARTH_KM * c;
}

// ---------------------------------------------------------------------------
// searchAdvanced: fuzzy name + structured filter + spatial ranking
// ---------------------------------------------------------------------------
std::vector<SearchResult> SearchEngine::searchAdvanced(
        const std::string& query,
        double userLat, double userLon,
        int topK, int maxDist, bool useCoords,
        const StructuredFilter& filter) const {

    std::string normQuery = Utils::normalize(query);
    bool hasName = !normQuery.empty();
    bool hasFilter = filter.useCity || filter.useRating || filter.usePrice;

    if (!hasName && !hasFilter) return {};

    std::unordered_set<int> candidateIds;
    std::unordered_map<int,int> editDistMap;

    if (hasName) {
        // ---- Step 1: Fuzzy Trie search ----
        auto fuzzyMatches = m_trie.fuzzySearch(normQuery, maxDist);
        if (fuzzyMatches.empty()) return {};

        for (auto& fm : fuzzyMatches) {
            candidateIds.insert(fm.restaurantId);
            auto it = editDistMap.find(fm.restaurantId);
            if (it == editDistMap.end() || fm.editDistance < it->second)
                editDistMap[fm.restaurantId] = fm.editDistance;
        }
    }

    if (hasFilter) {
        auto filterIds = collectFilterIds(filter);
        if (filterIds.empty()) return {};

        if (hasName) {
            std::unordered_set<int> next;
            for (int id : candidateIds) {
                if (filterIds.count(id)) next.insert(id);
            }
            candidateIds.swap(next);
            if (candidateIds.empty()) return {};
        } else {
            candidateIds = std::move(filterIds);
        }
    }

    if (!hasName) {
        for (int id : candidateIds)
            editDistMap[id] = 0;
    }

    // ---- Step 2: Spatial ranking ----
    struct RankEntry {
        double      distKm;
        int         editDist;
        std::string name;
        int         id;
    };
    auto cmp = [](const RankEntry& a, const RankEntry& b) {
        if (a.distKm != b.distKm) return a.distKm < b.distKm;
        if (a.editDist != b.editDist) return a.editDist < b.editDist;
        return a.name > b.name;
    };
    std::priority_queue<RankEntry, std::vector<RankEntry>, decltype(cmp)> pq(cmp);

    if (useCoords && !m_kdtree.empty()) {
        auto kdResults = m_kdtree.knn(userLat, userLon,
                                       static_cast<int>(candidateIds.size()),
                                       &candidateIds);

        std::unordered_set<int> kdFound;
        for (auto& kr : kdResults) {
            kdFound.insert(kr.restaurantId);
            auto idxIt = m_idToIndex.find(kr.restaurantId);
            if (idxIt == m_idToIndex.end()) continue;
            const auto& r = m_restaurants[idxIt->second];

            int ed = editDistMap.count(r.id) ? editDistMap.at(r.id) : maxDist;
            if (!hasName) ed = 0;
            RankEntry entry{kr.distanceKm, ed, r.name, r.id};

            if (static_cast<int>(pq.size()) < topK) {
                pq.push(entry);
            } else if (cmp(entry, pq.top())) {
                pq.pop();
                pq.push(entry);
            }
        }

        for (int cid : candidateIds) {
            if (kdFound.count(cid)) continue;
            auto idxIt = m_idToIndex.find(cid);
            if (idxIt == m_idToIndex.end()) continue;
            const auto& r = m_restaurants[idxIt->second];
            if (r.hasCoords) continue;

            int ed = editDistMap.count(r.id) ? editDistMap.at(r.id) : maxDist;
            if (!hasName) ed = 0;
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
        for (int cid : candidateIds) {
            auto idxIt = m_idToIndex.find(cid);
            if (idxIt == m_idToIndex.end()) continue;
            const auto& r = m_restaurants[idxIt->second];
            int ed = editDistMap.count(r.id) ? editDistMap.at(r.id) : maxDist;
            if (!hasName) ed = 0;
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
    std::reverse(results.begin(), results.end());
    return results;
}
