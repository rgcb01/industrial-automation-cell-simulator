#pragma once

namespace cell {

struct Inputs {
    bool I00_EntrySensor = false;
    bool I01_StationSensor = false;
    bool I02_ClampClosed = false;
    bool I03_ClampOpen = true;
    bool I04_ProcessComplete = false;
    bool I05_InspectionPass = true;
    bool I06_ExitSensor = false;
    bool I07_EmergencyStop = false;
    bool I10_SafetyGuardClosed = true;
    bool I11_RejectBinFull = false;
    bool I12_InspectionComplete = false;
};

}  // namespace cell
