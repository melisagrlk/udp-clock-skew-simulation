
# Clock Skew Estimation Using OLS Regression

## 1. Objective

The objective of Day 11 is to estimate the clock skew
of four virtual devices using Ordinary Least Squares
(OLS) regression and evaluate the effectiveness of
minimum-offset filtering under different simulated
jitter conditions.

## 2. Implementation Files

- `include/ols_regression.hpp`
- `src/ols_regression.cpp`
- `src/clock_skew_analysis.cpp`
- `tests/test_ols_regression.cpp`
- `tests/test_skew_validation.cpp`

## 3. Input Datasets

The estimation program uses the normalized and filtered
CSV datasets generated during Day 10.

- Number of experiments: 7
- Devices per experiment: 4
- Normalized measurements: 16,800
- Filtered measurements: 168
- Filtering window: 10 seconds
- Raw samples per device: 600
- Filtered samples per device: 6

## 4. Regression Model

The independent variable is the receiver elapsed time
in nanoseconds.

The dependent variable is the relative timestamp
offset in nanoseconds.

The regression model is:

    y = a + b*x

where:

- x: Receiver elapsed time
- y: Relative timestamp offset
- a: Regression intercept
- b: Regression slope

The slope is converted into a clock skew estimate:

    estimated_skew_ppm = -b * 1000000

The negative sign follows the receiver-minus-sender
timestamp difference convention.

The implementation uses centered sums and long double
arithmetic to improve numerical precision.

The intercept is estimated rather than forced to zero.

## 5. Configured Device Clock Skews

| Device | Configured Skew (ppm) |
|--------|----------------------:|
| 1      | +25                   |
| 2      | -15                   |
| 3      | +50                   |
| 4      | -40                   |

Configured skew values are used only for evaluation.
They are not used as regression input features.

Device IDs are used to group measurements and associate
estimated values with evaluation labels.

## 6. Evaluation Metrics

The regression implementation calculates:

- Regression slope
- Regression intercept
- Estimated clock skew in ppm
- Coefficient of determination (R-squared)
- Residual RMSE in nanoseconds
- Residual MAE in nanoseconds
- Sample count
- Measurement duration

The analysis program additionally calculates:

- Signed estimation error in ppm
- Absolute estimation error in ppm
- Relative estimation error in percent
- Error reduction after filtering
- Estimation MAE in ppm
- Estimation RMSE in ppm

Regression residual errors and clock skew estimation
errors represent different quantities and units.

## 7. Experimental Results

| Experiment | Raw MAE (ppm) | Filtered MAE (ppm) |
|------------|--------------:|-------------------:|
| J0         | 0.368865493   | 0.411094261        |
| J1         | 2.194475556   | 1.031434906        |
| J2         | 0.666483224   | 1.193693541        |
| J3         | 1.820047978   | 1.475752030        |
| J4         | 3.092542971   | 1.061169767        |
| J5         | 6.874376058   | 3.493950737        |
| J6         | 5.125983347   | 9.866431625        |

### Overall Results

- Raw estimations: 28
- Filtered estimations: 28
- Total estimations: 56
- Overall raw MAE: 2.87754 ppm
- Overall filtered MAE: 2.64765 ppm
- Overall MAE reduction: approximately 7.99%
- Improved device-experiment pairs: 16
- Worsened device-experiment pairs: 12
- Unchanged device-experiment pairs: 0

Filtering reduced the overall mean absolute estimation
error across the evaluated datasets.

The strongest consistent improvement across all four
devices was observed in experiment J4.

However, filtering did not improve every experiment.
In particular, J2 and J6 produced higher estimation
errors after filtering.

## 8. Output Files

- `results/day11/skew_estimates.csv`
- `results/day11/raw_vs_filtered.csv`
- `results/day11/estimation_summary.csv`

The output files contain 56 estimation records,
28 comparison records and 7 experiment summaries.

## 9. Compilation

    g++ -std=c++17 -Wall -Wextra -Wpedantic \
    -Iinclude \
    src/ols_regression.cpp \
    src/clock_skew_analysis.cpp \
    -o build/clock_skew_analysis

## 10. Execution

    ./build/clock_skew_analysis data/day10 results/day11

## 11. Unit Testing

    g++ -std=c++17 -Wall -Wextra -Wpedantic \
    -Iinclude \
    src/ols_regression.cpp \
    tests/test_ols_regression.cpp \
    -o build/test_ols_regression

    ./build/test_ols_regression

Results:

- Total tests: 30
- Passed: 30
- Failed: 0
- Overall result: PASS

## 12. Independent Result Validation

    g++ -std=c++17 -Wall -Wextra -Wpedantic \
    tests/test_skew_validation.cpp \
    -o build/test_skew_validation

    ./build/test_skew_validation data/day10 results/day11

The validation program independently recalculates
regression coefficients using the normal equations.

It does not depend on the OLS regression implementation.

Results:

- Validation checks: 12/12 PASS
- Verified estimations: 56
- Verified comparisons: 28
- Verified experiment summaries: 7

## 13. Reproducibility

    mkdir -p build/day11_reproducibility

    ./build/clock_skew_analysis \
    data/day10 build/day11_reproducibility

    diff -qr results/day11 build/day11_reproducibility

The regenerated CSV files were identical to the
original output files.

Reproducibility comparison exit code: 0.

## 14. Limitations

- All devices are simulated virtual clocks running
  on a single physical computer.
- Each jitter condition currently contains one
  experimental run.
- Minimum-offset filtering does not guarantee
  improved clock skew estimation.
- Filtering reduces each device dataset from
  600 measurements to 6 selected measurements.
- Receiver elapsed timestamps are affected by
  communication and scheduling delays.
- A high R-squared value does not necessarily
  indicate an accurate clock skew estimate.
- The batch analysis and validation programs are
  currently specific to the Day 10 datasets.
- Reproducibility testing confirms deterministic
  analysis of existing datasets, not repeatability
  across new measurement sessions.
- The results do not establish physical hardware
  identification performance.

## 15. Next Step

Day 12 will implement clock-skew-based device
classification using nearest-neighbor matching
and a configurable acceptance tolerance.
