#include <iostream>
#include <string>

#include "integration/VirtualPlcCell.h"

using namespace cell;

struct PlcCliOptions {
    std::string scenario = "normal";
    int parts = 1;
    unsigned seed = 42;
};

PlcCliOptions parsePlcArgs(int argc, char** argv) {
    PlcCliOptions options;
    for (int i = 1; i < argc; ++i) {
        std::string arg = argv[i];
        if (arg == "--scenario" && i + 1 < argc) options.scenario = argv[++i];
        else if (arg == "--parts" && i + 1 < argc) options.parts = std::stoi(argv[++i]);
        else if (arg == "--seed" && i + 1 < argc) options.seed = static_cast<unsigned>(std::stoul(argv[++i]));
    }
    return options;
}

int main(int argc, char** argv) {
    auto options = parsePlcArgs(argc, argv);
    MachineConfig config;
    config.defect_probability = 0.10;
    VirtualPlcCell cell(config, options.seed);
    if (options.scenario == "reject") {
        cell.forceNextPartReject(true);
    } else {
        cell.setFaultMode(faultModeFromString(options.scenario));
    }

    auto result = cell.run(options.parts, options.parts * 12.0 + 30.0);
    cell.plant().exportEventsCsv("logs/plc_plant_events.csv");
    cell.plant().exportSnapshotJson("logs/hmi_snapshot.json", cell.plc().outputs(), cell.plc().status());

    std::cout << "PLC integration simulation summary\n";
    std::cout << "Scenario: " << options.scenario << '\n';
    std::cout << "Final PLC state: " << toString(result.final_state) << '\n';
    std::cout << "Completed: " << (result.completed ? "true" : "false") << '\n';
    std::cout << "Total parts: " << result.total_parts << '\n';
    std::cout << "Good parts: " << result.good_parts << '\n';
    std::cout << "Rejected parts: " << result.rejected_parts << '\n';
    std::cout << "Fault code: " << result.fault_code << '\n';
    std::cout << "PLC scans: " << result.scan_count << '\n';
    std::cout << "Mean cycle time: " << result.mean_cycle_time_s << " s\n";
    std::cout << "Reports exported to logs/\n";
    return result.completed || result.fault_code != 0 ? 0 : 1;
}
