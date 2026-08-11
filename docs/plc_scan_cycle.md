# PLC Scan Cycle

The target runtime follows the standard PLC scan concept:

1. Read Modbus-backed plant inputs.
2. Execute IEC 61131-3 logic.
3. Evaluate timers, permissives and alarms.
4. Write output coils/registers.
5. Repeat.

The C++ digital plant uses a physics update interval. The PLC scan period and plant physics update do not have to be identical. For deterministic offline validation, the integration harness uses a fixed 50 ms scan/update step by default.

```text
Plant sensors -> PLC input image -> Ladder logic -> PLC output image -> Plant actuators
```

The plant owns physical state such as part position and clamp position. The PLC owns sequence state, command outputs, permissives, timers and latched faults.
