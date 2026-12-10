
#ifndef DEVICE_CLASSIFIER_HPP
#define DEVICE_CLASSIFIER_HPP

#include <cstdint>
#include <vector>

namespace clockskew {

struct DeviceProfile {
    std::uint32_t device_id;
    double reference_skew_ppm;
};

enum class ClassificationStatus {
    MATCHED,
    UNKNOWN,
    AMBIGUOUS
};

struct ClassificationResult {
    double estimated_skew_ppm;

    std::uint32_t nearest_device_id;
    std::uint32_t predicted_device_id;

    double reference_skew_ppm;
    double distance_ppm;
    double tolerance_ppm;

    ClassificationStatus status;
};

class DeviceClassifier {
public:

    explicit DeviceClassifier(
        const std::vector<DeviceProfile>& profiles,
        double tolerance_ppm = 5.0
    );

    ClassificationResult classify(
        double estimated_skew_ppm
    ) const;

    void set_tolerance_ppm(
        double tolerance_ppm
    );

    double get_tolerance_ppm() const;

    const std::vector<DeviceProfile>&
    get_profiles() const;

private:

    std::vector<DeviceProfile> profiles_;

    double tolerance_ppm_;

    void validate_profiles() const;

    static void validate_tolerance(
        double tolerance_ppm
    );
};

} // namespace clockskew

#endif
