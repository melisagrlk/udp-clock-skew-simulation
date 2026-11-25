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
- [ ] UDP communication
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
