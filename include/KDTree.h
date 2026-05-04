#pragma once
#include <cstddef>
#include <vector>
#include <memory>
#include <unordered_set>
#include <limits>

struct Point2D {
    double x;   // latitude
    double y;   // longitude
    int    id;  // restaurant ID
};

struct KDResult {
    int    restaurantId;
    double distanceKm;
};

class KDTree {
public:
    KDTree() : m_root(nullptr), m_size(0) {}

    // Build balanced KD-Tree from a list of points
    void build(std::vector<Point2D> points);

    // Find up to k nearest neighbors; optionally filter by candidateIds
    std::vector<KDResult> knn(double queryLat, double queryLon,
                              int k,
                              const std::unordered_set<int>* candidateIds = nullptr) const;

    bool empty() const { return m_root == nullptr; }
    size_t size() const { return m_size; }

private:
    struct Node {
        Point2D point;
        std::unique_ptr<Node> left;
        std::unique_ptr<Node> right;
    };

    std::unique_ptr<Node> m_root;
    size_t m_size;

    std::unique_ptr<Node> buildRecursive(std::vector<Point2D>& pts,
                                         int lo, int hi, int depth);

    void searchRecursive(const Node* node,
                         double qx, double qy,
                         int k, int depth,
                         const std::unordered_set<int>* filter,
                         // max-heap: (dist, id)
                         std::vector<std::pair<double,int>>& heap) const;

    // Haversine distance in km
    static double haversine(double lat1, double lon1,
                            double lat2, double lon2);
};
