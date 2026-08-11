#pragma once

#include <vector>

namespace cell {

struct CycleMetricsSnapshot {
    int total_parts = 0;
    int good_parts = 0;
    int rejected_parts = 0;
    int fault_count = 0;
    double average_cycle_time_s = 0.0;
    double last_cycle_time_s = 0.0;
    double throughput_parts_per_hour = 0.0;
    double downtime_s = 0.0;
    double mean_time_between_faults_s = 0.0;
    double recovery_time_s = 0.0;
};

class CycleMetrics {
public:
    void recordCycle(bool good, double cycle_time_s, double timestamp_s);
    void recordFault(double timestamp_s);
    void addDowntime(double dt_s);
    void addRecoveryTime(double dt_s);
    CycleMetricsSnapshot snapshot(double now_s) const;

private:
    int total_parts_ = 0;
    int good_parts_ = 0;
    int rejected_parts_ = 0;
    int fault_count_ = 0;
    double total_cycle_time_s_ = 0.0;
    double last_cycle_time_s_ = 0.0;
    double first_cycle_time_s_ = -1.0;
    double last_timestamp_s_ = 0.0;
    double downtime_s_ = 0.0;
    double recovery_time_s_ = 0.0;
    std::vector<double> fault_times_;
};

}  // namespace cell
