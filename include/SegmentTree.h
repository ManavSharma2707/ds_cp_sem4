#pragma once

#include <vector>

struct RatingStats {
    int    count = 0;
    double sum   = 0.0;

    double average() const {
        return count == 0 ? 0.0 : sum / count;
    }
};

struct RatingBucketSummary {
    double rating = 0.0;
    int    count  = 0;
    double average = 0.0;
};

class SegmentTree {
public:
    SegmentTree() = default;

    void clear();
    void build(const std::vector<double>& ratings);
    bool empty() const { return m_totalCount == 0; }
    int totalCount() const { return m_totalCount; }

    RatingStats query(double minRating, double maxRating) const;
    std::vector<RatingBucketSummary> topBuckets(double minRating,
                                                double maxRating,
                                                int limit) const;

private:
    static constexpr int kScale = 10;
    static constexpr int kMinBucket = 1;
    static constexpr int kMaxBucket = 50;
    static constexpr int kBucketCount = kMaxBucket - kMinBucket + 1;

    std::vector<RatingStats> m_tree;
    int m_leafCount = 0;
    int m_totalCount = 0;

    static int lowerBucket(double rating);
    static int upperBucket(double rating);
    static int ratingToBucket(double rating);
    static double bucketToRating(int bucket);
    static RatingStats merge(const RatingStats& a, const RatingStats& b);
};
