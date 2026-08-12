#include "cli/CliOptions.h"

namespace cell {

CliOptions parseCliArgs(int argc, char** argv) {
    CliOptions options;
    for (int i = 1; i < argc; ++i) {
        std::string arg = argv[i];
        if (arg == "--help" || arg == "-h") options.help = true;
        else if (arg == "--health-check") options.health_check = true;
        else if (arg == "--plc-diagnostics") options.plc_diagnostics = true;
        else if (arg == "--mode" && i + 1 < argc) options.mode = argv[++i];
        else if (arg == "--scenario" && i + 1 < argc) options.scenario = argv[++i];
        else if (arg == "--fault" && i + 1 < argc) options.fault = argv[++i];
        else if (arg == "--plc-host" && i + 1 < argc) options.plc_host = argv[++i];
        else if (arg == "--plc-port" && i + 1 < argc) options.plc_port = std::stoi(argv[++i]);
        else if (arg == "--modbus-unit" && i + 1 < argc) options.modbus_unit = std::stoi(argv[++i]);
        else if (arg == "--poll-ms" && i + 1 < argc) options.poll_ms = std::stoi(argv[++i]);
        else if (arg == "--parts" && i + 1 < argc) options.parts = std::stoi(argv[++i]);
        else if (arg == "--seed" && i + 1 < argc) options.seed = static_cast<unsigned>(std::stoul(argv[++i]));
        else if (arg == "--speed" && i + 1 < argc) options.speed = std::stod(argv[++i]);
        else if (arg == "--timeout-s" && i + 1 < argc) options.timeout_s = std::stod(argv[++i]);
        else if (arg == "--inspection-result" && i + 1 < argc) options.inspection_result = argv[++i];
    }
    return options;
}

CliExecutionPath executionPath(const CliOptions& options) {
    if (options.help) return CliExecutionPath::HelpOnly;
    if (options.mode == "plc" && options.health_check) return CliExecutionPath::PlcHealthCheckOnly;
    if (options.mode == "plc" && options.plc_diagnostics) return CliExecutionPath::PlcDiagnosticsOnly;
    if (options.mode == "plc") return CliExecutionPath::PlcLiveSimulation;
    return CliExecutionPath::StandaloneSimulation;
}

}  // namespace cell
