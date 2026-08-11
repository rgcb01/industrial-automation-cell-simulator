#pragma once

#include <random>
#include <string>
#include <vector>

#include "config/MachineConfig.h"
#include "plc/PlcIoImage.h"
#include "simulation/FaultInjector.h"

namespace cell {

struct PlantSnapshot {
    double time_s = 0.0;
    double part_position = 0.0;
    double clamp_position = 0.0;
    bool part_loaded = false;
    bool current_part_good = true;
    int total_parts = 0;
    int good_parts = 0;
    int rejected_parts = 0;
    double mean_cycle_time_s = 0.0;
};

struct PlantEvent {
    double timestamp_s = 0.0;
    std::string source;
    std::string plc_state;
    std::string event;
    std::string part_id;
    int fault_code = 0;
};

class DigitalPlant {
public:
    DigitalPlant(MachineConfig config = {}, unsigned seed = 42);

    void setFaultMode(FaultInjectionMode mode);
    void forceNextPartReject(bool reject);
    void step(const PlcOutputs& outputs, PlcSequenceState plc_state, double dt_s);

    const PlcInputs& inputs() const;
    PlantSnapshot snapshot() const;
    const std::vector<PlantEvent>& events() const;
    void exportEventsCsv(const std::string& path) const;
    void exportSnapshotJson(const std::string& path, const PlcOutputs& outputs, const PlcStatus& status) const;

private:
    MachineConfig config_;
    FaultInjector injector_;
    std::mt19937 rng_;
    std::bernoulli_distribution reject_distribution_;
    PlcInputs inputs_;
    std::vector<PlantEvent> events_;
    double now_s_ = 0.0;
    double part_position_ = 0.0;
    double clamp_position_ = 0.0;
    double process_elapsed_s_ = 0.0;
    double inspection_elapsed_s_ = 0.0;
    double cycle_start_s_ = 0.0;
    double cycle_time_sum_s_ = 0.0;
    int next_part_index_ = 0;
    int total_parts_ = 0;
    int good_parts_ = 0;
    int rejected_parts_ = 0;
    bool part_loaded_ = false;
    bool current_part_good_ = true;
    bool force_reject_ = false;
    bool force_reject_set_ = false;
    bool reject_recorded_ = false;
    bool exit_seen_ = false;

    void loadPartIfNeeded();
    bool nextQualityPass();
    std::string currentPartId() const;
    void updateClamp(const PlcOutputs& outputs, double dt_s);
    void updatePartMotion(const PlcOutputs& outputs, double dt_s);
    void updateProcess(const PlcOutputs& outputs, double dt_s);
    void updateInspection(const PlcOutputs& outputs, double dt_s);
    void applyFaults();
    void updateSensors();
    void recordCycle();
    void log(const std::string& event, PlcSequenceState plc_state, int fault_code = 0);
};

}  // namespace cell
