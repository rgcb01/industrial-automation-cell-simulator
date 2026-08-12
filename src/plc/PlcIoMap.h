#pragma once

#include <cstdint>
#include <vector>

#include "plc/PlcIoImage.h"

namespace cell {

struct PlcIoOffsets {
    static constexpr int OutputBase = 0;
    static constexpr int OutputCount = 9;
    static constexpr int CommandBase = 16;
    static constexpr int CommandCount = 11;
    static constexpr int DiagnosticBase = 27;
    static constexpr int DiagnosticCount = 4;
    static constexpr int PlantInputBase = 32;
    static constexpr int PlantInputCount = 13;
    static constexpr int StatusRegisterBase = 10;
    static constexpr int StatusRegisterCount = 3;
};

std::vector<bool> packPlantInputs(const PlcInputs& inputs);
std::vector<bool> packCommands(const PlcCommands& commands);
PlcOutputs unpackPlcOutputs(const std::vector<bool>& coils);
PlcStatus unpackStatusRegisters(const std::vector<uint16_t>& registers, PlcStatus fallback = {});

}  // namespace cell
