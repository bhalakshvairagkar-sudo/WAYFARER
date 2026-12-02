#ifndef WAYFARER_EXCEPTIONS_HPP
#define WAYFARER_EXCEPTIONS_HPP

#include <stdexcept>
#include <string>

namespace wayfarer {

/**
 * @brief Base exception class for all WAYFARER domain errors.
 * Demonstrates: Inheritance from std::runtime_error & Exception Hierarchy.
 */
class WayfarerException : public std::runtime_error {
private:
    std::string errorCode_;

public:
    WayfarerException(const std::string& message, const std::string& code = "WAYFARER_ERROR")
        : std::runtime_error(message), errorCode_(code) {}

    virtual ~WayfarerException() noexcept = default;

    const std::string& getErrorCode() const noexcept {
        return errorCode_;
    }
};

/**
 * @brief Thrown when no candidate route satisfies mandatory accessibility constraints.
 * Mirrors WAYFARER Phase 5 & Phase 7 safety policy: never silently relax constraints.
 */
class ConstraintViolationException : public WayfarerException {
private:
    std::string segmentId_;

public:
    ConstraintViolationException(const std::string& segmentId, const std::string& message)
        : WayfarerException(message, "NO_SAFE_ALTERNATIVE"), segmentId_(segmentId) {}

    const std::string& getSegmentId() const noexcept {
        return segmentId_;
    }
};

/**
 * @brief Thrown on unauthorized cross-user access attempts (IDOR Prevention - Phase 10).
 */
class UnauthorizedAccessException : public WayfarerException {
private:
    std::string actorId_;
    std::string resourceId_;

public:
    UnauthorizedAccessException(const std::string& actorId,
                                const std::string& resourceId,
                                const std::string& message = "Access denied: unauthorized resource access")
        : WayfarerException(message, "UNAUTHORIZED_JOURNEY_ACCESS"),
          actorId_(actorId),
          resourceId_(resourceId) {}

    const std::string& getActorId() const noexcept { return actorId_; }
    const std::string& getResourceId() const noexcept { return resourceId_; }
};

/**
 * @brief Thrown when invalid geospatial coordinates, duplicate keys, or unsupported
 *        What-If simulation scenarios are encountered (Phase 2 & Phase 9).
 */
class InvalidDomainException : public WayfarerException {
public:
    explicit InvalidDomainException(const std::string& message,
                                    const std::string& code = "INVALID_DOMAIN_INPUT")
        : WayfarerException(message, code) {}
};

} // namespace wayfarer

#endif // WAYFARER_EXCEPTIONS_HPP
