#include "simulation/CellSimulator.h"

#include <filesystem>
#include <fstream>

#include "io/Outputs.h"

namespace cell {

CellSimulator::CellSimulator(MachineConfig config, unsigned seed)
    : config_(config),
      controller_(config),
      rng_(seed),
      reject_distribution_(config.defect_probability) {
    physical_inputs_.I03_ClampOpen = true;
    physical_inputs_.I10_SafetyGuardClosed = true;
}

CellController& CellSimulator::controller() { return controller_; }
const CellController& CellSimulator::controller() const { return controller_; }
void CellSimulator::setFaultMode(FaultInjectionMode mode) { injector_.setMode(mode); }
void CellSimulator::forceNextPartReject(bool reject) {
    force_reject_ = reject;
    force_reject_set_ = true;
}

SimulationResult CellSimulator::run(int parts, double max_time_s, double dt_s) {
    target_parts_ = parts;
    controller_.setMode(MachineMode::Auto);
    controller_.start();
    while (now_s_ < max_time_s && controller_.metrics().snapshot(now_s_).total_parts < parts) {
        step(dt_s);
        if (controller_.state() == MachineState::Fault || controller_.state() == MachineState::EmergencyStop) break;
    }
    auto snapshot = controller_.metrics().snapshot(now_s_);
    return SimulationResult{
        snapshot.total_parts >= parts,
        controller_.state(),
        snapshot,
        static_cast<int>(controller_.events().size()),
        static_cast<int>(controller_.faults().history().size())
    };
}

void CellSimulator::step(double dt_s) {
    now_s_ += dt_s;
    maybeLoadPart();
    updatePhysicalInputs(dt_s);
    injector_.apply(physical_inputs_, now_s_);
    controller_.setInputs(physical_inputs_);
    controller_.tick(dt_s);
}

void CellSimulator::maybeLoadPart() {
    if (controller_.currentPart() != nullptr) return;
    if (target_parts_ > 0 && next_part_index_ >= target_parts_) return;
    if (controller_.state() != MachineState::Idle && controller_.state() != MachineState::WaitingForPart) return;

    bool quality_pass = nextQualityPass();
    Part part = makePart(next_part_index_++, now_s_, quality_pass, config_.process_time_s);
    controller_.loadPart(part);
    physical_inputs_.I00_EntrySensor = true;
    physical_inputs_.I06_ExitSensor = false;
    exit_seen_ = false;
}

void CellSimulator::updatePhysicalInputs(double dt_s) {
    const auto& outputs = controller_.outputs();
    MachineState state = controller_.state();
    if (state != last_state_) {
        phase_timer_s_ = 0.0;
        last_state_ = state;
    }

    if (outputs.Q00_ConveyorMotor || outputs.Q01_ClampExtend || outputs.Q02_ClampRetract ||
        outputs.Q03_ProcessCommand || outputs.Q04_RejectActuator) {
        phase_timer_s_ += dt_s;
    } else if (state == MachineState::WaitingForPart || state == MachineState::Positioning ||
               state == MachineState::AcceptingPart || state == MachineState::RejectingPart) {
        phase_timer_s_ = 0.0;
    }

    if (state == MachineState::IndexingPart && outputs.Q00_ConveyorMotor && !injector_.stationBlocked()) {
        if (phase_timer_s_ >= config_.conveyor_index_time_s) {
            physical_inputs_.I01_StationSensor = true;
            physical_inputs_.I00_EntrySensor = false;
        }
    }

    if (outputs.Q01_ClampExtend) {
        physical_inputs_.I03_ClampOpen = false;
        if (phase_timer_s_ >= config_.clamp_extend_time_s) {
            physical_inputs_.I02_ClampClosed = true;
        }
    }

    if (outputs.Q02_ClampRetract) {
        physical_inputs_.I02_ClampClosed = false;
        if (phase_timer_s_ >= config_.clamp_retract_time_s) {
            physical_inputs_.I03_ClampOpen = true;
        }
    }

    if (state == MachineState::Processing && outputs.Q03_ProcessCommand && !injector_.processCompletionBlocked()) {
        if (phase_timer_s_ >= config_.process_time_s) physical_inputs_.I04_ProcessComplete = true;
    } else if (state != MachineState::Processing) {
        physical_inputs_.I04_ProcessComplete = false;
    }

    if (state == MachineState::Inspecting && !injector_.inspectionCompletionBlocked()) {
        if (phase_timer_s_ >= config_.inspection_time_s) {
            physical_inputs_.I12_InspectionComplete = true;
            const Part* part = controller_.currentPart();
            physical_inputs_.I05_InspectionPass = part == nullptr ? true : part->quality_pass;
        }
    } else if (state != MachineState::Inspecting) {
        physical_inputs_.I12_InspectionComplete = false;
    }

    if (state == MachineState::Releasing && physical_inputs_.I03_ClampOpen && outputs.Q00_ConveyorMotor && !injector_.exitBlocked()) {
        if (phase_timer_s_ >= config_.exit_time_s && !exit_seen_) {
            physical_inputs_.I06_ExitSensor = true;
            physical_inputs_.I01_StationSensor = false;
            exit_seen_ = true;
        }
    } else if (state == MachineState::WaitingForPart) {
        physical_inputs_.I06_ExitSensor = false;
    }
}

bool CellSimulator::nextQualityPass() {
    if (force_reject_set_) {
        force_reject_set_ = false;
        return !force_reject_;
    }
    return !reject_distribution_(rng_);
}

void CellSimulator::exportSnapshotJson(const std::string& path) const {
    std::ofstream file(path);
    const auto& in = controller_.inputs();
    const auto& out = controller_.outputs();
    const auto metrics = controller_.metrics().snapshot(now_s_);
    file << "{\n";
    file << "  \"mode\": \"" << toString(controller_.mode()) << "\",\n";
    file << "  \"state\": \"" << toString(controller_.state()) << "\",\n";
    file << "  \"stack_light\": \"" << stackLightName(out) << "\",\n";
    file << "  \"current_part\": \"" << (controller_.currentPart() ? controller_.currentPart()->id : "") << "\",\n";
    file << "  \"inputs\": {\"EntrySensor\": " << in.I00_EntrySensor
         << ", \"StationSensor\": " << in.I01_StationSensor
         << ", \"ClampClosed\": " << in.I02_ClampClosed
         << ", \"ClampOpen\": " << in.I03_ClampOpen
         << ", \"EmergencyStop\": " << in.I07_EmergencyStop
         << ", \"SafetyGuardClosed\": " << in.I10_SafetyGuardClosed << "},\n";
    file << "  \"outputs\": {\"ConveyorMotor\": " << out.Q00_ConveyorMotor
         << ", \"ClampExtend\": " << out.Q01_ClampExtend
         << ", \"ClampRetract\": " << out.Q02_ClampRetract
         << ", \"ProcessCommand\": " << out.Q03_ProcessCommand
         << ", \"RejectActuator\": " << out.Q04_RejectActuator << "},\n";
    file << "  \"metrics\": {\"total_parts\": " << metrics.total_parts
         << ", \"good_parts\": " << metrics.good_parts
         << ", \"rejected_parts\": " << metrics.rejected_parts
         << ", \"fault_count\": " << metrics.fault_count
         << ", \"average_cycle_time_s\": " << metrics.average_cycle_time_s << "}\n";
    file << "}\n";
}

void CellSimulator::exportReports(const std::string& directory) const {
    std::filesystem::create_directories(directory);
    controller_.exportLogCsv(directory + "/machine_log.csv");
    controller_.faults().exportCsv(directory + "/alarm_history.csv");
    exportSnapshotJson(directory + "/hmi_snapshot.json");
}

}  // namespace cell
