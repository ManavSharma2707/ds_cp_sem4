#include "Trie.h"
#include <algorithm>
#include <limits>

// ---------------------------------------------------------------------------
// Trie
// ---------------------------------------------------------------------------
Trie::Trie() : m_root(std::make_unique<TrieNode>()), m_size(0) {}

void Trie::insert(const std::string& normName, int restaurantId) {
    TrieNode* cur = m_root.get();
    for (unsigned char c : normName) {
        if (c >= 128) continue; // skip non-ASCII
        if (!cur->children[c])
            cur->children[c] = std::make_unique<TrieNode>();
        cur = cur->children[c].get();
    }
    cur->isEnd = true;
    cur->restaurantIds.push_back(restaurantId);
    ++m_size;
}

// ---------------------------------------------------------------------------
// fuzzySearch: Levenshtein DFS with early pruning.
//
// We maintain one DP row per Trie level, using the classic "current-row"
// approach.  At each node we compute the new DP row from the parent row.
// If the minimum value in the current row exceeds maxDist we prune the
// entire subtree.
// ---------------------------------------------------------------------------
std::vector<FuzzyMatch> Trie::fuzzySearch(const std::string& query,
                                           int maxDist) const {
    std::vector<FuzzyMatch> results;

    // Initial DP row: distance from empty string prefix to query prefixes
    int qlen = static_cast<int>(query.size());
    std::vector<int> initRow(qlen + 1);
    for (int j = 0; j <= qlen; ++j) initRow[j] = j;

    // Explore each child of root
    for (int c = 0; c < 128; ++c) {
        if (m_root->children[c])
            dfs(m_root->children[c].get(),
                static_cast<char>(c),
                std::string(1, static_cast<char>(c)),
                query, initRow, results, maxDist);
    }

    // De-duplicate by restaurantId keeping best (lowest) edit distance
    // Sort by (editDistance ASC, restaurantId ASC) then deduplicate
    std::sort(results.begin(), results.end(),
              [](const FuzzyMatch& a, const FuzzyMatch& b){
                  if (a.restaurantId != b.restaurantId)
                      return a.restaurantId < b.restaurantId;
                  return a.editDistance < b.editDistance;
              });
    std::vector<FuzzyMatch> deduped;
    for (auto& fm : results) {
        if (deduped.empty() || deduped.back().restaurantId != fm.restaurantId)
            deduped.push_back(fm);
    }
    return deduped;
}

void Trie::dfs(const TrieNode* node,
               char            ch,
               const std::string& word,
               const std::string& query,
               std::vector<int>&  prevRow,
               std::vector<FuzzyMatch>& results,
               int maxDist) const {
    int qlen = static_cast<int>(query.size());
    // Compute current DP row
    std::vector<int> currRow(qlen + 1);
    currRow[0] = static_cast<int>(word.size()); // deletions from word to empty

    int rowMin = currRow[0];
    for (int j = 1; j <= qlen; ++j) {
        int cost = (query[j-1] == ch) ? 0 : 1;
        currRow[j] = std::min({
            prevRow[j]   + 1,           // deletion
            currRow[j-1] + 1,           // insertion
            prevRow[j-1] + cost         // substitution / match
        });
        rowMin = std::min(rowMin, currRow[j]);
    }

    // Pruning: if smallest value in row already exceeds maxDist, no child
    // can ever produce a match
    if (rowMin > maxDist) return;

    // If this node marks a word end, check final distance
    if (node->isEnd) {
        int dist = currRow[qlen];
        if (dist <= maxDist) {
            for (int rid : node->restaurantIds) {
                results.push_back({rid, word, dist});
            }
        }
    }

    // Recurse into children
    for (int c = 0; c < 128; ++c) {
        if (node->children[c]) {
            dfs(node->children[c].get(),
                static_cast<char>(c),
                word + static_cast<char>(c),
                query, currRow, results, maxDist);
        }
    }
}

// ---------------------------------------------------------------------------
// prefixSearch: collect all restaurant IDs under a given prefix
// ---------------------------------------------------------------------------
std::vector<int> Trie::prefixSearch(const std::string& prefix) const {
    const TrieNode* cur = m_root.get();
    for (unsigned char c : prefix) {
        if (c >= 128 || !cur->children[c]) return {};
        cur = cur->children[c].get();
    }
    // BFS/DFS collect all IDs in subtree
    std::vector<int> ids;
    std::vector<const TrieNode*> stack;
    stack.push_back(cur);
    while (!stack.empty()) {
        const TrieNode* n = stack.back(); stack.pop_back();
        if (n->isEnd)
            ids.insert(ids.end(), n->restaurantIds.begin(), n->restaurantIds.end());
        for (int c = 0; c < 128; ++c)
            if (n->children[c]) stack.push_back(n->children[c].get());
    }
    return ids;
}