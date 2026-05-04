#include "Trie.h"
#include <algorithm>

// ---------------------------------------------------------------------------
// Trie
// ---------------------------------------------------------------------------
Trie::Trie() : m_root(std::make_unique<TrieNode>()), m_size(0) {}

std::string Trie::asciiKey(const std::string& s) {
    std::string out;
    out.reserve(s.size());
    for (unsigned char c : s) {
        if (c < 128) out.push_back(static_cast<char>(c));
    }
    return out;
}

size_t Trie::commonPrefixLen(const std::string& a,
                             const std::string& b,
                             size_t bStart) {
    size_t i = 0;
    while (i < a.size() && bStart + i < b.size() &&
           a[i] == b[bStart + i]) {
        ++i;
    }
    return i;
}

TrieNode* Trie::splitChild(TrieNode* parent,
                           char childKey,
                           size_t splitPos) {
    auto childIt = parent->children.find(childKey);
    if (childIt == parent->children.end()) return nullptr;

    std::unique_ptr<TrieNode> oldChild = std::move(childIt->second);
    std::string commonEdge = oldChild->edge.substr(0, splitPos);
    oldChild->edge = oldChild->edge.substr(splitPos);

    auto middle = std::make_unique<TrieNode>(commonEdge);
    char oldKey = oldChild->edge.front();
    middle->children[oldKey] = std::move(oldChild);

    TrieNode* middlePtr = middle.get();
    childIt->second = std::move(middle);
    return middlePtr;
}

void Trie::insert(const std::string& normName, int restaurantId) {
    std::string key = asciiKey(normName);
    TrieNode* cur = m_root.get();
    size_t pos = 0;

    while (pos < key.size()) {
        char next = key[pos];
        auto childIt = cur->children.find(next);
        if (childIt == cur->children.end()) {
            auto leaf = std::make_unique<TrieNode>(key.substr(pos));
            leaf->isEnd = true;
            leaf->restaurantIds.push_back(restaurantId);
            cur->children[next] = std::move(leaf);
            ++m_size;
            return;
        }

        TrieNode* child = childIt->second.get();
        size_t common = commonPrefixLen(child->edge, key, pos);
        if (common == child->edge.size()) {
            cur = child;
            pos += common;
            continue;
        }

        TrieNode* middle = splitChild(cur, next, common);
        pos += common;
        if (pos == key.size()) {
            middle->isEnd = true;
            middle->restaurantIds.push_back(restaurantId);
        } else {
            auto leaf = std::make_unique<TrieNode>(key.substr(pos));
            leaf->isEnd = true;
            leaf->restaurantIds.push_back(restaurantId);
            middle->children[key[pos]] = std::move(leaf);
        }
        ++m_size;
        return;
    }

    cur->isEnd = true;
    cur->restaurantIds.push_back(restaurantId);
    ++m_size;
}

// ---------------------------------------------------------------------------
// fuzzySearch: Levenshtein DFS over compressed edges.
//
// Each radix node may represent several characters. We still update one DP row
// per character, but avoid storing one heap node for every single character.
// ---------------------------------------------------------------------------
std::vector<FuzzyMatch> Trie::fuzzySearch(const std::string& query,
                                          int maxDist) const {
    std::vector<FuzzyMatch> results;
    std::string key = asciiKey(query);

    int qlen = static_cast<int>(key.size());
    std::vector<int> initRow(qlen + 1);
    for (int j = 0; j <= qlen; ++j) initRow[j] = j;

    for (const auto& kv : m_root->children) {
        dfsEdge(kv.second.get(), "", key, initRow, results, maxDist);
    }

    std::sort(results.begin(), results.end(),
              [](const FuzzyMatch& a, const FuzzyMatch& b) {
                  if (a.restaurantId != b.restaurantId)
                      return a.restaurantId < b.restaurantId;
                  return a.editDistance < b.editDistance;
              });
    std::vector<FuzzyMatch> deduped;
    for (const auto& fm : results) {
        if (deduped.empty() || deduped.back().restaurantId != fm.restaurantId)
            deduped.push_back(fm);
    }
    return deduped;
}

std::vector<int> Trie::nextDpRow(char ch,
                                 const std::string& query,
                                 const std::vector<int>& prevRow,
                                 int wordLength) {
    int qlen = static_cast<int>(query.size());
    std::vector<int> currRow(qlen + 1);
    currRow[0] = wordLength;

    for (int j = 1; j <= qlen; ++j) {
        int cost = (query[j - 1] == ch) ? 0 : 1;
        currRow[j] = std::min({
            prevRow[j] + 1,
            currRow[j - 1] + 1,
            prevRow[j - 1] + cost
        });
    }
    return currRow;
}

void Trie::dfsEdge(const TrieNode* node,
                   const std::string& wordPrefix,
                   const std::string& query,
                   const std::vector<int>& prevRow,
                   std::vector<FuzzyMatch>& results,
                   int maxDist) const {
    std::vector<int> row = prevRow;
    std::string word = wordPrefix;

    for (char ch : node->edge) {
        word.push_back(ch);
        row = nextDpRow(ch, query, row, static_cast<int>(word.size()));
        if (*std::min_element(row.begin(), row.end()) > maxDist)
            return;
    }

    if (node->isEnd) {
        int dist = row[query.size()];
        if (dist <= maxDist) {
            for (int rid : node->restaurantIds) {
                results.push_back({rid, word, dist});
            }
        }
    }

    for (const auto& kv : node->children) {
        dfsEdge(kv.second.get(), word, query, row, results, maxDist);
    }
}

// ---------------------------------------------------------------------------
// prefixSearch: supports prefixes that stop in the middle of a compressed edge
// ---------------------------------------------------------------------------
std::vector<int> Trie::prefixSearch(const std::string& prefix) const {
    std::string key = asciiKey(prefix);
    const TrieNode* cur = m_root.get();
    size_t pos = 0;

    while (pos < key.size()) {
        auto childIt = cur->children.find(key[pos]);
        if (childIt == cur->children.end()) return {};

        const TrieNode* child = childIt->second.get();
        size_t common = commonPrefixLen(child->edge, key, pos);
        if (common == key.size() - pos) {
            std::vector<int> ids;
            collectIds(child, ids);
            return ids;
        }
        if (common < child->edge.size()) return {};

        cur = child;
        pos += common;
    }

    std::vector<int> ids;
    collectIds(cur, ids);
    return ids;
}

void Trie::collectIds(const TrieNode* node, std::vector<int>& ids) {
    if (node->isEnd)
        ids.insert(ids.end(), node->restaurantIds.begin(),
                   node->restaurantIds.end());

    for (const auto& kv : node->children) {
        collectIds(kv.second.get(), ids);
    }
}
