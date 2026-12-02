#ifndef WAYFARER_GEO_TYPES_HPP
#define WAYFARER_GEO_TYPES_HPP

#include "Exceptions.hpp"
#include <algorithm>
#include <cmath>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <string>

namespace wayfarer {

/**
 * @brief Generic utility template for clamping numeric domain metrics.
 * Demonstrates: C++ Function Template.
 */
template <typename T>
T clampValue(T value, T minVal, T maxVal) {
    return std::max(minVal, std::min(value, maxVal));
}

/**
 * @brief Encapsulated geographic coordinate with invariant checks ([-90,90], [-180,180]).
 * Demonstrates: Encapsulation, Validation in Constructors/Setters, Operator Overloading.
 */
class GeoCoordinate {
private:
    double lat_;
    double lng_;
    std::string label_;

    static void validateCoords(double lat, double lng) {
        if (lat < -90.0 || lat > 90.0 || lng < -180.0 || lng > 180.0) {
            throw InvalidDomainException("Coordinates out of valid WGS-84 bounds", "INVALID_COORDINATE");
        }
    }

public:
    GeoCoordinate() : lat_(0.0), lng_(0.0), label_("Origin") {}

    GeoCoordinate(double lat, double lng, const std::string& label = "")
        : lat_(lat), lng_(lng), label_(label) {
        validateCoords(lat, lng);
    }

    double getLat() const noexcept { return lat_; }
    double getLng() const noexcept { return lng_; }
    const std::string& getLabel() const noexcept { return label_; }

    void setCoordinates(double lat, double lng) {
        validateCoords(lat, lng);
        lat_ = lat;
        lng_ = lng;
    }

    /**
     * @brief Calculates great-circle distance in meters using the Haversine formula.
     * Mirrors haversineDistanceMeters() in server/engine/evidenceFusionEngine.js.
     */
    double distanceToMeters(const GeoCoordinate& other) const;

    // Compile-time Polymorphism: Overloaded equality and stream insertion operators
    bool operator==(const GeoCoordinate& other) const noexcept {
        return std::fabs(lat_ - other.lat_) < 1e-6 && std::fabs(lng_ - other.lng_) < 1e-6;
    }

    bool operator!=(const GeoCoordinate& other) const noexcept {
        return !(*this == other);
    }

    friend std::ostream& operator<<(std::ostream& os, const GeoCoordinate& coord);
};

/**
 * @brief Encapsulates WAYFARER's 5-Factor route weights, guaranteeing sum == 1.0 invariant.
 * Mirrors deriveTravelerWeights() in server/engine/scoringEngine.js.
 */
class FiveFactorWeights {
private:
    double safety_;
    double accessibility_;
    double crowd_;
    double convenience_;
    double cost_;

    void normalize() {
        double total = safety_ + accessibility_ + crowd_ + convenience_ + cost_;
        if (total <= 0.0) {
            safety_ = accessibility_ = crowd_ = convenience_ = cost_ = 0.20;
            return;
        }
        safety_        = std::round((safety_ / total) * 100.0) / 100.0;
        accessibility_ = std::round((accessibility_ / total) * 100.0) / 100.0;
        crowd_         = std::round((crowd_ / total) * 100.0) / 100.0;
        convenience_   = std::round((convenience_ / total) * 100.0) / 100.0;
        cost_          = std::round((cost_ / total) * 100.0) / 100.0;

        double sum = safety_ + accessibility_ + crowd_ + convenience_ + cost_;
        double diff = std::round((1.0 - sum) * 100.0) / 100.0;
        accessibility_ = std::round((accessibility_ + diff) * 100.0) / 100.0;
    }

public:
    FiveFactorWeights(double safety = 0.20,
                      double accessibility = 0.20,
                      double crowd = 0.20,
                      double convenience = 0.20,
                      double cost = 0.20)
        : safety_(std::max(0.05, safety)),
          accessibility_(std::max(0.05, accessibility)),
          crowd_(std::max(0.05, crowd)),
          convenience_(std::max(0.05, convenience)),
          cost_(std::max(0.05, cost)) {
        normalize();
    }

    double getSafety() const noexcept { return safety_; }
    double getAccessibility() const noexcept { return accessibility_; }
    double getCrowd() const noexcept { return crowd_; }
    double getConvenience() const noexcept { return convenience_; }
    double getCost() const noexcept { return cost_; }

    double totalWeight() const noexcept {
        return safety_ + accessibility_ + crowd_ + convenience_ + cost_;
    }

    friend std::ostream& operator<<(std::ostream& os, const FiveFactorWeights& w);
};

/**
 * @brief Value object holding mathematical breakdown of a scored route (Phase 6).
 */
struct ScoreBreakdown {
    double safetyWeighted = 0.0;
    double accessibilityWeighted = 0.0;
    double crowdWeighted = 0.0;
    double convenienceWeighted = 0.0;
    double costWeighted = 0.0;
    double rawScore = 0.0;
    int compositeScore = 0;

    friend std::ostream& operator<<(std::ostream& os, const ScoreBreakdown& sb);
};

} // namespace wayfarer

#endif // WAYFARER_GEO_TYPES_HPP
