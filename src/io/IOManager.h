#pragma once

#include "io/Inputs.h"
#include "io/Outputs.h"

namespace cell {

class IOManager {
public:
    Inputs& inputs();
    Outputs& outputs();
    const Inputs& inputs() const;
    const Outputs& outputs() const;
    void forceSafeOutputs();

private:
    Inputs inputs_;
    Outputs outputs_;
};

}  // namespace cell
