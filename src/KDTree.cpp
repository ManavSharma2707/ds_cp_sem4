#include "KDTree.h"
#include <algorithm>
#include <cmath>
#include <queue>

// ---------------------------------------------------------------------------
// Build a balanced 2D KD-Tree.
// ---------------------------------------------------------------------------
void KDTree::build(std::vector<Point2D> points) {
    m_size = points.size();
    m_root = buildRecursive(points, 0, static_cast<int>(points.size()) - 1, 0);
}

std::unique_ptr<KDTree::Node> KDTree::buildRecursive(
        std::vector<Point2D>& pts, int lo, int hi, int depth) {
    if (lo > hi) return nullptr;

    // Alternate splitting axis: depth%2 == 0 → split on x(lat), else y(lon)
    int axis = depth % 2;
    int mid  = (lo + hi) / 2;

    // Partial sort so pts[mid] is the median
    std::nth_element(pts.begin() + lo, pts.begin() + mid, pts.begin() + hi + 1,
        [axis](const Point2D& a, const Point2D& b) {
            return (axis == 0) ? (a.x < b.x) : (a.y < b.y);
        });

    auto node       = std::make_unique<Node>();
    node->point     = pts[mid];
    node->left      = buildRecursive(pts, lo, mid - 1, depth + 1);
    node->right     = buildRecursive(pts, mid + 1, hi, depth + 1);
    return node;
}

// ---------------------------------------------------------------------------
// KNN search using a max-heap of size k.
// ---------------------------------------------------------------------------
std::vector<KDResult> KDTree::knn(double queryLat, double queryLon,
                                   int k,
                                   const std::unordered_set<int>* filter) const {
    if (!m_root || k <= 0) return {};

    // max-heap: (distance, restaurantId) — we keep the k smallest distances
    std::vector<std::pair<double,int>> heap;
    heap.reserve(static_cast<size_t>(k) + 1);

    searchRecursive(m_root.get(), queryLat, queryLon, k, 0, filter, heap);

    // Convert heap → sorted results (closest first)
    std::sort(heap.begin(), heap.end(),
              [](const auto& a, const auto& b){ return a.first < b.first; });

    std::vector<KDResult> out;
    out.reserve(heap.size());
    for (auto& [d, id] : heap)
        out.push_back({id, d});
    return out;
}

void KDTree::searchRecursive(const Node* node,
                              double qx, double qy,
                              int k, int depth,
                              const std::unordered_set<int>* filter,
                              std::vector<std::pair<double,int>>& heap) const {
    if (!node) return;

    // Compute actual distance to this node's point
    double d = haversine(qx, qy, node->point.x, node->point.y);

    // Check filter
    bool eligible = !filter || (filter->count(node->point.id) > 0);

    if (eligible) {
        if (static_cast<int>(heap.size()) < k) {
            heap.push_back({d, node->point.id});
            // Maintain max-heap property
            std::push_heap(heap.begin(), heap.end());
        } else if (!heap.empty() && d < heap.front().first) {
            std::pop_heap(heap.begin(), heap.end());
            heap.back() = {d, node->point.id};
            std::push_heap(heap.begin(), heap.end());
        }
    }

    // Decide which subtree to explore first
    int axis      = depth % 2;
    double nodeVal = (axis == 0) ? node->point.x : node->point.y;
    double queryVal = (axis == 0) ? qx : qy;
    double axisDiff = queryVal - nodeVal; // signed

    // Primary and secondary subtrees
    const Node* primary   = (axisDiff <= 0) ? node->left.get()  : node->right.get();
    const Node* secondary = (axisDiff <= 0) ? node->right.get() : node->left.get();

    searchRecursive(primary, qx, qy, k, depth + 1, filter, heap);

    // Prune secondary branch: distance to splitting plane (in km, approx.)
    // We compare against worst current answer
    double planeDist = std::abs(axisDiff) * 111.32; // rough km/degree

    double worstInHeap = heap.empty() ? std::numeric_limits<double>::max()
                                      : heap.front().first;

    if (static_cast<int>(heap.size()) < k || planeDist < worstInHeap) {
        searchRecursive(secondary, qx, qy, k, depth + 1, filter, heap);
    }
}

// ---------------------------------------------------------------------------
// Haversine formula: returns distance in km between two lat/lon points.
// ---------------------------------------------------------------------------
double KDTree::haversine(double lat1, double lon1,
                          double lat2, double lon2) {
    constexpr double R  = 6371.0; // Earth radius km
    constexpr double PI = 3.14159265358979323846;
    auto toRad = [&](double deg){ return deg * PI / 180.0; };

    double dLat = toRad(lat2 - lat1);
    double dLon = toRad(lon2 - lon1);
    double a    = std::sin(dLat/2) * std::sin(dLat/2)
                + std::cos(toRad(lat1)) * std::cos(toRad(lat2))
                * std::sin(dLon/2) * std::sin(dLon/2);
    double c    = 2 * std::atan2(std::sqrt(a), std::sqrt(1-a));
    return R * c;
}
