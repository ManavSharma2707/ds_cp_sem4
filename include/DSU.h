#pragma once

#include <cstddef>
#include <vector>

class DSU {
public:
    DSU() = default;
    explicit DSU(size_t n) { reset(n); }

    void reset(size_t n);
    int find(int x);
    int find(int x) const;
    bool unite(int a, int b);
    int size(int x) const;
    size_t count() const { return m_parent.size(); }

private:
    mutable std::vector<int> m_parent;
    std::vector<int> m_size;
};
