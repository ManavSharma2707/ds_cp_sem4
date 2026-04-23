#pragma once
#include <string>
#include <vector>

struct Restaurant {
    int         id;
    std::string name;
    std::string nameNorm;   // lowercase, no punctuation
    std::string city;
    std::string locality;
    std::string cuisines;
    std::string priceRange;
    std::string ratingText;
    double      rating;
    double      lat;
    double      lon;
    bool        hasCoords;

    Restaurant()
        : id(0), rating(0.0), lat(0.0), lon(0.0), hasCoords(false) {}
};