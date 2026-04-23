#include "CSVParser.h"
#include "Utils.h"
#include <fstream>
#include <iostream>
#include <sstream>
#include <algorithm>
#include <cctype>

// ---------------------------------------------------------------------------
// parseLine: RFC-4180-style parser supporting quoted fields with embedded
// commas and escaped double-quotes ("").
// ---------------------------------------------------------------------------
std::vector<std::string> CSVParser::parseLine(const std::string& line) {
    std::vector<std::string> fields;
    std::string field;
    bool inQuotes = false;

    for (size_t i = 0; i < line.size(); ++i) {
        char c = line[i];
        if (inQuotes) {
            if (c == '"') {
                // Peek ahead for escaped quote
                if (i + 1 < line.size() && line[i+1] == '"') {
                    field += '"';
                    ++i;
                } else {
                    inQuotes = false;
                }
            } else {
                field += c;
            }
        } else {
            if (c == '"') {
                inQuotes = true;
            } else if (c == ',') {
                fields.push_back(Utils::trim(field));
                field.clear();
            } else {
                field += c;
            }
        }
    }
    fields.push_back(Utils::trim(field));
    return fields;
}

// ---------------------------------------------------------------------------
// detectColumns: map header names → column indices (case-insensitive, partial)
// ---------------------------------------------------------------------------
CSVParser::ColMap CSVParser::detectColumns(const std::vector<std::string>& headers) {
    ColMap cm;
    for (int i = 0; i < static_cast<int>(headers.size()); ++i) {
        std::string h = headers[i];
        // lowercase for comparison
        std::transform(h.begin(), h.end(), h.begin(),
                       [](unsigned char c){ return std::tolower(c); });

        if (cm.id < 0 && (h == "restaurant id" || h == "id" || h == "res_id"))
            cm.id = i;
        else if (cm.name < 0 && (Utils::containsCI(h, "restaurant name") ||
                                  h == "name"))
            cm.name = i;
        else if (cm.city < 0 && h == "city")
            cm.city = i;
        else if (cm.locality < 0 && (Utils::containsCI(h, "locality") ||
                                      Utils::containsCI(h, "location") ||
                                      Utils::containsCI(h, "address")))
            cm.locality = i;
        else if (cm.cuisines < 0 && Utils::containsCI(h, "cuisines"))
            cm.cuisines = i;
        else if (cm.lat < 0 && (h == "latitude" || h == "lat"))
            cm.lat = i;
        else if (cm.lon < 0 && (h == "longitude" || h == "lon" ||
                                  h == "long"))
            cm.lon = i;
        else if (cm.price < 0 && (Utils::containsCI(h, "price range") ||
                                   Utils::containsCI(h, "average cost") ||
                                   Utils::containsCI(h, "cost for two")))
            cm.price = i;
        else if (cm.ratingTxt < 0 && Utils::containsCI(h, "rating text"))
            cm.ratingTxt = i;
        else if (cm.rating < 0 && (Utils::containsCI(h, "aggregate rating") ||
                                    Utils::containsCI(h, "rating")))
            cm.rating = i;
    }
    return cm;
}

// ---------------------------------------------------------------------------
// load: Open file, read header, parse rows into Restaurant objects.
// ---------------------------------------------------------------------------
std::vector<Restaurant> CSVParser::load(const std::string& filepath) {
    std::vector<Restaurant> restaurants;

    std::ifstream file(filepath);
    if (!file.is_open()) {
        std::cerr << "[CSVParser] Cannot open file: " << filepath << '\n';
        return restaurants;
    }

    // ---- Read header line ----
    std::string headerLine;
    if (!std::getline(file, headerLine)) {
        std::cerr << "[CSVParser] File is empty.\n";
        return restaurants;
    }
    // Strip UTF-8 BOM if present
    if (headerLine.size() >= 3 &&
        static_cast<unsigned char>(headerLine[0]) == 0xEF &&
        static_cast<unsigned char>(headerLine[1]) == 0xBB &&
        static_cast<unsigned char>(headerLine[2]) == 0xBF) {
        headerLine = headerLine.substr(3);
    }

    auto headers = parseLine(headerLine);
    ColMap cm = detectColumns(headers);

    if (cm.name < 0) {
        std::cerr << "[CSVParser] Could not find 'Restaurant Name' column.\n";
        std::cerr << "[CSVParser] Detected headers:\n";
        for (auto& h : headers) std::cerr << "  \"" << h << "\"\n";
        return restaurants;
    }

    std::cout << "[CSVParser] Columns mapped — name:" << cm.name
              << " city:" << cm.city
              << " lat:" << cm.lat
              << " lon:" << cm.lon << '\n';

    // ---- Parse data rows ----
    std::string line;
    int lineNo = 1;
    int skipped = 0;
    int autoId  = 1;

    while (std::getline(file, line)) {
        ++lineNo;
        if (Utils::trim(line).empty()) continue;

        auto fields = parseLine(line);

        // Safety check: must have at least enough columns for name
        if (static_cast<int>(fields.size()) <= cm.name) {
            ++skipped;
            continue;
        }

        Restaurant r;

        // ID
        if (cm.id >= 0 && cm.id < static_cast<int>(fields.size())) {
            if (!Utils::parseInt(fields[cm.id], r.id) || r.id <= 0)
                r.id = autoId;
        } else {
            r.id = autoId;
        }
        ++autoId;

        // Name
        r.name = fields[cm.name];
        if (r.name.empty()) { ++skipped; continue; }
        r.nameNorm = Utils::normalize(r.name);

        // City
        if (cm.city >= 0 && cm.city < static_cast<int>(fields.size()))
            r.city = fields[cm.city];

        // Locality
        if (cm.locality >= 0 && cm.locality < static_cast<int>(fields.size()))
            r.locality = fields[cm.locality];

        // Cuisines
        if (cm.cuisines >= 0 && cm.cuisines < static_cast<int>(fields.size()))
            r.cuisines = fields[cm.cuisines];

        // Price range
        if (cm.price >= 0 && cm.price < static_cast<int>(fields.size()))
            r.priceRange = fields[cm.price];

        // Rating text
        if (cm.ratingTxt >= 0 && cm.ratingTxt < static_cast<int>(fields.size()))
            r.ratingText = fields[cm.ratingTxt];

        // Rating value
        if (cm.rating >= 0 && cm.rating < static_cast<int>(fields.size()))
            Utils::parseDouble(fields[cm.rating], r.rating);

        // Coordinates
        r.hasCoords = false;
        if (cm.lat >= 0 && cm.lon >= 0 &&
            cm.lat < static_cast<int>(fields.size()) &&
            cm.lon < static_cast<int>(fields.size())) {
            double lat, lon;
            if (Utils::parseDouble(fields[cm.lat], lat) &&
                Utils::parseDouble(fields[cm.lon], lon) &&
                lat != 0.0 && lon != 0.0 &&
                lat >= -90.0 && lat <= 90.0 &&
                lon >= -180.0 && lon <= 180.0) {
                r.lat = lat;
                r.lon = lon;
                r.hasCoords = true;
            }
        }

        restaurants.push_back(std::move(r));
    }

    if (skipped > 0)
        std::cerr << "[CSVParser] Skipped " << skipped << " malformed rows.\n";

    std::cout << "[CSVParser] Loaded " << restaurants.size()
              << " restaurants.\n";
    return restaurants;
}