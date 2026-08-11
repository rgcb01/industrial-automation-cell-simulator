# PLC Source

This folder contains the OpenPLC-ready source and tag tables for the virtual automation cell.

- `automation_cell.st` contains IEC 61131-3 logic organized as ladder-style networks.
- `modbus_map.csv` defines the Modbus TCP interface between OpenPLC, the C++ plant and the HMI.
- `io_tags.csv` provides a recruiter/interviewer-readable tag table.

The final runtime validation still requires importing/compiling this program in OpenPLC Runtime. The C++ `plc_cell_simulator` executable is an offline integration harness that validates the same sequence, interlock and fault behavior without claiming a live OpenPLC scan.
