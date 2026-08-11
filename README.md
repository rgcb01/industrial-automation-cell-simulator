# Industrial Automation Cell Simulator

![C++](https://img.shields.io/badge/C%2B%2B-17-blue)
![CMake](https://img.shields.io/badge/build-CMake-lightgrey)
![Controls](https://img.shields.io/badge/domain-controls%20engineering-green)
![HMI](https://img.shields.io/badge/HMI-Streamlit-red)

This project uses synthetic simulation data and was created as a professional engineering portfolio project.

## Problem

Industrial automation systems require deterministic sequencing, safety interlocks, fault diagnostics, alarm handling and controlled recovery. Entry-level automation engineers are expected to understand how sensors, actuators, modes, interlocks and faults interact in a production cell.

## Solution

A software simulation of a PLC-style automated manufacturing cell implemented primarily in C++17. The simulator models explicit I/O, deterministic state transitions, actuator commands, sensor feedback, fault injection, latched alarms, manual/auto behavior and cycle metrics.

This is an educational software simulation and is not a safety-certified control system.

## Cell Process

```txt
Part enters conveyor
  -> Entry sensor detects part
  -> Conveyor indexes to station
  -> Station sensor confirms position
  -> Clamp closes
  -> Process operation runs
  -> Inspection evaluates PASS / FAIL
  -> PASS part exits
  -> FAIL part is rejected
  -> Clamp releases and cell resets
```

## Control Architecture

```txt
C++ CLI / Scenarios
  -> CellSimulator
  -> CellController
  -> PLC-style Inputs / Outputs
  -> Interlock Checks
  -> Fault Manager
  -> Cycle Metrics
  -> Logs / HMI Snapshot
  -> Streamlit Engineering HMI
```

## Portfolio Screenshots

### Cell Overview

![Cell overview](assets/screenshots/cell-overview.png)

### Normal Cycle

![Normal cycle](assets/screenshots/normal-cycle.png)

### Fault Diagnostics

![Fault diagnostics](assets/screenshots/fault-diagnostics.png)

### Manual Mode

![Manual mode](assets/screenshots/manual-mode.png)

## State Machine

Core states:

- `IDLE`
- `WAITING_FOR_PART`
- `INDEXING_PART`
- `POSITIONING`
- `CLAMPING`
- `PROCESSING`
- `INSPECTING`
- `ACCEPTING_PART`
- `REJECTING_PART`
- `RELEASING`
- `FAULT`
- `EMERGENCY_STOP`
- `RECOVERY`

The transition diagram is documented in [docs/state_machine.md](docs/state_machine.md).

## Inputs / Outputs

### Inputs

| Address | Signal |
|---|---|
| I0.0 | EntrySensor |
| I0.1 | StationSensor |
| I0.2 | ClampClosed |
| I0.3 | ClampOpen |
| I0.4 | ProcessComplete |
| I0.5 | InspectionPass |
| I0.6 | ExitSensor |
| I0.7 | EmergencyStop |
| I1.0 | SafetyGuardClosed |
| I1.1 | RejectBinFull |
| I1.2 | InspectionComplete |

### Outputs

| Address | Signal |
|---|---|
| Q0.0 | ConveyorMotor |
| Q0.1 | ClampExtend |
| Q0.2 | ClampRetract |
| Q0.3 | ProcessCommand |
| Q0.4 | RejectActuator |
| Q0.5 | GreenLight |
| Q0.6 | YellowLight |
| Q0.7 | RedLight |

## Interlocks

Implemented examples:

- Conveyor cannot run while clamp is closed.
- Process cannot start unless part is present, clamp is closed, guard is closed and E-stop is reset.
- Clamp cannot retract while the process actuator is active.
- Reject actuator cannot fire unless a rejected part is present and reject bin is available.
- Manual commands still honor safety and process interlocks.
- Recovery cannot begin while emergency stop remains active.

## Fault Management

Faults are structured with code, name, severity, timestamp, state, part ID, active/latched status and recommended recovery.

| Code | Fault |
|---|---|
| F001 | Emergency Stop Active |
| F002 | Safety Guard Open |
| F003 | Part Index Timeout |
| F004 | Clamp Close Timeout |
| F005 | Clamp Open Timeout |
| F006 | Process Timeout |
| F007 | Inspection Timeout |
| F008 | Part Exit Timeout |
| F009 | Sensor Conflict |
| F010 | Reject Bin Full |
| F011 | Part Jam |

Troubleshooting scenarios are documented in [docs/fault_scenarios.md](docs/fault_scenarios.md).

## Fault Injection

Supported scenario names:

```bash
cell_simulator --scenario normal
cell_simulator --scenario reject
cell_simulator --scenario clamp-fault
cell_simulator --scenario process-timeout
cell_simulator --scenario estop
cell_simulator --scenario jam
cell_simulator --scenario sensor-conflict
cell_simulator --scenario reject-bin-full
cell_simulator --parts 100 --seed 42
```

## Recovery

Fault recovery is controlled:

1. Unsafe outputs are disabled.
2. Fault is latched.
3. Operator acknowledges the alarm.
4. Fault condition must be removed.
5. Reset enters `RECOVERY`.
6. Clamp retracts and station is cleared.
7. Cell returns to `WAITING_FOR_PART`.

The controller does not blindly resume the interrupted state after emergency stop or fault reset.

## Manual / Auto

`AUTO` mode runs the state machine.

`MANUAL` mode allows selected actuator commands for maintenance/testing:

- jog conveyor
- clamp extend
- clamp retract
- process pulse
- reject pulse

Manual mode still enforces interlocks. For example, conveyor jog is blocked if E-stop is active, the guard is open or the clamp is closed.

## Timing

Nominal timings are centralized in `src/config/MachineConfig.h`.

Example defaults:

- conveyor indexing: `1.2 s`
- clamp extend: `0.5 s`
- process: `2.5 s`
- inspection: `0.4 s`
- clamp retract: `0.5 s`
- exit: `1.0 s`

The nominal timing diagram is documented in [docs/timing_diagram.md](docs/timing_diagram.md).

## Testing

The C++ test executable covers:

- nominal pass cycle
- reject cycle
- interlocks
- manual command blocking
- clamp close timeout
- process timeout
- exit timeout
- fault latch / acknowledge / clear
- emergency stop safe outputs
- sensor conflict
- recovery
- cycle metrics
- deterministic seed behavior

Current validation status:

- Clean CMake/Ninja build completed with GNU C++ 16.1.0.
- CTest passed all simulator behavior tests.
- CLI scenarios validated: normal, reject, clamp-fault, process-timeout, jam, sensor-conflict, estop, reject-bin-full.
- Deterministic 100-part run validated with seed 42.
- Streamlit HMI startup validated locally.

## How to Build

```bash
cmake -S . -B build
cmake --build build
ctest --test-dir build --output-on-failure
```

On Windows, use a C++17 toolchain such as Visual Studio Build Tools, MinGW or LLVM plus CMake.

## How to Run

```bash
./build/cell_simulator --scenario normal
./build/cell_simulator --scenario reject
./build/cell_simulator --scenario clamp-fault
./build/cell_simulator --scenario estop
./build/cell_simulator --parts 100 --seed 42
```

The simulator exports:

- `logs/machine_log.csv`
- `logs/alarm_history.csv`
- `logs/hmi_snapshot.json`

## HMI

The HMI reads the simulator-exported snapshot and logs:

```bash
pip install -r requirements.txt
streamlit run hmi/app.py --server.port 8504
```

The HMI displays machine mode, state, I/O, active faults, alarm history, current part, metrics and an industrial-style cell diagram. Control buttons are shown for layout, while command execution remains in the C++ CLI scenarios for this first version.

## Repository Structure

```txt
industrial-automation-cell-simulator/
  src/
    control/
    faults/
    io/
    metrics/
    simulation/
    config/
  tests/
  hmi/
  docs/
  assets/screenshots/
  logs/
```

## Limitations

- Software simulation only.
- No real PLC hardware.
- No safety certification.
- Simplified deterministic timing instead of plant physics.
- Synthetic sensors and actuators.
- HMI reads exported simulator state instead of using an industrial communication protocol.

## Future Experiment Plan

The future paper-ready experiment is prepared in [docs/experiment_plan.md](docs/experiment_plan.md). It proposes 100 deterministic cycles with controlled fault scenarios, detection latency, safe-state response, recovery time and cycle-time impact.

No technical paper, DOI, Zenodo record or v1.0.0 release is created in this version.

## Interview Summary

I built a C++ simulation of an industrial automation cell using PLC-style inputs and outputs, a deterministic state machine, safety interlocks, timeouts, alarm handling and controlled recovery. The simulator supports manual and automatic modes, fault injection and troubleshooting scenarios. I used automated tests to validate normal cycles, unsafe command blocking, emergency-stop behavior, sensor conflicts and fault recovery.
