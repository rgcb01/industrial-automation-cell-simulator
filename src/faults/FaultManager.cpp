#include "faults/FaultManager.h"

#include <fstream>

namespace cell {

void FaultManager::raise(double timestamp_s, FaultCode code, MachineState state, const std::string& part_id) {
    if (code == FaultCode::None || containsActive(code)) return;
    history_.push_back(FaultRecord{
        timestamp_s,
        code,
        severityFor(code),
        faultName(code),
        state,
        part_id,
        true,
        true,
        false,
        false,
        recoveryText(code)
    });
}

void FaultManager::acknowledge() {
    for (auto& fault : history_) {
        if (fault.active) fault.acknowledged = true;
    }
}

void FaultManager::clearActive() {
    for (auto& fault : history_) {
        if (fault.active && fault.acknowledged) {
            fault.active = false;
            fault.cleared = true;
        }
    }
}

bool FaultManager::hasActiveFault() const {
    for (const auto& fault : history_) {
        if (fault.active) return true;
    }
    return false;
}

bool FaultManager::hasLatchedFault() const {
    for (const auto& fault : history_) {
        if (fault.latched && !fault.cleared) return true;
    }
    return false;
}

bool FaultManager::acknowledged() const {
    bool any = false;
    for (const auto& fault : history_) {
        if (fault.active) {
            any = true;
            if (!fault.acknowledged) return false;
        }
    }
    return any;
}

FaultCode FaultManager::highestPriorityCode() const {
    FaultCode selected = FaultCode::None;
    Severity selected_severity = Severity::Info;
    for (const auto& fault : history_) {
        if (!fault.active) continue;
        if (static_cast<int>(fault.severity) >= static_cast<int>(selected_severity)) {
            selected = fault.code;
            selected_severity = fault.severity;
        }
    }
    return selected;
}

const std::vector<FaultRecord>& FaultManager::history() const { return history_; }

std::vector<FaultRecord> FaultManager::activeFaults() const {
    std::vector<FaultRecord> active;
    for (const auto& fault : history_) {
        if (fault.active) active.push_back(fault);
    }
    return active;
}

void FaultManager::exportCsv(const std::string& path) const {
    std::ofstream file(path);
    file << "timestamp_s,code,message,state,part_id,severity,acknowledged,cleared,recommended_recovery\n";
    for (const auto& fault : history_) {
        file << fault.timestamp_s << ','
             << faultCodeId(fault.code) << ','
             << fault.message << ','
             << toString(fault.state) << ','
             << fault.part_id << ','
             << toString(fault.severity) << ','
             << (fault.acknowledged ? "true" : "false") << ','
             << (fault.cleared ? "true" : "false") << ','
             << fault.recommended_recovery << '\n';
    }
}

bool FaultManager::containsActive(FaultCode code) const {
    for (const auto& fault : history_) {
        if (fault.code == code && fault.active) return true;
    }
    return false;
}

std::string recoveryText(FaultCode code) {
    switch (code) {
        case FaultCode::EmergencyStopActive: return "Release E-stop, acknowledge, then execute controlled recovery.";
        case FaultCode::SafetyGuardOpen: return "Close guard, acknowledge, verify safe condition, then recover.";
        case FaultCode::ClampCloseTimeout: return "Inspect clamp actuator, air pressure, obstruction and closed sensor.";
        case FaultCode::ClampOpenTimeout: return "Inspect clamp retract path and open sensor.";
        case FaultCode::PartIndexTimeout: return "Check conveyor drive, entry sensor, station sensor and part jam.";
        case FaultCode::ProcessTimeout: return "Review process actuator and process-complete sensor.";
        case FaultCode::InspectionTimeout: return "Review inspection sensor/result timing.";
        case FaultCode::PartExitTimeout: return "Check outfeed path and exit sensor.";
        case FaultCode::SensorConflict: return "Inspect sensor wiring, alignment and stuck ON/OFF conditions.";
        case FaultCode::RejectBinFull: return "Empty reject bin and verify reject-bin sensor.";
        case FaultCode::PartJam: return "Clear jam, verify station and exit sensors, then recover.";
        case FaultCode::None: return "No recovery required.";
    }
    return "Review machine condition.";
}

}  // namespace cell
