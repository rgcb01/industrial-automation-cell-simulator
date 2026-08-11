#pragma once

#include <random>
#include <string>

#include "config/MachineConfig.h"
#include "control/CellController.h"
#include "simulation/FaultInjector.h"

namespace cell {

struct SimulationResult {
    bool completed = false;
    MachineState final_state = MachineState::Idle;
    CycleMetricsSnapshot metrics;
    int event_count = 0;
    int fault_history_count = 0;
};

class CellSimulator {
public:
    CellSimulator(MachineConfig config = {}, unsigned seed = 42);
    CellController& controller();
    const CellController& controller() const;
    void setFaultMode(FaultInjectionMode mode);
    void forceNextPartReject(bool reject);
    SimulationResult run(int parts, double max_time_s = 120.0, double dt_s = 0.05);
    void step(double dt_s);
    void exportSnapshotJson(const std::string& path) const;
    void exportReports(const std::string& directory) const;

private:
    MachineConfig config_;
    CellController controller_;
    FaultInjector injector_;
    std::mt19937 rng_;
    std::bernoulli_distribution reject_distribution_;
    Inputs physical_inputs_;
    int next_part_index_ = 0;
    int target_parts_ = 0;
    bool force_reject_ = false;
    bool force_reject_set_ = false;
    double phase_timer_s_ = 0.0;
    double now_s_ = 0.0;
    bool exit_seen_ = false;
    MachineState last_state_ = MachineState::Idle;

    void maybeLoadPart();
    void updatePhysicalInputs(double dt_s);
    bool nextQualityPass();
};

}  // namespace cell
