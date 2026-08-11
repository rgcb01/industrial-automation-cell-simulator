#include <iostream>
#include <string>

#include "simulation/CellSimulator.h"

using namespace cell;

struct CliOptions {
    std::string scenario = "normal";
    int parts = 1;
    unsigned seed = 42;
    double speed = 20.0;
};

CliOptions parseArgs(int argc, char** argv) {
    CliOptions options;
    for (int i = 1; i < argc; ++i) {
        std::string arg = argv[i];
        if (arg == "--scenario" && i + 1 < argc) options.scenario = argv[++i];
        else if (arg == "--parts" && i + 1 < argc) options.parts = std::stoi(argv[++i]);
        else if (arg == "--seed" && i + 1 < argc) options.seed = static_cast<unsigned>(std::stoul(argv[++i]));
        else if (arg == "--speed" && i + 1 < argc) options.speed = std::stod(argv[++i]);
    }
    return options;
}

void printEvents(const CellController& controller) {
    for (const auto& event : controller.events()) {
        std::cout << "[" << event.timestamp_s << "] "
                  << event.level << " | "
                  << toString(event.state) << " | "
                  << (event.part_id.empty() ? "-" : event.part_id) << " | "
                  << event.message << '\n';
    }
}

int main(int argc, char** argv) {
    CliOptions options = parseArgs(argc, argv);
    MachineConfig config;
    config.simulation_speed = options.speed;

    CellSimulator simulator(config, options.seed);
    if (options.scenario == "reject") {
        simulator.forceNextPartReject(true);
    } else {
        simulator.setFaultMode(faultModeFromString(options.scenario));
    }

    SimulationResult result = simulator.run(options.parts, options.parts * 10.0 + 30.0);
    simulator.exportReports("logs");

    printEvents(simulator.controller());
    const auto metrics = result.metrics;
    std::cout << "\nSimulation summary\n";
    std::cout << "Scenario: " << options.scenario << '\n';
    std::cout << "Final state: " << toString(result.final_state) << '\n';
    std::cout << "Completed: " << (result.completed ? "true" : "false") << '\n';
    std::cout << "Total parts: " << metrics.total_parts << '\n';
    std::cout << "Good parts: " << metrics.good_parts << '\n';
    std::cout << "Rejected parts: " << metrics.rejected_parts << '\n';
    std::cout << "Average cycle time: " << metrics.average_cycle_time_s << " s\n";
    std::cout << "Fault count: " << metrics.fault_count << '\n';
    std::cout << "Downtime: " << metrics.downtime_s << " s\n";
    std::cout << "Reports exported to logs/\n";

    if (simulator.controller().faults().hasActiveFault()) {
        std::cout << "\nActive faults\n";
        for (const auto& fault : simulator.controller().faults().activeFaults()) {
            std::cout << faultCodeId(fault.code) << " | "
                      << fault.message << " | "
                      << toString(fault.severity) << " | "
                      << fault.recommended_recovery << '\n';
        }
    }
    return result.completed || result.fault_history_count > 0 ? 0 : 1;
}
