Clock-Skew-Based Device Identification over UDP
A Single-Computer Simulation Study
Overview
This academic project for the Data Communications and Computer Networks course investigates clock-skew estimation and virtual device identification using UDP timestamp measurements on a single physical computer. Configurable software clocks simulate different device clock rates; physical hardware fingerprint uniqueness is outside the scope.
Project Objectives
- Implement a lightweight 20-byte UDP probe protocol.
- Simulate multiple virtual devices with configurable clock rates.
- Collect timestamp measurements and store them in CSV files.
- Investigate controlled simulated network jitter.
- Evaluate window-minimum filtering and Ordinary Least Squares (OLS) clock-skew estimation.
- Evaluate classification using simulated clock profiles, estimation accuracy and repeatability.
Technologies and Development Environment
C++17, POSIX sockets, UDP, Linux/WSL2, Git and GitHub. CMake integration is planned.
Component	Specification
Host OS	Windows 11
Development environment	Ubuntu 22.04 / WSL2
Architecture	x86_64
Compiler	G++ 11.4.0
Host byte order	Little-endian
Network byte order	Big-endian
Transport	UDP
Address	127.0.0.1
Port	9000


Project Structure
udp-clock-skew-simulation/
├── include/
│   ├── probe_packet.hpp
│   ├── serialization.hpp
│   ├── timestamp.hpp
│   └── virtual_clock.hpp
├── src/
│   ├── udp_sender.cpp
│   ├── udp_receiver.cpp
│   ├── serialization.cpp
│   ├── timestamp.cpp
│   └── virtual_clock.cpp
├── tests/
│   ├── test_probe_packet.cpp
│   ├── test_byte_order.cpp
│   ├── test_serialization.cpp
│   ├── test_deserialization.cpp
│   ├── test_invalid_packet.cpp
│   ├── test_timestamp.cpp
│   └── test_virtual_clock.cpp
├── docs/
│   ├── probe-protocol.md
│   ├── serialization-and-validation.md
│   ├── timestamp-and-time-measurement.md
│   └── virtual-clock-model.md
├── data/
│   ├── day05_baseline_measurements.csv
│   └── day06_virtual_clock_experiments.csv
├── results/
│   ├── day05_baseline_statistics.csv
│   └── day06_virtual_clock_statistics.csv
├── build/                  # Generated files, ignored by Git
├── .gitignore
└── README.md
System Architecture
Reference clock (steady_clock)
          |
          v
VirtualClock (skew, offset)
          |
          v
UDP Sender -> ProbePacket -> Serialization
          |
          v
20-byte UDP payload (127.0.0.1:9000)
          |
          v
UDP Receiver (recvfrom)
          |
          v
Reference timestamp acquisition
          |
          v
Length validation -> Deserialization
          |
          v
Timestamp range validation -> Signed time difference
Custom UDP Probe Protocol
Field	Data type	Byte offset	Size
Device ID	uint32_t	0	4 bytes
Sequence Number	uint32_t	4	4 bytes
Sender Timestamp	uint64_t	8	8 bytes
Reserved	uint32_t	16	4 bytes
Total			20 bytes


Device ID is intended for grouping and ground-truth evaluation, not as a classification feature. Sequence Number supports future loss, duplication and ordering analysis. Sender Timestamp stores virtual time in nanoseconds. Reserved is currently zero.

The application payload is 20 bytes; the UDP header adds 8 bytes, giving a 28-byte UDP datagram excluding the IP header.
Memory Alignment and Padding
Property	Observed value
Wire size	20 bytes
Structure size	24 bytes
Alignment	8 bytes
Padding	4 bytes


Explicit serialization prevents structure padding from being transmitted.
Serialization and Deserialization
serialize() converts integer fields to big-endian byte sequences using shifts and masks, producing a fixed-size ProbeBuffer. deserialize() reconstructs fields using left shifts and bitwise OR. Both are implemented in the shared serialization module.
Packet Validation
The receiver accepts only 20-byte payloads for deserialization. Both timestamps must fit in the nonnegative int64_t range before signed subtraction. Other field semantics are not currently validated. The 1024-byte receive buffer can truncate larger datagrams, which are still rejected.
Timestamp Generation and Time Measurement
get_timestamp_ns() in the shared timestamp module uses std::chrono::steady_clock. Both processes share the monotonic reference clock in the current Linux/WSL2 environment. The sender now obtains virtual time immediately before serialization; the receiver obtains reference time immediately after recvfrom() returns.

The receiver computes D = receiver_timestamp - sender_timestamp using signed 64-bit arithmetic and displays nanoseconds, microseconds and milliseconds. The difference includes clock effects, serialization, socket processing, scheduling and timestamp acquisition overhead. It is not isolated network latency or a clock-skew estimate.
Virtual Clock Model
Clock offset is the difference between clock readings at an instant. Clock skew is a difference in clock rates, expressed in ppm. Clock drift, in the terminology used here, is variation in skew over time; the current model assumes constant skew.
alpha = 1 + skew_ppm / 1000000
C(t) = t0 + alpha * (t - t0) + beta
clock_error = C(t) - t = (alpha - 1) * (t - t0) + beta
t0 is the initial reference timestamp, t is the current reference timestamp, alpha is the clock rate and beta is the configured offset in nanoseconds. Applying skew to elapsed time avoids scaling the absolute reference epoch. At +25 ppm, the nominal accumulated error after 30 seconds is +750000 ns; at -15 ppm it is -450000 ns.
Interface	Purpose
VirtualClock(skew_ppm, offset_ns)	Initialize clock configuration
now_ns()	Generate current virtual timestamp
timestamp_at(reference_ns)	Calculate virtual time at a supplied reference time
get_skew_ppm()	Return configured skew
get_offset_ns()	Return configured offset
get_clock_rate()	Return clock rate
get_reference_start_ns()	Return initial reference timestamp


The implementation uses long double arithmetic and rounds to integer nanoseconds. It rejects non-finite skew, non-positive clock rates, reference times before initialization and virtual timestamps outside the uint64_t range. The receiver imposes the additional signed timestamp range restriction described above.
Build and Run
Requirements: Ubuntu/Linux or WSL2, G++ with C++17 support and POSIX sockets.
mkdir -p build
g++ -std=c++17 -Wall -Wextra -Wpedantic -pthread -Iinclude src/udp_sender.cpp src/serialization.cpp src/timestamp.cpp src/virtual_clock.cpp -o build/udp_sender
g++ -std=c++17 -Wall -Wextra -Wpedantic -Iinclude src/udp_receiver.cpp src/serialization.cpp src/timestamp.cpp -o build/udp_receiver
Terminal 1:
./build/udp_receiver
Terminal 2:
./build/udp_sender 25 0
Command-Line Arguments
./build/udp_sender [skew_ppm offset_ns]
Supply both arguments or neither. Defaults are zero skew and zero offset. The sender waits nominally 30 seconds after clock initialization and sends one probe. Restart the receiver before each run.
Command arguments	Skew (ppm)	Offset (ms)
0 0	0	0
25 0	25	0
-15 0	-15	0
0 5000000	0	5
0 -5000000	0	-5
25 5000000	25	5


Observed Day 6 Example
Sender:
Virtual Clock Configuration
===========================
Clock skew: 25 ppm
Clock offset: 0 ns
Clock rate: 1.000025000
Reference start: 750890670745 ns
Waiting 30 seconds...

Binary UDP probe sent.
Device ID: 1
Sequence number: 5
Sender timestamp: 780893272171 ns
Reserved: 0
Sent bytes: 20
Receiver:
Binary UDP Receiver started.
Listening on 127.0.0.1:9000

Binary UDP probe received.
Received bytes: 20
Device ID: 1
Sequence number: 5
Sender timestamp: 780893272171 ns
Receiver timestamp: 780893214121 ns
Time difference: -58050 ns
Time difference: -58.05 us
Time difference: -0.05805 ms
Reserved: 0
Timestamps and timing differences vary between executions. Negative differences can occur when the sender clock is ahead; they do not imply negative physical latency.
Testing
Build test executables
g++ -std=c++17 -Wall -Wextra -Wpedantic -Iinclude tests/test_probe_packet.cpp -o build/test_probe_packet
g++ -std=c++17 -Wall -Wextra -Wpedantic tests/test_byte_order.cpp -o build/test_byte_order
g++ -std=c++17 -Wall -Wextra -Wpedantic -Iinclude src/serialization.cpp tests/test_serialization.cpp -o build/test_serialization
g++ -std=c++17 -Wall -Wextra -Wpedantic -Iinclude src/serialization.cpp tests/test_deserialization.cpp -o build/test_deserialization
g++ -std=c++17 -Wall -Wextra -Wpedantic tests/test_invalid_packet.cpp -o build/test_invalid_packet
g++ -std=c++17 -Wall -Wextra -Wpedantic -pthread -Iinclude src/timestamp.cpp tests/test_timestamp.cpp -o build/test_timestamp
g++ -std=c++17 -Wall -Wextra -Wpedantic -Iinclude src/timestamp.cpp src/virtual_clock.cpp tests/test_virtual_clock.cpp -o build/test_virtual_clock
Run unit tests
./build/test_probe_packet
./build/test_byte_order
./build/test_serialization
./build/test_deserialization
./build/test_timestamp
./build/test_virtual_clock
Earlier test results (Days 2–5)
Basic UDP communication, probe structure, memory alignment, byte order, serialization, known-byte deserialization, round-trip, boundary values and binary UDP integration passed. Day 5 regression checks passed before commit 6a7b686. Day 6 regression checks passed.

Observed byte order: host 78 56 34 12, network 12 34 56 78 for 0x12345678.

Known serialized packet:
12 34 56 78 00 00 00 05 11 22 33 44 55 66 77 88 00 00 00 00
Invalid Packet Tests
Start the receiver in Terminal 1 before each test. In Terminal 2 run ./build/test_invalid_packet 19, substituting other invalid sizes as required. A normal sender is used for the valid packet test.
Sent bytes	Reported bytes	Behavior	Result
0	0	Rejected	PASS
19	19	Rejected	PASS
20	20	Accepted	PASS
21	21	Rejected	PASS
24	24	Rejected	PASS
2048	1024	Truncated and rejected	PASS


Day 5 Timestamp Test Results
Parameter	Observed result
Monotonicity	PASS
Requested wait	100 ms
Measured elapsed time	101.487889 ms
Elapsed time test	PASS
Clock is steady	true
Nominal clock period	1 ns
Minimum observed positive difference	69 ns
Repeated clock test (10000 measurements)	PASS
Exit code	0
Dynamic sender/receiver integration	PASS


The minimum observed difference is not a direct measurement of hardware clock resolution.
Day 6 Virtual Clock Unit Tests
Test	Result
Zero skew	PASS
Positive skew	PASS
Negative skew	PASS
Positive offset	PASS
Negative offset	PASS
Combined skew and offset	PASS
Clock rate	PASS
Monotonicity	PASS
Invalid skew	PASS
Invalid reference time	PASS
Long duration (20 minutes)	PASS
Timestamp overflow	PASS


12 passed, 0 failed; exit code 0. The 20-minute test uses a synthetic reference timestamp, not a real-time 20-minute UDP experiment.
Day 6 Argument Validation
Arguments	Expected rejection	Observed exit code
25	Missing argument	1
25abc 0	Invalid numeric argument	1
hello 0	Non-numeric input	1
-1000000 0	Non-positive clock rate	1
nan 0	Non-finite skew	1
25 5abc	Invalid offset	1
25 999999999999999999999999	Offset overflow	1


All seven negative tests passed. Run each argument combination with ./build/udp_sender and inspect echo $? immediately afterward.
Day 5 Baseline UDP Time Measurement
Ten manually recorded loopback measurements using 20-byte probes without simulated jitter or skew.
Metric	Value
Count	10
Minimum	146.824 us
Maximum	288.511 us
Mean	218.9237 us
Median	213.8795 us
Range	141.687 us
Sample standard deviation	39.503002 us
Coefficient of variation	18.04%


All ten differences were below 1 ms. These preliminary measurements describe application-level timing under the tested conditions, not general UDP performance.
- [Raw measurements](data/day05_baseline_measurements.csv)
- [Descriptive statistics](results/day05_baseline_statistics.csv)
Day 6 Virtual Clock Experiments
Six single-probe experiments were performed with a nominal 30-second wait. The theoretical error uses the nominal duration, not an independently measured elapsed duration.
ID	Skew (ppm)	Offset (ms)	Theoretical error (ns)	Measured difference (ns)	Estimated processing and communication (ns)
E1	25	0	750000	-58050	691950
E2	0	0	0	669402	669402
E3	-15	0	-450000	829037	379037
E4	0	5	5000000	-4770457	229543
E5	0	-5	-5000000	5386190	386190
E6	25	5	5750000	-5008502	741498


The measurement model is D ≈ d - clock_error, so d ≈ D + clock_error. Here d is the estimated combined processing and communication time, not an independent network latency measurement.
Metric	Value (ns)
Minimum estimated time	229543
Maximum estimated time	741498
Mean estimated time (rounded)	516270
Range	511955


The observations are consistent with the configured clock effects and variable processing and communication time. One observation per configuration is insufficient to estimate skew or establish repeatability. The difference from Day 5 timing cannot be attributed solely to the virtual clock implementation.
- [Experiment measurements](data/day06_virtual_clock_experiments.csv)
- [Summary statistics](results/day06_virtual_clock_statistics.csv)
Planned Clock-Skew Estimation Methodology
1. Generate sender and receiver timestamps (implemented).
2. Simulate configurable virtual clocks (implemented for one sender per run).
3. Generate repeated measurements for multiple virtual devices (planned).
4. Automatically log measurements to CSV (manual CSV files currently available).
5. Normalize timestamps relative to initial measurements.
6. Introduce controlled simulated jitter.
7. Apply window-minimum filtering.
8. Estimate clock skew using OLS regression; with receiver-minus-sender differences, a faster sender produces a negative slope under the ideal model.
9. Construct simulated device profiles and perform classification.
10. Evaluate estimation accuracy, repeatability and classification performance.
Development Roadmap
Checked items represent implemented technical milestones, not necessarily completed Git synchronization.
- [x] Day 1 - Repository initialization and development environment
- [x] Day 2 - Basic UDP sender and receiver
- [x] Day 3 - Custom 20-byte UDP probe protocol
- [x] Day 4 - Serialization, deserialization, and packet validation
- [x] Day 5 - Timestamp generation and time measurement
- [x] Day 6 - Virtual clock simulation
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
Binary UDP communication, timestamp measurement and configurable virtual clock simulation have been implemented and tested. Day 6 includes 12 passing virtual clock unit tests, six preliminary UDP experiments and seven passing negative argument tests. Day 6 final regression checks passed. The next stage is repeated probe transmission and multiple virtual devices.
Current Limitations
- One probe per sender run and one datagram per receiver run; fixed device ID and sequence number.
- Temporary nominal 30-second sender wait; actual elapsed time may be longer.
- Constant simulated skew; no time-varying drift or independent hardware oscillators.
- Loopback-only communication and 1024-byte receive buffer; original length of truncated datagrams is not reported.
- Validation covers payload length and timestamp range, not all field semantics.
- Ten baseline observations and six single-probe virtual clock experiments; no repeatability assessment yet.
- Automatic CSV logging, controlled jitter, filtering, regression and classification are not implemented yet.
- Pure network delay is not isolated; clock skew has not yet been estimated from measurements.
Project Scope
This is a controlled single-computer simulation study. Virtual devices will be represented by software processes with configurable simulated clock rates. The study evaluates simulated estimation and classification performance, not real physical device identification or hardware-level clock fingerprint uniqueness.
Technical Documentation
- [Custom UDP Probe Protocol](docs/probe-protocol.md)
- [Serialization and Packet Validation](docs/serialization-and-validation.md)
- [Timestamp Generation and Time Measurement](docs/timestamp-and-time-measurement.md)
- [Virtual Clock Model and UDP Integration](docs/virtual-clock-model.md)
References
Kohno, T., Broido, A., and Claffy, K. C. (2005). Remote Physical Device Fingerprinting. IEEE Symposium on Security and Privacy.
Academic Purpose
This repository is developed as an academic project for the Data Communications and Computer Networks course.
