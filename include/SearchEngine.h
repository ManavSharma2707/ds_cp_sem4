#pragma once
#include <string>
#include <vector>
#include <unordered_map>
#include <unordered_set>
#include "Restaurant.h"
#include "Trie.h"
#include "KDTree.h"
#include "BPlusTree.h"
#include "SegmentTree.h"
#include "DSU.h"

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

struct StructuredFilter {
    bool        useCity   = false;
    bool        useRating = false;
    bool        usePrice  = false;
    std::string cityNorm;
    int         ratingMin = 0;
    int         ratingMax = 0;
    int         priceMin  = 0;
    int         priceMax  = 0;
};

struct ClusterConfig {
    bool   useSameChain      = true;
    bool   useCuisineCity    = false;
    bool   useGeoProximity   = false;
    bool   useCityRatingBand = false;
    double geoThresholdKm    = 0.005;
    double ratingBandWidth   = 0.2;
};

struct ClusterMember {
    int         restaurantId = 0;
    std::string name;
    std::string city;
    std::string locality;
    std::string cuisines;
    double      rating = 0.0;
};

struct ClusterSummary {
    int clusterId = -1;
    int size = 0;
    std::string sampleName;
    std::string sampleCity;
};

struct ClusterStats {
    int totalClusters = 0;
    int singletonClusters = 0;
    int largestClusterSize = 0;
    double averageClusterSize = 0.0;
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

    // Search with optional structured filters (city, rating bucket, price range)
    std::vector<SearchResult> searchAdvanced(const std::string& query,
                                             double userLat, double userLon,
                                             int topK,
                                             int maxDist,
                                             bool useCoords,
                                             const StructuredFilter& filter) const;

    // Stats
    size_t restaurantCount() const { return m_restaurants.size(); }
    void   printStats() const;
    RatingStats ratingStats(double minRating,
                            double maxRating,
                            const std::string& cityPrefix = "") const;
    std::vector<RatingBucketSummary> ratingBucketSummaries(
                            double minRating,
                            double maxRating,
                            int limit,
                            const std::string& cityPrefix = "") const;
    int clusterIdForRestaurant(int restaurantId) const;
    std::vector<ClusterMember> clusterMembers(int restaurantId,
                                              int limit = 25) const;
    ClusterStats clusterStats() const;
    std::vector<ClusterSummary> largestClusters(int limit = 5) const;

    // Rebuild indexes and analytics structures from current data
    void rebuildIndexes();

private:
    std::vector<Restaurant>         m_restaurants;
    std::unordered_map<int, size_t> m_idToIndex;  // id -> index in vector
    Trie                            m_trie;
    KDTree                          m_kdtree;
    BPlusTree<std::string>          m_cityIndex;
    BPlusTree<int>                  m_ratingIndex;
    BPlusTree<int>                  m_priceIndex;
    SegmentTree                     m_ratingSegmentTree;
    DSU                             m_clusters;
    ClusterConfig                   m_clusterConfig;

    void buildTrie();
    void buildKDTree();
    void buildAllIndexes(const ClusterConfig& config = ClusterConfig());
    void buildBPlusTrees();
    void buildRatingSegmentTree();
    void buildClusters(const ClusterConfig& config = ClusterConfig());
    SegmentTree buildRatingSegmentTreeForCityPrefix(
            const std::string& cityPrefix) const;
    std::unordered_set<int> collectFilterIds(const StructuredFilter& filter) const;
    static int ratingBucket(double rating);
    static int priceBucket(const std::string& priceRange);
    static std::string primaryCuisineKey(const std::string& cuisines);
    static int ratingBand(double rating, double bandWidth);
    static double haversineKm(double lat1, double lon1,
                              double lat2, double lon2);
};
