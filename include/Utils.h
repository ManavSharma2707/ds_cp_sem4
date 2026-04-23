#pragma once
#include <string>
#include <vector>

namespace Utils {

// Convert to lowercase, strip punctuation, collapse spaces
std::string normalize(const std::string& s);

// Trim whitespace from both ends
std::string trim(const std::string& s);

// Case-insensitive substring check
bool containsCI(const std::string& haystack, const std::string& needle);

// Parse double safely; return false on failure
bool parseDouble(const std::string& s, double& out);

// Parse int safely; return false on failure
bool parseInt(const std::string& s, int& out);

// Print a horizontal separator line
void printSeparator(int width = 60);

// Center a string in a field of given width
std::string center(const std::string& s, int width);

// Levenshtein edit distance between two strings
int editDistance(const std::string& a, const std::string& b);

} // namespace Utils