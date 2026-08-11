#include "control/CellController.h"

#include <fstream>

#include "control/Interlocks.h"

namespace cell {

CellController::CellController(MachineConfig config) : config_(config) {}

void CellController::setInputs(const Inputs& inputs) { inputs_ = inputs; }
const Inputs& CellController::inputs() const { return inputs_; }
const Outputs& CellController::outputs() const { return outputs_; }
const FaultManager& CellController::faults() const { return faults_; }
FaultManager& CellController::faults() { return faults_; }
const CycleMetrics& CellController::metrics() const { return metrics_; }
MachineState CellController::state() const { return state_; }
MachineMode CellController::mode() const { return mode_; }
const std::vector<EventRecord>& CellController::events() const { return events_; }
const Part* CellController::currentPart() const { return has_part_ ? &current_part_ : nullptr; }

void CellController::loadPart(const Part& part) {
    current_part_ = part;
    current_part_.status = PartStatus::InCell;
    has_part_ = true;
    cycle_start_s_ = now_s_;
    log("INFO", "Part loaded");
}

void CellController::setMode(MachineMode mode) {
    mode_ = mode;
    log("INFO", std::string("Mode selected: ") + toString(mode));
}

void CellController::start() {
    start_requested_ = true;
    log("INFO", "Start requested");
}

void CellController::stop() {
    stop_requested_ = true;
    log("INFO", "Controlled stop requested");
}

void CellController::reset() {
    if (state_ == MachineState::Fault && faults_.acknowledged() && !inputs_.I07_EmergencyStop) {
        recovery_requested_ = true;
        faults_.clearActive();
        enterState(MachineState::Recovery, "operator reset");
    } else if (state_ == MachineState::Idle) {
        start_requested_ = false;
        stop_requested_ = false;
    }
}

void CellController::faultAcknowledge() {
    faults_.acknowledge();
    log("INFO", "Fault acknowledged");
}

void CellController::emergencyReset() {
    if (!inputs_.I07_EmergencyStop && state_ == MachineState::EmergencyStop) {
        emergency_reset_requested_ = true;
        faultAcknowledge();
        enterState(MachineState::Recovery, "emergency reset");
    }
}

bool CellController::manualCommand(ManualCommand command) {
    if (mode_ != MachineMode::Manual) return false;
    outputs_ = Outputs{};
    switch (command) {
        case ManualCommand::JogConveyor:
            if (!Interlocks::conveyorAllowed(inputs_).allowed) return false;
            outputs_.Q00_ConveyorMotor = true;
            break;
        case ManualCommand::ClampExtend:
            if (!Interlocks::clampExtendAllowed(inputs_, outputs_).allowed) return false;
            outputs_.Q01_ClampExtend = true;
            break;
        case ManualCommand::ClampRetract:
            if (!Interlocks::clampRetractAllowed(outputs_).allowed) return false;
            outputs_.Q02_ClampRetract = true;
            break;
        case ManualCommand::ProcessPulse:
            if (!Interlocks::processAllowed(inputs_).allowed) return false;
            outputs_.Q03_ProcessCommand = true;
            break;
        case ManualCommand::RejectPulse:
            if (!Interlocks::rejectAllowed(inputs_, rejected_part_present_).allowed) return false;
            outputs_.Q04_RejectActuator = true;
            break;
    }
    updateLights();
    return true;
}

void CellController::tick(double dt_s) {
    now_s_ += dt_s;
    state_elapsed_s_ += dt_s;

    if (inputs_.I07_EmergencyStop && state_ != MachineState::EmergencyStop) {
        raiseFault(FaultCode::EmergencyStopActive);
        enterState(MachineState::EmergencyStop, "E-stop active");
    }
    if (Interlocks::sensorConflict(inputs_, outputs_)) {
        raiseFault(FaultCode::SensorConflict);
    }
    if (!inputs_.I10_SafetyGuardClosed && state_ == MachineState::Processing) {
        raiseFault(FaultCode::SafetyGuardOpen);
    }
    if (inputs_.I11_RejectBinFull) {
        raiseFault(FaultCode::RejectBinFull);
    }
    if (faults_.hasActiveFault() && state_ != MachineState::EmergencyStop && state_ != MachineState::Recovery) {
        enterState(MachineState::Fault, "active fault");
    }

    if (state_ == MachineState::EmergencyStop) {
        safeStop();
        metrics_.addDowntime(dt_s);
        updateLights();
        return;
    }
    if (state_ == MachineState::Fault) {
        safeStop();
        metrics_.addDowntime(dt_s);
        updateLights();
        return;
    }
    if (mode_ == MachineMode::Auto) runAuto();
    updateLights();
}

void CellController::runAuto() {
    outputs_ = Outputs{};
    if (stop_requested_) {
        enterState(MachineState::Idle, "controlled stop");
        stop_requested_ = false;
        return;
    }
    switch (state_) {
        case MachineState::Idle:
            if (start_requested_) enterState(MachineState::WaitingForPart, "start");
            break;
        case MachineState::WaitingForPart:
            if (inputs_.I00_EntrySensor && has_part_) {
                enterState(MachineState::IndexingPart, "entry sensor active");
            }
            break;
        case MachineState::IndexingPart:
            if (state_elapsed_s_ > config_.part_index_timeout_s) raiseFault(FaultCode::PartIndexTimeout);
            if (Interlocks::conveyorAllowed(inputs_).allowed) outputs_.Q00_ConveyorMotor = true;
            if (inputs_.I01_StationSensor) enterState(MachineState::Positioning, "station sensor active");
            break;
        case MachineState::Positioning:
            enterState(MachineState::Clamping, "part positioned");
            break;
        case MachineState::Clamping:
            if (state_elapsed_s_ > config_.clamp_close_timeout_s) raiseFault(FaultCode::ClampCloseTimeout);
            if (Interlocks::clampExtendAllowed(inputs_, outputs_).allowed) outputs_.Q01_ClampExtend = true;
            if (inputs_.I02_ClampClosed) {
                current_part_.status = PartStatus::Processing;
                enterState(MachineState::Processing, "clamp closed");
            }
            break;
        case MachineState::Processing:
            if (state_elapsed_s_ > config_.process_timeout_s) raiseFault(FaultCode::ProcessTimeout);
            if (Interlocks::processAllowed(inputs_).allowed) outputs_.Q03_ProcessCommand = true;
            if (inputs_.I04_ProcessComplete) enterState(MachineState::Inspecting, "process complete");
            break;
        case MachineState::Inspecting:
            if (state_elapsed_s_ > config_.inspection_timeout_s) raiseFault(FaultCode::InspectionTimeout);
            if (inputs_.I12_InspectionComplete) {
                enterState(inputs_.I05_InspectionPass ? MachineState::AcceptingPart : MachineState::RejectingPart,
                           inputs_.I05_InspectionPass ? "inspection pass" : "inspection fail");
            }
            break;
        case MachineState::AcceptingPart:
            current_part_.status = PartStatus::Passed;
            enterState(MachineState::Releasing, "accepted part");
            break;
        case MachineState::RejectingPart:
            rejected_part_present_ = true;
            if (Interlocks::rejectAllowed(inputs_, rejected_part_present_).allowed) outputs_.Q04_RejectActuator = true;
            if (state_elapsed_s_ >= config_.reject_actuation_time_s) {
                current_part_.status = PartStatus::Rejected;
                rejected_part_present_ = false;
                enterState(MachineState::Releasing, "rejected part");
            }
            break;
        case MachineState::Releasing:
            if (state_elapsed_s_ > config_.clamp_open_timeout_s + config_.exit_timeout_s) raiseFault(FaultCode::PartExitTimeout);
            if (!inputs_.I03_ClampOpen) {
                if (Interlocks::clampRetractAllowed(outputs_).allowed) outputs_.Q02_ClampRetract = true;
            } else {
                if (Interlocks::conveyorAllowed(inputs_).allowed) outputs_.Q00_ConveyorMotor = true;
                if (inputs_.I06_ExitSensor) completeCycle(current_part_.quality_pass);
            }
            break;
        case MachineState::Recovery:
            metrics_.addRecoveryTime(0.0);
            outputs_.Q02_ClampRetract = !inputs_.I03_ClampOpen;
            if (inputs_.I03_ClampOpen && !inputs_.I07_EmergencyStop && !faults_.hasActiveFault()) {
                has_part_ = false;
                enterState(MachineState::WaitingForPart, "recovery complete");
            }
            break;
        case MachineState::Fault:
        case MachineState::EmergencyStop:
            break;
    }
}

void CellController::enterState(MachineState next, const std::string& reason) {
    if (state_ == next) return;
    log("INFO", "STATE " + toString(state_) + " -> " + toString(next) + " | " + reason);
    state_ = next;
    state_elapsed_s_ = 0.0;
}

void CellController::raiseFault(FaultCode code) {
    bool had_fault = faults_.hasActiveFault();
    faults_.raise(now_s_, code, state_, partId());
    if (!had_fault && faults_.hasActiveFault()) {
        metrics_.recordFault(now_s_);
        log("FAULT", faultCodeId(code) + " " + faultName(code));
    }
}

void CellController::safeStop() {
    outputs_.Q00_ConveyorMotor = false;
    outputs_.Q01_ClampExtend = false;
    outputs_.Q02_ClampRetract = false;
    outputs_.Q03_ProcessCommand = false;
    outputs_.Q04_RejectActuator = false;
}

void CellController::updateLights() {
    outputs_.Q05_GreenLight = state_ == MachineState::WaitingForPart || state_ == MachineState::IndexingPart ||
                              state_ == MachineState::Processing || state_ == MachineState::Inspecting;
    outputs_.Q06_YellowLight = mode_ == MachineMode::Manual || state_ == MachineState::Recovery || state_ == MachineState::Idle;
    outputs_.Q07_RedLight = state_ == MachineState::Fault || state_ == MachineState::EmergencyStop || faults_.hasActiveFault();
}

void CellController::completeCycle(bool good) {
    current_part_.status = PartStatus::Completed;
    metrics_.recordCycle(good, now_s_ - cycle_start_s_, now_s_);
    log("INFO", "Cycle complete: " + partId());
    has_part_ = false;
    enterState(MachineState::WaitingForPart, "cycle complete");
}

void CellController::log(const std::string& level, const std::string& message) {
    events_.push_back(EventRecord{now_s_, level, state_, partId(), message});
}

std::string CellController::partId() const {
    return has_part_ ? current_part_.id : "";
}

void CellController::exportLogCsv(const std::string& path) const {
    std::ofstream file(path);
    file << "timestamp_s,level,state,part_id,message\n";
    for (const auto& event : events_) {
        file << event.timestamp_s << ',' << event.level << ',' << toString(event.state) << ','
             << event.part_id << ',' << event.message << '\n';
    }
}

}  // namespace cell
