
# Minimum Offset Filtering

## 1. Objective

Reduce the influence of variable communication delays
before clock skew estimation.

## 2. Implementation

The filtering module consists of:

- include/minimum_offset_filter.hpp
- src/minimum_offset_filter.cpp
- src/filter_analysis.cpp
- tests/test_minimum_offset_filter.cpp
- tests/test_filter_validation.cpp

## 3. Normalization

Measurements are grouped by device ID and sorted
by sequence number.

The first measurement of each device is used
as its independent reference.

x_i = r_i - r_1

y_i = (r_i - r_1) - (s_i - s_1)

Where:

- r_i: receiver timestamp
- s_i: sender timestamp
- x_i: elapsed receiver time
- y_i: relative offset

All timestamp calculations use nanoseconds.

## 4. Minimum Offset Filter

The default window duration is 10 seconds.

Each measurement is assigned to a window using:

window_index = elapsed_time_ns / window_size_ns

The measurement with the minimum relative offset
is selected from each non-empty window.

Equal minimum values are resolved using the
earliest elapsed timestamp, followed by the
lowest sequence number.

The selected measurement retains its actual
elapsed timestamp for subsequent regression.

## 5. Experimental Results

Seven Day 09 jitter datasets were processed.

| Experiment | Raw | Filtered | Reduction |
|---|---:|---:|---:|
| J0_disabled | 2400 | 24 | 99% |
| J1_constant_5ms | 2400 | 24 | 99% |
| J2_uniform_0_5ms | 2400 | 24 | 99% |
| J3_uniform_2ms | 2400 | 24 | 99% |
| J4_uniform_5ms | 2400 | 24 | 99% |
| J5_uniform_10ms | 2400 | 24 | 99% |
| J6_normal | 2400 | 24 | 99% |
| Total | 16800 | 168 | 99% |

Each device contributes 600 normalized measurements
and six filtered measurements per experiment.

## 6. Output Files

Each experiment directory under data/day10 contains:

- normalized.csv
- filtered.csv

The experiment summary is stored in:

results/day10/filter_summary.csv

## 7. Validation

- Minimum offset filter unit tests: 26/26 PASS
- Independent filtering validation: 7/7 PASS
- Verified minimum measurements: 168/168
- Covered raw measurements: 16800/16800
- Data reproducibility: PASS
- Summary reproducibility: PASS

The independent validator verifies minimum selection,
window boundaries, sample counts and selected
measurement metadata.

## 8. Reproduction

Compile:

    g++ -std=c++17 -Wall -Wextra -Wpedantic \
    -Iinclude src/minimum_offset_filter.cpp \
    src/filter_analysis.cpp \
    -o build/filter_analysis

Run:

    ./build/filter_analysis \
    data/day09/experiments \
    data/day10 \
    results/day10/filter_summary.csv \
    10

## 9. Limitations

- The batch analysis targets the seven existing
  experiments with complete, ordered packet sequences.
- Minimum offset filtering does not eliminate
  all communication delay variation.
- A 99% reduction in measurement count does not
  imply a 99% reduction in estimation error.
- Independent validation checks filtering against
  normalized data rather than recomputing normalization
  from the original receiver CSV.
- Clock skew estimation accuracy will be evaluated
  in Day 11.

## 10. Next Stage

Ordinary Least Squares regression will be applied
to the normalized and filtered measurements.

Estimated clock skew values will be compared
against the configured virtual clock skew values.
