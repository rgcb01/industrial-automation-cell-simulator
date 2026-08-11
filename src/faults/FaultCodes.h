#pragma once

#include <string>

namespace cell {

enum class Severity { Info, Warning, Fault, Safety };

enum class FaultCode {
    None,
    EmergencyStopActive,
    SafetyGuardOpen,
    PartIndexTimeout,
    ClampCloseTimeout,
    ClampOpenTimeout,
    ProcessTimeout,
    InspectionTimeout,
    PartExitTimeout,
    SensorConflict,
    RejectBinFull,
    PartJam
};

inline std::string faultCodeId(FaultCode code) {
    switch (code) {
        case FaultCode::EmergencyStopActive: return "F001";
        case FaultCode::SafetyGuardOpen: return "F002";
        case FaultCode::PartIndexTimeout: return "F003";
        case FaultCode::ClampCloseTimeout: return "F004";
        case FaultCode::ClampOpenTimeout: return "F005";
        case FaultCode::ProcessTimeout: return "F006";
        case FaultCode::InspectionTimeout: return "F007";
        case FaultCode::PartExitTimeout: return "F008";
        case FaultCode::SensorConflict: return "F009";
        case FaultCode::RejectBinFull: return "F010";
        case FaultCode::PartJam: return "F011";
        case FaultCode::None: return "F000";
    }
    return "F999";
}

inline std::string faultName(FaultCode code) {
    switch (code) {
        case FaultCode::EmergencyStopActive: return "Emergency Stop Active";
        case FaultCode::SafetyGuardOpen: return "Safety Guard Open";
        case FaultCode::PartIndexTimeout: return "Part Index Timeout";
        case FaultCode::ClampCloseTimeout: return "Clamp Close Timeout";
        case FaultCode::ClampOpenTimeout: return "Clamp Open Timeout";
        case FaultCode::ProcessTimeout: return "Process Timeout";
        case FaultCode::InspectionTimeout: return "Inspection Timeout";
        case FaultCode::PartExitTimeout: return "Part Exit Timeout";
        case FaultCode::SensorConflict: return "Sensor Conflict";
        case FaultCode::RejectBinFull: return "Reject Bin Full";
        case FaultCode::PartJam: return "Part Jam";
        case FaultCode::None: return "No Fault";
    }
    return "Unknown Fault";
}

inline Severity severityFor(FaultCode code) {
    if (code == FaultCode::EmergencyStopActive || code == FaultCode::SafetyGuardOpen) return Severity::Safety;
    if (code == FaultCode::RejectBinFull) return Severity::Warning;
    if (code == FaultCode::None) return Severity::Info;
    return Severity::Fault;
}

inline std::string toString(Severity severity) {
    switch (severity) {
        case Severity::Info: return "INFO";
        case Severity::Warning: return "WARNING";
        case Severity::Fault: return "FAULT";
        case Severity::Safety: return "SAFETY";
    }
    return "UNKNOWN";
}

}  // namespace cell
