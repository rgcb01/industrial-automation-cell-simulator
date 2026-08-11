# Modbus TCP Map

The formal map is stored in `plc/modbus_map.csv`.

Human-readable addresses use common Modbus notation:

- `00001` range: coils.
- `10001` range: discrete inputs.
- `40001` range: holding registers.

Most Modbus client libraries use zero-based offsets internally. For example, human-readable coil `00001` is offset `0`.

The HMI writes command coils. The PLC writes actuator coils. The plant writes sensor inputs. The HMI must not directly command plant actuators.
