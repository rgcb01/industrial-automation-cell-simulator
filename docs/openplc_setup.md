# OpenPLC Setup

This project is prepared for OpenPLC Runtime as the virtual PLC controller.

## Install OpenPLC Runtime

1. Install OpenPLC Runtime from the official OpenPLC project for your operating system.
2. Start the OpenPLC web interface.
3. Confirm that the runtime is reachable locally.
4. Do not treat this software runtime as a certified safety PLC.

## Load the PLC Program

1. Import or recreate the logic from `plc/automation_cell.st`.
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

Live OpenPLC runtime validation is still required before experiment freeze.
