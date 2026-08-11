#pragma once

#include <string>

#include "control/MachineTypes.h"
#include "io/Inputs.h"
#include "io/Outputs.h"

namespace cell {

struct InterlockResult {
    bool allowed = true;
    std::string reason;
};

class Interlocks {
public:
    static InterlockResult conveyorAllowed(const Inputs& inputs);
    static InterlockResult clampExtendAllowed(const Inputs& inputs, const Outputs& outputs);
    static InterlockResult clampRetractAllowed(const Outputs& outputs);
    static InterlockResult processAllowed(const Inputs& inputs);
    static InterlockResult rejectAllowed(const Inputs& inputs, bool rejected_part_present);
    static bool sensorConflict(const Inputs& inputs, const Outputs& outputs);
};

}  // namespace cell
