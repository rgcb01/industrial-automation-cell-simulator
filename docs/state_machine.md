# State Machine

The simulator uses a deterministic finite state machine. Each state has explicit transitions, timeouts and interlock checks.

```mermaid
stateDiagram-v2
    [*] --> IDLE
    IDLE --> WAITING_FOR_PART: Start
    WAITING_FOR_PART --> INDEXING_PART: Entry sensor + part loaded
    INDEXING_PART --> POSITIONING: Station sensor
    POSITIONING --> CLAMPING: Conveyor stopped
    CLAMPING --> PROCESSING: Clamp closed
    PROCESSING --> INSPECTING: Process complete
    INSPECTING --> ACCEPTING_PART: Inspection PASS
    INSPECTING --> REJECTING_PART: Inspection FAIL
    ACCEPTING_PART --> RELEASING: Accept decision
    REJECTING_PART --> RELEASING: Reject actuator complete
    RELEASING --> WAITING_FOR_PART: Clamp open + part exited

    INDEXING_PART --> FAULT: Index timeout
    CLAMPING --> FAULT: Clamp close timeout
    PROCESSING --> FAULT: Process timeout / guard open
    INSPECTING --> FAULT: Inspection timeout
    RELEASING --> FAULT: Exit timeout
    WAITING_FOR_PART --> EMERGENCY_STOP: E-stop
    INDEXING_PART --> EMERGENCY_STOP: E-stop
    CLAMPING --> EMERGENCY_STOP: E-stop
    PROCESSING --> EMERGENCY_STOP: E-stop
    FAULT --> RECOVERY: Ack + reset + condition removed
    EMERGENCY_STOP --> RECOVERY: E-stop released + reset
    RECOVERY --> WAITING_FOR_PART: Safe station clear
```

## State Responsibilities

| State | Primary behavior | Timeout / fault |
|---|---|---|
| IDLE | Outputs off, waits for Start | None |
| WAITING_FOR_PART | Waits for entry sensor and loaded part | None |
| INDEXING_PART | Runs conveyor until station sensor | F003 Part Index Timeout |
| POSITIONING | Stops conveyor and confirms position | Sensor conflict checks |
| CLAMPING | Commands clamp extend | F004 Clamp Close Timeout |
| PROCESSING | Runs process actuator | F006 Process Timeout |
| INSPECTING | Waits for inspection complete/result | F007 Inspection Timeout |
| ACCEPTING_PART | Marks pass decision | None |
| REJECTING_PART | Fires reject actuator when allowed | F010 Reject Bin Full |
| RELEASING | Retracts clamp and exits part | F008 Part Exit Timeout |
| FAULT | Safe outputs, waits for acknowledgement | Fault latched |
| EMERGENCY_STOP | Immediate safe stop | Requires explicit reset |
| RECOVERY | Safe reset sequence | Returns only after fault removed |

Safety and fault transitions have priority over normal production transitions.
