#include "metrics/CycleMetrics.h"

namespace cell {

void CycleMetrics::recordCycle(bool good, double cycle_time_s, double timestamp_s) {
    if (total_parts_ == 0) first_cycle_time_s_ = timestamp_s;
    ++total_parts_;
    good ? ++good_parts_ : ++rejected_parts_;
    total_cycle_time_s_ += cycle_time_s;
    last_cycle_time_s_ = cycle_time_s;
    last_timestamp_s_ = timestamp_s;
}

void CycleMetrics::recordFault(double timestamp_s) {
    ++fault_count_;
    fault_times_.push_back(timestamp_s);
}

void CycleMetrics::addDowntime(double dt_s) { downtime_s_ += dt_s; }
void CycleMetrics::addRecoveryTime(double dt_s) { recovery_time_s_ += dt_s; }

CycleMetricsSnapshot CycleMetrics::snapshot(double now_s) const {
    double elapsed = now_s > 0.0 ? now_s : last_timestamp_s_;
    double mtbf = 0.0;
    if (fault_times_.size() >= 2) {
        mtbf = (fault_times_.back() - fault_times_.front()) / static_cast<double>(fault_times_.size() - 1);
    }
    return CycleMetricsSnapshot{
        total_parts_,
        good_parts_,
        rejected_parts_,
        fault_count_,
        total_parts_ > 0 ? total_cycle_time_s_ / total_parts_ : 0.0,
        last_cycle_time_s_,
        elapsed > 0.0 ? total_parts_ / elapsed * 3600.0 : 0.0,
        downtime_s_,
        mtbf,
        recovery_time_s_
    };
}

}  // namespace cell
