# Virtual PLC Industrial Automation Cell

![C++](https://img.shields.io/badge/C%2B%2B-17-blue)
![CMake](https://img.shields.io/badge/build-CMake-lightgrey)
![OpenPLC](https://img.shields.io/badge/PLC-OpenPLC-green)
![IEC 61131-3](https://img.shields.io/badge/IEC%2061131--3-ST%20%2F%20Ladder--style-orange)
![HMI](https://img.shields.io/badge/HMI-Streamlit-red)

This project uses synthetic simulation data and was created as a professional engineering portfolio project.

## Problem

Industrial automation engineers need to understand how PLC logic, sensors, actuators, permissives, interlocks, alarms, manual mode and fault recovery interact in a production cell.

## Solution

A virtual manufacturing cell prepared for OpenPLC Runtime. The control sequence is represented as IEC 61131-3 logic, the physical equipment is simulated as a C++ digital plant, the communication boundary is documented as Modbus TCP, and a Streamlit HMI displays state, I/O, alarms and diagnostics.

The current repository includes an offline C++ PLC integration harness and a live Modbus TCP mode for OpenPLC Runtime v4.

## Architecture

```mermaid
flowchart LR
    HMI["Streamlit HMI"] -->|"Start / Stop / Manual requests"| PLC["OpenPLC Runtime\nIEC 61131-3 Logic"]
    PLC -->|"Modbus output coils"| Plant["C++ Digital Plant\nConveyor / Clamp / Process / Inspection"]
    Plant -->|"Modbus input image"| PLC
    PLC -->|"Status / fault registers"| HMI
    Plant -->|"Snapshot / event logs"| HMI
```

## Virtual PLC

PLC source is stored in [`plc/automation_cell.st`](plc/automation_cell.st). It is organized into ladder-style networks:

- Master control and run latch
- Safety permissives
- Conveyor control
- Clamp control
- Process and inspection sequence
- Reject logic
- Fault detection
- Alarm latching and reset
- Manual mode interlocks
- Stack light logic

## C++ Digital Plant

The plant model lives under `src/plant/` and simulates:

- part position along the cell
- conveyor movement
- clamp physical position
- process completion
- inspection result generation
- reject actuation
- sensor transitions
- fault injection

The plant responds to PLC outputs. It does not own the automatic sequence.

## Modbus TCP

The Modbus map is documented in:

- [`docs/modbus_map.md`](docs/modbus_map.md)
- [`plc/modbus_map.csv`](plc/modbus_map.csv)
- [`plc/io_tags.csv`](plc/io_tags.csv)

Human-readable addresses are 1-based. Internal offsets for most Modbus libraries are 0-based.

Live OpenPLC slave mode maps simulated plant sensors to writable `%MX2.x` memory coils because Modbus discrete inputs are read-only from a client. PLC actuator outputs remain mapped to `%QX`, and HMI commands are mapped to `%MX0.x`.

## Automatic Sequence

The PLC sequence uses these states:

- Waiting
- Indexing
- Clamping
- Processing
- Inspecting
- Releasing
- Rejecting
- Fault
- Emergency Stop

The legacy C++ state-machine simulator remains available for comparison, but the OpenPLC architecture path uses `plc_cell_simulator`.

## Manual Mode

Manual commands are requests into the PLC:

- conveyor jog
- clamp extend
- clamp retract
- process
- reject

The PLC still applies safety permissives and interlocks. The HMI does not directly command plant actuators.

## Fault Detection

Preserved fault codes:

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

Fault responsibility is documented in [`docs/fault_responsibility.md`](docs/fault_responsibility.md).

## HMI

The Streamlit HMI reads exported plant/PLC snapshots and event logs:

```bash
pip install -r requirements.txt
streamlit run hmi/app.py --server.port 8504
```

It shows PLC state, fault status, plant position, clamp position, I/O diagnostics, metrics and plant event history.

## Build

```bash
cmake -S . -B build
cmake --build build
ctest --test-dir build --output-on-failure
```

On Windows, use a C++17 toolchain such as Visual Studio Build Tools, MinGW or LLVM plus CMake.

## Run

Legacy C++ controller:

```bash
./build/cell_simulator --scenario normal
```

PLC/digital-plant integration harness:

```bash
./build/plc_cell_simulator --scenario normal --parts 1 --seed 42
./build/plc_cell_simulator --scenario reject --parts 1 --seed 42
./build/plc_cell_simulator --scenario clamp-fault --parts 1 --seed 42
./build/plc_cell_simulator --scenario process-timeout --parts 1 --seed 42
./build/plc_cell_simulator --scenario jam --parts 1 --seed 42
./build/plc_cell_simulator --scenario sensor-conflict --parts 1 --seed 42
./build/plc_cell_simulator --scenario estop --parts 1 --seed 42
./build/plc_cell_simulator --scenario reject-bin-full --parts 1 --seed 42
./build/plc_cell_simulator --scenario normal --parts 100 --seed 42
```

Live OpenPLC Runtime mode:

```bash
./build/cell_simulator --mode plc --health-check --plc-host 127.0.0.1 --plc-port 5020
./build/cell_simulator --mode plc --plc-host 127.0.0.1 --plc-port 5020 --parts 1 --seed 42 --poll-ms 20
```

## OpenPLC Setup

See [`docs/openplc_setup.md`](docs/openplc_setup.md).

Expected workflow:

```text
Terminal 1: OpenPLC Runtime
Terminal 2: C++ plant / integration simulator
Terminal 3: Streamlit HMI
```

Windows helper scripts:

```powershell
.\scripts\start_stack.ps1
python .\scripts\check_stack.py
.\scripts\stop_stack.ps1
```

## Testing

The test suite covers:

- legacy C++ state-machine behavior
- virtual PLC normal and reject cycles
- conveyor/clamp interlock
- process permissive
- E-stop safe outputs
- clamp timeout
- process timeout
- sensor conflict

Current local validation:

- Clean CMake/Ninja build completed with GNU C++ 16.1.0.
- CTest passed.
- Live Modbus health check passed against `127.0.0.1:5020`.
- Live normal one-part cycle completed against OpenPLC Modbus TCP.
- Offline PLC integration scenarios passed.
- 100-part seed-42 offline PLC run completed.
- Streamlit HMI startup was validated locally.

## Portfolio Screenshots

Existing screenshots are retained until live OpenPLC screenshots are captured:

- `assets/screenshots/cell-overview.png`
- `assets/screenshots/normal-cycle.png`
- `assets/screenshots/fault-diagnostics.png`
- `assets/screenshots/manual-mode.png`

Planned OpenPLC screenshots:

- `assets/screenshots/plc-cell-overview.png`
- `assets/screenshots/ladder-logic.png`
- `assets/screenshots/modbus-io.png`
- `assets/screenshots/plc-fault-diagnostics.png`
- `assets/screenshots/manual-mode.png`

## Limitations

- OpenPLC Runtime v4 Modbus TCP connectivity was validated on `127.0.0.1:5020`.
- Software simulation only.
- No physical PLC hardware.
- No certified safety logic.
- No SIL/PL validation.
- No real industrial I/O.
- Fault-case live validation still requires confirming OpenPLC Runtime is running the latest imported XML with located variables.
- Physics are simplified.
- Streamlit is not an industrial HMI platform.

## Future Experiment Plan

The future paper-ready experiment is prepared in [`docs/experiment_plan.md`](docs/experiment_plan.md). It will evaluate 100 nominal cycles plus controlled PLC-detected fault cases, detection latency, scan count, safe output response, recovery requirement and cycle impact.

No technical paper, DOI, Zenodo record or v1.0.0 release is created in this version.

## Interview Summary

I built a virtual PLC-controlled manufacturing cell. The control sequence, timers, interlocks, alarms and manual mode are represented as IEC 61131-3 logic prepared for OpenPLC. A C++ program acts as the digital plant and simulates conveyor motion, sensors, clamp dynamics, processing, inspection and physical faults. The PLC and plant communicate over Modbus TCP, and a Streamlit HMI exposes machine state, I/O, alarms and fault injection outputs. I validated Modbus connectivity and a live one-part cycle against OpenPLC Runtime, with live fault-case validation still pending after loading the latest located-variable PLC XML.
