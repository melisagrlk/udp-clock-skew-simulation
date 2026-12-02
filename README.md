Clock-Skew-Based Device Identification over UDP
A Single-Computer Simulation Study
Overview
This project is developed for the Data Communications and Computer Networks course.

The main objective is to investigate clock-skew estimation and virtual device identification using UDP timestamp measurements in a single-computer simulation environment.

Multiple virtual devices with configurable clock rates will be simulated on the same physical computer. Timestamp measurements will be collected and analyzed to estimate clock skew and evaluate virtual device classification performance.
Project Objectives
- Implement a lightweight 20-byte UDP probe protocol.
- Simulate multiple virtual devices with configurable clock rates.
- Collect timestamp measurements and store them in CSV files.
- Investigate the effects of simulated network jitter.
- Evaluate clock-skew estimation using window-minimum filtering and Ordinary Least Squares (OLS) regression.
- Evaluate virtual device classification using stored simulated clock profiles.
- Analyze estimation accuracy, repeatability, and classification performance.
Technologies
- C++17
- POSIX Sockets
- UDP
- Linux / WSL2
- CMake (planned)
- Git and GitHub
Development Environment
  Component             Specification
  Host Operating System     Windows 11
Development Environment   Ubuntu 22.04 / WSL2
Architecture              x86_64
Compiler                  G++ 11.4.0
C++ Standard              C++17
Host Byte Order           Little-endian
Network Byte Order        Big-endian
Transport Protocol        UDP
IP Address                127.0.0.1
Port                      9000
Project Structure
  Directory   Description
  src/            C++ source files
include/        Header files
tests/          Unit and integration tests
data/           Raw simulation measurements
results/        Experimental results
docs/           Technical documentation
build/          Generated executable files (ignored by Git)
Current File Structure
udp-clock-skew-simulation/
├── include/
│   ├── probe_packet.hpp
│   ├── serialization.hpp
│   └── timestamp.hpp
├── src/
│   ├── udp_sender.cpp
│   ├── udp_receiver.cpp
│   ├── serialization.cpp
│   └── timestamp.cpp
├── tests/
│   ├── test_probe_packet.cpp
│   ├── test_byte_order.cpp
│   ├── test_serialization.cpp
│   ├── test_deserialization.cpp
│   ├── test_invalid_packet.cpp
│   └── test_timestamp.cpp
├── docs/
│   ├── probe-protocol.md
│   ├── serialization-and-validation.md
│   └── timestamp-and-time-measurement.md
├── data/
│   └── day05_baseline_measurements.csv
├── results/
│   └── day05_baseline_statistics.csv
├── build/
├── .gitignore
└── README.md
System Architecture
The current implementation consists of a UDP sender, a UDP receiver, a shared serialization module, and a shared timestamp module.
UDP Sender
    |
    v
ProbePacket Structure + Sender Timestamp
    |
    v
Serialization
    |
    v
20-byte Binary Payload
    |
    v
UDP Loopback (127.0.0.1:9000)
    |
    v
UDP Receiver (recvfrom)
    |
    v
Receiver Timestamp Acquisition
    |
    v
Packet Length Validation
    |
    v
Deserialization
    |
    v
Decoded ProbePacket
    |
    v
Timestamp Range Validation
    |
    v
Signed Time Difference Calculation
Custom UDP Probe Protocol
The project implements a fixed-size 20-byte binary application-layer probe protocol.
Packet Format
  Field          Data Type   Offset   Size
  Device ID          uint32_t        0            4 bytes
Sequence Number    uint32_t        4            4 bytes
Sender Timestamp   uint64_t        8            8 bytes
Reserved           uint32_t        16           4 bytes
Total                                           20 bytes
Field Descriptions
- Device ID: Identifies the simulated device for data grouping and ground-truth evaluation. It is not used as a classification feature.
- Sequence Number: Supports future packet loss, duplication, and ordering analysis.
- Sender Timestamp: Stores the dynamically generated sender timestamp in nanoseconds.
- Reserved: Reserved for future protocol extensions. Currently set to zero during normal transmission.
Packet Size Analysis
  Component         Size
  Application Payload   20 bytes
UDP Header            8 bytes
Total UDP Datagram    28 bytes

The IP header is not included in this calculation.
Memory Alignment and Padding
The ProbePacket structure occupies 24 bytes on the current development platform due to memory alignment and padding.

  Property            Measured Value
  Expected Wire Size      20 bytes
Actual Structure Size   24 bytes
Structure Alignment     8 bytes
Padding                 4 bytes

Explicit serialization is used to prevent memory padding from being transmitted over the network.
Serialization and Deserialization
The project uses explicit big-endian serialization to convert the ProbePacket structure into a fixed-size 20-byte binary representation.
Serialization
The serialize() function:
- Converts integer fields into big-endian byte sequences.
- Uses bitwise shift and masking operations.
- Excludes memory padding.
- Produces a fixed-size ProbeBuffer.
Deserialization
The deserialize() function:
- Reconstructs integer values from binary data.
- Uses left shift and bitwise OR operations.
- Restores the original ProbePacket field values.
Both functions are implemented in the shared serialization module.
Packet Validation
The UDP receiver validates the received payload length before performing deserialization.

Only datagrams with a payload length of exactly 20 bytes pass the current length validation.

Datagrams with other payload lengths are rejected.

The receiver also checks that both timestamps fit within the nonnegative int64_t range before signed subtraction. Other field semantics are not validated.
Timestamp Generation and Time Measurement
The shared timestamp module (include/timestamp.hpp and src/timestamp.cpp) uses std::chrono::steady_clock to generate nanosecond timestamps through get_timestamp_ns().
- The sender captures its timestamp immediately before serialization.
- The receiver captures its timestamp immediately after recvfrom() returns.
- Both processes use the same monotonic clock source in the current Linux/WSL2 environment.
- The receiver validates the timestamp range before converting to signed 64-bit integers.
- The signed time difference is calculated as receiver_timestamp - sender_timestamp after conversion to int64_t.
- Results are displayed in nanoseconds, microseconds, and milliseconds.
The measured difference includes serialization, socket processing, scheduling and timestamp acquisition overhead. It is not isolated network delay or a clock-skew estimate.
Build and Run
Requirements
- Ubuntu/Linux or WSL2
- G++ with C++17 support
- POSIX sockets
Create Build Directory
mkdir -p build
Build UDP Sender
g++ -std=c++17 -Wall -Wextra -Wpedantic -Iinclude src/udp_sender.cpp src/serialization.cpp src/timestamp.cpp -o build/udp_sender
Build UDP Receiver
g++ -std=c++17 -Wall -Wextra -Wpedantic -Iinclude src/udp_receiver.cpp src/serialization.cpp src/timestamp.cpp -o build/udp_receiver
Run UDP Receiver
Open Terminal 1 and execute:
./build/udp_receiver
Run UDP Sender
Open Terminal 2 and execute:
./build/udp_sender
The sender transmits a 20-byte binary UDP probe to the receiver through the local loopback interface.
Example Sender Output
Binary UDP probe sent.
Device ID: 1
Sequence number: 5
Sender timestamp: 1730035663112
Reserved: 0
Sent bytes: 20
Example Receiver Output
Binary UDP Receiver started.
Listening on 127.0.0.1:9000

Binary UDP probe received.
Received bytes: 20
Device ID: 1
Sequence number: 5
Sender timestamp: 1730035663112 ns
Receiver timestamp: 1730035809936 ns
Time difference: 146824 ns
Time difference: 146.824 us
Time difference: 0.146824 ms
Reserved: 0
These are observed example outputs. Timestamps are generated dynamically and will differ between executions.
Testing
The project includes unit testing, integration testing, boundary value testing, regression testing, and negative testing.
1. Probe Packet Test
g++ -std=c++17 -Wall -Wextra -Iinclude tests/test_probe_packet.cpp -o build/test_probe_packet

./build/test_probe_packet
2. Byte Order Test
g++ -std=c++17 -Wall -Wextra tests/test_byte_order.cpp -o build/test_byte_order

./build/test_byte_order
Expected output:
Original value: 0x12345678
Host memory order: 78 56 34 12
Network byte order: 12 34 56 78
3. Serialization Test
g++ -std=c++17 -Wall -Wextra -Iinclude src/serialization.cpp tests/test_serialization.cpp -o build/test_serialization

./build/test_serialization
Expected output:
Struct size: 24 bytes
Serialized size: 20 bytes
Serialized packet:
12 34 56 78 00 00 00 05 11 22 33 44 55 66 77 88 00 00 00 00
Serialization test: PASSED
4. Deserialization Test
g++ -std=c++17 -Wall -Wextra -Iinclude src/serialization.cpp tests/test_deserialization.cpp -o build/test_deserialization

./build/test_deserialization
Expected output:
Known byte test: PASSED
Round-trip test: PASSED
Boundary value test: PASSED

All deserialization tests passed.
5. Invalid Packet Test
Build the test program:
g++ -std=c++17 -Wall -Wextra -Wpedantic tests/test_invalid_packet.cpp -o build/test_invalid_packet
Start the receiver in Terminal 1:
./build/udp_receiver
Send a test packet from Terminal 2:
./build/test_invalid_packet 19
Restart the receiver before each additional test.

Additional test sizes:
./build/test_invalid_packet 0
./build/test_invalid_packet 21
./build/test_invalid_packet 24
./build/test_invalid_packet 2048
Each command must be executed with a newly started receiver instance.
6. Timestamp Test
g++ -std=c++17 -Wall -Wextra -Wpedantic -pthread -Iinclude src/timestamp.cpp tests/test_timestamp.cpp -o build/test_timestamp
./build/test_timestamp
The test checks timestamp generation, monotonicity, elapsed time after a 100 ms wait, and 10,000 repeated timestamp measurements. It also reports the nominal clock period and minimum observed positive difference.
Test Results
Unit and Integration Tests
  Test                        Result
  Basic UDP Communication         PASS
Probe Packet Structure          PASS
Memory Alignment Verification   PASS
Byte Order Verification         PASS
Serialization                   PASS
Known Byte Sequence             PASS
Round-trip                      PASS
Boundary Values                 PASS
Serialization Regression        PASS
Binary UDP Integration          PASS
Packet Length Validation Results
  Sent Bytes   Reported Bytes   Behavior   Result
  0                0                    Rejected       PASS
19               19                   Rejected       PASS
20               20                   Accepted       PASS
21               21                   Rejected       PASS
24               24                   Rejected       PASS
2048             1024                 Rejected       PASS

The 2048-byte datagram is truncated because the receiver buffer has a capacity of 1024 bytes.

The truncated datagram is correctly rejected.

All executed tests produced the expected results.
Day 5 Timestamp Test Results
  Parameter                                   Observed result
  Monotonicity                                PASS
Requested waiting time                      100 ms
Measured elapsed time                       101.487889 ms
Elapsed time test                           PASS
Clock is steady                             true
Nominal clock period                        1 ns
Minimum observed positive difference        69 ns
Repeated clock test (10,000 measurements)   PASS
Exit code                                   0
Dynamic sender/receiver integration         PASS

The minimum observed difference is not a direct measurement of hardware clock resolution. The Day 4 regression tests on the updated build are pending confirmation.
Baseline UDP Time Measurement Experiment
Ten manually recorded measurements were collected using 20-byte UDP probes on 127.0.0.1:9000, without simulated jitter or clock skew.

  Metric                               Value
  Measurement count                       10
Minimum                         146.824 us
Maximum                         288.511 us
Mean                           218.9237 us
Median                         213.8795 us
Range                           141.687 us
Sample standard deviation     39.503002 us
Coefficient of variation            18.04%

All ten measured differences were below 1 ms. These preliminary measurements demonstrate variability in application-level timing under the current test conditions, not general UDP performance.

Experiment files (to be saved during Day 5 documentation):
- [Raw measurements](data/day05_baseline_measurements.csv)
- [Descriptive statistics](results/day05_baseline_statistics.csv)
Automatic CSV logging remains planned for Day 8.
Planned Clock-Skew Estimation Methodology
The following workflow includes implemented and planned components:
1. Generate sender and receiver timestamps (implemented).
2. Simulate virtual devices with configurable clock rates.
3. Collect timestamp measurements.
4. Store measurement data in CSV files.
5. Normalize timestamp measurements.
6. Introduce controlled simulated network jitter.
7. Apply window-minimum filtering.
8. Estimate clock skew using OLS regression.
9. Construct simulated device clock profiles.
10. Perform virtual device classification.
11. Evaluate estimation and classification performance.
Development Roadmap
Checked items indicate implemented technical milestones; Day 5 final regression and Git push are pending.
- [x] Day 1 - Repository initialization and development environment
- [x] Day 2 - Basic UDP sender and receiver
- [x] Day 3 - Custom 20-byte UDP probe protocol
- [x] Day 4 - Serialization, deserialization, and packet validation
- [x] Day 5 - Timestamp generation and time measurement
- [ ] Day 6 - Virtual clock simulation
- [ ] Day 7 - Multiple virtual devices
- [ ] Day 8 - CSV measurement logging
- [ ] Day 9 - Network jitter simulation
- [ ] Day 10 - Window-minimum filtering
- [ ] Day 11 - OLS clock-skew estimation
- [ ] Day 12 - Virtual device classification
- [ ] Day 13 - Experimental evaluation
- [ ] Day 14 - Graphs and results analysis
- [ ] Day 15 - Final report and documentation
Current Project Status
The UDP communication infrastructure and binary probe protocol have been successfully implemented and tested.

Dynamic timestamps and signed time-difference calculations have been implemented and tested. Ten preliminary baseline measurements have been collected. Day 5 documentation, regression verification and Git synchronization remain to be finalized.

The next development stage focuses on virtual clock simulation.
Current Limitations
- The sender currently transmits a single probe.
- The receiver currently processes a single datagram.
- Virtual clock simulation is not implemented yet.
- The receive buffer is limited to 1024 bytes.
- The original length of truncated datagrams is not reported.
- Packet validation checks payload length and timestamp range; other field semantics are not validated.
- Sequence numbers are fixed.
- Only ten baseline measurements have been collected.
- Automatic CSV logging and controlled jitter are not implemented yet.
- Pure network delay is not isolated and clock skew has not yet been estimated.
- Communication is restricted to the local loopback interface.
Project Scope
This project is a controlled single-computer simulation study.

Virtual devices will be represented by software processes with configurable simulated clock rates.

The project investigates the feasibility and performance of clock-skew estimation and classification under controlled simulation conditions.

It does not claim to identify real physical devices or demonstrate hardware-level clock fingerprint uniqueness.
Technical Documentation
- [Custom UDP Probe Protocol](docs/probe-protocol.md)
- [Serialization and Packet Validation](docs/serialization-and-validation.md)
- [Timestamp Generation and Time Measurement](docs/timestamp-and-time-measurement.md)
References
Kohno, T., Broido, A., and Claffy, K. C. (2005). Remote Physical Device Fingerprinting. IEEE Symposium on Security and Privacy.
Academic Purpose
This repository is developed as an academic project for the Data Communications and Computer Networks course.
