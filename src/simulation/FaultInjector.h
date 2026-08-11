#pragma once

#include <string>

#include "io/Inputs.h"

namespace cell {

enum class FaultInjectionMode {
    None,
    ClampSensorStuckOff,
    ClampSensorStuckOn,
    EntrySensorFailure,
    StationSensorFailure,
    ProcessTooLong,
    InspectionTimeout,
    RejectBinFull,
    EmergencyStop,
    SafetyGuardOpen,
    PartJam,
    SensorConflict
};

FaultInjectionMode faultModeFromString(const std::string& name);

class FaultInjector {
public:
    void setMode(FaultInjectionMode mode);
    FaultInjectionMode mode() const;
    bool processCompletionBlocked() const;
    bool inspectionCompletionBlocked() const;
    bool stationBlocked() const;
    bool exitBlocked() const;
    bool clampMotionBlocked() const;
    void applyLegacyAliases(bool& estop_ok, bool& guard_closed, bool& reject_bin_full,
                            bool& clamp_closed, bool& clamp_open, double now_s) const;
    void apply(Inputs& inputs, double now_s) const;

private:
    FaultInjectionMode mode_ = FaultInjectionMode::None;
};

}  // namespace cell
