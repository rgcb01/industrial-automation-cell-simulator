# Future PLC Integration Experiment Plan

This document prepares the simulator for a later paper-ready experiment. It does not freeze results yet.

## Proposed Experiment

Run 100 deterministic production cycles with OpenPLC Runtime controlling the C++ digital plant over Modbus TCP.

Seed: `42`

## Controlled Fault Scenarios

- Clamp Close Timeout
- Process Timeout
- Part Jam
- Sensor Conflict
- Emergency Stop
- Reject Bin Full

## Measurements to Record

| Measurement | Description |
|---|---|
| Detection latency | Time from injected fault condition to latched fault |
| PLC scan count | Number of PLC scans from start to detection/completion |
| Safe-state response | Whether unsafe outputs were disabled |
| Recovery time | Time from acknowledgement/reset to production-ready state |
| Cycle time impact | Difference between nominal and disturbed cycle time |
| Correct fault classification | Whether expected fault code was raised |

## Planned Evaluation Questions

- Does each fault produce the expected fault code?
- Are unsafe outputs blocked during faults and manual mode?
- Does E-stop require explicit recovery instead of automatic resume?
- Are cycle metrics deterministic for a fixed seed?
- Does alarm history provide enough information for troubleshooting?

This plan is intentionally limited to software simulation. It does not claim PLC safety certification, metrological validation or production-line validation.
