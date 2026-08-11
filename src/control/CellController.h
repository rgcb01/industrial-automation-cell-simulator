#pragma once

#include <string>
#include <vector>

#include "config/MachineConfig.h"
#include "control/MachineTypes.h"
#include "faults/FaultManager.h"
#include "io/Inputs.h"
#include "io/Outputs.h"
#include "metrics/CycleMetrics.h"
#include "simulation/Part.h"

namespace cell {

enum class ManualCommand {
    JogConveyor,
    ClampExtend,
    ClampRetract,
    ProcessPulse,
    RejectPulse
};

struct EventRecord {
    double timestamp_s = 0.0;
    std::string level;
    MachineState state = MachineState::Idle;
    std::string part_id;
    std::string message;
};

class CellController {
public:
    explicit CellController(MachineConfig config = {});

    void setInputs(const Inputs& inputs);
    const Inputs& inputs() const;
    const Outputs& outputs() const;
    const FaultManager& faults() const;
    FaultManager& faults();
    const CycleMetrics& metrics() const;
    MachineState state() const;
    MachineMode mode() const;
    const std::vector<EventRecord>& events() const;

    void loadPart(const Part& part);
    const Part* currentPart() const;
    void setMode(MachineMode mode);
    void start();
    void stop();
    void reset();
    void faultAcknowledge();
    void emergencyReset();
    bool manualCommand(ManualCommand command);
    void tick(double dt_s);
    void exportLogCsv(const std::string& path) const;

private:
    MachineConfig config_;
    Inputs inputs_;
    Outputs outputs_;
    FaultManager faults_;
    CycleMetrics metrics_;
    MachineState state_ = MachineState::Idle;
    MachineMode mode_ = MachineMode::Auto;
    Part current_part_;
    bool has_part_ = false;
    bool start_requested_ = false;
    bool stop_requested_ = false;
    bool emergency_reset_requested_ = false;
    bool recovery_requested_ = false;
    double now_s_ = 0.0;
    double state_elapsed_s_ = 0.0;
    double cycle_start_s_ = 0.0;
    bool rejected_part_present_ = false;
    std::vector<EventRecord> events_;

    void runAuto();
    void enterState(MachineState next, const std::string& reason);
    void raiseFault(FaultCode code);
    void safeStop();
    void updateLights();
    void completeCycle(bool good);
    void log(const std::string& level, const std::string& message);
    std::string partId() const;
};

}  // namespace cell
