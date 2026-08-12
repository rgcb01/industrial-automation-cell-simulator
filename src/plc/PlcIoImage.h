#pragma once

#include <string>

namespace cell {

enum class PlcSequenceState {
    Idle = 0,
    Waiting = 10,
    Indexing = 20,
    Positioning = 30,
    Clamping = 40,
    Processing = 50,
    Inspecting = 60,
    Accepting = 70,
    Rejecting = 80,
    Releasing = 90,
    Fault = 100,
    EmergencyStop = 110
};

struct PlcInputs {
    bool entry_sensor = false;
    bool station_sensor = false;
    bool clamp_open = true;
    bool clamp_closed = false;
    bool process_complete = false;
    bool inspection_complete = false;
    bool inspection_pass = true;
    bool exit_sensor = false;
    bool guard_closed = true;
    bool estop_ok = true;
    bool reject_bin_full = false;
    bool part_present = false;
    bool jam_detected = false;
};

struct PlcOutputs {
    bool conveyor_motor = false;
    bool clamp_extend = false;
    bool clamp_retract = false;
    bool process_start = false;
    bool inspection_trigger = false;
    bool reject_actuator = false;
    bool green_stack_light = false;
    bool yellow_stack_light = false;
    bool red_stack_light = false;
};

struct PlcCommands {
    bool start = false;
    bool stop = false;
    bool reset = false;
    bool fault_ack = false;
    bool auto_mode = true;
    bool manual_mode = false;
    bool manual_conveyor_jog = false;
    bool manual_clamp_extend = false;
    bool manual_clamp_retract = false;
    bool manual_process = false;
    bool manual_reject = false;
};

struct PlcStatus {
    bool run_latch = false;
    bool machine_permissive = false;
    bool fault_latched = false;
    bool fault_acknowledged = false;
    int active_fault_code = 0;
    int active_fault_severity = 0;
    PlcSequenceState sequence_state = PlcSequenceState::Idle;
    int scan_count = 0;
};

inline std::string toString(PlcSequenceState state) {
    switch (state) {
        case PlcSequenceState::Idle: return "IDLE";
        case PlcSequenceState::Waiting: return "WAITING";
        case PlcSequenceState::Indexing: return "INDEXING";
        case PlcSequenceState::Positioning: return "POSITIONING";
        case PlcSequenceState::Clamping: return "CLAMPING";
        case PlcSequenceState::Processing: return "PROCESSING";
        case PlcSequenceState::Inspecting: return "INSPECTING";
        case PlcSequenceState::Accepting: return "ACCEPTING";
        case PlcSequenceState::Releasing: return "RELEASING";
        case PlcSequenceState::Rejecting: return "REJECTING";
        case PlcSequenceState::Fault: return "FAULT";
        case PlcSequenceState::EmergencyStop: return "EMERGENCY_STOP";
    }
    return "UNKNOWN";
}

}  // namespace cell
