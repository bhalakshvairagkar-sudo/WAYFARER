#ifndef WAYFARER_TRAVELER_PROFILE_HPP
#define WAYFARER_TRAVELER_PROFILE_HPP

#include "GeoTypes.hpp"
#include <string>
#include <vector>

namespace wayfarer {

/**
 * @brief Encapsulates non-negotiable physical accessibility requirements (Phase 5).
 * Separated strictly from soft preferences/weights.
 */
struct HardAccessibilityConstraints {
    bool stairsAllowed = true;
    bool stepFreeRequired = false;
    bool elevatorRequired = false;
    bool rampRequired = false;
    double maxWalkDistanceKm = 5.0;

    std::vector<std::string> describeActiveConstraints() const {
        std::vector<std::string> active;
        if (!stairsAllowed) active.push_back("NO_STAIRS");
        if (stepFreeRequired) active.push_back("STEP_FREE_MANDATORY");
        if (elevatorRequired) active.push_back("ELEVATOR_MANDATORY");
        if (rampRequired) active.push_back("RAMP_MANDATORY");
        if (maxWalkDistanceKm < 5.0) active.push_back("MAX_WALK_CONSTRAINED");
        return active;
    }
};

/**
 * @brief Abstract Base Class representing any domain entity with a unique ID.
 * Demonstrates: Multilevel Inheritance Root & Abstraction.
 */
class DomainEntity {
protected:
    std::string id_;
    std::string name_;

public:
    DomainEntity(const std::string& id, const std::string& name)
        : id_(id), name_(name) {}

    virtual ~DomainEntity() = default;

    const std::string& getId() const noexcept { return id_; }
    const std::string& getName() const noexcept { return name_; }

    // Pure virtual identity contract
    virtual std::string getEntityType() const = 0;
};

/**
 * @brief Abstract Base Class representing a WAYFARER traveler profile.
 * Demonstrates: Abstraction, Pure Virtual Functions, Polymorphism, and Protected Inheritance.
 */
class TravelerProfile : public DomainEntity {
protected:
    std::string safetyPriority_;
    std::string crowdTolerance_;
    std::string budgetPriority_;
    bool preferShade_;

public:
    TravelerProfile(const std::string& id,
                    const std::string& name,
                    const std::string& safetyPriority = "high",
                    const std::string& crowdTolerance = "medium",
                    const std::string& budgetPriority = "medium",
                    bool preferShade = false)
        : DomainEntity(id, name),
          safetyPriority_(safetyPriority),
          crowdTolerance_(crowdTolerance),
          budgetPriority_(budgetPriority),
          preferShade_(preferShade) {}

    virtual ~TravelerProfile() = default;

    std::string getEntityType() const override { return "TravelerProfile"; }
    bool prefersShade() const noexcept { return preferShade_; }

    // Pure virtual methods overridden differently by each mobility archetype
    virtual std::string getMobilityType() const = 0;
    virtual HardAccessibilityConstraints getHardConstraints() const = 0;
    virtual FiveFactorWeights deriveWeights() const = 0;
    virtual double weatherRiskMultiplier() const = 0;

    virtual void printSummary(std::ostream& os) const {
        os << "[" << getMobilityType() << "] " << name_ << " (ID: " << id_ << ")";
    }
};

/**
 * @brief Standard able-bodied traveler profile.
 */
class StandardTraveler : public TravelerProfile {
public:
    StandardTraveler(const std::string& id,
                     const std::string& name,
                     const std::string& budgetPriority = "medium")
        : TravelerProfile(id, name, "medium", "medium", budgetPriority, false) {}

    std::string getMobilityType() const override { return "standard"; }

    HardAccessibilityConstraints getHardConstraints() const override {
        HardAccessibilityConstraints c;
        c.stairsAllowed = true;
        c.stepFreeRequired = false;
        c.elevatorRequired = false;
        c.maxWalkDistanceKm = 5.0;
        return c;
    }

    FiveFactorWeights deriveWeights() const override {
        double costW = (budgetPriority_ == "high") ? 0.30 : 0.15;
        double convW = (budgetPriority_ == "high") ? 0.25 : 0.30;
        return FiveFactorWeights(0.25, 0.10, 0.20, convW, costW);
    }

    double weatherRiskMultiplier() const override { return 1.0; }
};

/**
 * @brief Wheelchair traveler profile (e.g., Aditi scenario in WAYFARER).
 * Enforces zero stairs, mandatory step-free & elevator access, and high accessibility weight.
 */
class WheelchairTraveler : public TravelerProfile {
private:
    bool needsElevator_;
    bool rampsPreferred_;
    double maxWalkKm_;

public:
    WheelchairTraveler(const std::string& id,
                       const std::string& name,
                       bool needsElevator = true,
                       bool rampsPreferred = true,
                       double maxWalkKm = 0.8)
        : TravelerProfile(id, name, "high", "low", "medium", true),
          needsElevator_(needsElevator),
          rampsPreferred_(rampsPreferred),
          maxWalkKm_(maxWalkKm) {}

    std::string getMobilityType() const override { return "wheelchair"; }

    HardAccessibilityConstraints getHardConstraints() const override {
        HardAccessibilityConstraints c;
        c.stairsAllowed = false;
        c.stepFreeRequired = true;
        c.elevatorRequired = needsElevator_;
        c.rampRequired = rampsPreferred_;
        c.maxWalkDistanceKm = maxWalkKm_;
        return c;
    }

    // Mirrors canonical WAYFARER wheelchair weights: {0.25, 0.35, 0.15, 0.10, 0.15}
    FiveFactorWeights deriveWeights() const override {
        return FiveFactorWeights(0.25, 0.35, 0.15, 0.10, 0.15);
    }

    // Wheelchair travelers experience amplified hazard during surface waterlogging
    double weatherRiskMultiplier() const override { return 1.45; }
};

/**
 * @brief Elderly / Senior traveler profile prioritizing gentle gradients and safety.
 */
class ElderlyTraveler : public TravelerProfile {
private:
    bool avoidStairs_;

public:
    ElderlyTraveler(const std::string& id, const std::string& name, bool avoidStairs = true)
        : TravelerProfile(id, name, "high", "low", "medium", true),
          avoidStairs_(avoidStairs) {}

    std::string getMobilityType() const override { return "elderly"; }

    HardAccessibilityConstraints getHardConstraints() const override {
        HardAccessibilityConstraints c;
        c.stairsAllowed = !avoidStairs_;
        c.stepFreeRequired = avoidStairs_;
        c.elevatorRequired = false;
        c.maxWalkDistanceKm = 1.2;
        return c;
    }

    FiveFactorWeights deriveWeights() const override {
        return FiveFactorWeights(0.30, 0.30, 0.20, 0.10, 0.10);
    }

    double weatherRiskMultiplier() const override { return 1.30; }
};

/**
 * @brief Visually impaired traveler profile requiring tactile paving and clear corridors.
 */
class VisuallyImpairedTraveler : public TravelerProfile {
public:
    VisuallyImpairedTraveler(const std::string& id, const std::string& name)
        : TravelerProfile(id, name, "critical", "low", "medium", false) {}

    std::string getMobilityType() const override { return "visually_impaired"; }

    HardAccessibilityConstraints getHardConstraints() const override {
        HardAccessibilityConstraints c;
        c.stairsAllowed = false;
        c.stepFreeRequired = true;
        c.elevatorRequired = false;
        c.maxWalkDistanceKm = 1.5;
        return c;
    }

    FiveFactorWeights deriveWeights() const override {
        return FiveFactorWeights(0.35, 0.30, 0.20, 0.10, 0.05);
    }

    double weatherRiskMultiplier() const override { return 1.25; }
};

} // namespace wayfarer

#endif // WAYFARER_TRAVELER_PROFILE_HPP
