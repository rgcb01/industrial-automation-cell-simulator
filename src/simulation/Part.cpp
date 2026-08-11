#include "simulation/Part.h"

#include <iomanip>
#include <sstream>

namespace cell {

Part makePart(int index, double timestamp_s, bool quality_pass, double process_time_s) {
    std::ostringstream id;
    id << "PART-" << std::setw(4) << std::setfill('0') << index;
    return Part{id.str(), timestamp_s, quality_pass, process_time_s, PartStatus::Created};
}

}  // namespace cell
