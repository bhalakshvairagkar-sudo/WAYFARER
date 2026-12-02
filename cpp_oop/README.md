# WAYFARER AI — C++ Object-Oriented Programming (OOP) Architecture Showcase

This directory provides a standalone, compilable **ISO C++14** object-oriented model of **WAYFARER AI**'s production engines and safety guarantees. It runs independently from the Node.js/React web stack so that the live application remains completely undisturbed while clearly showcasing all OOP pillars for academic review.

## Directory Structure

```text
cpp_oop/
├── include/
│   ├── Exceptions.hpp         # Custom Exception Hierarchy (Safety, IDOR, Domain errors)
│   ├── GeoTypes.hpp           # Encapsulated value types, invariants, operator<<, templates
│   ├── TravelerProfile.hpp    # Multilevel & hierarchical inheritance + pure virtual interfaces
│   ├── RouteAndSegment.hpp    # Composition, aggregation, const/operator overloading (<, >)
│   ├── DomainEvents.hpp       # Polymorphic events + TrustShield EvidenceFusionPipeline
│   ├── JourneyAndAudit.hpp    # Aggregate root, friend simulation access, +=, AuditRepository<T>
│   └── Engines.hpp            # Strategy pattern, ScoringEngine, ReroutingEngine, DigitalTwinSimulator
└── src/
    ├── DomainImplementations.cpp  # Out-of-line method definitions
    └── main.cpp                   # End-to-end OOP scenarios & assertions
```

## OOP Concepts & Project Mapping

| OOP Concept | C++ Implementation in `cpp_oop/` | Corresponding Production JS Module |
|---|---|---|
| **Encapsulation & Invariants** | `GeoCoordinate` validates `[-90,90]` / `[-180,180]`; `FiveFactorWeights` auto-normalizes sum to `1.0`; `RouteCandidate` clamps factor scores to `[0, 100]` | `scoringEngine.js`, `routingService.js` |
| **Abstraction & Interfaces** | Pure virtual abstract classes `DomainEntity`, `TravelerProfile`, `DomainEvent`, `IScoringStrategy` | `Traveler` & `Event` domain contracts |
| **Inheritance (Multilevel & Hierarchical)** | `DomainEntity` → `TravelerProfile` → `WheelchairTraveler`, `ElderlyTraveler`, `StandardTraveler`, `VisuallyImpairedTraveler`; `DomainEvent` → `AccessibilityDegradationEvent`, `WeatherHazardEvent` | `User.js`, `eventEngine.js`, `weatherImpactEngine.js` |
| **Runtime Polymorphism (Virtual Dispatch)** | Heterogeneous `std::vector<std::shared_ptr<TravelerProfile>>` calling overridden `deriveWeights()`, `getHardConstraints()`, `weatherRiskMultiplier()`; `event.applyImpact(...)` | `deriveTravelerWeights()`, `applyJourneyEvent()` |
| **Compile-Time Polymorphism (Operator & Function Overloading)** | `RouteCandidate::operator>` / `<` for `std::sort`; `Journey::operator+=` for decision history; `GeoCoordinate::operator==`; `operator<<` stream printers; `const` vs non-`const` `findRouteById` | `rankSegmentRoutes()`, `decisionHistoryService.js` |
| **Composition & Aggregation** | `Journey` composes `JourneySegment`s, `DecisionRecord`s, and `JourneyHealth`, and aggregates `std::shared_ptr<TravelerProfile>` | `Journey.js`, `journeyHealthEngine.js` |
| **Design Pattern (Strategy)** | `ScoringEngine` delegates scoring to injected `std::unique_ptr<IScoringStrategy>` (`DeterministicFiveFactorScoring`) | `calculateRouteScore()` |
| **Friend Class Isolation** | `DigitalTwinSimulator` declared `friend class` of `Journey` to deep-clone baseline snapshots into strict What-If isolation | `digitalTwinEngine.js` |
| **Templates & STL Containers** | Generic `AuditRepository<T>` template with IDOR enforcement; `clampValue<T>`; `std::map`, `std::unordered_set`, `std::vector` | `decisionHistoryService.js` |
| **Custom Exception Hierarchy** | `WayfarerException` → `ConstraintViolationException`, `UnauthorizedAccessException`, `InvalidDomainException` | `reroutingEngine.js`, `server.js` |
| **Static Members** | `ScoringEngine::totalEvaluationsPerformed_` tracks evaluations across instances | Engine telemetry |

## Build & Run

Requires any standard C++14 compiler (`g++`, `clang++`, or MSVC).

### Windows (MinGW `g++` / PowerShell)
```powershell
New-Item -ItemType Directory -Force -Path cpp_oop/build | Out-Null
g++ -std=c++14 -Wall -Wextra -pedantic -Icpp_oop/include cpp_oop/src/DomainImplementations.cpp cpp_oop/src/main.cpp -o cpp_oop/build/wayfarer_oop.exe
.\cpp_oop\build\wayfarer_oop.exe
```

### Linux / macOS (`g++` or `clang++`)
```bash
mkdir -p cpp_oop/build
g++ -std=c++14 -Wall -Wextra -pedantic -Icpp_oop/include cpp_oop/src/DomainImplementations.cpp cpp_oop/src/main.cpp -o cpp_oop/build/wayfarer_oop
./cpp_oop/build/wayfarer_oop
```
