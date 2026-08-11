#include "integration/VirtualPlcCell.h"

namespace cell {

VirtualPlcCell::VirtualPlcCell(MachineConfig config, unsigned seed) : plc_(config), plant_(config, seed) {}

void VirtualPlcCell::setFaultMode(FaultInjectionMode mode) { plant_.setFaultMode(mode); }
void VirtualPlcCell::forceNextPartReject(bool reject) { plant_.forceNextPartReject(reject); }
LadderController& VirtualPlcCell::plc() { return plc_; }
DigitalPlant& VirtualPlcCell::plant() { return plant_; }

VirtualPlcResult VirtualPlcCell::run(int target_parts, double max_time_s, double scan_period_s) {
    PlcCommands commands;
    commands.auto_mode = true;
    commands.start = true;
    double now_s = 0.0;
    while (now_s < max_time_s) {
        plc_.setCommands(commands);
        plc_.scan(plant_.inputs(), scan_period_s);
        commands.start = false;
        plant_.step(plc_.outputs(), plc_.status().sequence_state, scan_period_s);
        auto snap = plant_.snapshot();
        if (snap.total_parts >= target_parts) break;
        if (plc_.status().fault_latched) break;
        now_s += scan_period_s;
    }
    auto snap = plant_.snapshot();
    return VirtualPlcResult{
        snap.total_parts >= target_parts,
        snap.total_parts,
        snap.good_parts,
        snap.rejected_parts,
        plc_.status().active_fault_code,
        plc_.status().sequence_state,
        plc_.status().scan_count,
        snap.mean_cycle_time_s
    };
}

}  // namespace cell
