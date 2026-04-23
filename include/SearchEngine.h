#pragma once
#include <vector>
#include <unordered_map>
#include "Restaurant.h"
#include "Trie.h"
#include "KDTree.h"

struct SearchResult {
    int         restaurantId;
    std::string name;
    std::string city;
    std::string locality;
    std::string cuisines;
    double      distanceKm;
    int         editDistance;
    double      rating;
    std::string ratingText;
};

class SearchEngine {
public:
    SearchEngine() = default;

    // Load and index restaurants from CSV
    bool loadData(const std::string& filepath);

    // Search: fuzzy name match + spatial filtering
    std::vector<SearchResult> search(const std::string& query,
                                     double userLat, double userLon,
                                     int topK      = 5,
                                     int maxDist   = 2,
                                     bool useCoords = true) const;

    // Stats
    size_t restaurantCount() const { return m_restaurants.size(); }
    void   printStats() const;

    // Rebuild both indexes from current data
    void rebuildIndexes();

private:
    std::vector<Restaurant>         m_restaurants;
    std::unordered_map<int, size_t> m_idToIndex;  // id -> index in vector
    Trie                            m_trie;
    KDTree                          m_kdtree;

    void buildTrie();
    void buildKDTree();
};