#include "Utils.h"
#include <algorithm>
#include <cctype>
#include <iostream>
#include <sstream>
#include <vector>

namespace Utils {

std::string normalize(const std::string& s) {
    std::string out;
    out.reserve(s.size());
    bool lastSpace = true; // collapse leading spaces too
    for (unsigned char c : s) {
        if (std::isalnum(c)) {
            out += static_cast<char>(std::tolower(c));
            lastSpace = false;
        } else if (std::isspace(c) || c == '-' || c == '_') {
            if (!lastSpace) {
                out += ' ';
                lastSpace = true;
            }
        }
        // Strip all other punctuation silently
    }
    // Trim trailing space
    while (!out.empty() && out.back() == ' ')
        out.pop_back();
    return out;
}

std::string trim(const std::string& s) {
    size_t start = s.find_first_not_of(" \t\r\n");
    if (start == std::string::npos) return "";
    size_t end = s.find_last_not_of(" \t\r\n");
    return s.substr(start, end - start + 1);
}

bool containsCI(const std::string& haystack, const std::string& needle) {
    auto it = std::search(
        haystack.begin(), haystack.end(),
        needle.begin(),   needle.end(),
        [](unsigned char a, unsigned char b) {
            return std::tolower(a) == std::tolower(b);
        });
    return it != haystack.end();
}

bool parseDouble(const std::string& s, double& out) {
    std::string t = trim(s);
    if (t.empty()) return false;
    try {
        size_t pos;
        out = std::stod(t, &pos);
        return pos == t.size();
    } catch (...) {
        return false;
    }
}

bool parseInt(const std::string& s, int& out) {
    std::string t = trim(s);
    if (t.empty()) return false;
    try {
        size_t pos;
        out = std::stoi(t, &pos);
        return pos == t.size();
    } catch (...) {
        return false;
    }
}

void printSeparator(int width) {
    std::cout << std::string(static_cast<size_t>(width), '-') << '\n';
}

std::string center(const std::string& s, int width) {
    int len = static_cast<int>(s.size());
    if (len >= width) return s;
    int left  = (width - len) / 2;
    int right = width - len - left;
    return std::string(static_cast<size_t>(left),  ' ') + s +
           std::string(static_cast<size_t>(right), ' ');
}

int editDistance(const std::string& a, const std::string& b) {
    const int m = static_cast<int>(a.size());
    const int n = static_cast<int>(b.size());
    // Two-row DP
    std::vector<int> prev(n + 1), curr(n + 1);
    for (int j = 0; j <= n; ++j) prev[j] = j;
    for (int i = 1; i <= m; ++i) {
        curr[0] = i;
        for (int j = 1; j <= n; ++j) {
            if (a[i-1] == b[j-1])
                curr[j] = prev[j-1];
            else
                curr[j] = 1 + std::min({prev[j-1], prev[j], curr[j-1]});
        }
        std::swap(prev, curr);
    }
    return prev[n];
}

} // namespace Utils