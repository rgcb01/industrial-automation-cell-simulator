# Ladder Logic Design

The PLC source is stored in `plc/automation_cell.st`. It is written as OpenPLC-compatible IEC 61131-3 Structured Text and organized into ladder-style networks so the same logic can be recreated as Ladder Diagram in the OpenPLC editor.

## Network 1 - Master Control

Implements the run latch using Start, Stop, AutoMode and the machine permissive.

## Network 2 - Safety Permissives

Combines EStopOK, GuardClosed, RejectBinFull and FaultLatched into MachinePermissive.

## Networks 3-8 - Automatic Sequence

Uses `SequenceState` for Waiting, Indexing, Clamping, Processing, Inspecting, Releasing and Rejecting.

## Network 9 - Fault Detection

Faults are detected from sensor feedback, timeouts and permissives. The plant injects physical or sensor faults; the PLC detects them.

## Network 10 - Alarm Latching / Reset

Faults latch until acknowledged and reset. E-stop does not auto-resume after release.

## Network 11 - Manual Mode

Manual commands are still evaluated through PLC interlocks. The HMI command is only a request.

## Network 12 - Stack Light

Green indicates auto running and healthy. Yellow indicates stopped/manual. Red indicates fault or E-stop.
