
#include "device_classifier.hpp"

#include <iostream>
#include <vector>
#include <cmath>
#include <limits>
#include <stdexcept>
#include <functional>
#include <string>

using namespace clockskew;

int passed = 0;
int failed = 0;

void check(
    const std::string& name,
    bool condition
)
{
    if (condition) {
        std::cout << "[PASS] " << name << '\n';
        ++passed;
    } else {
        std::cout << "[FAIL] " << name << '\n';
        ++failed;
    }
}

bool near(double a, double b)
{
    return std::abs(a - b) <= 1e-6;
}

bool rejects(const std::function<void()>& action)
{
    try {
        action();
    } catch (const std::invalid_argument&) {
        return true;
    }

    return false;
}

bool matched(
    const ClassificationResult& result,
    std::uint32_t expected_id
)
{
    return result.status ==
               ClassificationStatus::MATCHED &&
           result.predicted_device_id == expected_id;
}

int main()
{
    std::cout << "Device Classification Unit Tests\n";
    std::cout << "================================\n\n";

    const std::vector<DeviceProfile> profiles = {
        {1, 25.0},
        {2, -15.0},
        {3, 50.0},
        {4, -40.0}
    };

    DeviceClassifier classifier(profiles);

    // T1-T4: Exact profile matches.

    check("T1: Exact Device 1 match",
          matched(classifier.classify(25.0), 1));

    check("T2: Exact Device 2 match",
          matched(classifier.classify(-15.0), 2));

    check("T3: Exact Device 3 match",
          matched(classifier.classify(50.0), 3));

    check("T4: Exact Device 4 match",
          matched(classifier.classify(-40.0), 4));

    // T5-T8: Noisy estimates.

    check("T5: Noisy Device 1 estimate",
          matched(classifier.classify(27.2), 1));

    check("T6: Noisy Device 2 estimate",
          matched(classifier.classify(-17.5), 2));

    check("T7: Noisy Device 3 estimate",
          matched(classifier.classify(46.0), 3));

    check("T8: Noisy Device 4 estimate",
          matched(classifier.classify(-43.0), 4));

    // T9-T12: Result fields.

    const auto result = classifier.classify(27.2);

    check("T9: Distance calculation",
          near(result.distance_ppm, 2.2));

    check("T10: Reference skew",
          near(result.reference_skew_ppm, 25.0));

    check("T11: Estimated skew preservation",
          near(result.estimated_skew_ppm, 27.2));

    check("T12: Nearest device ID",
          result.nearest_device_id == 1);

    // T13-T16: Acceptance tolerance.

    check("T13: Default tolerance",
          near(classifier.get_tolerance_ppm(), 5.0));

    check("T14: Upper tolerance boundary",
          matched(classifier.classify(30.0), 1));

    check("T15: Lower tolerance boundary",
          matched(classifier.classify(20.0), 1));

    const auto outside = classifier.classify(30.01);

    check("T16: Outside tolerance",
          outside.status == ClassificationStatus::UNKNOWN &&
          outside.predicted_device_id == 0);

    // T17-T20: Unknown and ambiguous results.

    const auto unknown = classifier.classify(100.0);

    check("T17: Unknown device estimate",
          unknown.status == ClassificationStatus::UNKNOWN &&
          unknown.predicted_device_id == 0);

    check("T18: Nearest profile retained on rejection",
          unknown.nearest_device_id == 3 &&
          near(unknown.distance_ppm, 50.0));

    DeviceClassifier wide_classifier(profiles, 20.0);

    const auto ambiguous =
        wide_classifier.classify(37.5);

    check("T19: Equidistant profiles",
          ambiguous.status ==
              ClassificationStatus::AMBIGUOUS &&
          ambiguous.predicted_device_id == 0);

    check("T20: Equidistant but outside tolerance",
          classifier.classify(37.5).status ==
              ClassificationStatus::UNKNOWN);

    // T21-T24: Tolerance modification.

    classifier.set_tolerance_ppm(10.0);

    check("T21: Tolerance update",
          near(classifier.get_tolerance_ppm(), 10.0));

    check("T22: Acceptance after tolerance update",
          matched(classifier.classify(32.0), 1));

    classifier.set_tolerance_ppm(0.0);

    check("T23: Zero tolerance exact match",
          matched(classifier.classify(25.0), 1));

    check("T24: Zero tolerance noisy estimate",
          classifier.classify(25.01).status ==
              ClassificationStatus::UNKNOWN);

    // T25-T32: Invalid input validation.

    check("T25: Empty profile list rejected",
          rejects([] {
              DeviceClassifier invalid(
                  std::vector<DeviceProfile>{}
              );
          }));

    check("T26: Zero device ID rejected",
          rejects([] {
              DeviceClassifier invalid({{0, 25.0}});
          }));

    check("T27: Duplicate device ID rejected",
          rejects([] {
              DeviceClassifier invalid({
                  {1, 25.0},
                  {1, 50.0}
              });
          }));

    check("T28: Non-finite reference skew rejected",
          rejects([] {
              DeviceClassifier invalid({
                  {1, std::numeric_limits<double>::infinity()}
              });
          }));

    check("T29: Negative tolerance rejected",
          rejects([&] {
              DeviceClassifier invalid(profiles, -1.0);
          }));

    check("T30: Non-finite tolerance rejected",
          rejects([&] {
              DeviceClassifier invalid(
                  profiles,
                  std::numeric_limits<double>::infinity()
              );
          }));

    check("T31: NaN estimate rejected",
          rejects([&] {
              classifier.classify(
                  std::numeric_limits<double>::quiet_NaN()
              );
          }));

    check("T32: Infinite estimate rejected",
          rejects([&] {
              classifier.classify(
                  std::numeric_limits<double>::infinity()
              );
          }));

    // T33-T40: Additional edge cases.

    classifier.set_tolerance_ppm(5.0);

    check("T33: Invalid tolerance update rejected",
          rejects([&] {
              classifier.set_tolerance_ppm(-5.0);
          }));

    check("T34: Previous tolerance preserved",
          near(classifier.get_tolerance_ppm(), 5.0));

    check("T35: Profile count",
          classifier.get_profiles().size() == 4);

    DeviceClassifier single_classifier(
        {{1, 25.0}}, 5.0
    );

    check("T36: Single profile accepted",
          matched(single_classifier.classify(26.0), 1));

    check("T37: Single profile rejected",
          single_classifier.classify(40.0).status ==
              ClassificationStatus::UNKNOWN);

    DeviceClassifier equal_profiles({
        {1, 25.0},
        {2, 25.0}
    }, 5.0);

    check("T38: Identical reference skews",
          equal_profiles.classify(25.0).status ==
              ClassificationStatus::AMBIGUOUS);

    DeviceClassifier reversed_profiles({
        {4, -40.0},
        {3, 50.0},
        {2, -15.0},
        {1, 25.0}
    }, 5.0);

    check("T39: Profile order independence",
          matched(reversed_profiles.classify(27.2), 1));

    check("T40: Tolerance recorded in result",
          near(
              classifier.classify(25.0).tolerance_ppm,
              5.0
          ));

    std::cout << "\nTest Summary\n";
    std::cout << "============\n";
    std::cout << "Total tests: "
              << passed + failed << '\n';
    std::cout << "Passed: " << passed << '\n';
    std::cout << "Failed: " << failed << '\n';

    std::cout << "Overall result: "
              << (failed == 0 ? "PASS" : "FAIL")
              << '\n';

    return failed == 0 ? 0 : 1;
}
