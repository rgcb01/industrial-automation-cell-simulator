# Ladder Logic Design

The importable PLC controller is stored in `plc/automation_cell.xml` as PLCOpen XML Ladder Diagram. `plc/automation_cell.st` remains as a Structured Text reference implementation, but the live OpenPLC validation path uses the XML Ladder project.

## Network 1 - Master Control

Implements the run latch using Start, Stop, AutoMode and the machine permissive.

## Network 2 - Safety Permissives

Combines EStopOK, GuardClosed, RejectBinFull and FaultLatched into MachinePermissive.

## Networks 3-8 - Automatic Sequence

Uses step bits for Waiting, Indexing, Clamping, Processing, Inspecting, Accepting, Rejecting and Releasing.

`SequenceState` is written to `%QW12` for diagnostics:

- `0` = IDLE
- `10` = WAITING_FOR_PART
- `20` = INDEXING
- `30` = CLAMPING
- `40` = PROCESSING
- `50` = INSPECTING
- `70` = ACCEPTING
- `80` = REJECTING
- `90` = RELEASING
- `100` = FAULT
- `110` = EMERGENCY_STOP

## Network 9 - Fault Detection

Faults are detected from sensor feedback, timeouts and permissives. The plant injects physical or sensor faults; the PLC detects them.

## Network 10 - Alarm Latching / Reset

Faults latch until acknowledged and reset. E-stop does not auto-resume after release.

## Network 11 - Manual Mode

Manual commands are still evaluated through PLC interlocks. The HMI command is only a request.

## Network 12 - Stack Light

Green indicates auto running and healthy. Yellow indicates stopped/manual. Red indicates fault or E-stop.

## Networks 15-18 - Diagnostics and Reset Polish

Additional Ladder rungs reset individual latched fault bits only through `FaultAck` + `ResetCommand` and only when the relevant unsafe condition is healthy. The PLC exposes `RunLatch`, `MachinePermissive`, `FaultLatched` and `FaultAcknowledged` as located diagnostic coils. `ActiveFaultCode` uses deterministic priority with `F001 Emergency Stop Active` as highest priority.
