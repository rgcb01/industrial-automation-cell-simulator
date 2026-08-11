#include "plc/LadderController.h"

namespace cell {

LadderController::LadderController(MachineConfig config) : config_(config) {}

void LadderController::setCommands(const PlcCommands& commands) { commands_ = commands; }
const PlcOutputs& LadderController::outputs() const { return outputs_; }
const PlcStatus& LadderController::status() const { return status_; }

void LadderController::scan(const PlcInputs& inputs, double scan_period_s) {
    status_.scan_count += 1;
    step_elapsed_s_ += scan_period_s;
    outputs_ = PlcOutputs{};

    if (!inputs.estop_ok) {
        setFault(1, 3);
        enterState(PlcSequenceState::EmergencyStop);
    } else if (!inputs.guard_closed && status_.run_latch) {
        setFault(2, 3);
    } else if (inputs.clamp_open && inputs.clamp_closed) {
        setFault(9, 2);
    } else if (inputs.reject_bin_full) {
        setFault(10, 1);
    } else if (inputs.jam_detected) {
        setFault(11, 2);
    }

    if (commands_.fault_ack) status_.fault_acknowledged = true;
    if (commands_.reset && status_.fault_acknowledged && inputs.estop_ok && inputs.guard_closed) {
        status_.fault_latched = false;
        status_.fault_acknowledged = false;
        status_.active_fault_code = 0;
        status_.active_fault_severity = 0;
        enterState(PlcSequenceState::Idle);
    }

    if (commands_.stop || status_.fault_latched) status_.run_latch = false;
    if (commands_.start && healthy(inputs) && commands_.auto_mode) status_.run_latch = true;
    status_.machine_permissive = healthy(inputs) && !status_.fault_latched;

    if (status_.fault_latched) {
        if (status_.sequence_state != PlcSequenceState::EmergencyStop) enterState(PlcSequenceState::Fault);
        clearUnsafeOutputs();
        updateLights();
        return;
    }

    if (commands_.manual_mode) {
        runManual(inputs);
    } else if (commands_.auto_mode && status_.run_latch) {
        runAuto(inputs);
    } else {
        enterState(PlcSequenceState::Idle);
    }

    updateLights();
}

void LadderController::clearUnsafeOutputs() { outputs_ = PlcOutputs{}; }

void LadderController::setFault(int code, int severity) {
    if (status_.fault_latched) return;
    status_.fault_latched = true;
    status_.active_fault_code = code;
    status_.active_fault_severity = severity;
}

void LadderController::enterState(PlcSequenceState next) {
    if (status_.sequence_state == next) return;
    status_.sequence_state = next;
    step_elapsed_s_ = 0.0;
}

bool LadderController::healthy(const PlcInputs& inputs) const {
    return inputs.estop_ok && inputs.guard_closed && !inputs.reject_bin_full;
}

bool LadderController::conveyorAllowed(const PlcInputs& inputs) const {
    return status_.machine_permissive && !inputs.clamp_closed;
}

bool LadderController::processAllowed(const PlcInputs& inputs) const {
    return status_.machine_permissive && inputs.station_sensor && inputs.clamp_closed;
}

void LadderController::runAuto(const PlcInputs& inputs) {
    switch (status_.sequence_state) {
        case PlcSequenceState::Idle:
            enterState(PlcSequenceState::Waiting);
            break;
        case PlcSequenceState::Waiting:
            if (inputs.entry_sensor && inputs.part_present) enterState(PlcSequenceState::Indexing);
            break;
        case PlcSequenceState::Indexing:
            outputs_.conveyor_motor = conveyorAllowed(inputs);
            if (step_elapsed_s_ > config_.part_index_timeout_s) setFault(3, 2);
            if (inputs.station_sensor) enterState(PlcSequenceState::Clamping);
            break;
        case PlcSequenceState::Clamping:
            outputs_.clamp_extend = status_.machine_permissive && !inputs.clamp_closed;
            if (step_elapsed_s_ > config_.clamp_close_timeout_s) setFault(4, 2);
            if (inputs.clamp_closed) enterState(PlcSequenceState::Processing);
            break;
        case PlcSequenceState::Processing:
            outputs_.process_start = processAllowed(inputs);
            if (step_elapsed_s_ > config_.process_timeout_s) setFault(6, 2);
            if (inputs.process_complete) enterState(PlcSequenceState::Inspecting);
            break;
        case PlcSequenceState::Inspecting:
            outputs_.inspection_trigger = status_.machine_permissive;
            if (step_elapsed_s_ > config_.inspection_timeout_s) setFault(7, 2);
            if (inputs.inspection_complete) {
                enterState(inputs.inspection_pass ? PlcSequenceState::Releasing : PlcSequenceState::Rejecting);
            }
            break;
        case PlcSequenceState::Rejecting:
            outputs_.reject_actuator = status_.machine_permissive && !inputs.reject_bin_full;
            if (step_elapsed_s_ >= config_.reject_actuation_time_s) enterState(PlcSequenceState::Releasing);
            break;
        case PlcSequenceState::Releasing:
            outputs_.clamp_retract = status_.machine_permissive && !inputs.clamp_open;
            if (inputs.clamp_open) outputs_.conveyor_motor = conveyorAllowed(inputs);
            if (step_elapsed_s_ > config_.clamp_open_timeout_s + config_.exit_timeout_s) setFault(8, 2);
            if (inputs.exit_sensor) enterState(PlcSequenceState::Waiting);
            break;
        case PlcSequenceState::Fault:
        case PlcSequenceState::EmergencyStop:
            break;
    }
}

void LadderController::runManual(const PlcInputs& inputs) {
    enterState(PlcSequenceState::Idle);
    outputs_.conveyor_motor = commands_.manual_conveyor_jog && conveyorAllowed(inputs);
    outputs_.clamp_extend = commands_.manual_clamp_extend && status_.machine_permissive && !inputs.clamp_closed;
    outputs_.clamp_retract = commands_.manual_clamp_retract && status_.machine_permissive && !inputs.clamp_open;
    outputs_.process_start = commands_.manual_process && processAllowed(inputs);
    outputs_.reject_actuator = commands_.manual_reject && status_.machine_permissive && !inputs.reject_bin_full;
}

void LadderController::updateLights() {
    outputs_.green_stack_light = status_.run_latch && !status_.fault_latched;
    outputs_.yellow_stack_light = !status_.run_latch && !status_.fault_latched;
    outputs_.red_stack_light = status_.fault_latched;
}

}  // namespace cell
