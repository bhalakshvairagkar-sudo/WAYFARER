#ifndef WAYFARER_DOMAIN_EVENTS_HPP
#define WAYFARER_DOMAIN_EVENTS_HPP

#include "GeoTypes.hpp"
#include "RouteAndSegment.hpp"
#include <map>
#include <string>
#include <vector>

namespace wayfarer {

/**
 * @brief Verification lifecycle states for TrustShield community intelligence (Phase 4).
 */
enum class VerificationStatus {
    PENDING,
    VERIFIED,
    DISPUTED,
    EXPIRED,
    RESOLVED,
    QUARANTINED
};

inline std::string verificationStatusToString(VerificationStatus vs) {
    switch (vs) {
        case VerificationStatus::PENDING: return "PENDING";
        case VerificationStatus::VERIFIED: return "VERIFIED";
        case VerificationStatus::DISPUTED: return "DISPUTED";
        case VerificationStatus::EXPIRED: return "EXPIRED";
        case VerificationStatus::RESOLVED: return "RESOLVED";
        case VerificationStatus::QUARANTINED: return "QUARANTINED";
        default: return "PENDING";
    }
}

/**
 * @brief Abstract Base Class for all environmental, infrastructure, and civic disruptions.
 * Demonstrates: Runtime Polymorphism, Pure Virtual Dispatch, Encapsulation.
 */
class DomainEvent {
protected:
    std::string eventId_;
    std::string targetSegmentId_;
    std::string targetRouteId_;
    std::string reason_;
    double severity_; // [0.0, 1.0]
    bool isVerified_;

public:
    DomainEvent(const std::string& eventId,
                const std::string& targetSegmentId,
                const std::string& targetRouteId,
                const std::string& reason,
                double severity,
                bool isVerified)
        : eventId_(eventId),
          targetSegmentId_(targetSegmentId),
          targetRouteId_(targetRouteId),
          reason_(reason),
          severity_(clampValue(severity, 0.0, 1.0)),
          isVerified_(isVerified) {}

    virtual ~DomainEvent() = default;

    const std::string& getEventId() const noexcept { return eventId_; }
    const std::string& getTargetSegmentId() const noexcept { return targetSegmentId_; }
    const std::string& getTargetRouteId() const noexcept { return targetRouteId_; }
    const std::string& getReason() const noexcept { return reason_; }
    double getSeverity() const noexcept { return severity_; }
    bool isVerified() const noexcept { return isVerified_; }

    // Pure virtual polymorphic contract
    virtual std::string getEventType() const = 0;
    virtual bool isCriticalSafetyHazard() const = 0;
    virtual void applyImpact(RouteCandidate& route, const TravelerProfile& traveler) const = 0;
};

/**
 * @brief Accessibility infrastructure failure (e.g., Elevator Outage / Ramp Blocked).
 */
class AccessibilityDegradationEvent : public DomainEvent {
private:
    bool elevatorOutage_;

public:
    AccessibilityDegradationEvent(const std::string& eventId,
                                  const std::string& segmentId,
                                  const std::string& routeId,
                                  const std::string& reason,
                                  double severity = 0.95,
                                  bool elevatorOutage = true,
                                  bool isVerified = true)
        : DomainEvent(eventId, segmentId, routeId, reason, severity, isVerified),
          elevatorOutage_(elevatorOutage) {}

    std::string getEventType() const override { return "ACCESSIBILITY_DEGRADATION"; }

    bool isCriticalSafetyHazard() const override {
        return isVerified_ && (elevatorOutage_ || severity_ >= 0.8);
    }

    void applyImpact(RouteCandidate& route, const TravelerProfile& traveler) const override;
};

/**
 * @brief Weather-driven physical corridor impact (e.g., Monsoon Cloudburst / Waterlogging).
 * Mirrors computeCorridorSurfaceState() in server/engine/weatherImpactEngine.js.
 */
class WeatherHazardEvent : public DomainEvent {
private:
    double rainfallMmPerHour_;
    double drainageEfficiency_; // [0.0, 1.0]
    double windSpeedKmH_;

public:
    WeatherHazardEvent(const std::string& eventId,
                       const std::string& segmentId,
                       const std::string& routeId,
                       const std::string& reason,
                       double rainfallMmPerHour,
                       double drainageEfficiency = 0.50,
                       double windSpeedKmH = 35.0,
                       bool isVerified = true)
        : DomainEvent(eventId, segmentId, routeId, reason,
                      clampValue(rainfallMmPerHour / 65.0, 0.0, 1.0), isVerified),
          rainfallMmPerHour_(std::max(0.0, rainfallMmPerHour)),
          drainageEfficiency_(clampValue(drainageEfficiency, 0.0, 1.0)),
          windSpeedKmH_(std::max(0.0, windSpeedKmH)) {}

    std::string getEventType() const override { return "WEATHER_HAZARD"; }

    bool isCriticalSafetyHazard() const override {
        return rainfallMmPerHour_ >= 50.0 || computeWaterAccumulationMm() >= 35.0;
    }

    double computeWaterAccumulationMm() const noexcept {
        return rainfallMmPerHour_ * (1.0 - drainageEfficiency_);
    }

    void applyImpact(RouteCandidate& route, const TravelerProfile& traveler) const override;
};

/**
 * @brief Single crowdsourced report submitted to TrustShield.
 */
struct CommunityReport {
    std::string reportId;
    std::string reporterId;
    std::string ipAddress;
    std::string resourceId;
    std::string eventType;
    std::string description;
    GeoCoordinate reporterLocation;
    double reporterReputation = 0.70;
    double severity = 0.75;
    bool hasPhotoEvidence = false;
    long long reportedAgeMinutes = 0; // 0 = just reported
};

/**
 * @brief TrustShield 4-Stage Evidence Fusion Engine (Phase 4).
 * Separates evidence confidence, verification status, attack risk, and expiry policies.
 */
class EvidenceFusionPipeline {
private:
    std::map<std::string, int> expiryPoliciesMinutes_;

public:
    EvidenceFusionPipeline();

    int getExpiryWindowMinutes(const std::string& eventType) const;

    /**
     * @brief Evaluates a cluster of community reports against spam, duplication, and expiry.
     * Distinguishes received report from verified authoritative incident.
     */
    VerificationStatus evaluateReports(const std::vector<CommunityReport>& reports,
                                       const GeoCoordinate& resourceLocation,
                                       double& outActionConfidence,
                                       double& outAttackRisk,
                                       std::string& outQuarantineReason) const;
};

} // namespace wayfarer

#endif // WAYFARER_DOMAIN_EVENTS_HPP
