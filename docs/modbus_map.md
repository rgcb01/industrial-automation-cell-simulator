# Modbus TCP Map

The formal map is stored in `plc/modbus_map.csv`.

Human-readable addresses use common Modbus notation:

- `00001` range: coils.
- `40001` range: holding registers.

Most Modbus client libraries use zero-based offsets internally. For example, human-readable coil `00001` is offset `0`.

For the live OpenPLC Runtime v4 slave workflow, simulated plant sensors are mapped to writable `%MX2.x` memory coils starting at coil `00033` / offset `32`.

This is intentional. Modbus discrete inputs are normally read-only from an external client, so a C++ plant acting as a Modbus client cannot update `%IX` inputs through standard function codes. The PLC still uses industrial-style input tag names such as `EntrySensor` and `ClampClosed`, but their live Modbus locations are writable memory coils.

The HMI writes command coils. The PLC writes actuator coils. The plant writes sensor memory coils. The HMI must not directly command plant actuators.

## Startup Diagnostics

The PLC exposes internal startup diagnostics as located memory coils so the live simulator and HMI can verify the start handshake without forcing control state from C++:

| Human address | Offset | IEC location | Tag | Meaning |
|---|---:|---|---|---|
| `00028` | `27` | `%MX1.3` | `RunLatch` | PLC master run latch |
| `00029` | `28` | `%MX1.4` | `MachinePermissive` | `EStopOK AND GuardClosed AND NOT RejectBinFull AND NOT FaultLatched` |
| `00030` | `29` | `%MX1.5` | `FaultLatched` | Any PLC fault is latched |
| `00031` | `30` | `%MX1.6` | `FaultAcknowledged` | Fault acknowledgement latch |

After changing `plc/automation_cell.xml`, reimport it in OpenPLC Editor, perform a clean build/upload, and place the runtime back in RUN before live validation.
