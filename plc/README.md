# PLC Source

This folder contains the OpenPLC-ready source and tag tables for the virtual automation cell.

- `automation_cell.xml` contains the PLCOpen XML Ladder Diagram project for OpenPLC Editor import.
- `automation_cell.st` contains the IEC 61131-3 Structured Text reference implementation. Keep it as a reference until Ladder import, compile and runtime validation are complete.
- `modbus_map.csv` defines the Modbus TCP interface between OpenPLC, the C++ plant and the HMI.
- `io_tags.csv` provides a recruiter/interviewer-readable tag table.

Located Modbus variables are declared as PLCOpen `globalVars` under the configuration so OpenPLC/STruC++ emits matching `VAR_GLOBAL` declarations. The `AutomationCell` POU references them through typed `externalVars` without locations. This keeps addresses out of `VAR_INPUT` / `VAR_OUTPUT`, while avoiding untyped `ANY_BIT` references during STruC++ compilation.

## Import in OpenPLC Editor

1. Open OpenPLC Editor.
2. Select `File`.
3. Select `Import PLCOpen XML`.
4. Choose `plc/automation_cell.xml`.
5. Confirm that the project opens as Ladder Diagram rungs.
6. Compile the project.
7. Deploy/run using OpenPLC Runtime.

The final runtime validation still requires importing, compiling and running this PLCOpen XML project in OpenPLC. The C++ `plc_cell_simulator` executable is an offline integration harness that validates the same sequence, interlock and fault behavior without claiming a live OpenPLC scan.
