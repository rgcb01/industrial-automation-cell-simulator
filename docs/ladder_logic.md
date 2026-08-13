# Ladder Logic Design

The importable PLC controller is stored in `plc/automation_cell.xml` as PLCOpen XML Ladder Diagram. `plc/automation_cell.st` remains as a Structured Text reference implementation, but the live OpenPLC validation path uses the XML Ladder project.

## Stabilized PLC Scan Architecture

The Ladder body is ordered deliberately because OpenPLC generates Structured Text from PLCOpen XML body order. The scan is organized so derived values are recalculated before any downstream rung consumes them:

1. Plant and HMI inputs are read from located Modbus-backed variables.
2. Individual fault bits `F001` through `F011` latch from PLC-detected conditions.
3. Recoverable fault bits reset from `FaultAcknowledged`, `ResetCommand` and healthy recovery conditions.
4. `FaultLatched` is derived combinationally from the finalized individual fault bits.
5. `ActiveFaultCode` and `ActiveFaultSeverity` are derived from the current-scan fault state.
6. `MachinePermissive` is derived from `EStopOK`, `GuardClosed`, `RejectBinFull` and current `FaultLatched`.
7. `RunLatch` is evaluated from current `MachinePermissive` and current `FaultLatched`.
8. Step bits implement the automatic sequence.
9. `SequenceState` is written after step transitions.
10. Auto and manual requests are converted into intermediate commands.
11. Final commands arbitrate auto/manual requests.
12. Physical outputs are written last.

This avoids a second independent fault memory and prevents scan-order overwrites or stale derived status from blocking startup.

## Network 1 - Master Control

Implements the run latch using Start, Stop, AutoMode and the machine permissive.

## Network 2 - Safety Permissives

`MachinePermissive` is combinational:

`EStopOK AND GuardClosed AND NOT RejectBinFull AND NOT FaultLatched`

It has one normal Ladder writer and no set/reset memory.

## Networks 3-8 - Automatic Sequence

Uses step bits for Waiting, Indexing, Clamping, Processing, Inspecting, Accepting, Rejecting and Releasing.

`SequenceState` is written to `%QW12` through one deterministic priority encoder:

- `0` = IDLE
- `10` = WAITING_FOR_PART
- `20` = INDEXING
- `40` = CLAMPING
- `50` = PROCESSING
- `60` = INSPECTING
- `70` = ACCEPTING
- `80` = REJECTING
- `90` = RELEASING
- `100` = FAULT
- `110` = EMERGENCY_STOP

## Network 9 - Fault Detection

Faults are detected from sensor feedback, timeouts and permissives. The plant injects physical or sensor faults; the PLC detects them.

## Network 10 - Fault Architecture

The only stored fault states are `F001` through `F011`.

`FaultLatched` is derived as:

`F001 OR F002 OR F003 OR F004 OR F005 OR F006 OR F007 OR F008 OR F009 OR F010 OR F011`

Individual fault reset requires:

`FaultAcknowledged AND ResetCommand AND EStopOK AND GuardClosed AND fault-specific-cleared-condition`

Timeout faults do not require transient completion sensors to be true during reset. For example, `F004 Clamp Close Timeout` clears from a healthy idle state using `ClampOpen AND NOT STEP_CLAMPING`.

`ActiveFaultCode` is written by one priority encoder:

- `1` = F001 Emergency Stop Active
- `2` = F002 Safety Guard Open
- `3` = F003 Part Index Timeout
- `4` = F004 Clamp Close Timeout
- `5` = F005 Clamp Open Timeout
- `6` = F006 Process Timeout
- `7` = F007 Inspection Timeout
- `8` = F008 Part Exit Timeout
- `9` = F009 Sensor Conflict
- `10` = F010 Reject Bin Full
- `11` = F011 Part Jam

`ActiveFaultSeverity` is also derived, with F001 reported as emergency severity.

## Network 11 - Manual Mode

Manual commands are still evaluated through PLC interlocks. The HMI command is only a request.

## Network 12 - Stack Light

Stack lights are derived, not latched:

- Green: `RunLatch AND NOT FaultLatched`
- Yellow: `NOT RunLatch AND NOT FaultLatched`
- Red: `FaultLatched`

## Auto / Manual Arbitration

Auto and manual command networks never write physical outputs directly. They write intermediate commands such as `AutoConveyorCmd` and `ManualConveyorCmd`.

Final commands are combinational arbitration points. Example:

`FinalConveyorCmd := AutoConveyorCmd OR ManualConveyorCmd`

Each physical output has one normal writer fed by its final command.

## Modbus Ownership Boundaries

The C++ plant owns simulated sensors and physical behavior. The PLC owns control decisions, sequencing, timers, interlocks, fault latching and output commands. The HMI writes requests only; it does not directly command actuators.
