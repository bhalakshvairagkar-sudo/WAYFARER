#ifndef WAYFARER_ENGINES_HPP
#define WAYFARER_ENGINES_HPP

#include "DomainEvents.hpp"
#include "JourneyAndAudit.hpp"
#include "RouteAndSegment.hpp"
#include "TravelerProfile.hpp"
#include <memory>
#include <string>
#include <unordered_set>
#include <vector>

namespace wayfarer {

/**
 * @brief Strategy Pattern Interface for Route Scoring Policies.
 * Demonstrates: Design Pattern (Strategy), Abstract Interface, Polymorphism.
 */
class IScoringStrategy {
public:
    virtual ~IScoringStrategy() = default;
    virtual ScoreBreakdown computeScore(const RouteCandidate& route,
                                        const FiveFactorWeights& weights) const = 0;
};

/**
 * @brief WAYFARER's deterministic 5-factor linear scoring formula (Phase 6).
 */
class DeterministicFiveFactorScoring : public IScoringStrategy {
public:
    ScoreBreakdown computeScore(const RouteCandidate& route,
                                const FiveFactorWeights& weights) const override;
};

/**
 * @brief Evaluates mandatory accessibility constraints before ranking routes (Phase 5 & 6).
 */
class ScoringEngine {
private:
    std::unique_ptr<IScoringStrategy> strategy_;
    static int totalEvaluationsPerformed_;

public:
    explicit ScoringEngine(std::unique_ptr<IScoringStrategy> strategy = nullptr)
        : strategy_(strategy ? std::move(strategy)
                             : std::unique_ptr<IScoringStrategy>(new DeterministicFiveFactorScoring())) {}

    /**
     * @brief Hard-constraint gate: eliminates stair/unverified routes for constrained travelers.
     */
    ValidationResult validateRouteConstraints(const RouteCandidate& route,
                                              const TravelerProfile& traveler) const;

    /**
     * @brief Validates, scores, and sorts all candidate routes on a segment.
     * Throws ConstraintViolationException if no compliant route exists.
     */
    std::string validateAndRankSegment(JourneySegment& segment,
                                       const TravelerProfile& traveler) const;

    static int getTotalEvaluationsPerformed() noexcept { return totalEvaluationsPerformed_; }
};

/**
 * @brief Outcome summary of an automatic reroute evaluation (Phase 7).
 */
struct RerouteOutcome {
    bool success = false;
    bool deduplicated = false;
    bool routeChanged = false;
    std::string previousRouteId;
    std::string newRouteId;
    RouteLifecycle lifecycleState = RouteLifecycle::ACTIVE;
    std::string explanation;
};

/**
 * @brief Event-driven automatic rerouting engine with idempotency & audit recording (Phase 7 & 10).
 */
class ReroutingEngine {
private:
    ScoringEngine scoringEngine_;
    std::unordered_set<std::string> processedEventKeys_;

public:
    RerouteOutcome processEventAndReroute(Journey& journey, const DomainEvent& event);

    void resetDeduplicationCache() { processedEventKeys_.clear(); }
};

/**
 * @brief Output comparison between live baseline and counterfactual What-If scenario (Phase 9).
 */
struct WhatIfComparison {
    std::string scenarioId;
    std::string scenarioType;
    int baselineVersion = 1;
    std::string baselineRouteId;
    std::string scenarioRouteId;
    int baselineEtaMin = 0;
    int scenarioEtaMin = 0;
    int baselineHealth = 0;
    int scenarioHealth = 0;
    bool baselineRemainedUntouched = true;
    std::string summary;
};

/**
 * @brief Reliable What-If Digital Twin Simulator (Phase 9).
 * Uses `friend` access on Journey to deep-copy baseline state into strict isolation.
 */
class DigitalTwinSimulator {
private:
    static const std::unordered_set<std::string>& supportedScenarioTypes();

public:
    WhatIfComparison runIsolatedSimulation(const Journey& liveBaseline,
                                           const std::string& scenarioId,
                                           const std::string& scenarioType,
                                           const DomainEvent& hypotheticalEvent) const;
};

} // namespace wayfarer

#endif // WAYFARER_ENGINES_HPP
