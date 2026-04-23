#pragma once
#include <memory>
#include <string>
#include <vector>
#include <unordered_map>

struct TrieNode {
    // Children indexed by printable ASCII (0–127)
    // unique_ptr default-initializes to nullptr — no explicit init needed
    std::unique_ptr<TrieNode> children[128];
    bool isEnd = false;
    // Restaurant IDs whose normalized name ends here
    std::vector<int> restaurantIds;

    TrieNode() = default;
};

struct FuzzyMatch {
    int         restaurantId;
    std::string matchedName;
    int         editDistance;
};

class Trie {
public:
    Trie();

    // Insert a normalized name mapping to a restaurant ID
    void insert(const std::string& normName, int restaurantId);

    // Fuzzy search: returns all matches within `maxDist` edit distance
    std::vector<FuzzyMatch> fuzzySearch(const std::string& query,
                                        int maxDist = 2) const;

    // Exact prefix search (returns IDs)
    std::vector<int> prefixSearch(const std::string& prefix) const;

    size_t size() const { return m_size; }

private:
    std::unique_ptr<TrieNode> m_root;
    size_t m_size;

    // DFS helper for fuzzy search
    void dfs(const TrieNode* node,
             char            ch,
             const std::string& word,
             const std::string& query,
             std::vector<int>& prevRow,
             std::vector<FuzzyMatch>& results,
             int maxDist) const;
};