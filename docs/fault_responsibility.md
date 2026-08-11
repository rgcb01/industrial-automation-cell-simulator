# Fault Responsibility

| Fault | Plant injected condition | PLC detection method | PLC code | Safe response |
|---|---|---|---|---|
| Emergency stop | `EStopOK = FALSE` | Safety permissive drops | F001 | Conveyor, process and reject outputs off |
| Safety guard open | `GuardClosed = FALSE` | Run permissive drops | F002 | Unsafe outputs off, red stack light |
| Part index timeout | Station sensor does not arrive | Index timer expires | F003 | Conveyor off, fault latched |
| Clamp close timeout | Clamp does not reach closed feedback | Clamp close timer expires | F004 | Clamp/conveyor/process off |
| Process timeout | Process complete feedback never arrives | Process timer expires | F006 | Process output off |
| Inspection timeout | Inspection complete never arrives | Inspection timer expires | F007 | Inspection trigger off |
| Exit timeout / jam | Exit sensor does not arrive | Release timer expires | F008 | Conveyor off, fault latched |
| Sensor conflict | Clamp open and closed both true | Conflict rung | F009 | Fault latched |
| Reject bin full | Reject bin full input true | Reject permissive/fault rung | F010 | Reject inhibited |
| Part jam | Jam signal or missing exit | Jam/exit logic | F011/F008 | Conveyor off |
