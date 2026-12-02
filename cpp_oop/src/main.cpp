/**
 * WAYFARER AI - Object-Oriented Programming Showcase (C++14)
 *
 * Demonstrates core OOP principles directly mapped to WAYFARER's production architecture:
 *   1. Encapsulation & Data Invariants (GeoCoordinate, FiveFactorWeights, RouteCandidate)
 *   2. Abstraction & Interfaces (DomainEntity, TravelerProfile, DomainEvent, IScoringStrategy)
 *   3. Multilevel & Hierarchical Inheritance (Standard, Wheelchair, Elderly, VisuallyImpaired)
 *   4. Runtime Polymorphism (Virtual dispatch on Travelers, Events, Scoring Strategies)
 *   5. Compile-Time Polymorphism (Operator overloading: <, >, ==, +=, << & function templates)
 *   6. Composition, Aggregation & Friend Isolation (Journey -> Segment -> RouteCandidate, DigitalTwin)
 *   7. Generic Templates (AuditRepository<T>, clampValue<T>)
 *   8. Domain Exception Hierarchy (ConstraintViolationException, UnauthorizedAccessException)
 */

#include "../include/DomainEvents.hpp"
#include "../include/Engines.hpp"
#include "../include/Exceptions.hpp"
#include "../include/GeoTypes.hpp"
#include "../include/JourneyAndAudit.hpp"
#include "../include/RouteAndSegment.hpp"
#include "../include/TravelerProfile.hpp"

#include <cassert>
#include <iostream>
#include <memory>
#include <vector>

using namespace wayfarer;

namespace {

JourneySegment buildSouthMumbaiCorridorS3() {
    GeoCoordinate colaba(18.9150, 72.8270, "Colaba Market");
    GeoCoordinate marineDrive(18.9430, 72.8230, "Marine Drive");
    JourneySegment s3("S3", "Colaba Causeway", "Marine Drive Promenade", colaba, marineDrive);

    // Route A: Fast scenic footbridge, BUT has cobblestone stairs -> must be eliminated for wheelchair
    RouteCandidate routeA(
        "A", "Heritage Footbridge Shortcut", 2.1, 18,
        88.0, 22.0, 65.0, 95.0, 90.0,
        AccessibilityStatus::INACCESSIBLE,
        true,  // hasStairs
        false, // stepFree
        false, // elevatorAvailable
        false  // rampAvailable
    );
    routeA.addGeometryPoint(colaba);
    routeA.addGeometryPoint(GeoCoordinate(18.9280, 72.8260, "Footbridge Steps"));
    routeA.addGeometryPoint(marineDrive);

    // Route B: Mandovi Promenade & Heritage Ramp -> initially optimal compliant route
    RouteCandidate routeB(
        "B", "Mandovi Promenade & Heritage Ramp", 2.8, 26,
        92.0, 96.0, 86.0, 84.0, 88.0,
        AccessibilityStatus::VERIFIED,
        false, // hasStairs
        true,  // stepFree
        true,  // elevatorAvailable
        true   // rampAvailable
    );
    routeB.addGeometryPoint(colaba);
    routeB.addGeometryPoint(GeoCoordinate(18.9290, 72.8250, "Promenade Lift"));
    routeB.addGeometryPoint(marineDrive);

    // Route C: Inland Plateau Express -> resilient accessible bypass
    RouteCandidate routeC(
        "C", "Inland Plateau Express", 3.4, 34,
        90.0, 92.0, 82.0, 78.0, 85.0,
        AccessibilityStatus::VERIFIED,
        false, // hasStairs
        true,  // stepFree
        true,  // elevatorAvailable
        true   // rampAvailable
    );
    routeC.addGeometryPoint(colaba);
    routeC.addGeometryPoint(GeoCoordinate(18.9320, 72.8295, "Inland Covered Corridor"));
    routeC.addGeometryPoint(marineDrive);

    // Route D: Unverified alley shortcut -> UNKNOWN accessibility cannot be passed off as VERIFIED
    RouteCandidate routeD(
        "D", "Unmapped Dockside Shortcut", 2.0, 17,
        75.0, 70.0, 70.0, 92.0, 95.0,
        AccessibilityStatus::UNKNOWN,
        false, false, false, false
    );

    s3.addCandidateRoute(routeA);
    s3.addCandidateRoute(routeB);
    s3.addCandidateRoute(routeC);
    s3.addCandidateRoute(routeD);
    return s3;
}

} // namespace

int main() {
    std::cout << "=====================================================================\n";
    std::cout << "  WAYFARER AI — C++ Object-Oriented Programming Showcase\n";
    std::cout << "=====================================================================\n\n";

    // -----------------------------------------------------------------
    // 1. Polymorphism & Inheritance: Heterogeneous Traveler Profiles
    // -----------------------------------------------------------------
    std::cout << "[1] Polymorphic Traveler Profiles & Weight Normalization\n";
    std::vector<std::shared_ptr<TravelerProfile>> profiles;
    profiles.push_back(std::make_shared<WheelchairTraveler>("usr-aditi", "Aditi Sharma"));
    profiles.push_back(std::make_shared<ElderlyTraveler>("usr-ramesh", "Ramesh Kulkarni"));
    profiles.push_back(std::make_shared<StandardTraveler>("usr-arjun", "Arjun Mehta", "high"));
    profiles.push_back(std::make_shared<VisuallyImpairedTraveler>("usr-meera", "Meera Nair"));

    for (const auto& t : profiles) {
        t->printSummary(std::cout);
        FiveFactorWeights w = t->deriveWeights();
        std::cout << " -> Weights: " << w << "\n";
        assert(std::fabs(w.totalWeight() - 1.0) < 0.02);
    }
    std::cout << "\n";

    // -----------------------------------------------------------------
    // 2. Hard Accessibility Constraints vs Soft Scoring (Phase 5 & 6)
    // -----------------------------------------------------------------
    std::cout << "[2] Hard Accessibility Gate & 5-Factor Scoring (Wheelchair: Aditi)\n";
    auto aditi = profiles[0]; // WheelchairTraveler
    auto journey = std::make_shared<Journey>("jrn-mumbai-01", "South Mumbai Accessible Loop", "usr-aditi", aditi);
    journey->addSegment(buildSouthMumbaiCorridorS3());

    ScoringEngine scorer;
    std::string initialBest = scorer.validateAndRankSegment(journey->getSegmentsMutable()[0], *aditi);
    std::cout << "  Initial recommended route: Route " << initialBest << "\n";
    for (const auto& r : journey->getSegments()[0].getCandidates()) {
        std::cout << "   - " << r << "\n";
    }
    assert(initialBest == "B");
    assert(journey->getSegments()[0].findRouteById("A")->isEliminated());
    assert(journey->getSegments()[0].findRouteById("D")->isEliminated());
    std::cout << "\n";

    // -----------------------------------------------------------------
    // 3. TrustShield 4-Stage Evidence Fusion (Spam Quarantine vs Verified)
    // -----------------------------------------------------------------
    std::cout << "[3] TrustShield Evidence Fusion Pipeline (Spam Flood vs Genuine Evidence)\n";
    EvidenceFusionPipeline trustShield;
    GeoCoordinate corridorS3Loc(18.9290, 72.8250, "Segment S3");

    // 3a. Coordinated spam flood from 500km away + same IP duplicates
    std::vector<CommunityReport> spamFlood = {
        {"r1", "bot-1", "10.0.0.1", "S3", "ACCESSIBILITY_ISSUE", "Buy cheap tours!", GeoCoordinate(23.5, 72.8), 0.15, 0.9, false, 1},
        {"r2", "bot-2", "10.0.0.1", "S3", "ACCESSIBILITY_ISSUE", "Discount deals!", GeoCoordinate(24.1, 73.0), 0.10, 0.9, false, 1}
    };
    double confSpam = 0.0, riskSpam = 0.0;
    std::string qReason;
    VerificationStatus spamStatus = trustShield.evaluateReports(spamFlood, corridorS3Loc, confSpam, riskSpam, qReason);
    std::cout << "  Spam Flood Result -> Status=" << verificationStatusToString(spamStatus)
              << ", AttackRisk=" << riskSpam << ", Reason=\"" << qReason << "\"\n";
    assert(spamStatus == VerificationStatus::QUARANTINED);

    // 3b. Genuine verified reports from 2 independent nearby travelers
    std::vector<CommunityReport> genuineReports = {
        {"g1", "priya-k", "49.37.12.8", "S3", "ACCESSIBILITY_ISSUE", "North elevator offline", GeoCoordinate(18.9292, 72.8252), 0.85, 0.90, true, 5},
        {"g2", "rohit-m", "103.22.45.19", "S3", "ACCESSIBILITY_ISSUE", "Confirmed ramp gate locked", GeoCoordinate(18.9289, 72.8254), 0.80, 0.85, false, 3}
    };
    double confReal = 0.0, riskReal = 0.0;
    VerificationStatus realStatus = trustShield.evaluateReports(genuineReports, corridorS3Loc, confReal, riskReal, qReason);
    std::cout << "  Genuine Cluster   -> Status=" << verificationStatusToString(realStatus)
              << ", ActionConfidence=" << confReal << ", AttackRisk=" << riskReal << "\n\n";
    assert(realStatus == VerificationStatus::VERIFIED);

    // -----------------------------------------------------------------
    // 4. Event-Driven Automatic Rerouting + Idempotency + Audit Record
    // -----------------------------------------------------------------
    std::cout << "[4] Event-Driven Autonomic Rerouting & Immutable Decision History\n";
    ReroutingEngine rerouter;
    AccessibilityDegradationEvent elevatorOutage(
        "evt-lift-99", "S3", "B", "Verified elevator outage on Promenade Lift", 0.95, true, true);

    RerouteOutcome out1 = rerouter.processEventAndReroute(*journey, elevatorOutage);
    std::cout << "  Outcome: " << out1.explanation << "\n";
    std::cout << "  Lifecycle State: " << lifecycleToString(out1.lifecycleState)
              << " | Journey Version: v" << journey->getVersion() << "\n";
    assert(out1.success && out1.routeChanged);
    assert(out1.previousRouteId == "B");
    assert(out1.newRouteId == "C");
    assert(journey->getVersion() == 2);

    // Record actual duration on audit record & showcase operator<<
    DecisionRecord& lastRec = const_cast<DecisionRecord&>(journey->getDecisionRecords().back());
    lastRec.actualDurationMinutes = 37; // 3 mins over estimated 34m
    std::cout << "  Audit Record: " << lastRec << "\n";

    // Reconnection / duplicate event must be idempotent
    RerouteOutcome dupOut = rerouter.processEventAndReroute(*journey, elevatorOutage);
    std::cout << "  Duplicate Event Retry -> Deduplicated=" << (dupOut.deduplicated ? "true" : "false")
              << ", Version still v" << journey->getVersion() << "\n\n";
    assert(dupOut.deduplicated && journey->getVersion() == 2);

    // -----------------------------------------------------------------
    // 5. What-If Digital Twin Isolation (Friend Snapshot Clone - Phase 9)
    // -----------------------------------------------------------------
    std::cout << "[5] Reliable What-If Digital Twin Simulation (Strict Baseline Isolation)\n";
    DigitalTwinSimulator simulator;
    WeatherHazardEvent cloudburst("sim-rain-65", "S3", "C", "65 mm/h Monsoon Cloudburst", 65.0, 0.50, 42.0, true);

    WhatIfComparison cmp = simulator.runIsolatedSimulation(*journey, "scenario-cloudburst", "RAINFALL", cloudburst);
    std::cout << "  " << cmp.summary << "\n";
    std::cout << "  Baseline Version Before=" << cmp.baselineVersion
              << ", After=" << journey->getVersion()
              << " (Untouched=" << (cmp.baselineRemainedUntouched ? "YES" : "NO") << ")\n";
    assert(cmp.baselineRemainedUntouched && journey->getVersion() == 2);

    // Unsupported scenario must throw InvalidDomainException
    bool caughtUnsupported = false;
    try {
        simulator.runIsolatedSimulation(*journey, "sim-bad", "ALIEN_INVASION", cloudburst);
    } catch (const InvalidDomainException& ex) {
        caughtUnsupported = true;
        std::cout << "  Unsupported Scenario Caught -> [" << ex.getErrorCode() << "] " << ex.what() << "\n\n";
    }
    assert(caughtUnsupported);

    // -----------------------------------------------------------------
    // 6. Generic Template Repository & IDOR Authorization Exception (Phase 10)
    // -----------------------------------------------------------------
    std::cout << "[6] Generic AuditRepository<Journey> & IDOR Security Enforcement\n";
    AuditRepository<Journey> repo;
    repo.save(journey->getId(), journey);

    auto ownerRead = repo.findAuthorized("jrn-mumbai-01", "usr-aditi", "USER");
    std::cout << "  Owner Read OK: " << ownerRead->getName()
              << " (Decisions stored=" << ownerRead->getDecisionRecords().size() << ")\n";

    bool caughtIdor = false;
    try {
        repo.findAuthorized("jrn-mumbai-01", "usr-mallory-attacker", "USER");
    } catch (const UnauthorizedAccessException& ex) {
        caughtIdor = true;
        std::cout << "  IDOR Attempt Blocked -> [" << ex.getErrorCode() << "] Actor="
                  << ex.getActorId() << ", Resource=" << ex.getResourceId() << "\n";
    }
    assert(caughtIdor);

    // -----------------------------------------------------------------
    // 7. Failsafe Constraint Policy (Never Silently Relax Constraints)
    // -----------------------------------------------------------------
    std::cout << "\n[7] Safety Constraint Failsafe (Never Silently Relax Stairs Ban)\n";
    JourneySegment blockedSeg("S_LOCKED", "Fort Gate", "Pier", GeoCoordinate(18.93, 72.83), GeoCoordinate(18.94, 72.84));
    blockedSeg.addCandidateRoute(RouteCandidate("X", "Staircase Only Overpass", 1.2, 14, 90, 20, 80, 95, 90,
                                                AccessibilityStatus::INACCESSIBLE, true, false, false, false));
    bool caughtNoSafeRoute = false;
    try {
        scorer.validateAndRankSegment(blockedSeg, *aditi);
    } catch (const ConstraintViolationException& ex) {
        caughtNoSafeRoute = true;
        std::cout << "  Failsafe Triggered -> [" << ex.getErrorCode() << "] " << ex.what() << "\n";
    }
    assert(caughtNoSafeRoute);

    std::cout << "\n=====================================================================\n";
    std::cout << "  ALL OOP SCENARIOS & ASSERTIONS PASSED! (Static Evaluations="
              << ScoringEngine::getTotalEvaluationsPerformed() << ")\n";
    std::cout << "=====================================================================\n";
    return 0;
}
