#include "plant/DigitalPlant.h"

#include <filesystem>
#include <fstream>

namespace cell {

DigitalPlant::DigitalPlant(MachineConfig config, unsigned seed)
    : config_(config), rng_(seed), reject_distribution_(config.defect_probability) {
    inputs_.clamp_open = true;
    inputs_.guard_closed = true;
    inputs_.estop_ok = true;
}

void DigitalPlant::setFaultMode(FaultInjectionMode mode) { injector_.setMode(mode); }

void DigitalPlant::forceNextPartReject(bool reject) {
    force_reject_ = reject;
    force_reject_set_ = true;
}

void DigitalPlant::step(const PlcOutputs& outputs, PlcSequenceState plc_state, double dt_s) {
    now_s_ += dt_s;
    loadPartIfNeeded();
    updateClamp(outputs, dt_s);
    updatePartMotion(outputs, dt_s);
    updateProcess(outputs, dt_s);
    updateInspection(outputs, dt_s);
    updateSensors();
    applyFaults();
    if (outputs.reject_actuator && part_loaded_ && !reject_recorded_) {
        rejected_parts_ += 1;
        reject_recorded_ = true;
        log("Reject actuator diverted part", plc_state);
    }
    if (inputs_.exit_sensor && !exit_seen_) {
        recordCycle();
        log("Part exited cell", plc_state);
    }
}

const PlcInputs& DigitalPlant::inputs() const { return inputs_; }

PlantSnapshot DigitalPlant::snapshot() const {
    PlantSnapshot snap;
    snap.time_s = now_s_;
    snap.part_position = part_position_;
    snap.clamp_position = clamp_position_;
    snap.part_loaded = part_loaded_;
    snap.current_part_good = current_part_good_;
    snap.total_parts = total_parts_;
    snap.good_parts = good_parts_;
    snap.rejected_parts = rejected_parts_;
    snap.mean_cycle_time_s = total_parts_ > 0 ? cycle_time_sum_s_ / total_parts_ : 0.0;
    return snap;
}

const std::vector<PlantEvent>& DigitalPlant::events() const { return events_; }

void DigitalPlant::loadPartIfNeeded() {
    if (part_loaded_) return;
    part_loaded_ = true;
    current_part_good_ = nextQualityPass();
    part_position_ = 0.0;
    process_elapsed_s_ = 0.0;
    inspection_elapsed_s_ = 0.0;
    cycle_start_s_ = now_s_;
    reject_recorded_ = false;
    exit_seen_ = false;
    inputs_.inspection_complete = false;
    inputs_.process_complete = false;
    log("Part loaded", PlcSequenceState::Waiting);
}

bool DigitalPlant::nextQualityPass() {
    if (force_reject_set_) {
        force_reject_set_ = false;
        return !force_reject_;
    }
    return !reject_distribution_(rng_);
}

std::string DigitalPlant::currentPartId() const {
    if (!part_loaded_) return "";
    int id = next_part_index_;
    std::string text = "PART-" + std::to_string(id);
    while (text.size() < 9) text.insert(5, "0");
    return text;
}

void DigitalPlant::updateClamp(const PlcOutputs& outputs, double dt_s) {
    double travel_per_s = 1.0 / config_.clamp_extend_time_s;
    if (outputs.clamp_extend && !injector_.clampMotionBlocked()) {
        clamp_position_ += travel_per_s * dt_s;
    } else if (outputs.clamp_retract) {
        clamp_position_ -= travel_per_s * dt_s;
    }
    if (clamp_position_ < 0.0) clamp_position_ = 0.0;
    if (clamp_position_ > 1.0) clamp_position_ = 1.0;
}

void DigitalPlant::updatePartMotion(const PlcOutputs& outputs, double dt_s) {
    if (!part_loaded_ || !outputs.conveyor_motor || clamp_position_ > 0.95) return;
    part_position_ += (1.0 / (config_.conveyor_index_time_s + config_.exit_time_s)) * dt_s;
    if (part_position_ > 1.05) part_position_ = 1.05;
}

void DigitalPlant::updateProcess(const PlcOutputs& outputs, double dt_s) {
    if (outputs.process_start && !injector_.processCompletionBlocked()) {
        process_elapsed_s_ += dt_s;
    }
    inputs_.process_complete = process_elapsed_s_ >= config_.process_time_s;
}

void DigitalPlant::updateInspection(const PlcOutputs& outputs, double dt_s) {
    if (outputs.inspection_trigger && !injector_.inspectionCompletionBlocked()) {
        inspection_elapsed_s_ += dt_s;
    }
    inputs_.inspection_complete = inspection_elapsed_s_ >= config_.inspection_time_s;
    if (inputs_.inspection_complete) inputs_.inspection_pass = current_part_good_;
}

void DigitalPlant::applyFaults() {
    if (injector_.exitBlocked()) inputs_.exit_sensor = false;
    if (injector_.stationBlocked()) inputs_.station_sensor = false;
    injector_.applyLegacyAliases(inputs_.estop_ok, inputs_.guard_closed, inputs_.reject_bin_full,
                                 inputs_.clamp_closed, inputs_.clamp_open, now_s_);
}

void DigitalPlant::updateSensors() {
    inputs_.part_present = part_loaded_;
    inputs_.entry_sensor = part_loaded_ && part_position_ < 0.15;
    inputs_.station_sensor = part_loaded_ && part_position_ >= 0.38 && part_position_ < 0.75;
    inputs_.exit_sensor = part_loaded_ && part_position_ >= 1.0;
    inputs_.clamp_open = clamp_position_ <= 0.02;
    inputs_.clamp_closed = clamp_position_ >= 0.98;
}

void DigitalPlant::recordCycle() {
    total_parts_ += 1;
    if (!reject_recorded_) good_parts_ += 1;
    cycle_time_sum_s_ += now_s_ - cycle_start_s_;
    part_loaded_ = false;
    next_part_index_ += 1;
    exit_seen_ = true;
}

void DigitalPlant::log(const std::string& event, PlcSequenceState plc_state, int fault_code) {
    events_.push_back(PlantEvent{now_s_, "PLANT", toString(plc_state), event, currentPartId(), fault_code});
}

void DigitalPlant::exportEventsCsv(const std::string& path) const {
    std::filesystem::create_directories(std::filesystem::path(path).parent_path());
    std::ofstream file(path);
    file << "timestamp,source,plc_state,event,part_id,fault_code\n";
    for (const auto& event : events_) {
        file << event.timestamp_s << ',' << event.source << ',' << event.plc_state << ','
             << event.event << ',' << event.part_id << ',' << event.fault_code << '\n';
    }
}

void DigitalPlant::exportSnapshotJson(const std::string& path, const PlcOutputs& outputs, const PlcStatus& status) const {
    std::filesystem::create_directories(std::filesystem::path(path).parent_path());
    std::ofstream file(path);
    auto snap = snapshot();
    file << "{\n";
    file << "  \"architecture\": \"PLC_MODBUS_DIGITAL_PLANT\",\n";
    file << "  \"plc_state\": \"" << toString(status.sequence_state) << "\",\n";
    file << "  \"fault_latched\": " << status.fault_latched << ",\n";
    file << "  \"active_fault_code\": " << status.active_fault_code << ",\n";
    file << "  \"part_position\": " << snap.part_position << ",\n";
    file << "  \"clamp_position\": " << snap.clamp_position << ",\n";
    file << "  \"modbus_connected\": false,\n";
    file << "  \"inputs\": {\"EntrySensor\": " << inputs_.entry_sensor
         << ", \"StationSensor\": " << inputs_.station_sensor
         << ", \"ClampClosed\": " << inputs_.clamp_closed
         << ", \"ClampOpen\": " << inputs_.clamp_open
         << ", \"EStopOK\": " << inputs_.estop_ok << "},\n";
    file << "  \"outputs\": {\"ConveyorMotor\": " << outputs.conveyor_motor
         << ", \"ClampExtend\": " << outputs.clamp_extend
         << ", \"ClampRetract\": " << outputs.clamp_retract
         << ", \"ProcessStart\": " << outputs.process_start
         << ", \"RejectActuator\": " << outputs.reject_actuator << "},\n";
    file << "  \"metrics\": {\"total_parts\": " << snap.total_parts
         << ", \"good_parts\": " << snap.good_parts
         << ", \"rejected_parts\": " << snap.rejected_parts
         << ", \"mean_cycle_time_s\": " << snap.mean_cycle_time_s << "}\n";
    file << "}\n";
}

}  // namespace cell
