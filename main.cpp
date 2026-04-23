/*
 * main.cpp — Zomato Restaurant Search System
 * Terminal-based interactive search using Trie + KD-Tree + Priority Queue
 */

#include <iostream>
#include <string>
#include <iomanip>
#include <limits>
#include <sstream>

#include "SearchEngine.h"
#include "Utils.h"

// ---------------------------------------------------------------------------
// Forward declarations
// ---------------------------------------------------------------------------
static void printBanner();
static void printMenu();
static void doSearch(const SearchEngine& engine);
static void doStats(const SearchEngine& engine);
static std::string promptString(const std::string& msg);
static bool promptDouble(const std::string& msg, double& out, double def);
static bool promptInt(const std::string& msg, int& out, int def);
static void printResults(const std::vector<SearchResult>& results,
                         bool useCoords);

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
            doStats(engine);
        } else if (choice == "3") {
            std::cout << "\n[*] Rebuilding indexes...\n";
            engine.rebuildIndexes();
            std::cout << "[✓] Done.\n";
        } else if (choice == "4" || choice == "q" || choice == "Q") {
            running = false;
        } else {
            std::cout << "[!] Invalid choice. Please enter 1-4.\n";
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

    printResults(results, useCoords);
}

// ---------------------------------------------------------------------------
// printResults
// ---------------------------------------------------------------------------
static void printResults(const std::vector<SearchResult>& results,
                         bool useCoords) {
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
// UI helpers
// ---------------------------------------------------------------------------
static void printBanner() {
    Utils::printSeparator();
    std::cout << Utils::center("ZOMATO RESTAURANT SEARCH SYSTEM", 60) << "\n";
    std::cout << Utils::center("Trie + KD-Tree + Priority Queue", 60) << "\n";
    Utils::printSeparator();
    std::cout << "\n";
}

static void printMenu() {
    std::cout << "\n";
    Utils::printSeparator(40);
    std::cout << "  1. Search restaurant\n";
    std::cout << "  2. Show dataset stats\n";
    std::cout << "  3. Rebuild indexes\n";
    std::cout << "  4. Exit\n";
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