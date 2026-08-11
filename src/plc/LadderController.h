#pragma once

#include "config/MachineConfig.h"
#include "plc/PlcIoImage.h"

namespace cell {

class LadderController {
public:
    explicit LadderController(MachineConfig config = {});

    void setCommands(const PlcCommands& commands);
    void scan(const PlcInputs& inputs, double scan_period_s);

    const PlcOutputs& outputs() const;
    const PlcStatus& status() const;

private:
    MachineConfig config_;
    PlcCommands commands_;
    PlcOutputs outputs_;
    PlcStatus status_;
    double step_elapsed_s_ = 0.0;

    void clearUnsafeOutputs();
    void setFault(int code, int severity);
    void enterState(PlcSequenceState next);
    bool healthy(const PlcInputs& inputs) const;
    bool conveyorAllowed(const PlcInputs& inputs) const;
    bool processAllowed(const PlcInputs& inputs) const;
    void runAuto(const PlcInputs& inputs);
    void runManual(const PlcInputs& inputs);
    void updateLights();
};

}  // namespace cell
