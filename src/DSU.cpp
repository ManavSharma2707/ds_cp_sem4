#include "DSU.h"

#include <algorithm>
#include <numeric>

void DSU::reset(size_t n) {
    m_parent.resize(n);
    m_size.assign(n, 1);
    std::iota(m_parent.begin(), m_parent.end(), 0);
}

int DSU::find(int x) {
    if (m_parent[x] != x)
        m_parent[x] = find(m_parent[x]);
    return m_parent[x];
}

int DSU::find(int x) const {
    if (m_parent[x] != x)
        m_parent[x] = find(m_parent[x]);
    return m_parent[x];
}

bool DSU::unite(int a, int b) {
    int rootA = find(a);
    int rootB = find(b);
    if (rootA == rootB) return false;

    if (m_size[rootA] < m_size[rootB])
        std::swap(rootA, rootB);
    m_parent[rootB] = rootA;
    m_size[rootA] += m_size[rootB];
    return true;
}

int DSU::size(int x) const {
    int root = find(x);
    return m_size[root];
}
