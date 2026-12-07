# Virtual Clock Model and UDP Integration

## 1. Objective

The objective of Day 6 is to implement a configurable
virtual clock model for simulating different device
clock characteristics on a single physical computer.

The model supports:

- Positive clock skew
- Negative clock skew
- Zero clock skew
- Positive clock offset
- Negative clock offset
- Combined skew and offset

## 2. Clock Concepts

### Clock Offset

Clock offset is the time difference between two clocks
at a specific instant.

### Clock Skew

Clock skew is the difference between the rates at which
two clocks advance.

Clock skew is expressed in parts per million (ppm).

### Clock Drift

Clock drift refers to changes in clock skew over time.

The current simulation assumes constant clock skew.
Time-varying clock drift is not implemented.

## 3. Mathematical Model

The virtual clock is defined as:

    C(t) = t0 + alpha * (t - t0) + beta

Where:

- C(t): Virtual timestamp
- t: Current reference timestamp
- t0: Initial reference timestamp
- alpha: Clock rate
- beta: Clock offset in nanoseconds

The clock rate is calculated as:

    alpha = 1 + skew_ppm / 1000000

The accumulated clock error is:

    clock_error = (alpha - 1) * elapsed_time + beta

## 4. Software Architecture

The virtual clock module consists of:

- include/virtual_clock.hpp
- src/virtual_clock.cpp
- tests/test_virtual_clock.cpp

The module uses the existing timestamp utility based
on std::chrono::steady_clock.

### Public Interface

| Function | Purpose |
|---|---|
| VirtualClock() | Initialize clock configuration |
| now_ns() | Generate current virtual timestamp |
| timestamp_at() | Calculate timestamp at a given reference time |
| get_skew_ppm() | Return configured clock skew |
| get_offset_ns() | Return configured clock offset |
| get_clock_rate() | Return clock rate |
| get_reference_start_ns() | Return initial reference timestamp |

The implementation uses long double arithmetic and
rounds the calculated timestamp to integer nanoseconds.

## 5. Input Validation

The implementation rejects:

- Non-finite clock skew values
- Non-positive clock rates
- Reference timestamps preceding clock initialization
- Virtual timestamps outside the uint64_t range

The sender also validates command-line arguments.

## 6. UDP Sender Integration

The UDP sender now generates timestamps using:

    packet.sender_timestamp = virtual_clock.now_ns();

The receiver continues to use the reference clock.

The existing 20-byte UDP probe packet format remains
unchanged.

Communication configuration:

- Protocol: UDP
- Address: 127.0.0.1
- Port: 9000
- Payload size: 20 bytes

### Command-Line Interface

    ./build/udp_sender [skew_ppm offset_ns]

Example configurations:

    ./build/udp_sender 0 0
    ./build/udp_sender 25 0
    ./build/udp_sender -15 0
    ./build/udp_sender 0 5000000
    ./build/udp_sender 0 -5000000
    ./build/udp_sender 25 5000000

The default configuration is zero skew and zero offset.

A nominal waiting period of 30 seconds is used to
allow clock skew to accumulate before transmission.

This waiting period is temporary and will be replaced
by continuous packet transmission in a later stage.

## 7. Unit Testing

| Test | Result |
|---|---|
| Zero skew | PASSED |
| Positive skew | PASSED |
| Negative skew | PASSED |
| Positive offset | PASSED |
| Negative offset | PASSED |
| Combined skew and offset | PASSED |
| Clock rate | PASSED |
| Monotonicity | PASSED |
| Invalid skew | PASSED |
| Invalid reference time | PASSED |
| Long duration (20 minutes) | PASSED |
| Timestamp overflow | PASSED |

Total tests: 12

Passed: 12

Failed: 0

Exit code: 0

The long-duration unit test uses a synthetic reference
timestamp rather than waiting for 20 minutes.

## 8. UDP Integration Experiments

Six experiments were conducted using different clock
configurations.

Each experiment transmitted one UDP probe packet.

| ID | Skew (ppm) | Offset (ms) | Theoretical error (ns) | Measured difference (ns) |
|---|---:|---:|---:|---:|
| E1 | 25 | 0 | 750000 | -58050 |
| E2 | 0 | 0 | 0 | 669402 |
| E3 | -15 | 0 | -450000 | 829037 |
| E4 | 0 | 5 | 5000000 | -4770457 |
| E5 | 0 | -5 | -5000000 | 5386190 |
| E6 | 25 | 5 | 5750000 | -5008502 |

The theoretical clock errors are calculated using
the nominal waiting period of 30 seconds.

## 9. Estimated Communication and Processing Time

The measured time difference is defined as:

    D = receiver_timestamp - sender_timestamp

The approximate measurement model is:

    D = d - clock_error

Therefore:

    d = D + clock_error

Where d represents the estimated communication
and processing time.

| Experiment | Estimated time (ns) |
|---|---:|
| E1 | 691950 |
| E2 | 669402 |
| E3 | 379037 |
| E4 | 229543 |
| E5 | 386190 |
| E6 | 741498 |

Summary:

- Minimum: 229543 ns
- Maximum: 741498 ns
- Mean: 516270 ns
- Range: 511955 ns

These values are model-based estimates rather than
independent measurements of network latency.

## 10. Command-Line Argument Validation

| Test | Result | Exit code |
|---|---|---:|
| Missing argument | PASSED | 1 |
| Invalid numeric argument | PASSED | 1 |
| Non-numeric argument | PASSED | 1 |
| Invalid clock skew | PASSED | 1 |
| NaN | PASSED | 1 |
| Invalid offset | PASSED | 1 |
| Offset overflow | PASSED | 1 |

All seven invalid input configurations were rejected.

## 11. Experimental Data

Raw experiment results:

    data/day06_virtual_clock_experiments.csv

Summary statistics:

    results/day06_virtual_clock_statistics.csv

## 12. Limitations

- All experiments run on a single physical computer.
- Clock skew is simulated rather than measured from
  independent hardware oscillators.
- Clock skew remains constant during each experiment.
- Time-varying clock drift is not implemented.
- Only one packet is transmitted per experiment.
- Communication and processing times are variable.
- The actual waiting duration may exceed 30 seconds.
- Clock skew estimation is not implemented yet.
- Device classification is not implemented yet.
- No conclusions about physical device uniqueness
  can be drawn from these experiments.

## 13. Conclusion

The configurable virtual clock module was successfully
implemented, tested, and integrated with the UDP sender.

The unit tests and preliminary UDP experiments support
the expected behavior of the mathematical clock model.

The next development stage will introduce multiple
virtual devices and repeated UDP probe transmission
to generate timestamp sequences for clock skew
estimation.
