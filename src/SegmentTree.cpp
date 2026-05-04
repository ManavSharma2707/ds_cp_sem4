#include "SegmentTree.h"

#include <algorithm>
#include <cmath>

void SegmentTree::clear() {
    m_tree.clear();
    m_leafCount = 0;
    m_totalCount = 0;
}

void SegmentTree::build(const std::vector<double>& ratings) {
    clear();

    m_leafCount = 1;
    while (m_leafCount < kBucketCount) m_leafCount *= 2;
    m_tree.assign(static_cast<size_t>(m_leafCount * 2), RatingStats{});

    for (double rating : ratings) {
        int bucket = ratingToBucket(rating);
        if (bucket < kMinBucket) continue;

        int pos = m_leafCount + (bucket - kMinBucket);
        ++m_tree[pos].count;
        m_tree[pos].sum += rating;
        ++m_totalCount;
    }

    for (int i = m_leafCount - 1; i >= 1; --i) {
        m_tree[i] = merge(m_tree[i * 2], m_tree[i * 2 + 1]);
    }
}

RatingStats SegmentTree::query(double minRating, double maxRating) const {
    if (m_tree.empty() || minRating > maxRating) return {};
    if (maxRating < 0.1 || minRating > 5.0) return {};

    int leftBucket = lowerBucket(minRating);
    int rightBucket = upperBucket(maxRating);
    if (leftBucket > rightBucket) return {};

    int left = m_leafCount + (leftBucket - kMinBucket);
    int right = m_leafCount + (rightBucket - kMinBucket);

    RatingStats result;
    while (left <= right) {
        if (left % 2 == 1) result = merge(result, m_tree[left++]);
        if (right % 2 == 0) result = merge(result, m_tree[right--]);
        left /= 2;
        right /= 2;
    }
    return result;
}

std::vector<RatingBucketSummary> SegmentTree::topBuckets(double minRating,
                                                         double maxRating,
                                                         int limit) const {
    std::vector<RatingBucketSummary> out;
    if (m_tree.empty() || limit <= 0 || minRating > maxRating) return out;
    if (maxRating < 0.1 || minRating > 5.0) return out;

    int leftBucket = lowerBucket(minRating);
    int rightBucket = upperBucket(maxRating);
    if (leftBucket > rightBucket) return out;

    for (int bucket = rightBucket; bucket >= leftBucket; --bucket) {
        int pos = m_leafCount + (bucket - kMinBucket);
        const RatingStats& stats = m_tree[pos];
        if (stats.count == 0) continue;

        out.push_back({bucketToRating(bucket), stats.count, stats.average()});
        if (static_cast<int>(out.size()) >= limit) break;
    }
    return out;
}

int SegmentTree::lowerBucket(double rating) {
    int bucket = static_cast<int>(std::ceil(rating * kScale - 1e-9));
    return std::max(kMinBucket, std::min(kMaxBucket, bucket));
}

int SegmentTree::upperBucket(double rating) {
    int bucket = static_cast<int>(std::floor(rating * kScale + 1e-9));
    return std::max(kMinBucket, std::min(kMaxBucket, bucket));
}

int SegmentTree::ratingToBucket(double rating) {
    if (rating <= 0.0) return -1;
    int bucket = static_cast<int>(std::round(rating * kScale));
    return std::max(kMinBucket, std::min(kMaxBucket, bucket));
}

double SegmentTree::bucketToRating(int bucket) {
    return static_cast<double>(bucket) / kScale;
}

RatingStats SegmentTree::merge(const RatingStats& a, const RatingStats& b) {
    return {a.count + b.count, a.sum + b.sum};
}
