# Fault Scenarios

The simulator includes fault injection modes to demonstrate troubleshooting and recovery behavior without modifying code.

## Scenario 1: Clamp Does Not Close

Command:

```bash
cell_simulator --scenario clamp-fault
```

Symptoms: clamp extend is commanded, but clamp-closed feedback never arrives.

Detected condition: clamp close timeout.

Control response: process actuator remains inhibited, outputs move to safe state and F004 is latched.

Operator recovery: acknowledge fault, verify clamp is safe, reset, execute recovery.

Engineering investigation: clamp actuator, air pressure, closed sensor, mechanical obstruction, wiring.

## Scenario 2: Part Jam

Command:

```bash
cell_simulator --scenario jam
```

Symptoms: part reaches station but does not exit after release.

Detected condition: part exit timeout.

Control response: conveyor stops, F008/F011-style jam investigation is required.

Operator recovery: clear jam, verify exit sensor, acknowledge and reset.

Engineering investigation: outfeed path, fixture interference, conveyor drive, exit sensor alignment.

## Scenario 3: Sensor Conflict

Command:

```bash
cell_simulator --scenario sensor-conflict
```

Symptoms: mutually exclusive sensors are active at the same time.

Detected condition: clamp open and clamp closed are both true.

Control response: F009 Sensor Conflict, safe outputs and fault state.

Operator recovery: acknowledge after the physical condition is corrected.

Engineering investigation: stuck sensor, incorrect wiring, sensor target alignment, failed input module.

## Scenario 4: Emergency Stop During Processing

Command:

```bash
cell_simulator --scenario estop
```

Symptoms: E-stop input becomes active during automatic operation.

Detected condition: emergency stop active.

Control response: immediate safe stop, conveyor off, process off, reject actuator off, EMERGENCY_STOP state.

Operator recovery: release E-stop, acknowledge, emergency reset, controlled recovery.

Engineering investigation: why E-stop was pressed, safe state verification, restart procedure.

## Scenario 5: Reject Bin Full

Command:

```bash
cell_simulator --scenario reject-bin-full
```

Symptoms: reject-bin sensor indicates full.

Detected condition: reject bin full.

Control response: F010 prevents reject actuator from firing into a full bin.

Operator recovery: empty reject bin, verify sensor clears, acknowledge and reset.

Engineering investigation: bin capacity, sensor location, reject chute, operator standard work.
