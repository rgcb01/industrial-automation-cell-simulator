#pragma once

#include "plant/DigitalPlant.h"
#include "plc/LadderController.h"

namespace cell {

struct VirtualPlcResult {
    bool completed = false;
    int total_parts = 0;
    int good_parts = 0;
    int rejected_parts = 0;
    int fault_code = 0;
    PlcSequenceState final_state = PlcSequenceState::Idle;
    int scan_count = 0;
    double mean_cycle_time_s = 0.0;
};

class VirtualPlcCell {
public:
    VirtualPlcCell(MachineConfig config = {}, unsigned seed = 42);

    void setFaultMode(FaultInjectionMode mode);
    void forceNextPartReject(bool reject);
    VirtualPlcResult run(int target_parts, double max_time_s, double scan_period_s = 0.05);

    LadderController& plc();
    DigitalPlant& plant();

private:
    LadderController plc_;
    DigitalPlant plant_;
};

}  // namespace cell
