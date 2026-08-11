#include "simulation/FaultInjector.h"

namespace cell {

FaultInjectionMode faultModeFromString(const std::string& name) {
    if (name == "clamp-fault") return FaultInjectionMode::ClampSensorStuckOff;
    if (name == "clamp-stuck-on") return FaultInjectionMode::ClampSensorStuckOn;
    if (name == "entry-failure") return FaultInjectionMode::EntrySensorFailure;
    if (name == "station-failure") return FaultInjectionMode::StationSensorFailure;
    if (name == "process-timeout") return FaultInjectionMode::ProcessTooLong;
    if (name == "inspection-timeout") return FaultInjectionMode::InspectionTimeout;
    if (name == "reject-bin-full") return FaultInjectionMode::RejectBinFull;
    if (name == "estop") return FaultInjectionMode::EmergencyStop;
    if (name == "guard-open") return FaultInjectionMode::SafetyGuardOpen;
    if (name == "jam") return FaultInjectionMode::PartJam;
    if (name == "sensor-conflict") return FaultInjectionMode::SensorConflict;
    return FaultInjectionMode::None;
}

void FaultInjector::setMode(FaultInjectionMode mode) { mode_ = mode; }
FaultInjectionMode FaultInjector::mode() const { return mode_; }
bool FaultInjector::processCompletionBlocked() const { return mode_ == FaultInjectionMode::ProcessTooLong; }
bool FaultInjector::inspectionCompletionBlocked() const { return mode_ == FaultInjectionMode::InspectionTimeout; }
bool FaultInjector::stationBlocked() const { return mode_ == FaultInjectionMode::StationSensorFailure; }
bool FaultInjector::exitBlocked() const { return mode_ == FaultInjectionMode::PartJam; }
bool FaultInjector::clampMotionBlocked() const { return mode_ == FaultInjectionMode::ClampSensorStuckOff; }

void FaultInjector::applyLegacyAliases(bool& estop_ok, bool& guard_closed, bool& reject_bin_full,
                                       bool& clamp_closed, bool& clamp_open, double now_s) const {
    switch (mode_) {
        case FaultInjectionMode::ClampSensorStuckOff:
            clamp_closed = false;
            break;
        case FaultInjectionMode::ClampSensorStuckOn:
        case FaultInjectionMode::SensorConflict:
            if (mode_ == FaultInjectionMode::ClampSensorStuckOn || now_s > 0.2) {
                clamp_closed = true;
                clamp_open = true;
            }
            break;
        case FaultInjectionMode::RejectBinFull:
            reject_bin_full = true;
            break;
        case FaultInjectionMode::EmergencyStop:
            if (now_s > 0.2) estop_ok = false;
            break;
        case FaultInjectionMode::SafetyGuardOpen:
            if (now_s > 0.3) guard_closed = false;
            break;
        case FaultInjectionMode::None:
        case FaultInjectionMode::EntrySensorFailure:
        case FaultInjectionMode::StationSensorFailure:
        case FaultInjectionMode::ProcessTooLong:
        case FaultInjectionMode::InspectionTimeout:
        case FaultInjectionMode::PartJam:
            break;
    }
}

void FaultInjector::apply(Inputs& inputs, double now_s) const {
    switch (mode_) {
        case FaultInjectionMode::ClampSensorStuckOff:
            inputs.I02_ClampClosed = false;
            break;
        case FaultInjectionMode::ClampSensorStuckOn:
            inputs.I02_ClampClosed = true;
            inputs.I03_ClampOpen = true;
            break;
        case FaultInjectionMode::EntrySensorFailure:
            inputs.I00_EntrySensor = false;
            break;
        case FaultInjectionMode::RejectBinFull:
            inputs.I11_RejectBinFull = true;
            break;
        case FaultInjectionMode::EmergencyStop:
            if (now_s > 0.2) inputs.I07_EmergencyStop = true;
            break;
        case FaultInjectionMode::SafetyGuardOpen:
            if (now_s > 0.3) inputs.I10_SafetyGuardClosed = false;
            break;
        case FaultInjectionMode::SensorConflict:
            if (now_s > 0.2) {
                inputs.I02_ClampClosed = true;
                inputs.I03_ClampOpen = true;
            }
            break;
        case FaultInjectionMode::None:
        case FaultInjectionMode::StationSensorFailure:
        case FaultInjectionMode::ProcessTooLong:
        case FaultInjectionMode::InspectionTimeout:
        case FaultInjectionMode::PartJam:
            break;
    }
}

}  // namespace cell
