# Experimental Evaluation

## 1. Objective

The experimental evaluation investigates the effects of measurement duration, simulated jitter, minimum-offset filtering, and classification tolerance on clock-skew-based device identification.

## 2. Experimental Configuration

- Four virtual devices
- Configured clock skews: +25, -15, +50, and -40 ppm
- Initial clock offsets: 0 ns
- Packet transmission interval: 100 ms
- Minimum-offset filter window: 10 seconds
- Estimation method: Ordinary Least Squares
- Classification method: Nearest Neighbor
- Classification tolerances: 1, 2, 3, 5, 10, 15, and 20 ppm

## 3. Automated Experiment Pipeline

The experimental pipeline is implemented using:

- `scripts/run_experiments.sh`
- `src/experiment_analysis.cpp`
- `src/experiment_summary.cpp`

The pipeline automates packet transmission, reception, CSV logging, normalization, filtering, clock skew estimation, classification, and performance evaluation.

## 4. Measurement Duration Experiments

Five separate experiments were conducted using uniform application-level jitter between 0 and 5 ms.

| Duration (min) | Raw Samples | Filtered Samples | RAW MAE (ppm) | FILTERED MAE (ppm) |
|---:|---:|---:|---:|---:|
| 1 | 2400 | 24 | 2.195286 | 1.130958 |
| 2 | 4800 | 48 | 2.036421 | 0.919400 |
| 5 | 12000 | 120 | 0.165811 | 0.184579 |
| 10 | 24000 | 240 | 0.044459 | 0.033408 |
| 20 | 48000 | 480 | 0.058977 | 0.038674 |

Longer measurement durations generally reduced estimation errors. However, the improvement was not strictly monotonic.

## 5. Repeatability Experiments

Five repetitions were performed under each of three jitter conditions.

| Group | Jitter Condition | Repetitions |
|---|---|---:|
| R0 | Disabled | 5 |
| R1 | Uniform 0–5 ms | 5 |
| R2 | Uniform 0–10 ms | 5 |

Each repetition used four virtual devices and 600 packets per device.

Repeatability was evaluated using mean estimated skew, sample standard deviation, MAE, and RMSE.

## 6. Classification Performance

Classification accuracy at a tolerance of 5 ppm:

| Jitter Condition | RAW Accuracy | FILTERED Accuracy |
|---|---:|---:|
| Disabled | 100% | 100% |
| Uniform 0–5 ms | 85% | 100% |
| Uniform 0–10 ms | 65% | 80% |

Minimum-offset filtering improved classification accuracy by 15 percentage points under both uniform jitter conditions.

Across all repeatability experiments, classification accuracy increased from 83.33% to 93.33% at a tolerance of 5 ppm.

At a tolerance of 10 ppm, the filtered method correctly classified all 60 device observations.

## 7. Dataset Summary

| Metric | Count |
|---|---:|
| Completed experiments | 20 |
| Raw measurements | 127200 |
| Normalized measurements | 127200 |
| Filtered measurements | 1272 |
| Clock skew estimates | 160 |
| Classification evaluations | 1120 |

Minimum-offset filtering reduced the number of measurements by 99%.

## 8. Result Files

The aggregated experimental results are stored in:

- `results/day13/duration_summary.csv`
- `results/day13/repeatability_summary.csv`
- `results/day13/classification_summary.csv`
- `results/day13/tolerance_summary.csv`
- `results/day13/confusion_matrix.csv`

## 9. Validation and Reproducibility

All 20 receiver CSV files passed record validation.

A total of 112 classification summary rows passed arithmetic consistency checks.

The summary analysis was executed again using the same input datasets. All five generated result files were identical to the original outputs.

These checks validate CSV integrity, selected classification metrics, and deterministic summary generation. They do not constitute an independent mathematical verification of every regression result.

## 10. Limitations

- All experiments

## 11. Conclusion

The experimental results demonstrate that clock-skew-based
identification is feasible within the implemented simulation
environment.

Longer measurement durations generally improve estimation
accuracy, while minimum-offset filtering can reduce the effects
of simulated jitter and improve classification performance.

The results support further investigation using independent
physical devices and real network conditions.
