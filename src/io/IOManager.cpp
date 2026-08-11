#include "io/IOManager.h"

namespace cell {

Inputs& IOManager::inputs() { return inputs_; }
Outputs& IOManager::outputs() { return outputs_; }
const Inputs& IOManager::inputs() const { return inputs_; }
const Outputs& IOManager::outputs() const { return outputs_; }

void IOManager::forceSafeOutputs() {
    outputs_.Q00_ConveyorMotor = false;
    outputs_.Q01_ClampExtend = false;
    outputs_.Q02_ClampRetract = false;
    outputs_.Q03_ProcessCommand = false;
    outputs_.Q04_RejectActuator = false;
    outputs_.Q05_GreenLight = false;
    outputs_.Q06_YellowLight = false;
    outputs_.Q07_RedLight = true;
}

}  // namespace cell
