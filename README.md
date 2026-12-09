# Clock-Skew-Based Device Identification over UDP
## A Single-Computer Simulation Study

## Overview

This academic project for the Data Communications and Computer Networks course investigates clock-skew estimation and virtual device identification using UDP timestamp measurements on a single physical computer. Configurable software clocks simulate different device clock rates; physical hardware fingerprint uniqueness is outside the scope.

## Project Objectives

- Implement a lightweight 20-byte UDP probe protocol.
- Simulate multiple virtual devices with configurable clock rates.
- Collect and validate timestamp measurements in CSV files.
- Investigate controlled simulated network jitter.
- Evaluate window-minimum filtering and Ordinary Least Squares (OLS) clock-skew estimation.
- Evaluate classification using simulated clock profiles, estimation accuracy and repeatability.

## Technologies and Development Environment

C++17, POSIX sockets, UDP, Linux/WSL2, Git and GitHub. CMake integration is planned.

| Component | Specification |
|---|---|
| Host OS | Windows 11 |
| Development environment | Ubuntu 22.04 / WSL2 |
| Architecture | x86_64 |
| Compiler | G++ 11.4.0 |
| Host byte order | Little-endian |
| Network byte order | Big-endian |
| Transport | UDP |
| Address | 127.0.0.1 |
| Port | 9000 |

## Project Structure

```text
udp-clock-skew-simulation/
├── include/
│   ├── probe_packet.hpp
│   ├── serialization.hpp
│   ├── timestamp.hpp
│   ├── virtual_clock.hpp
│   ├── csv_logger.hpp
│   ├── jitter_simulator.hpp
│   └── minimum_offset_filter.hpp
├── src/
│   ├── udp_sender.cpp
│   ├── udp_receiver.cpp
│   ├── serialization.cpp
│   ├── timestamp.cpp
│   ├── virtual_clock.cpp
│   ├── csv_logger.cpp
│   ├── jitter_simulator.cpp
│   ├── jitter_analysis.cpp
│   ├── minimum_offset_filter.cpp
│   └── filter_analysis.cpp
├── tests/
│   ├── test_probe_packet.cpp
│   ├── test_byte_order.cpp
│   ├── test_serialization.cpp
│   ├── test_deserialization.cpp
│   ├── test_invalid_packet.cpp
│   ├── test_timestamp.cpp
│   ├── test_virtual_clock.cpp
│   ├── test_sequence_packets.cpp
│   ├── test_csv_logger.cpp
│   ├── test_csv_validation.cpp
│   ├── test_jitter_simulator.cpp
│   ├── test_minimum_offset_filter.cpp
│   └── test_filter_validation.cpp
├── scripts/
│   └── run_jitter_experiments.sh
├── docs/
│   ├── probe-protocol.md
│   ├── serialization-and-validation.md
│   ├── timestamp-and-time-measurement.md
│   ├── virtual-clock-model.md
│   ├── multiple-virtual-devices.md
│   ├── csv-data-logging.md
│   ├── jitter-simulation-and-analysis.md
│   └── minimum-offset-filtering.md
├── data/
│   ├── day05_baseline_measurements.csv
│   ├── day06_virtual_clock_experiments.csv
│   ├── day07/                 # Experiment logs
│   ├── day08/                 # CSV datasets and sender logs
│   ├── day09/                 # Jitter experiments and integration data
│   └── day10/                 # Normalized and filtered measurements
├── results/
│   ├── day05_baseline_statistics.csv
│   ├── day06_virtual_clock_statistics.csv
│   ├── day07_multiple_device_experiments.csv
│   ├── day07_sequence_validation_tests.csv
│   ├── day08_csv_experiments.csv
│   ├── day08_csv_validation_tests.csv
│   ├── day09_analysis_tests.csv
│   ├── day09_device_statistics.csv
│   ├── day09_jitter_summary.csv
│   ├── day09_matching_validation.csv
│   ├── day09_theoretical_comparison.csv
│   └── day10/
│       └── filter_summary.csv
├── build/                     # Generated files, ignored by Git
├── .gitignore
└── README.md
```

## System Architecture

```text
Device 1 (+25 ppm) ----\
Device 2 (-15 ppm) -----+--> UDP receiver (127.0.0.1:9000)
Device 3 (+50 ppm) -----+        |
Device 4 (-40 ppm) ----/         v
                         Packet and sequence validation
                                 |
                                 v
                         Optional CSV logger
                                 |
                                 v
                         Measurement CSV --> CSV validator
```

Each sender process has its own VirtualClock, JitterSimulator, device ID, sequence counter, socket and transmission schedule. Optional sender delay CSVs are matched to receiver measurements by device ID, sequence number and sender timestamp. All share the underlying monotonic reference clock. Each probe is serialized into 20 bytes; the receiver timestamps, validates, deserializes and tracks sequences independently per device.

## Custom UDP Probe Protocol

| Field | Data type | Byte offset | Size |
|---|---|---:|---:|
| Device ID | uint32_t | 0 | 4 bytes |
| Sequence Number | uint32_t | 4 | 4 bytes |
| Sender Timestamp | uint64_t | 8 | 8 bytes |
| Reserved | uint32_t | 16 | 4 bytes |
| Total | | | 20 bytes |

Device ID is intended for grouping and ground-truth evaluation, not as a classification feature. Sequence Number supports sequence gap, duplication and ordering analysis. Sender Timestamp stores virtual time in nanoseconds. Reserved is currently zero.

The application payload is 20 bytes; the UDP header adds 8 bytes, giving a 28-byte UDP datagram excluding the IP header.

### Memory Alignment and Padding

| Property | Observed value |
|---|---|
| Wire size | 20 bytes |
| Structure size | 24 bytes |
| Alignment | 8 bytes |
| Padding | 4 bytes |

Explicit serialization prevents structure padding from being transmitted.

### Serialization and Deserialization

`serialize()` converts integer fields to big-endian byte sequences using shifts and masks, producing a fixed-size ProbeBuffer. `deserialize()` reconstructs fields using left shifts and bitwise OR. Both are implemented in the shared serialization module.

### Packet Validation

The receiver accepts only 20-byte payloads for deserialization. Both timestamps must fit in the nonnegative int64_t range before signed subtraction. Zero device IDs and sequence numbers are rejected. Reserved field semantics are not enforced. The 1024-byte receive buffer can truncate larger datagrams, which are still rejected.

## Timestamp Generation and Time Measurement

`get_timestamp_ns()` in the shared timestamp module uses `std::chrono::steady_clock`. Both processes share the monotonic reference clock in the current Linux/WSL2 environment. The sender obtains virtual time before generating and applying the optional artificial wait, then serializes the probe; the receiver obtains reference time immediately after `recvfrom()` returns.

The receiver computes `D = receiver_timestamp - sender_timestamp` using signed 64-bit arithmetic and displays nanoseconds (the Day 5 version also displayed microseconds and milliseconds). The difference includes clock effects, serialization, socket processing, scheduling and timestamp acquisition overhead. It is not isolated network latency or a clock-skew estimate.

## Virtual Clock Model

Clock offset is the difference between clock readings at an instant. Clock skew is a difference in clock rates, expressed in ppm. Clock drift, in the terminology used here, is variation in skew over time; the current model assumes constant skew.

```text
alpha = 1 + skew_ppm / 1000000
C(t) = t0 + alpha * (t - t0) + beta
clock_error = C(t) - t = (alpha - 1) * (t - t0) + beta
```

`t0` is the initial reference timestamp, `t` is the current reference timestamp, `alpha` is the clock rate and `beta` is the configured offset in nanoseconds. Applying skew to elapsed time avoids scaling the absolute reference epoch. At +25 ppm, the nominal accumulated error after 30 seconds is +750000 ns; at -15 ppm it is -450000 ns.

| Interface | Purpose |
|---|---|
| VirtualClock(skew_ppm, offset_ns) | Initialize clock configuration |
| now_ns() | Generate current virtual timestamp |
| timestamp_at(reference_ns) | Calculate virtual time at a supplied reference time |
| get_skew_ppm() | Return configured skew |
| get_offset_ns() | Return configured offset |
| get_clock_rate() | Return clock rate |
| get_reference_start_ns() | Return initial reference timestamp |

The implementation uses long double arithmetic and rounds to integer nanoseconds. It rejects non-finite skew, non-positive clock rates, reference times before initialization and virtual timestamps outside the uint64_t range. The receiver imposes the additional signed timestamp range restriction described above.

## Build and Run

Requirements: Ubuntu/Linux or WSL2, G++ with C++17 support and POSIX sockets.

```bash
mkdir -p build data/day08 data/day09
g++ -std=c++17 -Wall -Wextra -Wpedantic -pthread -Iinclude src/udp_sender.cpp src/serialization.cpp src/timestamp.cpp src/virtual_clock.cpp src/jitter_simulator.cpp -o build/udp_sender
g++ -std=c++17 -Wall -Wextra -Wpedantic -Iinclude src/udp_receiver.cpp src/serialization.cpp src/timestamp.cpp src/csv_logger.cpp -o build/udp_receiver
```

### Command-Line Arguments

```text
./build/udp_sender [device_id skew_ppm offset_ns packet_count interval_ms [jitter_mode delay_ns mean_ns stddev_ns seed [delay_csv_path]]]
./build/udp_receiver [expected_packets timeout_seconds [csv_path]]
```

Supply no sender arguments, all five base arguments, or the five base arguments followed by five jitter arguments and an optional sender CSV path. Jitter modes are disabled, constant, uniform and normal. Delay parameters are in nanoseconds; seed is an unsigned 32-bit integer. The default mode is disabled. For the receiver, supply no arguments, two arguments, or two arguments followed by a CSV output path. Sender defaults: 1, 0, 0, 10, 100. Receiver defaults: 10 unique packets and 10 seconds, CSV disabled. Sender count is limited to 100000 and interval to 60000 ms. Receiver count is limited to 1000000 and timeout to 3600 seconds. IDs and counts must be positive; skew must be finite with a positive clock rate. Offset is signed nanoseconds.

The first packet is scheduled immediately; subsequent packets use steady_clock and sleep_until. Nominal transmission duration is `(packet_count - 1) * interval_ms`. The receiver timeout applies per blocking receive, not to the whole experiment. Duplicate packets do not count toward the unique target.

Terminal 1:

```bash
./build/udp_receiver 40 60 data/day08/reproduction.csv
```

Terminal 2:

```bash
./build/udp_sender 1 25 0 10 100 &
./build/udp_sender 2 -15 0 10 100 &
./build/udp_sender 3 50 0 10 100 &
./build/udp_sender 4 -40 0 10 100 &
wait
```

Start the receiver first. Restart it for each experiment. Use a fresh CSV path to avoid overwriting recorded datasets. Omit the CSV path to disable logging. The Day 6 two-argument sender and 30-second wait are historical and no longer apply.

## CSV Measurement Logging (Day 8)

The reusable `CsvLogger` module writes structured measurement records using `std::ofstream` and the classic locale. It opens the file once, writes and flushes the header, buffers subsequent records, and explicitly flushes and closes the file at normal completion or receive timeout. The output path must have an existing parent directory. Existing output files are truncated.

| Field | Type | Meaning |
|---|---|---|
| packet_index | uint64_t | Global valid arrival index, starting at 1 |
| device_id | uint32_t | Ground-truth device identifier |
| sequence_number | uint32_t | Per-device sequence |
| sender_timestamp_ns | uint64_t | Virtual sender timestamp |
| receiver_timestamp_ns | uint64_t | Reference receiver timestamp |
| time_difference_ns | int64_t | Receiver minus sender timestamp |
| packet_size_bytes | uint32_t | Application payload size |
| sequence_status | string | Sequence validation result |

```csv
packet_index,device_id,sequence_number,sender_timestamp_ns,receiver_timestamp_ns,time_difference_ns,packet_size_bytes,sequence_status
1,1,1,3871893648388,3871893901278,252890,20,IN_ORDER
2,1,2,3871993812417,3871993945969,133552,20,IN_ORDER
3,1,3,3872093777219,3872093954163,176944,20,IN_ORDER
```

These are observed integration test records. Integer nanoseconds preserve the timestamp representation, not necessarily nanosecond measurement accuracy. Invalid packets are excluded; valid duplicates and sequence anomalies are retained. CSV writing occurs after receive timestamp capture, but logging overhead may affect later packets.

The logger exposes `log()`, `flush()`, `close()`, `is_open()` and `get_record_count()`. It reports invalid status values and file operation failures through exceptions. A timeout preserves collected records and returns receiver exit code 1; a valid partial CSV can independently pass validation.

## Testing

### Build Test Executables

```bash
g++ -std=c++17 -Wall -Wextra -Wpedantic -Iinclude tests/test_probe_packet.cpp -o build/test_probe_packet
g++ -std=c++17 -Wall -Wextra -Wpedantic tests/test_byte_order.cpp -o build/test_byte_order
g++ -std=c++17 -Wall -Wextra -Wpedantic -Iinclude src/serialization.cpp tests/test_serialization.cpp -o build/test_serialization
g++ -std=c++17 -Wall -Wextra -Wpedantic -Iinclude src/serialization.cpp tests/test_deserialization.cpp -o build/test_deserialization
g++ -std=c++17 -Wall -Wextra -Wpedantic tests/test_invalid_packet.cpp -o build/test_invalid_packet
g++ -std=c++17 -Wall -Wextra -Wpedantic -pthread -Iinclude src/timestamp.cpp tests/test_timestamp.cpp -o build/test_timestamp
g++ -std=c++17 -Wall -Wextra -Wpedantic -Iinclude src/timestamp.cpp src/virtual_clock.cpp tests/test_virtual_clock.cpp -o build/test_virtual_clock
g++ -std=c++17 -Wall -Wextra -Wpedantic -pthread -Iinclude tests/test_sequence_packets.cpp src/serialization.cpp src/timestamp.cpp -o build/test_sequence_packets
g++ -std=c++17 -Wall -Wextra -Wpedantic -Iinclude src/csv_logger.cpp tests/test_csv_logger.cpp -o build/test_csv_logger
g++ -std=c++17 -Wall -Wextra -Wpedantic tests/test_csv_validation.cpp -o build/test_csv_validation
g++ -std=c++17 -Wall -Wextra -Wpedantic -Iinclude src/jitter_simulator.cpp tests/test_jitter_simulator.cpp -o build/test_jitter_simulator
g++ -std=c++17 -Wall -Wextra -Wpedantic src/jitter_analysis.cpp -o build/jitter_analysis
```

### Run Unit Tests

```bash
./build/test_probe_packet
./build/test_byte_order
./build/test_serialization
./build/test_deserialization
./build/test_timestamp
./build/test_virtual_clock
./build/test_csv_logger
./build/test_jitter_simulator
```

### Earlier Test Results (Days 2–5)

Basic UDP communication, probe structure, memory alignment, byte order, serialization, known-byte deserialization, round-trip, boundary values and binary UDP integration passed. Day 5 regression checks passed before commit 6a7b686. Day 6 regression checks passed.

Observed byte order: host `78 56 34 12`, network `12 34 56 78` for `0x12345678`.

Known serialized packet: `12 34 56 78 00 00 00 05 11 22 33 44 55 66 77 88 00 00 00 00`.

### Invalid Packet Tests

Historical Day 4 results are listed below. In the current receiver, invalid datagrams are counted and skipped; a 20-byte all-zero payload is also rejected because its ID and sequence are zero. A valid normal sender probe is required to reach the unique target.

| Sent bytes | Reported bytes | Historical behavior | Result |
|---:|---:|---|---|
| 0 | 0 | Rejected | PASS |
| 19 | 19 | Rejected | PASS |
| 20 | 20 | Accepted | PASS |
| 21 | 21 | Rejected | PASS |
| 24 | 24 | Rejected | PASS |
| 2048 | 1024 | Truncated and rejected | PASS |

### Day 5 Timestamp Test Results

| Parameter | Observed result |
|---|---|
| Monotonicity | PASS |
| Requested wait | 100 ms |
| Measured elapsed time | 101.487889 ms |
| Elapsed time test | PASS |
| Clock is steady | true |
| Nominal clock period | 1 ns |
| Minimum observed positive difference | 69 ns |
| Repeated clock test (10000 measurements) | PASS |
| Exit code | 0 |
| Dynamic sender/receiver integration | PASS |

The minimum observed difference is not a direct measurement of hardware clock resolution.

### Day 6 Virtual Clock Unit Tests

All 12 tests passed: zero skew, positive skew, negative skew, positive offset, negative offset, combined skew and offset, clock rate, monotonicity, invalid skew, invalid reference time, long duration (20 minutes), and timestamp overflow. Exit code 0. The 20-minute test uses a synthetic reference timestamp, not a real-time 20-minute UDP experiment.

### Day 6 Argument Validation

| Historical arguments | Expected rejection | Exit code |
|---|---|---:|
| 25 | Missing argument | 1 |
| 25abc 0 | Invalid numeric argument | 1 |
| hello 0 | Non-numeric input | 1 |
| -1000000 0 | Non-positive clock rate | 1 |
| nan 0 | Non-finite skew | 1 |
| 25 5abc | Invalid offset | 1 |
| 25 999999999999999999999999 | Offset overflow | 1 |

All seven negative tests passed. These arguments refer to the historical Day 6 interface, not the current sender.

## Day 5 Baseline UDP Time Measurement

Ten manually recorded loopback measurements using 20-byte probes without simulated jitter or skew.

| Metric | Value |
|---|---:|
| Count | 10 |
| Minimum | 146.824 us |
| Maximum | 288.511 us |
| Mean | 218.9237 us |
| Median | 213.8795 us |
| Range | 141.687 us |
| Sample standard deviation | 39.503002 us |
| Coefficient of variation | 18.04% |

All ten differences were below 1 ms. These preliminary measurements describe application-level timing under the tested conditions, not general UDP performance.

[Raw measurements](data/day05_baseline_measurements.csv) · [Descriptive statistics](results/day05_baseline_statistics.csv)

## Day 6 Virtual Clock Experiments

Six single-probe experiments were performed with a nominal 30-second wait. The theoretical error uses the nominal duration, not an independently measured elapsed duration.

| ID | Skew (ppm) | Offset (ms) | Theoretical error (ns) | Measured difference (ns) | Estimated processing and communication (ns) |
|---|---:|---:|---:|---:|---:|
| E1 | 25 | 0 | 750000 | -58050 | 691950 |
| E2 | 0 | 0 | 0 | 669402 | 669402 |
| E3 | -15 | 0 | -450000 | 829037 | 379037 |
| E4 | 0 | 5 | 5000000 | -4770457 | 229543 |
| E5 | 0 | -5 | -5000000 | 5386190 | 386190 |
| E6 | 25 | 5 | 5750000 | -5008502 | 741498 |

The measurement model is `D ≈ d - clock_error`, so `d ≈ D + clock_error`. Here d is the estimated combined processing and communication time, not an independent network latency measurement.

| Metric | Value (ns) |
|---|---:|
| Minimum estimated time | 229543 |
| Maximum estimated time | 741498 |
| Mean estimated time (rounded) | 516270 |
| Range | 511955 |

Historical E1 example: reference start 750890670745 ns, sender timestamp 780893272171 ns, receiver timestamp 780893214121 ns, difference -58050 ns (-58.05 us). Device ID 1, sequence 5, reserved 0, payload 20 bytes. Negative differences can occur when the sender clock is ahead; they do not imply negative physical latency.

The observations are consistent with the configured clock effects and variable processing and communication time. One observation per configuration is insufficient to estimate skew or establish repeatability. The difference from Day 5 timing cannot be attributed solely to the virtual clock implementation.

[Experiment measurements](data/day06_virtual_clock_experiments.csv) · [Summary statistics](results/day06_virtual_clock_statistics.csv)

## Day 7 Sequence Validation

Per-device sequence tracking uses a set of observed positive sequence numbers and the highest observed number. A repeated sequence is DUPLICATE; an unseen lower sequence is OUT_OF_ORDER; a jump beyond the next expected sequence is SEQUENCE_GAP; otherwise it is IN_ORDER. Missing sequences equal highest sequence minus unique sequence count. Gap events are not necessarily permanent losses.

| Test | Valid | Unique | Duplicate | Out-of-order | Gap | Missing |
|---|---:|---:|---:|---:|---:|---:|
| Normal | 5 | 5 | 0 | 0 | 0 | 0 |
| Duplicate | 8 | 5 | 3 | 0 | 0 | 0 |
| Gap | 4 | 4 | 0 | 0 | 1 | 2 |
| Out-of-order | 5 | 5 | 0 | 1 | 1 | 0 |
| Mixed | 6 | 5 | 1 | 1 | 1 | 0 |

All five tests passed. The omitted sequences in the gap test were intentional, not measured network loss. Start `./build/udp_receiver 5 30` in Terminal 1 and run `./build/test_sequence_packets 1 1 2 4 3 4 5` in Terminal 2 for the mixed test.

## Day 7 Multiple Device Experiments

Four independent senders used configured skew values +25, -15, +50 and -40 ppm, zero offsets and 100 ms intervals.

| Experiment | Packets/device | Nominal duration (s) | Expected | Unique received | Delivery (%) |
|---|---:|---:|---:|---:|---:|
| E1 | 10 | 0.9 | 40 | 40 | 100 |
| E2 | 100 | 9.9 | 400 | 400 | 100 |
| E3 | 600 | 59.9 | 2400 | 2400 | 100 |

Recorded results report zero invalid, duplicate, out-of-order, gap and missing counts in all three experiments. All twelve sender logs were verified, confirming 2840 successful sends and zero failed sends. These are loopback observations, not a guarantee of UDP reliability. Durations are scheduled, not measured runtimes. At Day 7, no skew estimation or classification had been performed.

[Experiment summary](results/day07_multiple_device_experiments.csv) · [Sequence test results](results/day07_sequence_validation_tests.csv) · [Raw logs](data/day07/)

## Day 8 CSV Logger and Validation Tests

All 12 logger unit tests passed.

| Test | Description | Result |
|---|---|---|
| T1 | File creation and opening | PASS |
| T2 | Initial record count | PASS |
| T3 | Positive time difference | PASS |
| T4 | Negative time difference | PASS |
| T5 | Large timestamp preservation | PASS |
| T6 | Supported sequence status values | PASS |
| T7 | Invalid sequence status rejection | PASS |
| T8 | Exact CSV content | PASS |
| T9 | File closure and repeated closure | PASS |
| T10 | Closed-file write rejection | PASS |
| T11 | File truncation | PASS |
| T12 | Invalid output path | PASS |

The standalone validator checks the exact header, eight columns, integer representations and ranges, sequential packet indices, positive device IDs and sequence numbers, signed timestamp difference consistency, 20-byte payload size, supported statuses and nondecreasing receiver timestamps. It requires a nonempty dataset and returns 0 on success or 1 on failure. It does not independently reconstruct per-device sequence state.

| Test | Observed result | Status |
|---|---|---|
| V1 | Expected header accepted | PASS |
| V2 | Eight columns accepted | PASS |
| V3 | Sequential indices accepted | PASS |
| V4 | Correct differences accepted; incorrect difference rejected | PASS |
| V5 | 20-byte records accepted | PASS |
| V6 | Supported statuses accepted | PASS |
| V7 | Nondecreasing timestamps accepted | PASS |
| V8 | Three invalid packets excluded; three valid records retained | PASS |
| V9 | One duplicate recorded | PASS |
| V10 | One gap and one out-of-order packet recorded | PASS |
| V11 | Three of five expected records preserved on timeout | PASS |
| V12 | Receiver completed with CSV disabled | PASS |
| V13 | Invalid output path rejected with exit code 1 | PASS |

V1–V7 were checked using valid records; V4 also had a deliberate negative test. Separate negative tests were not performed for every validator condition. The integration dataset passed 5/5 records. Changing its first difference from 252890 to 999999 ns in a temporary copy caused the validator to reject one record and return 1. The original dataset was preserved.

The mixed sequence test produced six CSV records and five unique packets. The timeout test produced three valid records, receiver exit code 1 and validator exit code 0. The invalid-packet test produced three valid CSV records and excluded three invalid datagrams.

[Validation results](results/day08_csv_validation_tests.csv) · [Detailed documentation](docs/csv-data-logging.md)

## Day 8 Multiple Device CSV Experiments

| Device | Configured skew (ppm) | Offset (ns) | Clock rate | Interval (ms) |
|---|---:|---:|---:|---:|
| 1 | 25 | 0 | 1.000025 | 100 |
| 2 | -15 | 0 | 0.999985 | 100 |
| 3 | 50 | 0 | 1.000050 | 100 |
| 4 | -40 | 0 | 0.999960 | 100 |

| Metric | E1 | E2 | E3 |
|---|---:|---:|---:|
| Devices | 4 | 4 | 4 |
| Packets per device | 10 | 100 | 600 |
| Nominal duration (s) | 0.9 | 9.9 | 59.9 |
| Expected packets | 40 | 400 | 2400 |
| Valid packets | 40 | 400 | 2400 |
| Unique packets | 40 | 400 | 2400 |
| Invalid packets | 0 | 0 | 0 |
| Duplicate packets | 0 | 0 | 0 |
| Out-of-order packets | 0 | 0 | 0 |
| Gap events | 0 | 0 | 0 |
| Missing sequences | 0 | 0 | 0 |
| CSV records | 40 | 400 | 2400 |
| CSV lines | 41 | 401 | 2401 |
| Validator valid records | 40 | 400 | 2400 |
| Validator invalid records | 0 | 0 | 0 |
| Delivery rate (%) | 100 | 100 | 100 |

The recorded experiment summaries report 2840 valid measurement records across three datasets, with 2843 lines including headers. All records passed the implemented validation checks. The observed delivery rate applies only to these runs and does not establish classification accuracy or general UDP reliability.

### Datasets and Reproduction

- [E1 measurements](data/day08/E1_measurements.csv)
- [E2 measurements](data/day08/E2_measurements.csv)
- [E3 measurements](data/day08/E3_measurements.csv)
- [Device configuration](data/day08/device_configuration.csv)
- [Integration test](data/day08/integration_test.csv)
- [Invalid packet exclusion](data/day08/V8_invalid_packets.csv)
- [Sequence anomalies](data/day08/V9_V10_sequence_anomalies.csv)
- [Timeout test](data/day08/V11_timeout.csv)
- [Experiment summary](results/day08_csv_experiments.csv)

The Day 8 directory also contains twelve sender logs. Temporary file I/O demonstrations are not part of the primary experimental datasets. Configured skew is stored separately as ground truth, not as an estimation input.

```bash
./build/test_csv_validation data/day08/E1_measurements.csv
./build/test_csv_validation data/day08/E2_measurements.csv
./build/test_csv_validation data/day08/E3_measurements.csv
```

## Day 9 Jitter Simulation and Analysis

The sender generates configurable requested delays after virtual timestamp capture, measures actual waiting with steady_clock, and sends the unchanged 20-byte UDP payload. Sender delay CSVs record requested delay, actual delay, wait error and local send success. Receiver CSVs retain the existing schema. The simulation is application-level, not physical network emulation.

Four devices (skews +25, -15, +50, -40 ppm; zero offsets) each send 600 packets at 100 ms intervals with seeds 43–46. Seven experiments yield 16800 matched packets, with no observed loss or sequence anomalies. Each experiment has 2400 packets and a nominal 59.9-second schedule.

| Experiment | Requested mean | Requested SD | Actual mean | Actual SD | Wait error mean | Receiver difference SD |
|---|---:|---:|---:|---:|---:|---:|
| J0 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 0.000000 | 1.158296 |
| J1 | 5.000000 | 0.000000 | 5.351931 | 0.229961 | 0.351931 | 1.288214 |
| J2 | 0.249510 | 0.144555 | 0.493395 | 0.247206 | 0.243885 | 1.244458 |
| J3 | 0.997951 | 0.578197 | 1.270665 | 0.618295 | 0.272715 | 1.337029 |
| J4 | 2.494970 | 1.445510 | 2.806061 | 1.485402 | 0.311091 | 1.896360 |
| J5 | 4.994639 | 2.892646 | 5.317852 | 2.910138 | 0.323213 | 3.105068 |
| J6 | 5.039741 | 1.940890 | 5.350502 | 1.963427 | 0.310761 | 2.339316 |

All table values are in milliseconds. J0 is disabled; J1 is constant 5 ms; J2–J5 are uniform with maxima 0.5, 2, 5 and 10 ms; J6 is clamped normal (mean 5 ms, input SD 2 ms, maximum 10 ms). All defined theoretical mean and SD relative errors are below 2%. Actual waiting differs from requested waiting due to timing overhead. Pooled receiver differences are not pure network latency or jitter.

35 jitter unit tests and 8 analyzer tests passed. Three analysis outputs were reproduced byte-for-byte from the same data. The analyzer validates exact configurations and matches by device ID, sequence number and sender timestamp.

```bash
./build/jitter_analysis data/day09/experiments build/analysis_reproduction
```

The experiment script accepts J0 through J6 individually and refuses existing target folders. See the detailed documentation for reproduction and limitations.

- [Raw experiments](data/day09/experiments/)
- [Experiment statistics](results/day09_jitter_summary.csv)
- [Device statistics](results/day09_device_statistics.csv)
- [Matching validation](results/day09_matching_validation.csv)
- [Theoretical comparison](results/day09_theoretical_comparison.csv)
- [Analysis tests](results/day09_analysis_tests.csv)

## Day 10 Minimum Offset Filtering

Measurements are grouped by device and sorted by sequence number. Each device uses its first measurement as the reference:

```text
x_i = r_i - r_1
y_i = (r_i - r_1) - (s_i - s_1)
window_index = x_i / window_size_ns  (integer division)
```

All calculations use integer nanoseconds. Each nonempty 10-second window retains the minimum relative offset and its actual elapsed receiver timestamp. Ties are resolved by earlier elapsed time and then lower sequence number. Empty windows are omitted. Window boundaries are half-open.

| Experiment | Raw measurements | Selected minima | Reduction |
|---|---:|---:|---:|
| J0_disabled | 2400 | 24 | 99% |
| J1_constant_5ms | 2400 | 24 | 99% |
| J2_uniform_0_5ms | 2400 | 24 | 99% |
| J3_uniform_2ms | 2400 | 24 | 99% |
| J4_uniform_5ms | 2400 | 24 | 99% |
| J5_uniform_10ms | 2400 | 24 | 99% |
| J6_normal | 2400 | 24 | 99% |
| Total | 16800 | 168 | 99% |

Each device has 600 normalized samples and six selected minima per experiment. Window sample counts can vary. All 26 unit tests passed; independent validation verified all 168 minima and coverage of all 16800 measurements. Reprocessing the same input produced identical data files and summary. The validator checks minima against normalized data, not normalization against original receiver timestamps.

```bash
mkdir -p build
g++ -std=c++17 -Wall -Wextra -Wpedantic -Iinclude src/minimum_offset_filter.cpp src/filter_analysis.cpp -o build/filter_analysis
g++ -std=c++17 -Wall -Wextra -Wpedantic -Iinclude src/minimum_offset_filter.cpp tests/test_minimum_offset_filter.cpp -o build/test_minimum_offset_filter
g++ -std=c++17 -Wall -Wextra -Wpedantic tests/test_filter_validation.cpp -o build/test_filter_validation
./build/test_minimum_offset_filter
./build/filter_analysis data/day09/experiments data/day10 results/day10/filter_summary.csv 10
./build/test_filter_validation data/day10
```

The batch analyzer requires the seven complete, in-order datasets. It supports integer window durations from 1 to 3600 seconds; the independent validator is specific to the 10-second configuration. Existing output files are overwritten. The 99% reduction is a sample-count reduction, not a demonstrated reduction in estimation error.

- [Normalized and filtered datasets](data/day10/)
- [Filter summary](results/day10/filter_summary.csv)
- [Detailed documentation](docs/minimum-offset-filtering.md)

## Planned Clock-Skew Estimation Methodology

1. Generate sender and receiver timestamps (implemented).
2. Simulate configurable virtual clocks (implemented).
3. Generate repeated measurements for multiple virtual devices (implemented).
4. Automatically log and validate measurements in CSV (implemented).
5. Introduce controlled simulated jitter (implemented).
6. Normalize timestamps relative to initial measurements for each device (implemented).
7. Apply window-minimum filtering (implemented).
8. Estimate clock skew using OLS regression. With receiver-minus-sender differences, a faster sender produces a negative slope under the ideal model.
9. Construct simulated device profiles and perform classification.
10. Evaluate estimation accuracy, repeatability and classification performance.

## Development Roadmap

Checked items represent implemented technical milestones, not necessarily completed Git synchronization.

- [x] Day 1 - Repository initialization and development environment
- [x] Day 2 - Basic UDP sender and receiver
- [x] Day 3 - Custom 20-byte UDP probe protocol
- [x] Day 4 - Serialization, deserialization, and packet validation
- [x] Day 5 - Timestamp generation and time measurement
- [x] Day 6 - Virtual clock simulation
- [x] Day 7 - Multiple virtual devices
- [x] Day 8 - CSV measurement logging and validation
- [x] Day 9 - Application-level jitter simulation and analysis
- [x] Day 10 - Window-minimum filtering
- [ ] Day 11 - OLS clock-skew estimation
- [ ] Day 12 - Virtual device classification
- [ ] Day 13 - Experimental evaluation
- [ ] Day 14 - Graphs and results analysis
- [ ] Day 15 - Final report and documentation

## Current Project Status

Days 1–10 technical milestones are implemented. Day 9 jitter tests (35/35), analyzer tests (8/8), and matching of 16800 packets passed. Day 10 unit tests (26/26), independent minimum-selection validation (7/7 experiments), and byte-for-byte output reproducibility passed. Day 10 Git synchronization remains pending. Next technical milestone: OLS clock-skew estimation.

## Current Limitations

- Constant simulated skew; no independent hardware oscillators or time-varying drift.
- Loopback only; a 1024-byte receive buffer may truncate oversized datagrams.
- No session identifier; restarting a sender with the same ID can produce duplicates within a receiver session.
- Missing sequences are counted only up to the highest observed sequence; trailing losses require additional expected-count information.
- Timeout is per receive, not a total experiment deadline.
- Reserved field semantics are not enforced.
- CSV logging may affect subsequent packet processing. Existing output paths are overwritten.
- Abrupt termination may lose buffered records; stream flushing does not guarantee physical disk persistence. Disk-full and abrupt termination scenarios have not been evaluated.
- CSV validation does not detect every possible error or reconstruct sequence state.
- Artificial jitter is implemented using application-level waits, not physical network emulation. Filtering is implemented; regression and classification remain unimplemented.
- One primary run per jitter condition; reused seeds and shared scheduling limit independence. Actual waits may exceed requested bounds.
- The Day 9 analyzer requires the fixed complete, in-order experiment configurations.
- Pure network delay is not isolated; clock skew has not yet been estimated from measurements.

## Project Scope

This is a controlled single-computer simulation study. Virtual devices are represented by software processes with configurable simulated clock rates. The study evaluates simulated estimation and classification performance, not real physical device identification or hardware-level clock fingerprint uniqueness.

## Technical Documentation

- [Custom UDP Probe Protocol](docs/probe-protocol.md)
- [Serialization and Packet Validation](docs/serialization-and-validation.md)
- [Timestamp Generation and Time Measurement](docs/timestamp-and-time-measurement.md)
- [Virtual Clock Model and UDP Integration](docs/virtual-clock-model.md)
- [Multiple Virtual Devices and Sequence Validation](docs/multiple-virtual-devices.md)
- [CSV Data Logging and Validation](docs/csv-data-logging.md)
- [Jitter Simulation and Analysis](docs/jitter-simulation-and-analysis.md)
- [Minimum Offset Filtering](docs/minimum-offset-filtering.md)

## References

Kohno, T., Broido, A., and Claffy, K. C. (2005). Remote Physical Device Fingerprinting. IEEE Symposium on Security and Privacy.

## Academic Purpose

This repository is developed as an academic project for the Data Communications and Computer Networks course.
