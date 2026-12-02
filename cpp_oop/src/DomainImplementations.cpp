#include "../include/Engines.hpp"
#include <cmath>
#include <iomanip>
#include <sstream>

namespace wayfarer {

int ScoringEngine::totalEvaluationsPerformed_ = 0;

// ---------------------------------------------------------------------------
// GeoTypes stream & math implementations
// ---------------------------------------------------------------------------
double GeoCoordinate::distanceToMeters(const GeoCoordinate& other) const {
    const double R = 6371000.0;
    const double pi = 3.14159265358979323846;
    double dLat = (other.lat_ - lat_) * pi / 180.0;
    double dLon = (other.lng_ - lng_) * pi / 180.0;
    double lat1Rad = lat_ * pi / 180.0;
    double lat2Rad = other.lat_ * pi / 180.0;

    double a = std::sin(dLat / 2.0) * std::sin(dLat / 2.0) +
               std::cos(lat1Rad) * std::cos(lat2Rad) *
               std::sin(dLon / 2.0) * std::sin(dLon / 2.0);
    double c = 2.0 * std::atan2(std::sqrt(a), std::sqrt(1.0 - a));
    return std::round(R * c);
}

std::ostream& operator<<(std::ostream& os, const GeoCoordinate& coord) {
    os << std::fixed << std::setprecision(4)
       << "(" << coord.lat_ << ", " << coord.lng_ << ")";
    if (!coord.label_.empty()) {
        os << " [" << coord.label_ << "]";
    }
    return os;
}

std::ostream& operator<<(std::ostream& os, const FiveFactorWeights& w) {
    os << std::fixed << std::setprecision(2)
       << "{safety=" << w.safety_
       << ", access=" << w.accessibility_
       << ", crowd=" << w.crowd_
       << ", conv=" << w.convenience_
       << ", cost=" << w.cost_
       << ", sum=" << w.totalWeight() << "}";
    return os;
}

std::ostream& operator<<(std::ostream& os, const ScoreBreakdown& sb) {
    os << "Composite=" << sb.compositeScore
       << " (Safety=" << sb.safetyWeighted
       << ", Access=" << sb.accessibilityWeighted
       << ", Crowd=" << sb.crowdWeighted
       << ", Conv=" << sb.convenienceWeighted
       << ", Cost=" << sb.costWeighted << ")";
    return os;
}

std::ostream& operator<<(std::ostream& os, const RouteCandidate& r) {
    os << "Route " << r.id_ << " [" << r.name_ << "] | "
       << r.durationMin_ << " min | " << r.distanceKm_ << " km | "
       << "AccessStatus=" << accessibilityStatusToString(r.accessibilityStatus_) << " | "
       << (r.isEliminated_ ? "ELIMINATED" : ("Score=" + std::to_string(r.compositeScore_)));
    if (r.isRecommended_) os << " *RECOMMENDED*";
    return os;
}

std::ostream& operator<<(std::ostream& os, const DecisionRecord& rec) {
    os << "Decision[" << rec.decisionId << "] " << rec.decisionType
       << " v" << rec.previousRouteVersion << "->v" << rec.newRouteVersion
       << " (" << rec.previousRouteId << " -> " << rec.newRouteId << ")"
       << " Trigger=" << rec.triggerEventId
       << " EstETA=" << rec.estimatedDurationMinutes << "m";
    if (rec.actualDurationMinutes >= 0) {
        os << " Actual=" << rec.actualDurationMinutes
           << "m (Var=" << rec.getDurationVarianceMinutes() << "m)";
    }
    return os;
}

// ---------------------------------------------------------------------------
// DomainEvents implementations
// ---------------------------------------------------------------------------
void AccessibilityDegradationEvent::applyImpact(RouteCandidate& route,
                                                const TravelerProfile& traveler) const {
    if (route.getId() != targetRouteId_) return;

    double penalty = elevatorOutage_ ? 58.0 : (45.0 * severity_);
    // Wheelchair travelers suffer maximum functional penalty if an elevator fails
    if (traveler.getHardConstraints().elevatorRequired && elevatorOutage_) {
        route.setElevatorAvailable(false);
        route.setStepFree(false);
        route.setAccessibilityStatus(AccessibilityStatus::INACCESSIBLE);
        route.setAccessibility(route.getAccessibility() - penalty);
    } else {
        route.setAccessibility(route.getAccessibility() - penalty * 0.5);
    }
    route.setDurationMin(route.getDurationMin() + 12);
}

void WeatherHazardEvent::applyImpact(RouteCandidate& route,
                                     const TravelerProfile& traveler) const {
    if (!targetRouteId_.empty() && route.getId() != targetRouteId_) return;

    double waterMm = computeWaterAccumulationMm();
    double vuln = traveler.weatherRiskMultiplier();

    if (waterMm >= 15.0 || rainfallMmPerHour_ >= 20.0) {
        double safetyDrop = clampValue((waterMm * 0.8) * vuln, 5.0, 50.0);
        double accDrop = clampValue((waterMm * 0.7) * vuln, 5.0, 45.0);
        route.setSafety(route.getSafety() - safetyDrop);
        route.setAccessibility(route.getAccessibility() - accDrop);
        route.setDurationMin(static_cast<int>(std::round(route.getDurationMin() * 1.45)));
    }
}

EvidenceFusionPipeline::EvidenceFusionPipeline() {
    expiryPoliciesMinutes_["TEMPORARILY_CLOSED"] = 240;
    expiryPoliciesMinutes_["SAFETY_HAZARD"] = 180;
    expiryPoliciesMinutes_["ACCESSIBILITY_ISSUE"] = 360;
    expiryPoliciesMinutes_["TRANSPORT_DELAY"] = 60;
    expiryPoliciesMinutes_["CROWD_SURGE"] = 90;
    expiryPoliciesMinutes_["DEFAULT"] = 120;
}

int EvidenceFusionPipeline::getExpiryWindowMinutes(const std::string& eventType) const {
    auto it = expiryPoliciesMinutes_.find(eventType);
    return (it != expiryPoliciesMinutes_.end()) ? it->second : expiryPoliciesMinutes_.at("DEFAULT");
}

VerificationStatus EvidenceFusionPipeline::evaluateReports(
    const std::vector<CommunityReport>& reports,
    const GeoCoordinate& resourceLocation,
    double& outActionConfidence,
    double& outAttackRisk,
    std::string& outQuarantineReason) const {

    if (reports.empty()) {
        outActionConfidence = 0.0;
        outAttackRisk = 0.0;
        return VerificationStatus::PENDING;
    }

    std::unordered_set<std::string> uniqueReporters;
    std::unordered_set<std::string> uniqueIps;
    int validFreshCount = 0;
    int spamAnomalyCount = 0;
    double weightedConfidenceSum = 0.0;

    for (const auto& rep : reports) {
        int maxAge = getExpiryWindowMinutes(rep.eventType);
        if (rep.reportedAgeMinutes > maxAge) {
            continue; // Expired report ignores influence on current route state
        }

        // Geographic spoofing check (> 20km from reported corridor)
        double distMeters = rep.reporterLocation.distanceToMeters(resourceLocation);
        if (distMeters > 20000.0 || rep.reporterReputation < 0.25) {
            ++spamAnomalyCount;
            continue;
        }

        // Duplicate reporter / IP independence guard (prevents confidence inflation)
        if (uniqueReporters.count(rep.reporterId) || uniqueIps.count(rep.ipAddress)) {
            continue;
        }

        uniqueReporters.insert(rep.reporterId);
        uniqueIps.insert(rep.ipAddress);
        ++validFreshCount;

        double repScore = 0.45 * rep.reporterReputation +
                          0.35 * rep.severity +
                          (rep.hasPhotoEvidence ? 0.20 : 0.05);
        weightedConfidenceSum += repScore;
    }

    if (validFreshCount == 0 && spamAnomalyCount > 0) {
        outActionConfidence = 0.12;
        outAttackRisk = 0.91;
        outQuarantineReason = "Geographic anomaly or low-reputation spam flood quarantined";
        return VerificationStatus::QUARANTINED;
    }

    if (validFreshCount == 0) {
        outActionConfidence = 0.0;
        outAttackRisk = 0.0;
        return VerificationStatus::EXPIRED;
    }

    outAttackRisk = clampValue(static_cast<double>(spamAnomalyCount) / reports.size(), 0.0, 1.0);
    outActionConfidence = clampValue(weightedConfidenceSum / std::max(1, validFreshCount) +
                                     (validFreshCount >= 2 ? 0.12 : 0.0), 0.0, 1.0);

    // Require >= 2 independent reporters or high single verified trust to promote from PENDING -> VERIFIED
    if (validFreshCount >= 2 && outActionConfidence >= 0.70 && outAttackRisk < 0.35) {
        return VerificationStatus::VERIFIED;
    }
    return VerificationStatus::PENDING;
}

// ---------------------------------------------------------------------------
// ScoringEngine & Strategy implementations
// ---------------------------------------------------------------------------
ScoreBreakdown DeterministicFiveFactorScoring::computeScore(
    const RouteCandidate& route,
    const FiveFactorWeights& weights) const {

    ScoreBreakdown bd;
    bd.safetyWeighted = weights.getSafety() * route.getSafety();
    bd.accessibilityWeighted = weights.getAccessibility() * route.getAccessibility();
    bd.crowdWeighted = weights.getCrowd() * route.getCrowd();
    bd.convenienceWeighted = weights.getConvenience() * route.getConvenience();
    bd.costWeighted = weights.getCost() * route.getCostScore();
    bd.rawScore = bd.safetyWeighted + bd.accessibilityWeighted +
                  bd.crowdWeighted + bd.convenienceWeighted + bd.costWeighted;
    bd.compositeScore = static_cast<int>(std::round(bd.rawScore));
    return bd;
}

ValidationResult ScoringEngine::validateRouteConstraints(
    const RouteCandidate& route,
    const TravelerProfile& traveler) const {

    ValidationResult res;
    res.accessibilityStatus = route.getAccessibilityStatus();
    HardAccessibilityConstraints hc = traveler.getHardConstraints();

    if (!hc.stairsAllowed && route.hasStairs()) {
        res.rejectionReasons.push_back("PROHIBITED_STAIRS_PRESENT");
    }
    if (hc.stepFreeRequired && !route.isStepFree()) {
        if (route.getAccessibilityStatus() == AccessibilityStatus::UNKNOWN ||
            route.getAccessibilityStatus() == AccessibilityStatus::UNVERIFIED) {
            res.rejectionReasons.push_back("REQUIRED_STEP_FREE_ACCESS_UNVERIFIED");
        } else {
            res.rejectionReasons.push_back("STEP_FREE_REQUIRED_BUT_INACCESSIBLE");
        }
    }
    if (hc.elevatorRequired && !route.hasElevator()) {
        res.rejectionReasons.push_back("REQUIRED_ELEVATOR_UNAVAILABLE");
    }
    if (hc.rampRequired && !route.hasRamp()) {
        res.rejectionReasons.push_back("REQUIRED_RAMP_UNAVAILABLE");
    }
    if (route.getDistanceKm() > hc.maxWalkDistanceKm && route.getAccessibilityStatus() != AccessibilityStatus::VERIFIED) {
        res.rejectionReasons.push_back("EXCEEDS_MAX_WALKING_DISTANCE");
    }

    res.eligible = res.rejectionReasons.empty();
    return res;
}

std::string ScoringEngine::validateAndRankSegment(JourneySegment& segment,
                                                  const TravelerProfile& traveler) const {
    ++totalEvaluationsPerformed_;
    FiveFactorWeights weights = traveler.deriveWeights();
    auto& candidates = segment.getCandidatesMutable();

    for (auto& route : candidates) {
        ValidationResult vr = validateRouteConstraints(route, traveler);
        route.setValidationResult(vr);
        ScoreBreakdown bd = strategy_->computeScore(route, weights);
        route.setScoringResult(bd.compositeScore, bd);
    }

    // Sort using RouteCandidate::operator> (eligible routes strictly outrank eliminated ones)
    std::sort(candidates.begin(), candidates.end(),
              [](const RouteCandidate& a, const RouteCandidate& b) { return a > b; });

    const RouteCandidate* bestCompliant = nullptr;
    for (const auto& r : candidates) {
        if (!r.isEliminated()) {
            bestCompliant = &r;
            break;
        }
    }

    if (!bestCompliant) {
        throw ConstraintViolationException(
            segment.getId(),
            "No candidate route satisfies mandatory accessibility constraints on segment " + segment.getId());
    }

    std::string chosenId = bestCompliant->getId();
    int chosenScore = bestCompliant->getCompositeScore();
    segment.setRecommendation(chosenId, chosenScore);
    return chosenId;
}

// ---------------------------------------------------------------------------
// ReroutingEngine implementation (Phase 7 + Phase 10)
// ---------------------------------------------------------------------------
RerouteOutcome ReroutingEngine::processEventAndReroute(Journey& journey, const DomainEvent& event) {
    RerouteOutcome outcome;
    std::string dedupKey = journey.getId() + ":" + event.getEventId();

    if (processedEventKeys_.count(dedupKey)) {
        outcome.success = true;
        outcome.deduplicated = true;
        outcome.lifecycleState = journey.getLifecycleState();
        outcome.explanation = "Duplicate event suppressed via idempotency cache.";
        return outcome;
    }

    JourneySegment* seg = journey.findSegmentById(event.getTargetSegmentId());
    if (!seg || !journey.getTraveler()) {
        throw InvalidDomainException("Target segment or traveler missing for reroute", "SEGMENT_NOT_FOUND");
    }

    const RouteCandidate* prevRoute = seg->findRecommendedRoute();
    std::string prevId = prevRoute ? prevRoute->getId() : "";
    std::vector<GeoCoordinate> prevGeom = prevRoute ? prevRoute->getGeometry() : std::vector<GeoCoordinate>{};

    journey.setLifecycleState(RouteLifecycle::RECALCULATING);

    // Polymorphic event application onto matching candidate route(s)
    for (auto& route : seg->getCandidatesMutable()) {
        event.applyImpact(route, *journey.getTraveler());
    }

    try {
        std::string newId = scoringEngine_.validateAndRankSegment(*seg, *journey.getTraveler());
        const RouteCandidate* newRoute = seg->findRecommendedRoute();

        processedEventKeys_.insert(dedupKey);
        int prevVersion = journey.getVersion();
        journey.incrementVersion();
        journey.setLifecycleState(RouteLifecycle::ACCEPTED);
        if (newRoute) journey.setOverallScore(newRoute->getCompositeScore());

        // Update 6-axis journey health recovery
        auto& health = journey.getHealthMutable();
        health.disruption = (prevId != newId) ? 10 : 25;
        health.accessibility = newRoute ? static_cast<int>(newRoute->getAccessibility()) : health.accessibility;
        health.recomputeStatus();

        // Append immutable DecisionRecord using overloaded `+=` operator (Phase 10)
        DecisionRecord rec;
        rec.decisionId = "dec-" + event.getEventId() + "-v" + std::to_string(journey.getVersion());
        rec.journeyId = journey.getId();
        rec.decisionType = (prevId != newId) ? "REROUTE_ACCEPTED" : "ROUTE_RETAINED";
        rec.triggerEventId = event.getEventId();
        rec.previousRouteVersion = prevVersion;
        rec.newRouteVersion = journey.getVersion();
        rec.previousRouteId = prevId;
        rec.newRouteId = newId;
        rec.reasonCodes.push_back(event.getEventType());
        rec.estimatedDurationMinutes = newRoute ? newRoute->getDurationMin() : 0;
        rec.storedGeometry = newRoute ? newRoute->getGeometry() : prevGeom;
        rec.userAccepted = true;
        journey += rec;

        outcome.success = true;
        outcome.routeChanged = (prevId != newId);
        outcome.previousRouteId = prevId;
        outcome.newRouteId = newId;
        outcome.lifecycleState = RouteLifecycle::ACCEPTED;
        outcome.explanation = outcome.routeChanged
            ? ("Route " + newId + " recommended because Route " + prevId + " was impacted by " + event.getReason())
            : ("Route " + newId + " retained as optimal compliant corridor.");
        return outcome;
    } catch (const ConstraintViolationException&) {
        // Explicit failure state: NEVER relax hard accessibility constraints
        journey.setLifecycleState(RouteLifecycle::FAILED_NO_SAFE_ALTERNATIVE);
        outcome.success = false;
        outcome.lifecycleState = RouteLifecycle::FAILED_NO_SAFE_ALTERNATIVE;
        outcome.previousRouteId = prevId;
        outcome.explanation = "SAFETY HALT: No alternative satisfies mandatory accessibility constraints.";
        return outcome;
    }
}

// ---------------------------------------------------------------------------
// DigitalTwinSimulator implementation (Phase 9)
// ---------------------------------------------------------------------------
const std::unordered_set<std::string>& DigitalTwinSimulator::supportedScenarioTypes() {
    static const std::unordered_set<std::string> supported = {
        "RAINFALL", "ROAD_CLOSURE", "CROWD_SURGE", "MULTI_FACTOR"
    };
    return supported;
}

WhatIfComparison DigitalTwinSimulator::runIsolatedSimulation(
    const Journey& liveBaseline,
    const std::string& scenarioId,
    const std::string& scenarioType,
    const DomainEvent& hypotheticalEvent) const {

    if (!supportedScenarioTypes().count(scenarioType)) {
        throw InvalidDomainException("Unsupported simulation scenario type: " + scenarioType,
                                     "UNSUPPORTED_SCENARIO");
    }

    // Deep-copy baseline Journey via friend access so live state is 100% isolated
    Journey shadowJourney = liveBaseline;
    int baselineVersion = liveBaseline.version_;
    int baselineHealth = liveBaseline.health_.overall;

    const JourneySegment* baseSeg = nullptr;
    for (const auto& s : liveBaseline.segments_) {
        if (s.getId() == hypotheticalEvent.getTargetSegmentId()) {
            baseSeg = &s;
            break;
        }
    }
    std::string baseRouteId = (baseSeg && baseSeg->findRecommendedRoute()) ? baseSeg->findRecommendedRoute()->getId() : "N/A";
    int baseEta = (baseSeg && baseSeg->findRecommendedRoute()) ? baseSeg->findRecommendedRoute()->getDurationMin() : 0;

    ReroutingEngine simRouter;
    RerouteOutcome simOutcome = simRouter.processEventAndReroute(shadowJourney, hypotheticalEvent);

    const JourneySegment* simSeg = shadowJourney.findSegmentById(hypotheticalEvent.getTargetSegmentId());
    int simEta = (simSeg && simSeg->findRecommendedRoute()) ? simSeg->findRecommendedRoute()->getDurationMin() : baseEta;

    WhatIfComparison cmp;
    cmp.scenarioId = scenarioId;
    cmp.scenarioType = scenarioType;
    cmp.baselineVersion = baselineVersion;
    cmp.baselineRouteId = baseRouteId;
    cmp.scenarioRouteId = simOutcome.success ? simOutcome.newRouteId : "NONE_ELIGIBLE";
    cmp.baselineEtaMin = baseEta;
    cmp.scenarioEtaMin = simEta;
    cmp.baselineHealth = baselineHealth;
    cmp.scenarioHealth = shadowJourney.getHealth().overall;
    cmp.baselineRemainedUntouched = (liveBaseline.getVersion() == baselineVersion);
    cmp.summary = "Simulated " + scenarioType + ": Baseline Route " + baseRouteId +
                  " (" + std::to_string(baseEta) + "m) vs Scenario Route " + cmp.scenarioRouteId +
                  " (" + std::to_string(simEta) + "m). Live version=" + std::to_string(liveBaseline.getVersion()) + ".";
    return cmp;
}

} // namespace wayfarer
