# Timing Diagram

Example nominal PASS cycle. Timings are configurable in `src/config/MachineConfig.h`.

```txt
Time ->          0.0   1.2   1.7        4.2   4.6   5.1   6.1

EntrySensor      ____####____________________________________
Conveyor         ########_____________________############___
StationSensor    ______#######______________________________
ClampExtend      __________###______________________________
ClampClosed      ____________###################____________
ProcessCmd       _______________############________________
ProcessComplete  _________________________###______________
InspectionDone   ____________________________###___________
ClampRetract     ______________________________###_________
ClampOpen        ####___________ _____________________######
ExitSensor       ______________________________________###__
```

## Sequence Explanation

1. Entry sensor detects the part.
2. Conveyor indexes the part to the station.
3. Station sensor confirms position and conveyor stops.
4. Clamp extends and waits for clamp-closed confirmation.
5. Process command runs only after clamp, part-present and safety interlocks are satisfied.
6. Inspection produces PASS/FAIL result.
7. Clamp retracts.
8. Conveyor clears the station and exit sensor confirms completion.

The state machine monitors timeouts throughout the sequence so the cell cannot wait indefinitely for a missing sensor.
