
#include "device_classifier.hpp"

#include <cmath>
#include <limits>
#include <stdexcept>
#include <set>

namespace clockskew {

namespace {

constexpr double TIE_EPSILON = 1e-9;

}

DeviceClassifier::DeviceClassifier(
    const std::vector<DeviceProfile>& profiles,
    double tolerance_ppm
)
    : profiles_(profiles),
      tolerance_ppm_(tolerance_ppm)
{
    validate_profiles();
    validate_tolerance(tolerance_ppm_);
}

void DeviceClassifier::validate_profiles() const
{
    if (profiles_.empty()) {
        throw std::invalid_argument(
            "At least one device profile is required."
        );
    }

    std::set<std::uint32_t> device_ids;

    for (const auto& profile : profiles_) {

        if (profile.device_id == 0) {
            throw std::invalid_argument(
                "Device ID must be positive."
            );
        }

        if (!std::isfinite(
                profile.reference_skew_ppm)) {
            throw std::invalid_argument(
                "Reference skew must be finite."
            );
        }

        if (!device_ids.insert(
                profile.device_id).second) {
            throw std::invalid_argument(
                "Duplicate device ID."
            );
        }
    }
}

void DeviceClassifier::validate_tolerance(
    double tolerance_ppm
)
{
    if (!std::isfinite(tolerance_ppm) ||
        tolerance_ppm < 0.0) {

        throw std::invalid_argument(
            "Tolerance must be finite and non-negative."
        );
    }
}

ClassificationResult DeviceClassifier::classify(
    double estimated_skew_ppm
) const
{
    if (!std::isfinite(estimated_skew_ppm)) {
        throw std::invalid_argument(
            "Estimated skew must be finite."
        );
    }

    const DeviceProfile* nearest = nullptr;

    double minimum_distance =
        std::numeric_limits<double>::infinity();

    // Find the nearest reference profile.
    for (const auto& profile : profiles_) {

        const double distance = std::abs(
            estimated_skew_ppm -
            profile.reference_skew_ppm
        );

        if (!std::isfinite(distance)) {
            throw std::overflow_error(
                "Skew distance overflow."
            );
        }

        if (nearest == nullptr ||
            distance < minimum_distance ||
            (distance == minimum_distance &&
             profile.device_id < nearest->device_id)) {

            minimum_distance = distance;
            nearest = &profile;
        }
    }

    // Detect equally close profiles.
    std::size_t nearest_count = 0;

    for (const auto& profile : profiles_) {

        const double distance = std::abs(
            estimated_skew_ppm -
            profile.reference_skew_ppm
        );

        if (std::abs(
                distance - minimum_distance
            ) <= TIE_EPSILON &&
            distance <= tolerance_ppm_) {

            ++nearest_count;
        }
    }

    ClassificationResult result{};

    result.estimated_skew_ppm =
        estimated_skew_ppm;

    result.nearest_device_id =
        nearest->device_id;

    result.predicted_device_id = 0;

    result.reference_skew_ppm =
        nearest->reference_skew_ppm;

    result.distance_ppm =
        minimum_distance;

    result.tolerance_ppm =
        tolerance_ppm_;

    // Reject estimates outside the tolerance.
    if (minimum_distance > tolerance_ppm_) {

        result.status =
            ClassificationStatus::UNKNOWN;

        return result;
    }

    // Reject ambiguous matches.
    if (nearest_count > 1) {

        result.status =
            ClassificationStatus::AMBIGUOUS;

        return result;
    }

    // Accept the nearest device.
    result.predicted_device_id =
        nearest->device_id;

    result.status =
        ClassificationStatus::MATCHED;

    return result;
}

void DeviceClassifier::set_tolerance_ppm(
    double tolerance_ppm
)
{
    validate_tolerance(tolerance_ppm);

    tolerance_ppm_ = tolerance_ppm;
}

double DeviceClassifier::get_tolerance_ppm() const
{
    return tolerance_ppm_;
}

const std::vector<DeviceProfile>&
DeviceClassifier::get_profiles() const
{
    return profiles_;
}

} // namespace clockskew
