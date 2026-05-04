#pragma once
#include <memory>
#include <string>
#include <vector>
#include <unordered_map>
#include <utility>

struct TrieNode {
    // Compressed edge label from parent to this node.
    std::string edge;
    std::unordered_map<char, std::unique_ptr<TrieNode>> children;
    bool isEnd = false;
    std::vector<int> restaurantIds;

    TrieNode() = default;
    explicit TrieNode(std::string label) : edge(std::move(label)) {}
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

    static std::string asciiKey(const std::string& s);
    static size_t commonPrefixLen(const std::string& a,
                                  const std::string& b,
                                  size_t bStart);
    TrieNode* splitChild(TrieNode* parent,
                         char childKey,
                         size_t splitPos);
    static std::vector<int> nextDpRow(char ch,
                                      const std::string& query,
                                      const std::vector<int>& prevRow,
                                      int wordLength);
    static void collectIds(const TrieNode* node, std::vector<int>& ids);

    void dfsEdge(const TrieNode* node,
                 const std::string& wordPrefix,
                 const std::string& query,
                 const std::vector<int>& prevRow,
                 std::vector<FuzzyMatch>& results,
                 int maxDist) const;
};
