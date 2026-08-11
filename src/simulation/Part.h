#pragma once

#include <string>

#include "control/MachineTypes.h"

namespace cell {

struct Part {
    std::string id;
    double created_at_s = 0.0;
    bool quality_pass = true;
    double process_time_s = 0.0;
    PartStatus status = PartStatus::Created;
};

Part makePart(int index, double timestamp_s, bool quality_pass, double process_time_s);

}  // namespace cell
