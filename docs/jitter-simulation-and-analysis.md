# Jitter Simulation and Experimental Analysis (Day 9)

## 1. Purpose and scope

This milestone introduces controlled application-level delay into the existing C++17 UDP loopback simulation. It evaluates the delay generator, actual waiting behavior and timestamp measurement variability before clock-skew filtering and estimation. It does not emulate a physical network or establish hardware fingerprint uniqueness.

## 2. Latency and jitter fundamentals

Latency is elapsed communication time; jitter describes its variation. Processing, queuing, transmission and propagation can contribute to latency. Loopback avoids external links but still involves operating-system scheduling and socket processing. A constant delay is not itself jitter. Standard deviation describes dispersion; it is not identical to a consecutive-packet jitter metric.

## 3. Natural and artificial jitter

Natural timing variation remains even with the artificial delay disabled. Day 5's ten independent baseline measurements had a mean of 218.9237 us and sample standard deviation of 39.503002 us. These are not consecutive delay samples or universal bounds. Day 9 adds a configurable wait after sender timestamp capture and before serialization and sendto().

## 4. Mathematical model

```text
s_i = t0 + beta + (1 + epsilon)(t_i - t0)
r_i = t_i + a_i + d_i
D_i = r_i - s_i = -beta - epsilon(t_i - t0) + a_i + d_i
```

Here epsilon = skew_ppm / 1000000, beta is the configured offset, a_i is realized artificial waiting time and d_i includes remaining application and communication timing. The ideal slope of receiver-minus-sender difference against reference elapsed time is negative for positive sender skew. Negative D_i does not mean negative physical latency.

## 5. Distribution modes

| Mode | Requested delay |
|---|---|
| disabled | Zero |
| constant | Fixed configured value |
| uniform | Discrete uniform integer nanoseconds from zero through the configured maximum |
| normal | Normal sample clamped to [0, maximum], then rounded to integer nanoseconds |

For discrete uniform integers 0 through M, mean = M/2 and variance = M(M+2)/12 in ns squared. The continuous approximation is used in the comparison table. For the symmetric clamped normal experiment, mean = 5 ms and standard deviation = 1.977432662 ms, ignoring nanosecond rounding. With a = 2.5, standard normal density phi and upper tail Q, variance = 4[1 - 2a phi(a) + 2(a² - 1)Q(a)] ms². Clamping creates probability mass at the boundaries; this is not an unbounded normal distribution.

## 6. Random seed and reproducibility

Each sender owns an mt19937 engine. Seeds are 42 + device_id, giving 43–46. Reset reseeds the engine and resets distribution state, including cached normal samples. Identical seeds and configurations reproduce requested values in the same implementation, not actual waits or receiver timestamps. Uniform experiments reuse seeds to enable controlled comparisons; they are not independent repetitions.

## 7. Implementation architecture

- `include/jitter_simulator.hpp`: JitterMode, JitterConfig and JitterSimulator interface.
- `src/jitter_simulator.cpp`: configuration validation, generation, reset and accessors.
- `src/udp_sender.cpp`: optional jitter CLI, timestamp generation, waiting and sender CSV logging.
- `src/udp_receiver.cpp`: existing timestamp and CSV measurement pipeline, unchanged in Day 9.
- `src/jitter_analysis.cpp`: strict experiment-specific CSV matching and descriptive statistics.
- `scripts/run_jitter_experiments.sh`: one-experiment orchestration and validation.

The generator supports disabled, constant, uniform and normal modes. It rejects invalid modes, excessive configured delays and invalid normal parameters. The configured maximum is capped at 1 second; the sender additionally requires the configured delay to be less than its packet interval. Actual waits can exceed the requested bound.

## 8. Sender integration and wait measurement

The sender uses an absolute steady-clock transmission schedule. Each iteration captures the virtual timestamp, generates a requested delay, measures sleep_for() for positive delays, serializes the unchanged 20-byte probe and calls sendto(). Zero requested delay skips the wait and records zero actual delay. Wait error = actual delay - requested delay. The timestamp represents logical probe generation, not the exact sendto instant. Waiting and logging can influence subsequent scheduling.

## 9. Sender CSV logging

```csv
device_id,sequence_number,sender_timestamp_ns,requested_delay_ns,actual_delay_ns,wait_error_ns,send_success
```

The optional sender CSV records each send attempt. A success flag indicates successful local sendto(), not confirmed delivery. The file is opened once in truncate mode and explicitly closed. Use fresh paths. The receiver retains its eight-column CSV format; invalid packets are excluded and valid anomalies are retained by the receiver.

## 10. Experimental configuration

Four devices use skews +25, -15, +50 and -40 ppm respectively, zero offsets, 600 packets each and 100 ms intervals. Nominal first-to-last scheduled duration is 59.9 s. Each experiment contains 2400 packets.

| Experiment | Mode | Maximum or fixed delay (ms) | Normal mean / stddev (ms) |
|---|---|---:|---|
| J0_disabled | disabled | 0 | — |
| J1_constant_5ms | constant | 5 | — |
| J2_uniform_0_5ms | uniform | 0.5 | — |
| J3_uniform_2ms | uniform | 2 | — |
| J4_uniform_5ms | uniform | 5 | — |
| J5_uniform_10ms | uniform | 10 | — |
| J6_normal | normal | 10 | 5 / 2 |

Each folder contains configuration.csv, receiver.csv, four sender CSVs, receiver.log and four sender logs. The seven folders contain 42 CSVs and 35 logs (6.6 MB reported locally). All 16800 send attempts succeeded and all 16800 unique packets were received, with no observed invalid packets, duplicates, reordering, gaps or missing sequences. This is not a general UDP reliability guarantee.

## 11. Matching and statistical analysis

Within each experiment the key is (device_id, sequence_number, sender_timestamp_ns). Matching is independent of row order between sender and receiver files. The analyzer requires the exact seven configurations, four device IDs, 600 sender records per device, 2400 receiver records, valid delay bounds, successful sends, consistent signed differences, 20-byte payloads, IN_ORDER status, sequential receiver indices and complete unique matches. It is intentionally specialized to these datasets, not a general parser for arbitrary experiments.

Statistics are computed per device and pooled per experiment for requested delay, actual delay, wait error and receiver difference. Each group includes count, minimum, maximum, mean, median, sample variance (N-1 denominator), standard deviation, range and nearest-rank P95 (ceil(0.95N)). Units are ms and ms². Device IDs and configured skew are ground truth, not future classifier features.

## 12. Experimental results

| Experiment | Requested mean | Requested SD | Actual mean | Actual SD | Wait error mean | Receiver difference SD |
|---|---:|---:|---:|---:|---:|---:|
| J0 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 1.158296 |
| J1 | 5.000000 | 0.000000 | 5.351931 | 0.229961 | 0.351931 | 1.288214 |
| J2 | 0.249510 | 0.144555 | 0.493395 | 0.247206 | 0.243885 | 1.244458 |
| J3 | 0.997951 | 0.578197 | 1.270665 | 0.618295 | 0.272715 | 1.337029 |
| J4 | 2.494970 | 1.445510 | 2.806061 | 1.485402 | 0.311091 | 1.896360 |
| J5 | 4.994639 | 2.892646 | 5.317852 | 2.910138 | 0.323213 | 3.105068 |
| J6 | 5.039741 | 1.940890 | 5.350502 | 1.963427 | 0.310761 | 2.339316 |

All values are in milliseconds. J1 requested delay is constant but actual delay varies, consistent with scheduling overhead. Its maximum actual wait is 7.572443 ms. J6 has the largest observed wait error, 3.250227 ms. J5 has the largest pooled receiver difference SD. J0 still has nonzero receiver difference SD because the pooled data include different clock rates and natural timing variation. Device 3 has the lowest and Device 4 the highest mean receiver difference in each experiment; this does not establish classification accuracy.

## 13. Theoretical comparison

| Experiment | Theoretical mean (ms) | Theoretical SD (ms) | Mean relative error (%) | SD relative error (%) |
|---|---:|---:|---:|---:|
| J0 | 0 | 0 | NA | NA |
| J1 | 5 | 0 | 0 | NA |
| J2 | 0.25 | 0.144338 | 0.1959 | 0.1508 |
| J3 | 1 | 0.577350 | 0.2049 | 0.1467 |
| J4 | 2.5 | 1.443376 | 0.2012 | 0.1479 |
| J5 | 5 | 2.886751 | 0.1072 | 0.2042 |
| J6 | 5 | 1.977433 | 0.7948 | 1.8480 |

Relative error is absolute measured-minus-theoretical difference divided by absolute theoretical value, multiplied by 100. Zero reference values have undefined relative error (NA); absolute errors for these constant cases are zero. All defined errors are below 2%. Agreement of two moments supports the generator implementation but is not a full distribution goodness-of-fit test.

## 14. Tests

35 jitter unit tests passed, including disabled and constant modes, bounds, uniform moments, normal clamping, seed reproducibility, reset, configuration access and invalid configurations. Four-mode live integration and four-device integration passed. Backward-compatible CLI, invalid packet rejection and timeout behavior were checked. Eight analyzer tests passed:

| Test | Expected and observed |
|---|---|
| T1 valid dataset | Exit 0; 16800 matches |
| T2 incorrect wait error | Exit 1 |
| T3 incorrect receiver difference | Exit 1 |
| T4 missing sender record | Exit 1 |
| T5 duplicate sender record | Exit 1 |
| T6 matching error | Exit 1 |
| T7 invalid jitter range | Exit 1 |
| T8 constant statistics | Expected values |

Negative tests modified copies under build/, not original measurements. The three generated analysis CSVs matched the earlier outputs byte-for-byte. T8 checks constant cases; it is not an independent verification of all variable-distribution statistics. Final Day 9 regression and Git synchronization are pending at this documentation revision.

## 15. Reproduction

From the repository root:

```bash
mkdir -p build
g++ -std=c++17 -Wall -Wextra -Wpedantic -pthread -Iinclude src/udp_sender.cpp src/serialization.cpp src/timestamp.cpp src/virtual_clock.cpp src/jitter_simulator.cpp -o build/udp_sender
g++ -std=c++17 -Wall -Wextra -Wpedantic -Iinclude src/udp_receiver.cpp src/serialization.cpp src/timestamp.cpp src/csv_logger.cpp -o build/udp_receiver
g++ -std=c++17 -Wall -Wextra -Wpedantic tests/test_csv_validation.cpp -o build/test_csv_validation
g++ -std=c++17 -Wall -Wextra -Wpedantic -Iinclude src/jitter_simulator.cpp tests/test_jitter_simulator.cpp -o build/test_jitter_simulator
g++ -std=c++17 -Wall -Wextra -Wpedantic src/jitter_analysis.cpp -o build/jitter_analysis
./build/test_jitter_simulator
./build/jitter_analysis data/day09/experiments build/analysis_reproduction
```

Sender CLI:

```text
./build/udp_sender [device_id skew_ppm offset_ns packet_count interval_ms [jitter_mode delay_ns mean_ns stddev_ns seed [delay_csv_path]]]
```

To generate a new experiment, use `bash scripts/run_jitter_experiments.sh J0` (or J1 through J6) only when its target folder does not exist. The script refuses existing experiment folders to preserve raw measurements. Archive existing data before rerunning. Start no other receiver on port 9000 during the run. Analyze existing data without rerunning experiments using the command above.

## 16. Result files

- [Raw experiment data](../data/day09/experiments/)
- [Pooled statistics](../results/day09_jitter_summary.csv)
- [Per-device statistics](../results/day09_device_statistics.csv)
- [Matching validation](../results/day09_matching_validation.csv)
- [Theoretical comparison](../results/day09_theoretical_comparison.csv)
- [Analyzer tests](../results/day09_analysis_tests.csv)

## 17. Limitations and next steps

Only one primary run per jitter condition has been performed. Reused seeds and common host scheduling limit independence. Actual waits are not exact requested delays. The simulation does not model physical link propagation, real network congestion or independent hardware oscillators. Pooled receiver differences combine clock and delay effects. The analyzer assumes complete, in-order datasets; future loss experiments may require a generalized analyzer. CSV output files can be overwritten and multiple output writes are not transactional. No clock-skew estimation or classification has yet been performed. The next milestone is per-device normalization and window-minimum filtering, followed by OLS estimation and classification.
