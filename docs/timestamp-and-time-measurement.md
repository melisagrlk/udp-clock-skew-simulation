# Timestamp Generation and UDP Time Measurement

## 1. Objective

The objective of this development stage is to implement
dynamic timestamp generation and measure the application-level
time difference between UDP transmission and reception.

## 2. Clock Source

The project uses std::chrono::steady_clock as its
monotonic clock source.

The clock is suitable for elapsed-time measurements
because it does not move backward.

Both sender and receiver operate within the same
Ubuntu 22.04 / WSL2 environment.

## 3. Timestamp Module

The timestamp module consists of:

- include/timestamp.hpp
- src/timestamp.cpp
- tests/test_timestamp.cpp

The get_timestamp_ns() function returns a timestamp
represented as an unsigned 64-bit integer in nanoseconds.

## 4. Sender Timestamp Integration

The sender generates a dynamic timestamp immediately
before packet serialization.

The timestamp is stored in the sender_timestamp field
of the custom UDP probe.

The application payload remains 20 bytes.

## 5. Receiver Timestamp Integration

The receiver captures its timestamp immediately after
the recvfrom() function returns.

Packet length validation and deserialization are
performed after timestamp capture.

## 6. Time Difference Calculation

The application-level timestamp difference is calculated as:

Time Difference = Receiver Timestamp - Sender Timestamp

Signed 64-bit integers are used to support negative
timestamp differences in future virtual clock simulations.

Timestamp range validation is performed before signed
integer conversion.

The calculated difference is displayed in nanoseconds,
microseconds, and milliseconds.

## 7. Timestamp Unit Test Results

| Parameter | Result |
|---|---|
| Timestamp Generation | PASS |
| Monotonicity Test | PASS |
| Requested Waiting Time | 100 ms |
| Measured Elapsed Time | 101.487889 ms |
| Elapsed Time Test | PASS |
| Clock is Steady | true |
| Nominal Clock Period | 1 ns |
| Minimum Observed Difference | 69 ns |
| Repeated Clock Measurements | 10000 |
| Repeated Clock Test | PASS |
| Exit Code | 0 |

The minimum observed difference is not interpreted
as the exact hardware clock resolution.

## 8. Baseline Measurement Experiment

### Experimental Configuration

| Parameter | Value |
|---|---|
| Environment | Ubuntu 22.04 / WSL2 |
| Transport Protocol | UDP |
| Destination | 127.0.0.1 |
| Port | 9000 |
| Payload Size | 20 bytes |
| Clock Source | steady_clock |
| Measurement Count | 10 |
| Simulated Jitter | Disabled |
| Simulated Clock Skew | Disabled |

### Raw Measurements

| Measurement | Time Difference (ns) |
|---:|---:|
| 1 | 146824 |
| 2 | 288511 |
| 3 | 231704 |
| 4 | 268817 |
| 5 | 202388 |
| 6 | 202751 |
| 7 | 213763 |
| 8 | 192716 |
| 9 | 213996 |
| 10 | 227767 |

### Statistical Results

| Metric | Value (ns) |
|---|---:|
| Minimum | 146824 |
| Maximum | 288511 |
| Mean | 218923.7 |
| Median | 213879.5 |
| Range | 141687 |
| Sample Standard Deviation | 39503.002221 |

The coefficient of variation is approximately 18.04%.

All observed timestamp differences were below
one millisecond.

## 9. Experimental Interpretation

The baseline experiment demonstrates that
application-level UDP timestamp differences vary
even without explicitly simulated network jitter.

Possible contributing factors include operating system
scheduling, socket processing, serialization overhead,
and timestamp acquisition overhead.

These preliminary measurements provide a reference
for subsequent controlled simulation experiments.

## 10. Experimental Data

- data/day05_baseline_measurements.csv
- results/day05_baseline_statistics.csv

The files contain manually recorded measurements
and calculated descriptive statistics.

Automatic CSV logging is planned for a later stage.

## 11. Current Limitations

- Only ten baseline measurements were collected.
- The sender transmits a single probe per execution.
- The receiver processes a single datagram per execution.
- Sequence numbers are currently fixed.
- Virtual clock rates are not implemented yet.
- Controlled network jitter is not implemented yet.
- Timestamp differences include software and operating
  system overhead.
- Pure network delay is not isolated.
- Clock skew has not been estimated.
- Results are specific to the current test environment.

## 12. Conclusion

Dynamic timestamp generation and signed timestamp
difference calculation have been successfully
implemented and tested.

The next development stage will introduce virtual
clocks with configurable clock rates.
