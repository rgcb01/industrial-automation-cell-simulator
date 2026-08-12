#pragma once

#include <string>

namespace cell {

struct CliOptions {
    std::string mode = "standalone";
    std::string scenario = "normal";
    std::string fault = "none";
    std::string plc_host = "127.0.0.1";
    int plc_port = 5020;
    int modbus_unit = 1;
    int poll_ms = 20;
    int parts = 1;
    unsigned seed = 42;
    double speed = 20.0;
    double timeout_s = 30.0;
    std::string inspection_result = "auto";
    bool help = false;
    bool health_check = false;
    bool plc_diagnostics = false;
};

enum class CliExecutionPath {
    HelpOnly,
    StandaloneSimulation,
    PlcHealthCheckOnly,
    PlcDiagnosticsOnly,
    PlcLiveSimulation
};

CliOptions parseCliArgs(int argc, char** argv);
CliExecutionPath executionPath(const CliOptions& options);

}  // namespace cell
