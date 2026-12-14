# Clock-Skew-Based Device Identification over UDP

## A Single-Computer Simulation Study

This academic project investigates clock-skew estimation and virtual device identification using UDP timestamp measurements. Independent sender processes simulate configurable clock rates on a single physical computer. The system collects timestamp measurements, introduces controlled application-level jitter, applies minimum-offset filtering, and estimates clock skew using Ordinary Least Squares (OLS) regression.

Clock-skew-based classification uses nearest-neighbor matching with configurable acceptance tolerance. Physical hardware fingerprint uniqueness is outside the scope of this simulation.

## Objectives

- Implement a lightweight binary UDP probe protocol.
- Simulate multiple devices with configurable clock skew and offset.
- Collect, validate and analyze timestamp measurements.
- Evaluate the effect of controlled jitter and minimum-offset filtering on estimation accuracy.
- Develop and evaluate virtual device classification using clock-skew profiles.

## Technologies and Environment

| Component | Specification |
|---|---|
| Language | C++17 |
| Networking | POSIX sockets, UDP |
| Host OS | Windows 11 |
| Development environment | Ubuntu 22.04 / WSL2 |
| Compiler | G++ 11.4.0 |
| Architecture | x86_64, little-endian |
| Wire byte order | Big-endian |
| Endpoint | 127.0.0.1:9000 |
| Version control | Git / GitHub |

## System Architecture

```text
Virtual devices (independent sender processes)
  Device 1: +25 ppm     Device 2: -15 ppm
  Device 3: +50 ppm     Device 4: -40 ppm
                 |
      Virtual timestamp generation
                 |
      Optional simulated jitter
                 |
      Binary UDP probes (20 bytes)
                 |
      UDP receiver / reference clock
                 |
      Packet and sequence validation
                 |
           CSV measurements
                 |
          Per-device normalization
                 |
          +------+-------+
          |              |
     Raw samples    Minimum-offset filter
          |              |
          +------+-------+
                 |
            OLS regression
                 |
       Clock skew estimates (ppm)
                 |
       Accuracy evaluation
                 |
       Nearest-neighbor device classification
```

Device IDs group measurements and provide evaluation labels; they are not regression features or classification features.

## Repository Structure

| Directory | Contents |
|---|---|
| `include/` | Protocol, serialization, timestamp, virtual clock, CSV logger, jitter, filter, OLS and classifier interfaces |
| `src/` | UDP applications, reusable modules and batch analysis programs |
| `tests/` | Unit tests, packet generators and independent validation programs |
| `scripts/` | Jitter, duration and repeatability experiment automation |
| `data/` | Recorded measurements, configurations, logs and processed datasets |
| `results/` | Statistical summaries, skew estimates, classification metrics and confusion matrices |
| `docs/` | Detailed technical documentation |
| `build/` | Generated executables and temporary outputs (ignored by Git) |

## Custom UDP Probe Protocol

| Field | Type | Offset | Size |
|---|---|---:|---:|
| Device ID | uint32_t | 0 | 4 bytes |
| Sequence Number | uint32_t | 4 | 4 bytes |
| Sender Timestamp | uint64_t | 8 | 8 bytes |
| Reserved | uint32_t | 16 | 4 bytes |
| **Total** | | | **20 bytes** |

The UDP header adds 8 bytes, producing a 28-byte datagram excluding the IP header. The in-memory structure occupies 24 bytes on the tested platform due to alignment and padding. Explicit big-endian serialization avoids transmitting padding and makes the wire format independent of host byte order.

The receiver rejects invalid payload lengths, zero IDs or sequence numbers, and timestamps outside the supported signed subtraction range. Per-device sequence tracking identifies duplicates, out-of-order arrivals and sequence gaps. Duplicate packets do not count toward the unique-packet target. Gap events do not necessarily represent permanent losses.

## Virtual Clock and Timestamp Measurement

The reference clock uses `std::chrono::steady_clock`. Each sender has its own `VirtualClock`, socket, sequence counter, jitter generator and transmission schedule.

```text
alpha = 1 + skew_ppm / 1000000
C(t) = t0 + alpha * (t - t0) + beta
D = receiver_timestamp - sender_timestamp
```

Here `t0` is the reference start, `alpha` is the clock rate, and `beta` is the configured offset in nanoseconds. The sender captures virtual time before optional artificial waiting; the receiver captures reference time immediately after `recvfrom()` returns. The signed difference includes clock effects and application, socket and scheduling overhead. It is not isolated network latency.

## CSV Measurement Logging

The receiver optionally records valid packets in CSV format:

```csv
packet_index,device_id,sequence_number,sender_timestamp_ns,receiver_timestamp_ns,time_difference_ns,packet_size_bytes,sequence_status
```

Invalid packets are excluded; valid duplicates and sequence anomalies are retained. The logger buffers records and closes the file at normal completion or receive timeout. The standalone CSV validator checks headers, field counts, integer ranges, timestamp arithmetic, packet sizes and supported statuses.

## Jitter Simulation

Artificial waiting is applied after timestamp capture and before transmission. Supported modes are disabled, constant, uniform and clamped normal. Seeded random generation makes requested delay sequences reproducible. Actual waits are measured separately and may exceed requested delays because of scheduling overhead.

Sender and receiver measurements are matched using device ID, sequence number and sender timestamp. Sender logs record requested delay, actual delay, wait error and local send success. Local send success does not guarantee delivery.

## Minimum-Offset Filtering

Measurements are grouped by device and sorted by sequence number. The first measurement provides the normalization reference:

```text
x_i = r_i - r_1
y_i = (r_i - r_1) - (s_i - s_1)
window_index = x_i / window_size_ns  (integer division)
```

Each nonempty half-open window retains the smallest relative offset and its actual receiver elapsed timestamp. Ties are resolved by earlier elapsed time, then lower sequence number. The evaluated window duration is 10 seconds. Empty windows are omitted.

## OLS Clock Skew Estimation

The regression module fits an intercept and slope using centered sums and long double arithmetic:

```text
y = a + b*x
estimated_skew_ppm = -b * 1000000
```

The negative sign follows the receiver-minus-sender convention. The estimator uses timestamp measurements only; configured skew values are used separately to evaluate errors. The module reports slope, intercept, R-squared, residual RMSE and MAE (ns), sample count and duration. Estimation errors are reported separately in ppm.

## Clock-Skew-Based Device Classification

The classifier compares an estimated skew with the configured reference profiles (+25, -15, +50 and -40 ppm for devices 1–4). These profiles are not independently measured enrollment data.

```text
distance = abs(estimated_skew_ppm - reference_skew_ppm)
```

The nearest profile is accepted if its distance is within the configurable tolerance (inclusive). The default tolerance is 5 ppm. An estimate outside the tolerance is UNKNOWN; multiple nearest candidates within the numerical tie tolerance of 1e-9 ppm and acceptance threshold are AMBIGUOUS. Both rejection statuses use predicted ID zero. Actual device IDs are used only for evaluation, not as classifier inputs.

## Experimental Results

### Device Configuration

| Device | Skew (ppm) | Offset (ns) | Interval (ms) |
|---|---:|---:|---:|
| 1 | +25 | 0 | 100 |
| 2 | -15 | 0 | 100 |
| 3 | +50 | 0 | 100 |
| 4 | -40 | 0 | 100 |

### UDP Communication and Measurement

Three multi-device runs with 10, 100 and 600 packets per device produced 40, 400 and 2400 unique packets respectively, with no observed loss or sequence anomalies. All 2840 CSV measurement records passed validation. A separate preliminary baseline of ten probes produced a mean timestamp difference of 218.9237 microseconds; this is not a general UDP latency benchmark.

### Jitter and Estimation Evaluation

Each jitter condition contains four devices, 600 packets per device, a nominal 59.9-second transmission schedule and seeds 43–46. Across seven conditions, 16,800 packets were matched with no observed loss or sequence anomalies. Filtering retained 168 measurements (six per device per condition), a 99% sample-count reduction.

| Experiment | Requested delay model | Raw MAE (ppm) | Filtered MAE (ppm) |
|---|---|---:|---:|
| J0 | Disabled | 0.369 | 0.411 |
| J1 | Constant 5 ms | 2.194 | 1.031 |
| J2 | Uniform 0–0.5 ms | 0.666 | 1.194 |
| J3 | Uniform 0–2 ms | 1.820 | 1.476 |
| J4 | Uniform 0–5 ms | 3.093 | 1.061 |
| J5 | Uniform 0–10 ms | 6.874 | 3.494 |
| J6 | Clamped normal, mean 5 ms, input SD 2 ms, max 10 ms | 5.126 | 9.866 |
| **Overall** | | **2.878** | **2.648** |

The 56 estimates comprise 28 raw and 28 filtered estimates. Overall MAE decreased by approximately 7.99%; 16 device-condition pairs improved and 12 worsened. J4 improved for all four devices. J0, J2 and J6 had higher aggregate MAE after filtering. These preliminary results do not establish universal filtering effectiveness.

### Classification Evaluation

The 56 existing skew estimates were evaluated at seven tolerances, producing 392 decisions. Each method has 28 estimates per tolerance.

| Tolerance (ppm) | RAW accuracy (%) | FILTERED accuracy (%) |
|---:|---:|---:|
| 1 | 32.14 | 39.29 |
| 2 | 50.00 | 67.86 |
| 3 | 71.43 | 75.00 |
| 5 | 85.71 | 89.29 |
| 10 | 92.86 | 96.43 |
| 15 | 100.00 | 96.43 |
| 20 | 100.00 | 96.43 |

Accuracy counts rejected decisions in the denominator. Coverage is accepted decisions divided by all decisions; accepted accuracy is correct decisions divided by accepted decisions. Confusion matrices include a rejection column (predicted ID zero).

At 5 ppm, RAW produced 24 correct and four rejected decisions; FILTERED produced 25 correct, one incorrect and two rejected decisions. At 15 ppm, RAW correctly classified all 28 estimates, while FILTERED correctly classified 27 of 28. The J6 filtered estimate for device 4 (-17.040894450 ppm) was incorrectly matched to device 2 at five tolerances. These are repeated decisions on one estimate, not five independent errors. The lowest tested tolerance yielding complete RAW accuracy was 15 ppm; this does not establish an optimal threshold for new data.

### Measurement Duration and Repeatability

The automated experimental pipeline runs four virtual devices at 100 ms intervals, records measurements and applies the same normalization, filtering, OLS and classification modules to variable-length datasets.

Five separate duration experiments used uniform application-level jitter from 0 to 5 ms.

| Duration (min) | Raw samples | Filtered samples | RAW MAE (ppm) | FILTERED MAE (ppm) |
|---:|---:|---:|---:|---:|
| 1 | 2400 | 24 | 2.195286 | 1.130958 |
| 2 | 4800 | 48 | 2.036421 | 0.919400 |
| 5 | 12000 | 120 | 0.165811 | 0.184579 |
| 10 | 24000 | 240 | 0.044459 | 0.033408 |
| 20 | 48000 | 480 | 0.058977 | 0.038674 |

Estimation errors generally decreased with duration, but not monotonically. Each duration was tested once; the lowest observed MAE at 10 minutes does not establish an optimal duration.

Repeatability was evaluated with five separate one-minute runs per jitter condition, using 600 packets per device. At 5 ppm tolerance:

| Jitter condition | RAW correct / total | FILTERED correct / total | RAW accuracy | FILTERED accuracy |
|---|---:|---:|---:|---:|
| Disabled | 20/20 | 20/20 | 100% | 100% |
| Uniform 0–5 ms | 17/20 | 20/20 | 85% | 100% |
| Uniform 0–10 ms | 13/20 | 16/20 | 65% | 80% |
| Overall | 50/60 | 56/60 | 83.33% | 93.33% |

At 10 ppm, FILTERED classified 60/60 correctly; RAW classified 56/60 correctly, with two incorrect and two rejected decisions. These results concern known synthetic profiles only. Duration and repeatability results are summarized separately. Repeated tolerance decisions reuse the same estimates.

The 20 additional experiments produced 127,200 raw and normalized measurements, 1,272 filtered measurements, 160 skew estimates and 1,120 classification evaluations. All receiver CSV records passed validation. Filtering reduced sample count by 99%, not necessarily estimation error.

### Result Visualizations

The following figures were generated from recorded CSV datasets as a separate post-processing step using Python. The UDP simulation, estimation and classification implementation remains C++17. Figures are provided as PNG and SVG files.

| Figure | PNG | SVG |
|---|---|---|
| Clock offset of virtual devices | [PNG](results/day14/figures/01_clock_offset.png) | [SVG](results/day14/figures/01_clock_offset.svg) |
| Jitter distribution | [PNG](results/day14/figures/02_jitter_distribution.png) | [SVG](results/day14/figures/02_jitter_distribution.svg) |
| Minimum-offset filtering | [PNG](results/day14/figures/03_minimum_offset.png) | [SVG](results/day14/figures/03_minimum_offset.svg) |
| Configured versus estimated clock skew | [PNG](results/day14/figures/04_configured_estimated.png) | [SVG](results/day14/figures/04_configured_estimated.svg) |
| Estimation error under jitter | [PNG](results/day14/figures/05_jitter_mae.png) | [SVG](results/day14/figures/05_jitter_mae.svg) |
| Measurement duration versus MAE | [PNG](results/day14/figures/06_duration_mae.png) | [SVG](results/day14/figures/06_duration_mae.svg) |
| Measurement duration versus RMSE | [PNG](results/day14/figures/07_duration_rmse.png) | [SVG](results/day14/figures/07_duration_rmse.svg) |
| Clock skew repeatability | [PNG](results/day14/figures/08_repeatability.png) | [SVG](results/day14/figures/08_repeatability.svg) |
| Classification accuracy versus tolerance | [PNG](results/day14/figures/09_tolerance_accuracy.png) | [SVG](results/day14/figures/09_tolerance_accuracy.svg) |
| Classification accuracy under jitter | [PNG](results/day14/figures/10_jitter_accuracy.png) | [SVG](results/day14/figures/10_jitter_accuracy.svg) |
| RAW confusion matrix | [PNG](results/day14/figures/11_confusion_raw.png) | [SVG](results/day14/figures/11_confusion_raw.svg) |
| FILTERED confusion matrix | [PNG](results/day14/figures/12_confusion_filtered.png) | [SVG](results/day14/figures/12_confusion_filtered.svg) |

See [figure notes](results/day14/figures/figure_notes.md) for descriptions and interpretation.

### Data and Result Files

- [Baseline measurements](data/day05_baseline_measurements.csv) and [statistics](results/day05_baseline_statistics.csv)
- [Virtual clock experiments](data/day06_virtual_clock_experiments.csv) and [statistics](results/day06_virtual_clock_statistics.csv)
- [Multiple-device results](results/day07_multiple_device_experiments.csv) and [sequence tests](results/day07_sequence_validation_tests.csv)
- [CSV datasets](data/day08/) and [validation results](results/day08_csv_validation_tests.csv)
- [Jitter datasets](data/day09/experiments/), [jitter summary](results/day09_jitter_summary.csv), [device statistics](results/day09_device_statistics.csv), [matching validation](results/day09_matching_validation.csv), [theoretical comparison](results/day09_theoretical_comparison.csv)
- [Normalized and filtered datasets](data/day10/) and [filter summary](results/day10/filter_summary.csv)
- [Skew estimates](results/day11/skew_estimates.csv), [raw versus filtered comparison](results/day11/raw_vs_filtered.csv), [estimation summary](results/day11/estimation_summary.csv)
- [Classification decisions](results/day12/classification_results.csv), [tolerance summary](results/day12/tolerance_summary.csv), [experiment accuracy](results/day12/experiment_accuracy.csv), [confusion matrices](results/day12/confusion_matrix.csv)

- [Duration datasets](data/day13/duration/), [repeatability datasets](data/day13/repeatability/) and [experiment configurations](data/day13/config/)
- [Duration summary](results/day13/duration_summary.csv), [repeatability summary](results/day13/repeatability_summary.csv), [classification summary](results/day13/classification_summary.csv), [tolerance summary](results/day13/tolerance_summary.csv), [confusion matrices](results/day13/confusion_matrix.csv)

## Build and Usage

Requirements: Linux or WSL2, G++ with C++17 support, POSIX sockets and Bash. Run commands from the repository root. The current build uses direct compiler commands.

```bash
mkdir -p build
g++ -std=c++17 -Wall -Wextra -Wpedantic -pthread -Iinclude src/udp_sender.cpp src/serialization.cpp src/timestamp.cpp src/virtual_clock.cpp src/jitter_simulator.cpp -o build/udp_sender
g++ -std=c++17 -Wall -Wextra -Wpedantic -Iinclude src/udp_receiver.cpp src/serialization.cpp src/timestamp.cpp src/csv_logger.cpp -o build/udp_receiver
g++ -std=c++17 -Wall -Wextra -Wpedantic src/jitter_analysis.cpp -o build/jitter_analysis
g++ -std=c++17 -Wall -Wextra -Wpedantic -Iinclude src/minimum_offset_filter.cpp src/filter_analysis.cpp -o build/filter_analysis
g++ -std=c++17 -Wall -Wextra -Wpedantic -Iinclude src/ols_regression.cpp src/clock_skew_analysis.cpp -o build/clock_skew_analysis
g++ -std=c++17 -Wall -Wextra -Wpedantic -Iinclude src/device_classifier.cpp src/classification_analysis.cpp -o build/classification_analysis
```

```bash
g++ -std=c++17 -Wall -Wextra -Wpedantic -Iinclude src/minimum_offset_filter.cpp src/ols_regression.cpp src/device_classifier.cpp src/experiment_analysis.cpp -o build/experiment_analysis
g++ -std=c++17 -Wall -Wextra -Wpedantic src/experiment_summary.cpp -o build/experiment_summary
```

### Command-Line Interfaces

```text
./build/udp_sender [device_id skew_ppm offset_ns packet_count interval_ms [jitter_mode delay_ns mean_ns stddev_ns seed [delay_csv_path]]]
./build/udp_receiver [expected_packets timeout_seconds [csv_path]]
```

Sender defaults: `1 0 0 10 100`, jitter disabled. Receiver defaults: 10 unique packets, 10-second per-receive timeout, CSV disabled. Delay and offset parameters are in nanoseconds; interval is in milliseconds. Supply all five base sender arguments when overriding defaults, and all five jitter arguments when enabling custom jitter settings. The receiver accepts either no arguments or both numeric arguments with an optional CSV path.

### Run a Four-Device Simulation

Terminal 1 (start first):

```bash
./build/udp_receiver 40 60 build/example_measurements.csv
```

Terminal 2:

```bash
./build/udp_sender 1 25 0 10 100 &
./build/udp_sender 2 -15 0 10 100 &
./build/udp_sender 3 50 0 10 100 &
./build/udp_sender 4 -40 0 10 100 &
wait
```

Restart the receiver for each session. Use fresh CSV paths; existing files are truncated. Parent directories must exist. The jitter experiment script accepts J0 through J6 individually and refuses existing experiment directories. See the jitter documentation before collecting new datasets.

### Reproduce Analysis of Recorded Datasets

These commands use temporary output paths to preserve committed results:

```bash
mkdir -p build/reproduction
./build/jitter_analysis data/day09/experiments build/reproduction/jitter
./build/filter_analysis data/day09/experiments build/reproduction/filtered build/reproduction/filter_summary.csv 10
./build/clock_skew_analysis build/reproduction/filtered build/reproduction/estimates
diff -qr results/day11 build/reproduction/estimates
./build/classification_analysis build/reproduction/estimates/skew_estimates.csv build/reproduction/classification
diff -qr results/day12 build/reproduction/classification
```

The batch analyzers currently expect the fixed seven complete experiment datasets. The estimation analyzer expects six selected measurements per device from the 10-second filter configuration.

### Automated Experimental Evaluation

The general analysis program accepts a receiver CSV, device profile CSV, expected packet count per device and output directory. For example:

```bash
./build/experiment_analysis data/day09/experiments/J4_uniform_5ms/receiver.csv data/day13/config/device_profiles.csv 600 build/example_analysis
./build/experiment_summary data/day13 build/experiment_summary_reproduction
diff -qr results/day13 build/experiment_summary_reproduction
```

For fresh experiment directories only, the runner supports `smoke`, `duration` and `repeatability` modes:

```bash
./scripts/run_experiments.sh smoke
./scripts/run_experiments.sh duration
./scripts/run_experiments.sh repeatability
```

The duration and repeatability modes take approximately 38 and 15 minutes of nominal transmission time respectively. Existing experiment directories are not overwritten. Do not run multiple receivers concurrently on port 9000.

## Testing and Validation

| Test area | Recorded result |
|---|---|
| Probe layout, byte order, serialization and deserialization | PASS |
| Timestamp generation and monotonicity | PASS |
| Virtual clock unit tests | 12/12 PASS |
| Sequence validation scenarios | 5/5 PASS |
| CSV logger unit tests | 12/12 PASS |
| CSV validation checks | 13/13 PASS |
| Jitter simulator unit tests | 35/35 PASS |
| Jitter analysis tests | 8/8 PASS |
| Minimum-offset filter unit tests | 26/26 PASS |
| Independent minimum-selection validation | 7/7 experiments PASS |
| OLS regression unit tests | 30/30 PASS |
| Independent estimation validation | 12/12 checks PASS |
| Filter and OLS output reproducibility | PASS |
| Device classifier unit tests | 40/40 PASS |
| Independent classification validation | 5/5 checks PASS |
| Classification output reproducibility | PASS |
| General analysis comparison against recorded J4 data | PASS |
| Automated runner smoke test | 880/880 packets PASS |
| Additional receiver CSV validation | 127200/127200 records PASS |
| Classification summary arithmetic checks | 112/112 rows PASS |
| Experimental summary reproducibility | 5/5 files identical |

The independent estimation validator recalculates regression coefficients without linking the OLS module and verifies 56 estimates, 28 comparisons and seven summaries. The independent classification validator verifies 56 input estimates, 392 decisions, 14 tolerance summaries, 98 experiment summaries and 280 confusion matrix cells without linking the classifier module.

```bash
g++ -std=c++17 -Wall -Wextra -Wpedantic -Iinclude src/ols_regression.cpp tests/test_ols_regression.cpp -o build/test_ols_regression
g++ -std=c++17 -Wall -Wextra -Wpedantic tests/test_skew_validation.cpp -o build/test_skew_validation
g++ -std=c++17 -Wall -Wextra -Wpedantic -Iinclude src/minimum_offset_filter.cpp tests/test_minimum_offset_filter.cpp -o build/test_minimum_offset_filter
g++ -std=c++17 -Wall -Wextra -Wpedantic tests/test_filter_validation.cpp -o build/test_filter_validation
g++ -std=c++17 -Wall -Wextra -Wpedantic tests/test_csv_validation.cpp -o build/test_csv_validation
g++ -std=c++17 -Wall -Wextra -Wpedantic -Iinclude src/device_classifier.cpp tests/test_device_classifier.cpp -o build/test_device_classifier
g++ -std=c++17 -Wall -Wextra -Wpedantic tests/test_classification_validation.cpp -o build/test_classification_validation
./build/test_device_classifier
./build/test_classification_validation results/day11/skew_estimates.csv results/day12
./build/test_ols_regression
./build/test_skew_validation data/day10 results/day11
./build/test_minimum_offset_filter
./build/test_filter_validation data/day10
./build/test_csv_validation data/day08/E3_measurements.csv
```

The filter validator checks selected minima against normalized data, not normalization against original timestamps. The CSV validator does not independently reconstruct sequence state. Reproducibility checks establish deterministic analysis of existing data, not repeatability across new measurement sessions.

## Implementation Status

Implemented: binary UDP communication, configurable virtual clocks, multi-device collection, CSV logging, jitter simulation and analysis, minimum-offset filtering, OLS estimation, nearest-neighbor device classification, tolerance evaluation, independent validation, automated duration and repeatability experiments, aggregated performance evaluation, and result visualizations.

Final report, compilation and execution guide, data sample and UML diagrams are complete.

## Submission Documents

- [Compilation and Execution Guide](HELP.txt)
- [Final Report](docs/reports/Final_Report.pdf)
- [Data Sample](docs/reports/Data_Sample.pdf)
- [UML Diagrams](docs/reports/UML_Diagrams.pdf)

## Limitations

- Virtual devices share one physical reference clock; no independent hardware oscillators or time-varying drift are modeled.
- Communication is restricted to loopback. Artificial jitter is application-level waiting, not physical network emulation.
- Each preliminary jitter condition and each duration has one run. Three selected jitter conditions have five repeatability runs each; shared scheduling and reused seeds in duration experiments limit independence.
- Receiver elapsed time includes communication and scheduling effects. Filtering reduces sample count but does not guarantee more accurate estimates.
- No session identifier is implemented; restarting a sender with the same ID can create duplicates. Missing sequence counts exclude unobserved trailing losses.
- Receive timeout is per blocking receive, not an overall deadline. Oversized datagrams may be truncated before rejection. Reserved field semantics are not enforced.
- CSV logging may affect subsequent packet processing; abrupt termination may lose buffered records. Disk-full and abrupt termination scenarios have not been evaluated.
- Earlier batch analysis and independent validators target fixed datasets. The general analysis pipeline supports variable packet counts; the summary program targets the configured 20 experiments. The additional validation checks CSV integrity, selected metric arithmetic and deterministic summary generation, not independent recalculation of every regression. Classification accuracy has been evaluated only on simulated datasets with configured reference profiles. Physical device fingerprint uniqueness has not been established.
- Tolerance experiments reuse the same estimates. Independently generated unknown devices are not included in the experimental dataset; rejection behavior is covered by unit tests. The reported accuracy does not establish authentication reliability or generalization to physical devices or untested conditions.

## Technical Documentation

- [Custom UDP Probe Protocol](docs/probe-protocol.md)
- [Serialization and Packet Validation](docs/serialization-and-validation.md)
- [Timestamp Generation and Time Measurement](docs/timestamp-and-time-measurement.md)
- [Virtual Clock Model and UDP Integration](docs/virtual-clock-model.md)
- [Multiple Virtual Devices and Sequence Validation](docs/multiple-virtual-devices.md)
- [CSV Data Logging and Validation](docs/csv-data-logging.md)
- [Jitter Simulation and Analysis](docs/jitter-simulation-and-analysis.md)
- [Minimum Offset Filtering](docs/minimum-offset-filtering.md)
- [Clock Skew Estimation Using OLS](docs/clock-skew-estimation.md)
- [Clock-Skew-Based Device Classification](docs/device-classification.md)

- [Experimental Evaluation](docs/experimental-evaluation.md)

## Reference

Kohno, T., Broido, A., and Claffy, K. C. (2005). Remote Physical Device Fingerprinting. IEEE Transactions on Dependable and Secure Computing, 2(2), 93–108.

## Academic Purpose

Developed for the Data Communications and Computer Networks course as a controlled single-computer simulation study.
