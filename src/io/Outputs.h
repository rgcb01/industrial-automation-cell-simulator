#pragma once

#include <string>

namespace cell {

enum class StackLight { Off, Green, Yellow, Red };

struct Outputs {
    bool Q00_ConveyorMotor = false;
    bool Q01_ClampExtend = false;
    bool Q02_ClampRetract = false;
    bool Q03_ProcessCommand = false;
    bool Q04_RejectActuator = false;
    bool Q05_GreenLight = false;
    bool Q06_YellowLight = false;
    bool Q07_RedLight = false;
};

inline std::string stackLightName(const Outputs& outputs) {
    if (outputs.Q07_RedLight) return "RED";
    if (outputs.Q06_YellowLight) return "YELLOW";
    if (outputs.Q05_GreenLight) return "GREEN";
    return "OFF";
}

}  // namespace cell
