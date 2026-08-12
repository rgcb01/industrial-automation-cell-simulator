# OpenPLC Setup

This project is prepared for OpenPLC Runtime as the virtual PLC controller.

## Install OpenPLC Runtime

1. Install OpenPLC Runtime from the official OpenPLC project for your operating system.
2. Start the OpenPLC web interface.
3. Confirm that the runtime is reachable locally.
4. Do not treat this software runtime as a certified safety PLC.

## Load the PLC Program

1. Import `plc/automation_cell.xml` in OpenPLC Editor using `File -> Import PLCOpen XML`.
2. Use the tag table in `plc/io_tags.csv`.
3. Use the Modbus map in `plc/modbus_map.csv`.
4. Compile the PLC program.
5. Start the runtime and confirm scan execution.

## Modbus TCP

The intended communication path is:

```text
OpenPLC Runtime <-> Modbus TCP <-> C++ Digital Plant <-> Streamlit HMI
```

Human-readable Modbus addresses in the documentation are 1-based. Internal offsets in most Modbus client libraries are 0-based. The CSV map includes both values.

Use OpenPLC Runtime v4 with Modbus TCP enabled on:

```text
host: 127.0.0.1
port: 5020
unit id: 1
```

EtherCAT is not used. Modbus TCP is the selected industrial protocol for this experiment.

## Health Check

After compiling/uploading the PLC program, run:

```bash
cell_simulator --mode plc --health-check --plc-host 127.0.0.1 --plc-port 5020
```

Expected checks:

- TCP connection
- PLC output coil read
- plant sensor memory coil read/write
- HMI command memory coil read/write
- status register read

Live fault validation requires the PLC runtime to be running the XML with located variables from `plc/automation_cell.xml`.

## Startup Diagnostics

After any edit to `plc/automation_cell.xml`, reimport the PLCOpen XML in OpenPLC Editor, run a clean build/upload, and place the runtime in RUN. Then verify the start handshake:

```bash
cell_simulator --mode plc --plc-diagnostics --plc-host 127.0.0.1 --plc-port 5020 --poll-ms 20
```

Expected healthy startup:

- before Start: `MachinePermissive = 1`, `FaultLatched = 0`, `RunLatch = 0`, `SequenceState = IDLE`, `ActiveFaultCode = 0`, `RedStackLight = 0`
- during Start: `StartCommand = 1`, `MachinePermissive = 1`, `RunLatch = 1`
- after Start: `SequenceState` leaves `IDLE`; with `EntrySensor` and `PartPresent` active, `ConveyorMotor` should energize during indexing
