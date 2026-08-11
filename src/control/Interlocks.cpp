#include "control/Interlocks.h"

namespace cell {

InterlockResult Interlocks::conveyorAllowed(const Inputs& inputs) {
    if (inputs.I07_EmergencyStop) return {false, "emergency stop active"};
    if (!inputs.I10_SafetyGuardClosed) return {false, "safety guard open"};
    if (inputs.I02_ClampClosed) return {false, "clamp closed"};
    return {true, ""};
}

InterlockResult Interlocks::clampExtendAllowed(const Inputs& inputs, const Outputs&) {
    if (inputs.I07_EmergencyStop) return {false, "emergency stop active"};
    if (!inputs.I10_SafetyGuardClosed) return {false, "safety guard open"};
    if (!inputs.I01_StationSensor) return {false, "no part at station"};
    return {true, ""};
}

InterlockResult Interlocks::clampRetractAllowed(const Outputs& outputs) {
    if (outputs.Q03_ProcessCommand) return {false, "process actuator active"};
    return {true, ""};
}

InterlockResult Interlocks::processAllowed(const Inputs& inputs) {
    if (inputs.I07_EmergencyStop) return {false, "emergency stop active"};
    if (!inputs.I10_SafetyGuardClosed) return {false, "safety guard open"};
    if (!inputs.I01_StationSensor) return {false, "part not present"};
    if (!inputs.I02_ClampClosed) return {false, "clamp not closed"};
    return {true, ""};
}

InterlockResult Interlocks::rejectAllowed(const Inputs& inputs, bool rejected_part_present) {
    if (inputs.I07_EmergencyStop) return {false, "emergency stop active"};
    if (!inputs.I10_SafetyGuardClosed) return {false, "safety guard open"};
    if (inputs.I11_RejectBinFull) return {false, "reject bin full"};
    if (!rejected_part_present) return {false, "no rejected part present"};
    return {true, ""};
}

bool Interlocks::sensorConflict(const Inputs& inputs, const Outputs& outputs) {
    if (inputs.I02_ClampClosed && inputs.I03_ClampOpen) return true;
    if (!inputs.I01_StationSensor && outputs.Q03_ProcessCommand) return true;
    if (inputs.I01_StationSensor && inputs.I06_ExitSensor) return true;
    return false;
}

}  // namespace cell
