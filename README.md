# Clock-Skew-Based Device Identification over UDP

### A Single-Computer Simulation Study

## Overview

This project is developed for the Data Communications and Computer Networks course.

The main objective is to investigate clock-skew estimation and virtual device identification using a custom UDP-based communication protocol in a controlled, single-computer simulation environment.

## Project Objectives

- Implement a lightweight 20-byte UDP probe protocol.
- Simulate multiple virtual devices with configurable clock rates.
- Collect timestamp measurements and store them in CSV files.
- Investigate the effects of simulated network jitter.
- Evaluate clock-skew estimation using window-minimum filtering and Ordinary Least Squares (OLS) regression.
- Evaluate virtual device classification using stored simulated clock profiles.

## Technologies

- C++17
- POSIX Sockets
- UDP
- Linux / WSL2
- CMake
- Git and GitHub

## Project Structure

| Directory | Description |
|---|---|
| src/ | C++ source files |
| include/ | Header files |
| tests/ | Unit and integration tests |
| data/ | Raw simulation measurements |
| results/ | Experimental results |
| docs/ | Technical documentation |

## Experimental Scope

All experiments are conducted using simulated virtual device processes on a single physical computer through the loopback interface.

The study evaluates the correctness and performance of the estimation algorithm rather than the identification of real physical hardware.

## Development Status

Currently under development.

- [x] Repository initialization
- [x] Development environment setup
- [x] Project directory structure
- [x] UDP communication
- [ ] Custom probe protocol
- [ ] Virtual clock simulation
- [ ] Measurement collection
- [ ] Filtering and regression
- [ ] Virtual device classification
- [ ] Experimental evaluation
- [ ] Final documentation

## Reference

Kohno, T., Broido, A., and Claffy, K. C. (2005). Remote physical device fingerprinting. IEEE Transactions on Dependable and Secure Computing, 2(2), 93–108.# udp-clock-skew-simulation
A C++ simulation study of clock-skew estimation and virtual device identification over UDP using POSIX sockets and OLS regression.
## Build and Run

### Requirements

- Linux or WSL2 (Ubuntu 22.04)
- GCC/G++ with C++17 support

### Compilation

Create the build directory:

```bash
mkdir -p build
```

Compile the receiver:

```bash
g++ -std=c++17 -Wall -Wextra src/udp_receiver.cpp -o build/udp_receiver
```

Compile the sender:

```bash
g++ -std=c++17 -Wall -Wextra src/udp_sender.cpp -o build/udp_sender
```

### Execution

Open two terminals in the project directory.

Terminal 1 - Start the receiver:

```bash
./build/udp_receiver
```

Terminal 2 - Start the sender:

```bash
./build/udp_sender
```

### Initial Communication Test

- Protocol: UDP
- IP address: 127.0.0.1
- Destination port: 9000
- Message: Hello from UDP Sender!
- Sent payload: 22 bytes
- Received payload: 22 bytes
- Result: Successful

The current implementation supports single-datagram communication over the loopback interface. Clock-skew estimation and virtual clock simulation will be implemented in subsequent stages.
## Custom UDP Probe Protocol

The custom application-layer probe has a
fixed wire size of 20 bytes.

| Field | Size |
|---|---:|
| Device ID | 4 bytes |
| Sequence Number | 4 bytes |
| Sender Timestamp | 8 bytes |
| Reserved | 4 bytes |
| Total | 20 bytes |

The measured C++ structure size is 24 bytes
due to memory alignment and padding.

Explicit serialization will be used to
produce the required 20-byte wire format.

Detailed documentation:
[Probe Protocol Specification](docs/probe-protocol.md)

### Packet Structure Test

Compile:

```bash
g++ -std=c++17 -Wall -Wextra -Iinclude tests/test_probe_packet.cpp -o build/test_probe_packet
```

Run:

```bash
./build/test_probe_packet
```

Measured results:

- Defined wire size: 20 bytes
- Actual structure size: 24 bytes
- Structure alignment: 8 bytes
- Trailing padding: 4 bytes
