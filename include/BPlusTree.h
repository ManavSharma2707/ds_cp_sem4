#pragma once
#include <algorithm>
#include <functional>
#include <iterator>
#include <memory>
#include <optional>
#include <vector>

template <typename Key, typename Compare = std::less<Key>>
class BPlusTree {
public:
    explicit BPlusTree(size_t order = 4, Compare comp = Compare())
        : m_order(order < 3 ? 3 : order),
          m_maxKeys(m_order - 1),
          m_comp(comp),
          m_root(nullptr),
          m_keyCount(0) {}

    void clear() {
        m_root.reset();
        m_keyCount = 0;
    }

    bool empty() const { return m_root == nullptr; }
    size_t keyCount() const { return m_keyCount; }

    void insert(const Key& key, int value) {
        if (!m_root) {
            m_root = std::make_unique<Node>(true);
            m_root->keys.push_back(key);
            m_root->values.push_back({value});
            ++m_keyCount;
            return;
        }

        auto split = insertRecursive(m_root.get(), key, value);
        if (split) {
            auto newRoot = std::make_unique<Node>(false);
            newRoot->keys.push_back(split->separator);
            newRoot->children.push_back(std::move(m_root));
            newRoot->children.push_back(std::move(split->right));
            m_root = std::move(newRoot);
        }
    }

    std::vector<int> search(const Key& key) const {
        const Node* leaf = findLeaf(key);
        if (!leaf) return {};

        auto it = std::lower_bound(leaf->keys.begin(), leaf->keys.end(),
                                   key, m_comp);
        if (it != leaf->keys.end() && keysEqual(*it, key)) {
            size_t idx = static_cast<size_t>(std::distance(leaf->keys.begin(), it));
            return leaf->values[idx];
        }
        return {};
    }

    std::vector<int> rangeSearch(const Key& low, const Key& high) const {
        std::vector<int> out;
        if (!m_root || m_comp(high, low)) return out;

        const Node* leaf = findLeaf(low);
        if (!leaf) return out;

        while (leaf) {
            for (size_t i = 0; i < leaf->keys.size(); ++i) {
                const Key& k = leaf->keys[i];
                if (m_comp(k, low)) continue;
                if (m_comp(high, k)) return out;
                out.insert(out.end(),
                           leaf->values[i].begin(),
                           leaf->values[i].end());
            }
            leaf = leaf->next;
        }
        return out;
    }

private:
    struct Node {
        explicit Node(bool leaf) : isLeaf(leaf), next(nullptr) {}
        bool isLeaf;
        std::vector<Key> keys;
        std::vector<std::unique_ptr<Node>> children; // internal nodes
        std::vector<std::vector<int>> values;        // leaf nodes
        Node* next;
    };

    struct SplitResult {
        Key separator;
        std::unique_ptr<Node> right;
    };

    std::optional<SplitResult> insertRecursive(Node* node,
                                               const Key& key,
                                               int value) {
        if (node->isLeaf) {
            auto it = std::lower_bound(node->keys.begin(), node->keys.end(),
                                       key, m_comp);
            size_t idx = static_cast<size_t>(std::distance(node->keys.begin(), it));
            if (it != node->keys.end() && keysEqual(*it, key)) {
                node->values[idx].push_back(value);
            } else {
                node->keys.insert(it, key);
                node->values.insert(node->values.begin() + idx, std::vector<int>{value});
                ++m_keyCount;
            }

            if (node->keys.size() <= m_maxKeys) return std::nullopt;
            return splitLeaf(node);
        }

        size_t childIdx = findChildIndex(node, key);
        auto split = insertRecursive(node->children[childIdx].get(), key, value);
        if (!split) return std::nullopt;

        node->keys.insert(node->keys.begin() + childIdx, split->separator);
        node->children.insert(node->children.begin() + childIdx + 1,
                              std::move(split->right));

        if (node->keys.size() <= m_maxKeys) return std::nullopt;
        return splitInternal(node);
    }

    std::optional<SplitResult> splitLeaf(Node* node) {
        auto right = std::make_unique<Node>(true);
        size_t mid = (node->keys.size() + 1) / 2;

        right->keys.assign(node->keys.begin() + mid, node->keys.end());
        right->values.assign(node->values.begin() + mid, node->values.end());
        node->keys.erase(node->keys.begin() + mid, node->keys.end());
        node->values.erase(node->values.begin() + mid, node->values.end());

        right->next = node->next;
        node->next = right.get();

        SplitResult result{right->keys.front(), std::move(right)};
        return result;
    }

    std::optional<SplitResult> splitInternal(Node* node) {
        auto right = std::make_unique<Node>(false);
        size_t mid = node->keys.size() / 2;

        Key separator = node->keys[mid];
        right->keys.assign(node->keys.begin() + mid + 1, node->keys.end());
        node->keys.erase(node->keys.begin() + mid, node->keys.end());

        right->children.reserve(node->children.size() - (mid + 1));
        for (size_t i = mid + 1; i < node->children.size(); ++i) {
            right->children.push_back(std::move(node->children[i]));
        }
        node->children.erase(node->children.begin() + mid + 1, node->children.end());

        SplitResult result{separator, std::move(right)};
        return result;
    }

    size_t findChildIndex(const Node* node, const Key& key) const {
        auto it = std::upper_bound(node->keys.begin(), node->keys.end(),
                                   key,
                                   [this](const Key& a, const Key& b) {
                                       return m_comp(a, b);
                                   });
        return static_cast<size_t>(std::distance(node->keys.begin(), it));
    }

    const Node* findLeaf(const Key& key) const {
        const Node* cur = m_root.get();
        while (cur && !cur->isLeaf) {
            size_t idx = findChildIndex(cur, key);
            cur = cur->children[idx].get();
        }
        return cur;
    }

    bool keysEqual(const Key& a, const Key& b) const {
        return !m_comp(a, b) && !m_comp(b, a);
    }

    size_t m_order;
    size_t m_maxKeys;
    Compare m_comp;
    std::unique_ptr<Node> m_root;
    size_t m_keyCount;
};
