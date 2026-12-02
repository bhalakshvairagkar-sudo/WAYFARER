#ifndef WAYFARER_JOURNEY_AND_AUDIT_HPP
#define WAYFARER_JOURNEY_AND_AUDIT_HPP

#include "Exceptions.hpp"
#include "GeoTypes.hpp"
#include "RouteAndSegment.hpp"
#include "TravelerProfile.hpp"
#include <algorithm>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace wayfarer {

/**
 * @brief Strict Route Transition Lifecycle (Phase 7).
 */
enum class RouteLifecycle {
    ACTIVE,
    RECALCULATING,
    PROPOSED,
    ACCEPTED,
    FAILED_NO_SAFE_ALTERNATIVE
};

inline std::string lifecycleToString(RouteLifecycle state) {
    switch (state) {
        case RouteLifecycle::ACTIVE: return "ACTIVE";
        case RouteLifecycle::RECALCULATING: return "RECALCULATING";
        case RouteLifecycle::PROPOSED: return "PROPOSED";
        case RouteLifecycle::ACCEPTED: return "ACCEPTED";
        case RouteLifecycle::FAILED_NO_SAFE_ALTERNATIVE: return "FAILED_NO_SAFE_ALTERNATIVE";
        default: return "ACTIVE";
    }
}

/**
 * @brief Immutable audit decision record capturing every route transition (Phase 10).
 * Separates estimatedDurationMinutes from actualDurationMinutes.
 */
struct DecisionRecord {
    std::string decisionId;
    std::string journeyId;
    std::string decisionType;     // e.g., "REROUTE_ACCEPTED"
    std::string triggerEventId;
    int previousRouteVersion = 1;
    int newRouteVersion = 2;
    std::string previousRouteId;
    std::string newRouteId;
    std::vector<std::string> reasonCodes;
    int estimatedDurationMinutes = 0;
    int actualDurationMinutes = -1; // -1 denotes not yet recorded
    std::vector<GeoCoordinate> storedGeometry;
    bool userAccepted = true;
    std::string actor = "SYSTEM_AUTONOMIC";

    int getDurationVarianceMinutes() const noexcept {
        if (actualDurationMinutes < 0) return 0;
        return actualDurationMinutes - estimatedDurationMinutes;
    }

    friend std::ostream& operator<<(std::ostream& os, const DecisionRecord& rec);
};

/**
 * @brief 6-Axis Journey Health resilience model (91 -> 57 -> 86 story).
 */
struct JourneyHealth {
    int overall = 91;
    std::string status = "OPTIMAL";
    int accessibility = 92;
    int safety = 90;
    int reliability = 91;
    int time = 90;
    int comfort = 90;
    int disruption = 0;

    void recomputeStatus() {
        overall = clampValue((accessibility + safety + reliability + time + comfort) / 5 - disruption / 4, 0, 100);
        if (overall >= 80) status = "OPTIMAL";
        else if (overall >= 60) status = "DEGRADED";
        else status = "AT_RISK";
    }
};

/**
 * @brief Core Journey aggregate root composing segments, traveler profile, health, and audit history.
 * Demonstrates: Composition, Aggregation, Friend Access (DigitalTwinSimulator), Operator Overloading (+=).
 */
class Journey : public DomainEntity {
private:
    std::string ownerUserId_;
    std::shared_ptr<TravelerProfile> traveler_;
    std::vector<JourneySegment> segments_;
    std::vector<DecisionRecord> decisionRecords_;
    JourneyHealth health_;
    RouteLifecycle lifecycleState_;
    int version_;
    int overallScore_;
    bool isDeleted_;

    // Friend declaration: DigitalTwinSimulator can create isolated deep-cloned snapshots
    friend class DigitalTwinSimulator;

public:
    Journey(const std::string& journeyId,
            const std::string& tripName,
            const std::string& ownerUserId,
            std::shared_ptr<TravelerProfile> traveler)
        : DomainEntity(journeyId, tripName),
          ownerUserId_(ownerUserId),
          traveler_(std::move(traveler)),
          lifecycleState_(RouteLifecycle::ACTIVE),
          version_(1),
          overallScore_(88),
          isDeleted_(false) {}

    std::string getEntityType() const override { return "Journey"; }

    const std::string& getOwnerUserId() const noexcept { return ownerUserId_; }
    std::shared_ptr<TravelerProfile> getTraveler() const noexcept { return traveler_; }
    const std::vector<JourneySegment>& getSegments() const noexcept { return segments_; }
    std::vector<JourneySegment>& getSegmentsMutable() noexcept { return segments_; }
    const std::vector<DecisionRecord>& getDecisionRecords() const noexcept { return decisionRecords_; }
    const JourneyHealth& getHealth() const noexcept { return health_; }
    JourneyHealth& getHealthMutable() noexcept { return health_; }
    RouteLifecycle getLifecycleState() const noexcept { return lifecycleState_; }
    int getVersion() const noexcept { return version_; }
    int getOverallScore() const noexcept { return overallScore_; }
    bool isDeleted() const noexcept { return isDeleted_; }

    void setLifecycleState(RouteLifecycle state) noexcept { lifecycleState_ = state; }
    void incrementVersion() noexcept { ++version_; }
    void setOverallScore(int score) noexcept { overallScore_ = clampValue(score, 0, 100); }
    void markDeleted() noexcept { isDeleted_ = true; }

    void addSegment(const JourneySegment& seg) {
        segments_.push_back(seg);
    }

    JourneySegment* findSegmentById(const std::string& segId) {
        for (auto& seg : segments_) {
            if (seg.getId() == segId) return &seg;
        }
        return nullptr;
    }

    // Operator Overloading: Append audit decision record cleanly using `journey += record`
    Journey& operator+=(const DecisionRecord& record) {
        decisionRecords_.push_back(record);
        return *this;
    }

    /**
     * @brief IDOR authorization invariant check (Phase 10).
     */
    bool isAuthorizedForUser(const std::string& userId, const std::string& role = "USER") const noexcept {
        if (role == "ADMIN" || role == "CONTROLLER") return true;
        return ownerUserId_ == userId;
    }
};

/**
 * @brief Generic IDOR-protected persistence repository template (Phase 10).
 * Demonstrates: C++ Class Templates, Exception Safety, and Ownership Semantics.
 */
template <typename T>
class AuditRepository {
private:
    std::map<std::string, std::shared_ptr<T>> store_;

public:
    void save(const std::string& id, std::shared_ptr<T> entity) {
        store_[id] = std::move(entity);
    }

    std::shared_ptr<T> findAuthorized(const std::string& id,
                                      const std::string& requestingUserId,
                                      const std::string& role = "USER") const {
        auto it = store_.find(id);
        if (it == store_.end() || !it->second || it->second->isDeleted()) {
            throw InvalidDomainException("Record not found or deleted: " + id, "NOT_FOUND");
        }
        if (!it->second->isAuthorizedForUser(requestingUserId, role)) {
            throw UnauthorizedAccessException(requestingUserId, id);
        }
        return it->second;
    }

    bool softDelete(const std::string& id,
                    const std::string& requestingUserId,
                    const std::string& role = "USER") {
        auto entity = findAuthorized(id, requestingUserId, role);
        entity->markDeleted();
        return true;
    }

    size_t countActive() const noexcept {
        size_t count = 0;
        for (const auto& kv : store_) {
            if (kv.second && !kv.second->isDeleted()) ++count;
        }
        return count;
    }
};

} // namespace wayfarer

#endif // WAYFARER_JOURNEY_AND_AUDIT_HPP
