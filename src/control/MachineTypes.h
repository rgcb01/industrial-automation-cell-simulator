#pragma once

#include <string>

namespace cell {

enum class MachineMode { Manual, Auto };
enum class MachineState {
    Idle,
    WaitingForPart,
    IndexingPart,
    Positioning,
    Clamping,
    Processing,
    Inspecting,
    AcceptingPart,
    RejectingPart,
    Releasing,
    Fault,
    EmergencyStop,
    Recovery
};

enum class PartStatus { Created, InCell, Processing, Passed, Rejected, Completed };

inline std::string toString(MachineMode mode) {
    return mode == MachineMode::Auto ? "AUTO" : "MANUAL";
}

inline std::string toString(MachineState state) {
    switch (state) {
        case MachineState::Idle: return "IDLE";
        case MachineState::WaitingForPart: return "WAITING_FOR_PART";
        case MachineState::IndexingPart: return "INDEXING_PART";
        case MachineState::Positioning: return "POSITIONING";
        case MachineState::Clamping: return "CLAMPING";
        case MachineState::Processing: return "PROCESSING";
        case MachineState::Inspecting: return "INSPECTING";
        case MachineState::AcceptingPart: return "ACCEPTING_PART";
        case MachineState::RejectingPart: return "REJECTING_PART";
        case MachineState::Releasing: return "RELEASING";
        case MachineState::Fault: return "FAULT";
        case MachineState::EmergencyStop: return "EMERGENCY_STOP";
        case MachineState::Recovery: return "RECOVERY";
    }
    return "UNKNOWN";
}

inline std::string toString(PartStatus status) {
    switch (status) {
        case PartStatus::Created: return "CREATED";
        case PartStatus::InCell: return "IN_CELL";
        case PartStatus::Processing: return "PROCESSING";
        case PartStatus::Passed: return "PASSED";
        case PartStatus::Rejected: return "REJECTED";
        case PartStatus::Completed: return "COMPLETED";
    }
    return "UNKNOWN";
}

}  // namespace cell
