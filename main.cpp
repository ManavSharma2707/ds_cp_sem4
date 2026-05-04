/*
 * main.cpp — Zomato Restaurant Search System
 * Terminal-based interactive search using indexed restaurant data
 */

#include <iostream>
#include <string>
#include <iomanip>
#include <limits>
#include <sstream>
#include <algorithm>

#include "SearchEngine.h"
#include "Utils.h"

// ---------------------------------------------------------------------------
// Forward declarations
// ---------------------------------------------------------------------------
static void printBanner();
static void printMenu();
static void doSearch(const SearchEngine& engine);
static void doAdvancedSearch(const SearchEngine& engine);
static void doStats(const SearchEngine& engine);
static void doAnalytics(const SearchEngine& engine);
static void doClusters(const SearchEngine& engine);
static std::string promptString(const std::string& msg);
static bool promptDouble(const std::string& msg, double& out, double def);
static bool promptInt(const std::string& msg, int& out, int def);
static bool promptIntOptional(const std::string& msg, int& out, bool& hasValue);
static void printResults(const std::vector<SearchResult>& results,
                         bool useCoords,
                         bool showMatch);

// ---------------------------------------------------------------------------
// main
// ---------------------------------------------------------------------------
int main(int argc, char* argv[]) {
    printBanner();

    // Determine CSV path
    std::string csvPath;
    if (argc >= 2) {
        csvPath = argv[1];
    } else {
        csvPath = promptString(
            "Enter path to Zomato CSV file [default: zomato.csv]: ");
        if (csvPath.empty()) csvPath = "zomato.csv";
    }

    // Load data
    std::cout << "\n[*] Loading dataset from: " << csvPath << "\n\n";
    SearchEngine engine;
    if (!engine.loadData(csvPath)) {
        std::cerr << "\n[!] Failed to load data. "
                     "Check the CSV path and format.\n";
        return 1;
    }
    std::cout << "\n[✓] Dataset loaded successfully.\n";
    Utils::printSeparator();

    // Main loop
    bool running = true;
    while (running) {
        printMenu();
        std::string choice = promptString("Choice: ");

        if (choice == "1") {
            doSearch(engine);
        } else if (choice == "2") {
            doAdvancedSearch(engine);
        } else if (choice == "3") {
            doStats(engine);
        } else if (choice == "4") {
            doAnalytics(engine);
        } else if (choice == "5") {
            doClusters(engine);
        } else if (choice == "6") {
            std::cout << "\n[*] Rebuilding indexes and analytics structures...\n";
            engine.rebuildIndexes();
            std::cout << "[✓] Done.\n";
        } else if (choice == "7" || choice == "q" || choice == "Q") {
            running = false;
        } else {
            std::cout << "[!] Invalid choice. Please enter 1-7.\n";
        }
    }

    std::cout << "\nGoodbye!\n";
    return 0;
}

// ---------------------------------------------------------------------------
// doSearch: gather user parameters and run search
// ---------------------------------------------------------------------------
static void doSearch(const SearchEngine& engine) {
    std::cout << "\n";
    Utils::printSeparator();
    std::cout << Utils::center("RESTAURANT SEARCH", 60) << "\n";
    Utils::printSeparator();

    // Query
    std::string query = promptString("Restaurant name (or part of it): ");
    if (query.empty()) {
        std::cout << "[!] Empty query.\n";
        return;
    }

    // Ask about location
    std::string useLoc = promptString(
        "Use your location for distance ranking? [y/n, default y]: ");
    bool useCoords = (useLoc != "n" && useLoc != "N");

    double userLat = 0.0, userLon = 0.0;
    if (useCoords) {
        bool latOk = promptDouble("Your latitude  (e.g. 28.6139): ", userLat, 0.0);
        bool lonOk = promptDouble("Your longitude (e.g. 77.2090): ", userLon, 0.0);
        if (!latOk || !lonOk ||
            (userLat == 0.0 && userLon == 0.0)) {
            std::cout << "[!] Invalid coordinates — ranking by name match only.\n";
            useCoords = false;
        }
    }

    // Top K
    int topK;
    promptInt("Number of results [default 5]: ", topK, 5);
    if (topK <= 0 || topK > 50) topK = 5;

    // Typo threshold
    int typoThresh;
    promptInt("Typo tolerance (0=exact, 1=1 typo, 2=2 typos) [default 2]: ",
              typoThresh, 2);
    if (typoThresh < 0 || typoThresh > 4) typoThresh = 2;

    // Search
    std::cout << "\n[*] Searching for \"" << query << "\"...\n";
    auto results = engine.search(query, userLat, userLon,
                                  topK, typoThresh, useCoords);

    printResults(results, useCoords, true);
}

// ---------------------------------------------------------------------------
// doAdvancedSearch: structured filters + optional name + optional location
// ---------------------------------------------------------------------------
static void doAdvancedSearch(const SearchEngine& engine) {
    std::cout << "\n";
    Utils::printSeparator();
    std::cout << Utils::center("ADVANCED FILTER SEARCH", 60) << "\n";
    Utils::printSeparator();

    std::string query = promptString("Restaurant name (blank for any): ");
    bool hasName = !query.empty();

    StructuredFilter filter;

    std::string city = promptString("City (blank for any): ");
    if (!city.empty()) {
        filter.cityNorm = Utils::normalize(city);
        if (!filter.cityNorm.empty()) filter.useCity = true;
    }

    int minRating = 0, maxRating = 0;
    bool hasMinRating = false, hasMaxRating = false;
    if (!promptIntOptional("Min rating bucket 1-5 (blank for any): ",
                           minRating, hasMinRating)) {
        std::cout << "[!] Invalid rating bucket, ignoring.\n";
        hasMinRating = false;
    }
    if (!promptIntOptional("Max rating bucket 1-5 (blank for any): ",
                           maxRating, hasMaxRating)) {
        std::cout << "[!] Invalid rating bucket, ignoring.\n";
        hasMaxRating = false;
    }
    if (hasMinRating || hasMaxRating) {
        if (!hasMinRating) minRating = 1;
        if (!hasMaxRating) maxRating = 5;
        if (minRating < 1) minRating = 1;
        if (maxRating > 5) maxRating = 5;
        if (minRating > maxRating) std::swap(minRating, maxRating);
        filter.useRating = true;
        filter.ratingMin = minRating;
        filter.ratingMax = maxRating;
    }

    int minPrice = 0, maxPrice = 0;
    bool hasMinPrice = false, hasMaxPrice = false;
    if (!promptIntOptional("Min price bucket 1-4 (blank for any): ",
                           minPrice, hasMinPrice)) {
        std::cout << "[!] Invalid price bucket, ignoring.\n";
        hasMinPrice = false;
    }
    if (!promptIntOptional("Max price bucket 1-4 (blank for any): ",
                           maxPrice, hasMaxPrice)) {
        std::cout << "[!] Invalid price bucket, ignoring.\n";
        hasMaxPrice = false;
    }
    if (hasMinPrice || hasMaxPrice) {
        if (!hasMinPrice) minPrice = 1;
        if (!hasMaxPrice) maxPrice = 4;
        if (minPrice < 1) minPrice = 1;
        if (maxPrice > 4) maxPrice = 4;
        if (minPrice > maxPrice) std::swap(minPrice, maxPrice);
        filter.usePrice = true;
        filter.priceMin = minPrice;
        filter.priceMax = maxPrice;
    }

    std::string useLoc = promptString(
        "Use your location for distance ranking? [y/n, default n]: ");
    bool useCoords = (useLoc == "y" || useLoc == "Y");

    double userLat = 0.0, userLon = 0.0;
    if (useCoords) {
        bool latOk = promptDouble("Your latitude  (e.g. 28.6139): ", userLat, 0.0);
        bool lonOk = promptDouble("Your longitude (e.g. 77.2090): ", userLon, 0.0);
        if (!latOk || !lonOk ||
            (userLat == 0.0 && userLon == 0.0)) {
            std::cout << "[!] Invalid coordinates — ranking by filters only.\n";
            useCoords = false;
        }
    }

    int topK = 10;
    promptInt("Number of results [default 10]: ", topK, 10);
    if (topK <= 0 || topK > 50) topK = 10;

    int typoThresh = 2;
    if (hasName) {
        promptInt("Typo tolerance (0=exact, 1=1 typo, 2=2 typos) [default 2]: ",
                  typoThresh, 2);
        if (typoThresh < 0 || typoThresh > 4) typoThresh = 2;
    }

    std::cout << "\n[*] Searching with structured filters...\n";
    auto results = engine.searchAdvanced(query, userLat, userLon,
                                         topK, typoThresh, useCoords, filter);

    printResults(results, useCoords, hasName);
}

// ---------------------------------------------------------------------------
// printResults
// ---------------------------------------------------------------------------
static void printResults(const std::vector<SearchResult>& results,
                         bool useCoords,
                         bool showMatch) {
    Utils::printSeparator();
    if (results.empty()) {
        std::cout << "  No matching restaurants found.\n";
        Utils::printSeparator();
        return;
    }

    std::cout << "  Found " << results.size() << " result(s):\n\n";

    int rank = 1;
    for (const auto& r : results) {
        std::cout << "  #" << rank++ << " " << r.name << "\n";

        if (!r.city.empty())
            std::cout << "      City     : " << r.city << "\n";
        if (!r.locality.empty())
            std::cout << "      Area     : " << r.locality << "\n";
        if (!r.cuisines.empty())
            std::cout << "      Cuisines : " << r.cuisines << "\n";
        if (r.rating > 0.0) {
            std::cout << "      Rating   : " << std::fixed
                      << std::setprecision(1) << r.rating;
            if (!r.ratingText.empty())
                std::cout << " (" << r.ratingText << ")";
            std::cout << "\n";
        }
        if (useCoords && r.distanceKm >= 0.0)
            std::cout << "      Distance : "
                      << std::fixed << std::setprecision(2)
                      << r.distanceKm << " km\n";
        if (showMatch)
            std::cout << "      Match    : edit distance = " << r.editDistance << "\n";
        std::cout << "\n";
    }
    Utils::printSeparator();
}

// ---------------------------------------------------------------------------
// doStats — thin wrapper kept for readability
// ---------------------------------------------------------------------------
static void doStats(const SearchEngine& engine) {
    std::cout << "\n--- Dataset Statistics ---\n";
    engine.printStats();
}

// ---------------------------------------------------------------------------
// doAnalytics: segment-tree rating range queries
// ---------------------------------------------------------------------------
static void doAnalytics(const SearchEngine& engine) {
    std::cout << "\n";
    Utils::printSeparator();
    std::cout << Utils::center("RATING ANALYTICS", 60) << "\n";
    Utils::printSeparator();

    double minRating = 1.0, maxRating = 5.0;
    if (!promptDouble("Min rating [default 1.0]: ", minRating, 1.0))
        minRating = 1.0;
    if (!promptDouble("Max rating [default 5.0]: ", maxRating, 5.0))
        maxRating = 5.0;
    if (minRating < 0.1) minRating = 0.1;
    if (maxRating > 5.0) maxRating = 5.0;
    if (minRating > maxRating) std::swap(minRating, maxRating);

    std::string cityPrefix =
        promptString("City prefix filter (blank for all cities): ");

    int bucketLimit = 5;
    promptInt("Top rating buckets to show [default 5]: ", bucketLimit, 5);
    if (bucketLimit <= 0 || bucketLimit > 20) bucketLimit = 5;

    RatingStats stats = engine.ratingStats(minRating, maxRating, cityPrefix);
    auto buckets = engine.ratingBucketSummaries(minRating, maxRating,
                                                bucketLimit, cityPrefix);

    Utils::printSeparator();
    std::cout << "  Rating range : " << std::fixed << std::setprecision(1)
              << minRating << " - " << maxRating << "\n";
    if (!cityPrefix.empty())
        std::cout << "  City prefix  : " << cityPrefix << "\n";
    std::cout << "  Count        : " << stats.count << "\n";
    if (stats.count > 0)
        std::cout << "  Average      : " << std::fixed << std::setprecision(2)
                  << stats.average() << "\n";

    if (!buckets.empty()) {
        std::cout << "\n  Top rating buckets:\n";
        for (const auto& b : buckets) {
            std::cout << "    " << std::fixed << std::setprecision(1)
                      << b.rating << " stars"
                      << " -> count " << b.count
                      << ", avg " << std::setprecision(2) << b.average
                      << "\n";
        }
    }
    Utils::printSeparator();
}

// ---------------------------------------------------------------------------
// doClusters: Union-Find cluster summary and optional cluster expansion
// ---------------------------------------------------------------------------
static void doClusters(const SearchEngine& engine) {
    std::cout << "\n";
    Utils::printSeparator();
    std::cout << Utils::center("RESTAURANT CLUSTERS", 60) << "\n";
    Utils::printSeparator();

    ClusterStats stats = engine.clusterStats();
    std::cout << "  Total clusters     : " << stats.totalClusters << "\n";
    std::cout << "  Singleton clusters : " << stats.singletonClusters << "\n";
    std::cout << "  Largest cluster    : " << stats.largestClusterSize << "\n";
    std::cout << "  Average size       : " << std::fixed << std::setprecision(2)
              << stats.averageClusterSize << "\n";

    auto largest = engine.largestClusters(5);
    if (!largest.empty()) {
        std::cout << "\n  Largest cluster samples:\n";
        for (const auto& c : largest) {
            std::cout << "    Cluster " << c.clusterId
                      << " -> size " << c.size;
            if (!c.sampleName.empty())
                std::cout << ", sample " << c.sampleName;
            if (!c.sampleCity.empty())
                std::cout << " (" << c.sampleCity << ")";
            std::cout << "\n";
        }
    }

    int restaurantId = 0;
    bool hasId = false;
    if (!promptIntOptional(
            "\nRestaurant ID for cluster members (blank for summary only): ",
            restaurantId, hasId)) {
        std::cout << "[!] Invalid restaurant ID.\n";
        Utils::printSeparator();
        return;
    }
    if (!hasId) {
        Utils::printSeparator();
        return;
    }

    int clusterId = engine.clusterIdForRestaurant(restaurantId);
    if (clusterId < 0) {
        std::cout << "[!] Restaurant ID not found.\n";
        Utils::printSeparator();
        return;
    }

    auto members = engine.clusterMembers(restaurantId, 20);
    std::cout << "\n  Cluster ID : " << clusterId << "\n";
    std::cout << "  Showing " << members.size() << " member(s):\n\n";
    for (const auto& m : members) {
        std::cout << "  #" << m.restaurantId << " " << m.name << "\n";
        if (!m.city.empty())
            std::cout << "      City     : " << m.city << "\n";
        if (!m.locality.empty())
            std::cout << "      Area     : " << m.locality << "\n";
        if (!m.cuisines.empty())
            std::cout << "      Cuisines : " << m.cuisines << "\n";
        if (m.rating > 0.0)
            std::cout << "      Rating   : " << std::fixed
                      << std::setprecision(1) << m.rating << "\n";
        std::cout << "\n";
    }
    Utils::printSeparator();
}

// ---------------------------------------------------------------------------
// UI helpers
// ---------------------------------------------------------------------------
static void printBanner() {
    Utils::printSeparator();
    std::cout << Utils::center("ZOMATO RESTAURANT SEARCH SYSTEM", 60) << "\n";
    std::cout << Utils::center("Trie + KD-Tree + Analytics + Clusters", 60) << "\n";
    Utils::printSeparator();
    std::cout << "\n";
}

static void printMenu() {
    std::cout << "\n";
    Utils::printSeparator(40);
    std::cout << "  1. Search restaurant\n";
    std::cout << "  2. Advanced filter search\n";
    std::cout << "  3. Show dataset stats\n";
    std::cout << "  4. Rating analytics\n";
    std::cout << "  5. Restaurant clusters\n";
    std::cout << "  6. Rebuild indexes\n";
    std::cout << "  7. Exit\n";
    Utils::printSeparator(40);
}

static std::string promptString(const std::string& msg) {
    std::cout << msg;
    std::string line;
    std::getline(std::cin, line);
    return Utils::trim(line);
}

static bool promptDouble(const std::string& msg, double& out, double def) {
    std::cout << msg;
    std::string line;
    std::getline(std::cin, line);
    line = Utils::trim(line);
    if (line.empty()) { out = def; return true; }
    return Utils::parseDouble(line, out);
}

static bool promptInt(const std::string& msg, int& out, int def) {
    std::cout << msg;
    std::string line;
    std::getline(std::cin, line);
    line = Utils::trim(line);
    if (line.empty()) { out = def; return true; }
    return Utils::parseInt(line, out);
}

static bool promptIntOptional(const std::string& msg,
                              int& out,
                              bool& hasValue) {
    std::cout << msg;
    std::string line;
    std::getline(std::cin, line);
    line = Utils::trim(line);
    if (line.empty()) { hasValue = false; return true; }
    if (!Utils::parseInt(line, out)) { hasValue = false; return false; }
    hasValue = true;
    return true;
}
