#pragma once
#include <string>
#include <vector>
#include "Restaurant.h"

class CSVParser {
public:
    // Parse a single CSV line respecting quoted fields
    static std::vector<std::string> parseLine(const std::string& line);

    // Load all restaurants from a CSV file; returns count loaded
    static std::vector<Restaurant> load(const std::string& filepath);

private:
    // Map detected header names to column indices
    struct ColMap {
        int id        = -1;
        int name      = -1;
        int city      = -1;
        int locality  = -1;
        int cuisines  = -1;
        int lat       = -1;
        int lon       = -1;
        int price     = -1;
        int rating    = -1;
        int ratingTxt = -1;
    };

    static ColMap detectColumns(const std::vector<std::string>& headers);
};