# Custom UDP Probe Protocol

## 1. Overview

The project uses a custom fixed-size binary probe
protocol for clock-skew-based device identification
in a single-computer simulation environment.

The application-layer payload size is 20 bytes.

## 2. Packet Structure

| Field | Data Type | Offset | Size |
|---|---|---:|---:|
| Device ID | uint32_t | 0 | 4 bytes |
| Sequence Number | uint32_t | 4 | 4 bytes |
| Sender Timestamp | uint64_t | 8 | 8 bytes |
| Reserved | uint32_t | 16 | 4 bytes |
| Total | | | 20 bytes |

## 3. Field Descriptions

### Device ID

Identifies the simulated device and provides
ground-truth labels for experimental evaluation.

It must not be used as a classification feature.

### Sequence Number

Identifies the order of transmitted packets.
It supports packet loss, duplication, and
reordering analysis.

### Sender Timestamp

Represents the simulated sender clock value
at the time of packet transmission.

The planned timestamp unit is nanoseconds.

### Reserved

Reserved for future protocol extensions.
Its initial value is zero.

## 4. Protocol Overhead

- Application payload: 20 bytes
- UDP header: 8 bytes
- Total UDP datagram: 28 bytes

The IP header is excluded from this calculation.

## 5. Memory Alignment and Padding

The C++ ProbePacket structure contains
20 bytes of actual field data.

However, the measured structure size is
24 bytes in the current development environment.

This difference is caused by memory alignment
and trailing padding.

## 6. Experimental Results

Development environment:

- Ubuntu 22.04 (WSL2)
- GCC/G++ 11.4.0
- C++17

Measured results:

| Parameter | Result |
|---|---:|
| Defined wire size | 20 bytes |
| Actual structure size | 24 bytes |
| Structure alignment | 8 bytes |
| Trailing padding | 4 bytes |

Field offsets:

- Device ID: 0
- Sequence Number: 4
- Sender Timestamp: 8
- Reserved: 16

## 7. Design Decision

The raw C++ structure must not be transmitted
directly over the network.

Explicit serialization and deserialization
will be implemented to ensure a fixed
20-byte payload and consistent byte ordering.

The planned wire byte order is big-endian.

## 8. Current Status

- Packet structure defined.
- Fixed-width integer types selected.
- Memory layout experimentally verified.
- Serialization pending.
- Binary UDP transmission pending.
