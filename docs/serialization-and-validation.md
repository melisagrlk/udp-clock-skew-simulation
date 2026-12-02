# Serialization, Deserialization and Packet Validation

## 1. Overview

The custom UDP probe protocol uses a fixed-size
20-byte binary payload.

The C++ ProbePacket structure occupies 24 bytes
on the current development platform due to
memory alignment and padding.

Explicit serialization ensures that only the
required 20 bytes are transmitted.

## 2. Development Environment

- Operating system: Ubuntu 22.04 (WSL2)
- Architecture: x86_64
- Host byte order: Little-endian
- Network byte order: Big-endian
- Programming language: C++17
- Transport protocol: UDP
- Destination: 127.0.0.1:9000

## 3. Serialization

The serialize() function converts a ProbePacket
structure into a fixed-size ProbeBuffer.

Integer fields are encoded in big-endian order
using bitwise shift and masking operations.

Memory padding is not transmitted.

## 4. Deserialization

The deserialize() function reconstructs the
original ProbePacket from a 20-byte ProbeBuffer.

Integer values are reconstructed using left
shift and bitwise OR operations.

## 5. Unit Test Results

| Test | Result |
|---|---|
| Byte order verification | PASS |
| Serialization | PASS |
| Known byte sequence | PASS |
| Round-trip | PASS |
| Boundary values | PASS |
| Serialization regression | PASS |

## 6. Binary UDP Integration

The UDP sender serializes the probe before
transmission.

The receiver validates the payload length
before deserialization.

The following sample values were successfully
transmitted and reconstructed:

- Device ID: 1
- Sequence number: 5
- Sender timestamp: 1000000
- Reserved: 0
- Payload size: 20 bytes

The timestamp is currently a fixed test value.

## 7. Packet Length Validation

| Sent Bytes | Reported Bytes | Behavior | Result |
|---:|---:|---|---|
| 0 | 0 | Rejected | PASS |
| 19 | 19 | Rejected | PASS |
| 20 | 20 | Accepted | PASS |
| 21 | 21 | Rejected | PASS |
| 24 | 24 | Rejected | PASS |
| 2048 | 1024 | Rejected | PASS |

## 8. Current Limitations

- The sender transmits a single probe.
- The receiver processes a single datagram.
- The timestamp is not yet generated dynamically.
- The receive buffer is limited to 1024 bytes.
- Truncated datagrams are rejected, but their
  original lengths are not reported.
- Validation currently checks payload length,
  not the semantic validity of individual fields.
- Communication is restricted to the local
  loopback interface.

## 9. Conclusion

The serialization and deserialization modules
successfully convert between the C++ structure
and the 20-byte binary representation.

All executed packet length validation tests
produced the expected behavior.

The next development stage will implement
timestamp generation and time measurement.
