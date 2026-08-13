# OpenPLC Generated ST Ordering Issue

## Summary

This project uses PLCOpen XML Ladder Diagram as the OpenPLC controller source. During live validation, generated Structured Text inspection showed that execution order must be treated as an explicit design constraint.

This is documented as a project validation issue, not as a confirmed OpenPLC compiler defect.

## Observed Behavior

Generated execution ordering was observed where some downstream values could consume previous-scan intermediate values.

Examples observed during inspection:

```iecst
IF FaultLatched THEN
    RunLatch := FALSE;
END_IF;
```

before the current scan recalculated:

```iecst
FaultLatched :=
    F001_EStopActive OR
    F002_GuardOpen OR
    F003_IndexTimeout OR
    F004_ClampCloseTimeout OR
    F005_ClampOpenTimeout OR
    F006_ProcessTimeout OR
    F007_InspectionTimeout OR
    F008_ExitTimeout OR
    F009_SensorConflict OR
    F010_RejectBinFull OR
    F011_PartJam;
```

Other ordering risks observed:

- `RunLatch` consuming `MachinePermissive` before `MachinePermissive` is recalculated.
- `FaultLatched` aggregation appearing later than some consumers.
- Physical output assignment appearing before `Final*Cmd` calculation.

## Impact

The main communication path is healthy, but final live fault validation depends on deterministic scan ordering.

If derived states are evaluated too late in the scan, symptoms can include:

- healthy inputs but `MachinePermissive = 0`
- stale `FaultLatched` values holding the machine in IDLE
- `RunLatch` blocked by previous-scan state
- physical outputs not reflecting current-scan command arbitration

## Current Mitigation

The PLCOpen XML has been reorganized into explicit scan phases:

1. Fault detection and F001-F011 SET logic
2. Fault acknowledgement and F001-F011 RESET logic
3. `FaultLatched` aggregation
4. `ActiveFaultCode` and `ActiveFaultSeverity`
5. `MachinePermissive`
6. `RunLatch`
7. sequence step transitions
8. `SequenceState`
9. auto/manual intermediate commands
10. final command arbitration
11. physical output writers

Static XML tests now verify this ordering directly from the PLCOpen LD body.

## Planned Resolution

Before experiment freeze:

- Reimport `plc/automation_cell.xml` into OpenPLC Editor.
- Generate and inspect `program.st`.
- Confirm generated ST matches the intended dependency order.
- Run live normal validation.
- Run live reject validation.
- Run F004 clamp close timeout validation.
- Run F001 emergency-stop validation.
- Run reset/recovery validation.
- Run a deterministic multi-cycle stress test.

## Status

Current status: stabilization implemented in source, final OpenPLC reimport and generated-ST validation pending.

This project should be described as a working prototype with live PLC integration validated, not as a complete or paper-ready PLC experiment.
