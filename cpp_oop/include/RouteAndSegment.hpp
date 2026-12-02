#ifndef WAYFARER_ROUTE_AND_SEGMENT_HPP
#define WAYFARER_ROUTE_AND_SEGMENT_HPP

#include "GeoTypes.hpp"
#include "TravelerProfile.hpp"
#include <string>
#include <vector>

namespace wayfarer {

/**
 * @brief Canonical accessibility provenance states (Phase 5).
 * Missing/unknown data must NEVER be silently upgraded to VERIFIED.
 */
enum class AccessibilityStatus {
    VERIFIED,
    UNVERIFIED,
    UNKNOWN,
    INACCESSIBLE,
    PARTIALLY_ACCESSIBLE
};

inline std::string accessibilityStatusToString(AccessibilityStatus status) {
    switch (status) {
        case AccessibilityStatus::VERIFIED: return "VERIFIED";
        case AccessibilityStatus::UNVERIFIED: return "UNVERIFIED";
        case AccessibilityStatus::UNKNOWN: return "UNKNOWN";
        case AccessibilityStatus::INACCESSIBLE: return "INACCESSIBLE";
        case AccessibilityStatus::PARTIALLY_ACCESSIBLE: return "PARTIALLY_ACCESSIBLE";
        default: return "UNKNOWN";
    }
}

/**
 * @brief Structured eligibility output from hard constraint validation (Phase 5).
 */
struct ValidationResult {
    bool eligible = false;
    AccessibilityStatus accessibilityStatus = AccessibilityStatus::UNKNOWN;
    std::vector<std::string> rejectionReasons;

    bool isCompliant() const noexcept { return eligible && rejectionReasons.empty(); }
};

/**
 * @brief Represents a candidate route path within a journey segment.
 * Demonstrates: Encapsulation, Operator Overloading (< for ranking, << for output), Clamping.
 */
class RouteCandidate {
private:
    std::string id_;
    std::string name_;
    std::string provider_;
    double distanceKm_;
    int durationMin_;

    // 5-Factor Raw Scores [0, 100]
    double safety_;
    double accessibility_;
    double crowd_;
    double convenience_;
    double costScore_;

    // Accessibility Attributes
    AccessibilityStatus accessibilityStatus_;
    bool hasStairs_;
    bool stepFree_;
    bool elevatorAvailable_;
    bool rampAvailable_;

    // Stored Geometry Coordinates (Phase 10 Route Replay)
    std::vector<GeoCoordinate> geometry_;

    // Computed state
    bool isRecommended_;
    bool isEliminated_;
    int compositeScore_;
    ScoreBreakdown breakdown_;
    ValidationResult validation_;

public:
    RouteCandidate(const std::string& id,
                   const std::string& name,
                   double distanceKm,
                   int durationMin,
                   double safety,
                   double accessibility,
                   double crowd,
                   double convenience,
                   double costScore,
                   AccessibilityStatus accStatus = AccessibilityStatus::UNKNOWN,
                   bool hasStairs = false,
                   bool stepFree = false,
                   bool elevatorAvailable = false,
                   bool rampAvailable = false,
                   const std::string& provider = "GOOGLE_DIRECTIONS")
        : id_(id),
          name_(name),
          provider_(provider),
          distanceKm_(std::max(0.0, distanceKm)),
          durationMin_(std::max(1, durationMin)),
          safety_(clampValue(safety, 0.0, 100.0)),
          accessibility_(clampValue(accessibility, 0.0, 100.0)),
          crowd_(clampValue(crowd, 0.0, 100.0)),
          convenience_(clampValue(convenience, 0.0, 100.0)),
          costScore_(clampValue(costScore, 0.0, 100.0)),
          accessibilityStatus_(accStatus),
          hasStairs_(hasStairs),
          stepFree_(stepFree),
          elevatorAvailable_(elevatorAvailable),
          rampAvailable_(rampAvailable),
          isRecommended_(false),
          isEliminated_(false),
          compositeScore_(0) {}

    // Getters
    const std::string& getId() const noexcept { return id_; }
    const std::string& getName() const noexcept { return name_; }
    const std::string& getProvider() const noexcept { return provider_; }
    double getDistanceKm() const noexcept { return distanceKm_; }
    int getDurationMin() const noexcept { return durationMin_; }

    double getSafety() const noexcept { return safety_; }
    double getAccessibility() const noexcept { return accessibility_; }
    double getCrowd() const noexcept { return crowd_; }
    double getConvenience() const noexcept { return convenience_; }
    double getCostScore() const noexcept { return costScore_; }

    AccessibilityStatus getAccessibilityStatus() const noexcept { return accessibilityStatus_; }
    bool hasStairs() const noexcept { return hasStairs_; }
    bool isStepFree() const noexcept { return stepFree_; }
    bool hasElevator() const noexcept { return elevatorAvailable_; }
    bool hasRamp() const noexcept { return rampAvailable_; }

    bool isRecommended() const noexcept { return isRecommended_; }
    bool isEliminated() const noexcept { return isEliminated_; }
    int getCompositeScore() const noexcept { return compositeScore_; }
    const ScoreBreakdown& getBreakdown() const noexcept { return breakdown_; }
    const ValidationResult& getValidationResult() const noexcept { return validation_; }
    const std::vector<GeoCoordinate>& getGeometry() const noexcept { return geometry_; }

    // Mutators with invariant clamping
    void setSafety(double val) noexcept { safety_ = clampValue(val, 0.0, 100.0); }
    void setAccessibility(double val) noexcept { accessibility_ = clampValue(val, 0.0, 100.0); }
    void setCrowd(double val) noexcept { crowd_ = clampValue(val, 0.0, 100.0); }
    void setConvenience(double val) noexcept { convenience_ = clampValue(val, 0.0, 100.0); }
    void setDurationMin(int mins) noexcept { durationMin_ = std::max(1, mins); }

    void setAccessibilityStatus(AccessibilityStatus s) noexcept { accessibilityStatus_ = s; }
    void setElevatorAvailable(bool avail) noexcept { elevatorAvailable_ = avail; }
    void setStepFree(bool sf) noexcept { stepFree_ = sf; }
    void setRecommended(bool rec) noexcept { isRecommended_ = rec; }
    void setValidationResult(const ValidationResult& vr) {
        validation_ = vr;
        isEliminated_ = !vr.eligible;
    }

    void setScoringResult(int score, const ScoreBreakdown& bd) {
        compositeScore_ = score;
        breakdown_ = bd;
    }

    void addGeometryPoint(const GeoCoordinate& pt) {
        geometry_.push_back(pt);
    }

    // Operator Overloading: Enables sorting candidate routes with std::sort
    bool operator>(const RouteCandidate& other) const noexcept {
        if (isEliminated_ != other.isEliminated_) {
            return !isEliminated_; // Eligible routes strictly beat eliminated routes
        }
        if (compositeScore_ != other.compositeScore_) {
            return compositeScore_ > other.compositeScore_;
        }
        return durationMin_ < other.durationMin_;
    }

    bool operator<(const RouteCandidate& other) const noexcept {
        return other > *this;
    }

    friend std::ostream& operator<<(std::ostream& os, const RouteCandidate& r);
};

/**
 * @brief Represents one corridor leg of a Journey (e.g., S3: Colaba -> Marine Drive).
 * Demonstrates: Composition (owns RouteCandidates) & Corridor Coordinate Storage.
 */
class JourneySegment {
private:
    std::string id_;
    std::string originName_;
    std::string destinationName_;
    GeoCoordinate originCoord_;
    GeoCoordinate destinationCoord_;
    std::vector<RouteCandidate> candidateRoutes_;
    std::string recommendedRouteId_;
    int segmentScore_;

public:
    JourneySegment(const std::string& id,
                   const std::string& originName,
                   const std::string& destinationName,
                   const GeoCoordinate& originCoord,
                   const GeoCoordinate& destinationCoord)
        : id_(id),
          originName_(originName),
          destinationName_(destinationName),
          originCoord_(originCoord),
          destinationCoord_(destinationCoord),
          segmentScore_(0) {}

    const std::string& getId() const noexcept { return id_; }
    const std::string& getOriginName() const noexcept { return originName_; }
    const std::string& getDestinationName() const noexcept { return destinationName_; }
    const GeoCoordinate& getOriginCoord() const noexcept { return originCoord_; }
    const GeoCoordinate& getDestinationCoord() const noexcept { return destinationCoord_; }
    const std::string& getRecommendedRouteId() const noexcept { return recommendedRouteId_; }
    int getSegmentScore() const noexcept { return segmentScore_; }

    std::vector<RouteCandidate>& getCandidatesMutable() noexcept { return candidateRoutes_; }
    const std::vector<RouteCandidate>& getCandidates() const noexcept { return candidateRoutes_; }

    void addCandidateRoute(const RouteCandidate& route) {
        candidateRoutes_.push_back(route);
    }

    void setRecommendation(const std::string& routeId, int score) {
        recommendedRouteId_ = routeId;
        segmentScore_ = score;
        for (auto& r : candidateRoutes_) {
            r.setRecommended(r.getId() == routeId && !r.isEliminated());
        }
    }

    const RouteCandidate* findRecommendedRoute() const {
        for (const auto& r : candidateRoutes_) {
            if (r.getId() == recommendedRouteId_) return &r;
        }
        return nullptr;
    }

    RouteCandidate* findRouteById(const std::string& routeId) {
        for (auto& r : candidateRoutes_) {
            if (r.getId() == routeId) return &r;
        }
        return nullptr;
    }

    const RouteCandidate* findRouteById(const std::string& routeId) const {
        for (const auto& r : candidateRoutes_) {
            if (r.getId() == routeId) return &r;
        }
        return nullptr;
    }
};

} // namespace wayfarer

#endif // WAYFARER_ROUTE_AND_SEGMENT_HPP
