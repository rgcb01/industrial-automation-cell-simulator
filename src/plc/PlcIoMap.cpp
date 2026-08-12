#include "plc/PlcIoMap.h"

namespace cell {

std::vector<bool> packPlantInputs(const PlcInputs& i) {
    return {i.entry_sensor,       i.station_sensor,   i.clamp_open,    i.clamp_closed, i.process_complete,
            i.inspection_complete, i.inspection_pass, i.exit_sensor,   i.guard_closed, i.estop_ok,
            i.reject_bin_full,    i.part_present,     i.jam_detected};
}

std::vector<bool> packCommands(const PlcCommands& c) {
    return {c.start, c.stop, c.reset, c.fault_ack, c.auto_mode, c.manual_mode, c.manual_conveyor_jog,
            c.manual_clamp_extend, c.manual_clamp_retract, c.manual_process, c.manual_reject};
}

PlcOutputs unpackPlcOutputs(const std::vector<bool>& c) {
    PlcOutputs o;
    if (c.size() < PlcIoOffsets::OutputCount) return o;
    o.conveyor_motor = c[0];
    o.clamp_extend = c[1];
    o.clamp_retract = c[2];
    o.process_start = c[3];
    o.inspection_trigger = c[4];
    o.reject_actuator = c[5];
    o.green_stack_light = c[6];
    o.yellow_stack_light = c[7];
    o.red_stack_light = c[8];
    return o;
}

PlcStatus unpackStatusRegisters(const std::vector<uint16_t>& r, PlcStatus fallback) {
    if (r.size() >= 3) {
        fallback.active_fault_code = static_cast<int>(r[0]);
        fallback.active_fault_severity = static_cast<int>(r[1]);
        fallback.sequence_state = static_cast<PlcSequenceState>(r[2]);
        fallback.fault_latched = fallback.active_fault_code != 0;
    }
    return fallback;
}

}  // namespace cell
