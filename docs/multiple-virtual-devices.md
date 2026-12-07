# Multiple Virtual Devices and Sequence Validation

## 1. Objective

The objective of Day 7 is to extend the single-device UDP simulation
into a multiple-device communication system.

The implementation supports:

- Multiple independent sender processes
- Configurable virtual clocks
- Repeated UDP probe transmission
- Multi-packet reception
- Per-device packet statistics
- Duplicate packet detection
- Out-of-order packet detection
- Sequence gap detection
- Missing sequence tracking

## 2. System Architecture

Four virtual devices communicate with a central UDP receiver
on a single physical computer.

    Virtual Device 1 ----\
    Virtual Device 2 -----\
                           ---> UDP Receiver
    Virtual Device 3 -----/
    Virtual Device 4 ----/

Each sender process maintains its own:

- Device ID
- VirtualClock instance
- Clock skew
- Clock offset
- Sequence number
- UDP socket
- Transmission schedule

All communication takes place over the loopback interface.

Destination: 127.0.0.1
UDP port: 9000
Application payload: 20 bytes

The virtual devices do not represent independent physical hardware.

## 3. Virtual Device Configuration

| Device ID | Clock Skew (ppm) | Clock Rate | Offset (ns) |
|-----------|------------------|------------|-------------|
| 1 | +25 | 1.000025 | 0 |
| 2 | -15 | 0.999985 | 0 |
| 3 | +50 | 1.000050 | 0 |
| 4 | -40 | 0.999960 | 0 |

Each device uses a separate VirtualClock instance.

The configured clock skew values are simulation parameters,
not measured hardware characteristics.

## 4. Sender Configuration

The sender accepts five command-line arguments:

    ./build/udp_sender device_id skew_ppm offset_ns packet_count interval_ms

Example:

    ./build/udp_sender 1 25 0 600 100

This configuration represents:

- Device ID: 1
- Clock skew: +25 ppm
- Clock offset: 0 ns
- Packet count: 600
- Transmission interval: 100 ms

The sender also supports default configuration when no
arguments are supplied.

### 4.1 Argument Validation

The sender validates:

- Positive device ID
- Finite clock skew
- Positive virtual clock rate
- Valid signed clock offset
- Positive packet count
- Positive transmission interval

The packet count is limited to 100000.

The transmission interval is limited to 60000 milliseconds.

Seven negative argument tests were performed successfully.

## 5. Repeated Packet Transmission

The sender generates multiple UDP probe packets using a loop.

Sequence numbers start at 1 and increase for each transmission.

The VirtualClock instance is created before the transmission loop
to preserve the accumulated clock error.

The sender timestamp is generated using:

    virtual_clock.now_ns()

Packet scheduling uses the reference monotonic clock and:

    std::this_thread::sleep_until()

Absolute scheduling reduces the accumulation of scheduling errors
compared with repeatedly sleeping for a relative interval.

Operating system scheduling can still introduce timing variation.

A successful sendto() call does not independently guarantee
successful packet delivery.

## 6. Multi-Packet Receiver

The receiver accepts two command-line arguments:

    ./build/udp_receiver expected_packets timeout_seconds

Example:

    ./build/udp_receiver 2400 60

The receiver continues processing incoming UDP datagrams until
the expected number of unique packets is reached or a receive
timeout occurs.

The socket receive timeout is configured using SO_RCVTIMEO.

The timeout applies to individual blocking receive operations,
not to the total experiment duration.

The receiver records:

- Device ID
- Sequence number
- Sender timestamp
- Receiver timestamp
- Signed timestamp difference
- Received payload size
- Sequence status

The timestamp difference is calculated as:

    difference = receiver_timestamp - sender_timestamp

This difference includes virtual clock error and communication
and processing effects.

It is not an isolated measurement of network latency.

## 7. Packet Sequence Validation

Sequence validation is performed independently for each device.

The receiver tracks previously observed sequence numbers and
the highest observed sequence number.

### 7.1 In-Order Packet

Example:

    1, 2, 3, 4, 5

Packets arrive in their expected sequence order.

### 7.2 Duplicate Packet

Example:

    1, 2, 3, 2, 4

The second occurrence of sequence number 2 is classified as
DUPLICATE.

Duplicate packets do not increase the unique packet counter.

### 7.3 Sequence Gap

Example:

    1, 2, 5, 6

Sequence numbers 3 and 4 are missing.

The arrival of sequence number 5 creates a sequence gap event.

### 7.4 Out-of-Order Packet

Example:

    1, 2, 4, 3, 5

Sequence number 3 arrives after sequence number 4.

It is classified as OUT_OF_ORDER.

The final number of missing sequences is zero because all
sequence numbers from 1 to 5 were eventually received.

### 7.5 Missing Sequence Calculation

For positive sequence numbers starting at 1:

    missing_sequences = highest_sequence - unique_sequence_count

A sequence gap does not necessarily indicate permanent packet loss.

The calculation cannot identify missing trailing packets beyond
the highest observed sequence number without additional information.

Sequence tracking assumes that each device uses a continuous
sequence space within a receiver session.

## 8. Controlled Sequence Tests

The controlled test utility is:

    tests/test_sequence_packets.cpp

Example:

    ./build/test_sequence_packets 1 1 2 4 3 4 5

The first argument represents the device ID.

The remaining arguments represent the sequence numbers to transmit.

### Test Results

| Test | Valid | Unique | Duplicate | Out-of-Order | Gap | Missing |
|------|-------|--------|-----------|--------------|-----|---------|
| Normal | 5 | 5 | 0 | 0 | 0 | 0 |
| Duplicate | 8 | 5 | 3 | 0 | 0 | 0 |
| Sequence Gap | 4 | 4 | 0 | 0 | 1 | 2 |
| Out-of-Order | 5 | 5 | 0 | 1 | 1 | 0 |
| Mixed | 6 | 5 | 1 | 1 | 1 | 0 |

All five controlled sequence tests passed.

The missing sequence numbers in the controlled gap test were
intentionally omitted. They do not represent measured network loss.

## 9. Multiple Device Experiments

Three experiments were conducted with four concurrent sender
processes.

All devices used a nominal transmission interval of 100 ms.

| Experiment | Devices | Packets per Device | Total Packets |
|------------|---------|--------------------|---------------|
| E1 | 4 | 10 | 40 |
| E2 | 4 | 100 | 400 |
| E3 | 4 | 600 | 2400 |

Nominal transmission durations:

- E1: 0.9 seconds
- E2: 9.9 seconds
- E3: 59.9 seconds

These durations represent the scheduled interval between the
first and last transmissions.

They are not exact measured experiment runtimes.

## 10. Experimental Results

| Metric | E1 | E2 | E3 |
|--------|----|----|----|
| Expected packets | 40 | 400 | 2400 |
| Valid packets | 40 | 400 | 2400 |
| Unique packets | 40 | 400 | 2400 |
| Unique device IDs | 4 | 4 | 4 |
| Invalid packets | 0 | 0 | 0 |
| Duplicate packets | 0 | 0 | 0 |
| Out-of-order packets | 0 | 0 | 0 |
| Gap events | 0 | 0 | 0 |
| Missing sequences | 0 | 0 | 0 |
| Delivery rate (%) | 100 | 100 | 100 |

Total expected packets: 2840

Total received unique packets: 2840

All four devices delivered their expected sequence numbers
in each experiment.

No packet loss, duplication, or reordering was observed in
these three loopback experiments.

These results do not imply that UDP guarantees reliable delivery.

## 11. Expected Clock Skew Behavior

Under the ideal virtual clock model, a faster sender clock
produces a decreasing receiver-minus-sender timestamp difference.

A slower sender clock produces an increasing difference.

For approximately 60 seconds, the theoretical accumulated
clock errors are:

| Device | Skew (ppm) | Theoretical Clock Error (ms) |
|--------|------------|------------------------------|
| 1 | +25 | +1.5 |
| 2 | -15 | -0.9 |
| 3 | +50 | +3.0 |
| 4 | -40 | -2.4 |

These are theoretical clock errors, not measured timestamp
differences.

Clock skew estimation will be implemented in a later stage.

## 12. Data and Result Files

Raw experiment logs:

    data/day07/

Receiver logs:

    E1_receiver.log
    E2_receiver.log
    E3_receiver.log

Separate sender logs are generated for each device and experiment.

Result files:

    results/day07_multiple_device_experiments.csv
    results/day07_sequence_validation_tests.csv

## 13. Limitations

- All experiments use a single physical computer.
- Virtual devices share the same underlying reference clock.
- Clock skew values are artificially configured.
- Clock rates remain constant during each experiment.
- Controlled network jitter is not implemented yet.
- Automatic CSV logging is not implemented yet.
- Timestamp differences include processing and scheduling effects.
- Device ID is used for grouping and ground truth, not as a
  clock-based classification feature.
- Clock skew estimation and classification are not implemented yet.

## 14. Conclusion

Day 7 successfully extended the simulation to support multiple
concurrent virtual devices, repeated probe transmission,
multi-packet reception, and packet sequence validation.

Five controlled sequence tests and three multiple-device
experiments were completed successfully.

The next stage is automatic CSV data logging to prepare
timestamp measurements for subsequent filtering, regression,
and device classification.
