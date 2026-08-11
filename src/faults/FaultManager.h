#pragma once

#include <string>
#include <vector>

#include "control/MachineTypes.h"
#include "faults/FaultCodes.h"

namespace cell {

struct FaultRecord {
    double timestamp_s = 0.0;
    FaultCode code = FaultCode::None;
    Severity severity = Severity::Info;
    std::string message;
    MachineState state = MachineState::Idle;
    std::string part_id;
    bool active = true;
    bool latched = true;
    bool acknowledged = false;
    bool cleared = false;
    std::string recommended_recovery;
};

class FaultManager {
public:
    void raise(double timestamp_s, FaultCode code, MachineState state, const std::string& part_id);
    void acknowledge();
    void clearActive();
    bool hasActiveFault() const;
    bool hasLatchedFault() const;
    bool acknowledged() const;
    FaultCode highestPriorityCode() const;
    const std::vector<FaultRecord>& history() const;
    std::vector<FaultRecord> activeFaults() const;
    void exportCsv(const std::string& path) const;

private:
    std::vector<FaultRecord> history_;
    bool containsActive(FaultCode code) const;
};

std::string recoveryText(FaultCode code);

}  // namespace cell
