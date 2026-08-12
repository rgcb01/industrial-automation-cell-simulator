#include <algorithm>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>
#include <thread>

#include "cli/CliOptions.h"
#include "plant/DigitalPlant.h"
#include "plc/ModbusClient.h"
#include "plc/PlcIoMap.h"
#include "simulation/CellSimulator.h"

using namespace cell;

void printHelp() {
    std::cout << "Usage:\n"
              << "  cell_simulator --mode standalone --scenario normal --parts 1 --seed 42\n"
              << "  cell_simulator --mode plc --plc-host 127.0.0.1 --plc-port 5020 --parts 1 --seed 42\n"
              << "  cell_simulator --mode plc --health-check --plc-host 127.0.0.1 --plc-port 5020\n\n"
              << "  cell_simulator --mode plc --plc-diagnostics --plc-host 127.0.0.1 --plc-port 5020\n\n"
              << "Options:\n"
              << "  --mode standalone|plc\n"
              << "  --scenario normal|reject|clamp-fault|process-timeout|jam|sensor-conflict|estop|reject-bin-full\n"
              << "  --fault none|reject|clamp-stuck|clamp-sensor-off|station-sensor-off|process-timeout|inspection-timeout|exit-jam|sensor-conflict|reject-bin-full|estop|guard-open\n"
              << "  --plc-host HOST\n"
              << "  --plc-port PORT\n"
              << "  --modbus-unit ID\n"
              << "  --plc-diagnostics\n"
              << "  --poll-ms MS\n"
              << "  --timeout-s S\n"
              << "  --inspection-result auto|pass|reject\n"
              << "  --parts N\n"
              << "  --seed N\n"
              << "  --speed N\n";
}

FaultInjectionMode liveFaultFromString(const std::string& name) {
    if (name == "none") return FaultInjectionMode::None;
    if (name == "clamp-stuck" || name == "clamp-sensor-off") return FaultInjectionMode::ClampSensorStuckOff;
    if (name == "station-sensor-off") return FaultInjectionMode::StationSensorFailure;
    if (name == "process-timeout") return FaultInjectionMode::ProcessTooLong;
    if (name == "inspection-timeout") return FaultInjectionMode::InspectionTimeout;
    if (name == "exit-jam") return FaultInjectionMode::PartJam;
    if (name == "sensor-conflict") return FaultInjectionMode::SensorConflict;
    if (name == "reject-bin-full") return FaultInjectionMode::RejectBinFull;
    if (name == "estop") return FaultInjectionMode::EmergencyStop;
    if (name == "guard-open") return FaultInjectionMode::SafetyGuardOpen;
    if (name == "reject") return FaultInjectionMode::None;
    return faultModeFromString(name);
}

void printEvents(const CellController& controller) {
    for (const auto& event : controller.events()) {
        std::cout << "[" << event.timestamp_s << "] " << event.level << " | " << toString(event.state) << " | "
                  << (event.part_id.empty() ? "-" : event.part_id) << " | " << event.message << '\n';
    }
}

int runStandalone(const CliOptions& options) {
    MachineConfig config;
    config.simulation_speed = options.speed;
    CellSimulator simulator(config, options.seed);
    if (options.scenario == "reject") simulator.forceNextPartReject(true);
    else simulator.setFaultMode(faultModeFromString(options.scenario));

    SimulationResult result = simulator.run(options.parts, options.parts * 10.0 + 30.0);
    simulator.exportReports("logs");
    printEvents(simulator.controller());
    const auto metrics = result.metrics;
    std::cout << "\nSimulation summary\n";
    std::cout << "Mode: standalone\n";
    std::cout << "Scenario: " << options.scenario << '\n';
    std::cout << "Final state: " << toString(result.final_state) << '\n';
    std::cout << "Completed: " << (result.completed ? "true" : "false") << '\n';
    std::cout << "Total parts: " << metrics.total_parts << '\n';
    std::cout << "Good parts: " << metrics.good_parts << '\n';
    std::cout << "Rejected parts: " << metrics.rejected_parts << '\n';
    std::cout << "Average cycle time: " << metrics.average_cycle_time_s << " s\n";
    std::cout << "Fault count: " << metrics.fault_count << '\n';
    return result.completed || result.fault_history_count > 0 ? 0 : 1;
}

double avg(const std::vector<double>& values) {
    if (values.empty()) return 0.0;
    double sum = 0.0;
    for (double v : values) sum += v;
    return sum / values.size();
}

double percentile(std::vector<double> values, double p) {
    if (values.empty()) return 0.0;
    std::sort(values.begin(), values.end());
    size_t idx = static_cast<size_t>((values.size() - 1) * p);
    return values[idx];
}

bool healthCheck(ModbusClient& plc, const CliOptions& options) {
    auto t0 = std::chrono::steady_clock::now();
    bool connected = plc.connect();
    auto t1 = std::chrono::steady_clock::now();
    std::vector<bool> coils, inputs;
    std::vector<uint16_t> regs;
    bool coils_ok = connected && plc.readCoils(PlcIoOffsets::OutputBase, PlcIoOffsets::OutputCount, coils);
    bool inputs_ok = connected && plc.readCoils(PlcIoOffsets::PlantInputBase, PlcIoOffsets::PlantInputCount, inputs);
    bool regs_ok = connected && plc.readHoldingRegisters(PlcIoOffsets::StatusRegisterBase, PlcIoOffsets::StatusRegisterCount, regs);
    PlcCommands command_probe;
    command_probe.auto_mode = true;
    bool command_write_ok = connected && plc.writeMultipleCoils(PlcIoOffsets::CommandBase, packCommands(command_probe));
    std::vector<bool> command_readback;
    bool command_readback_ok = command_write_ok && plc.readCoils(PlcIoOffsets::CommandBase, PlcIoOffsets::CommandCount, command_readback) &&
                                command_readback.size() >= 5 && command_readback[4];
    PlcInputs plant_probe;
    plant_probe.clamp_open = true;
    plant_probe.guard_closed = true;
    plant_probe.estop_ok = true;
    plant_probe.part_present = true;
    bool plant_write_ok = connected && plc.writeMultipleCoils(PlcIoOffsets::PlantInputBase, packPlantInputs(plant_probe));
    std::vector<bool> plant_readback;
    bool plant_readback_ok = plant_write_ok && plc.readCoils(PlcIoOffsets::PlantInputBase, PlcIoOffsets::PlantInputCount, plant_readback) &&
                              plant_readback.size() >= 12 && plant_readback[2] && plant_readback[8] && plant_readback[9] && plant_readback[11];
    std::cout << "OpenPLC Modbus TCP: " << (connected ? "CONNECTED" : "DISCONNECTED") << '\n';
    std::cout << "Host: " << options.plc_host << '\n';
    std::cout << "Port: " << options.plc_port << '\n';
    std::cout << "Unit ID: " << options.modbus_unit << '\n';
    std::cout << "Read PLC output coils: " << (coils_ok ? "PASS" : "FAIL") << '\n';
    std::cout << "Read plant input memory coils: " << (inputs_ok ? "PASS" : "FAIL") << '\n';
    std::cout << "Write/read HMI command coils: " << (command_readback_ok ? "PASS" : "FAIL") << '\n';
    std::cout << "Write/read plant sensor coils: " << (plant_readback_ok ? "PASS" : "FAIL") << '\n';
    std::cout << "Read status registers: " << (regs_ok ? "PASS" : "FAIL") << '\n';
    std::cout << "Connection time: " << std::chrono::duration<double, std::milli>(t1 - t0).count() << " ms\n";
    if (!connected) std::cout << "Error: " << plc.lastError() << '\n';
    return connected && coils_ok && inputs_ok && command_readback_ok && plant_readback_ok;
}

bool livePreflight(ModbusClient& plc, const CliOptions& options) {
    std::cout << "OpenPLC live preflight started\n";
    bool ok = healthCheck(plc, options);
    std::cout << "OpenPLC live preflight: " << (ok ? "PASS" : "FAIL") << '\n';
    return ok;
}

bool valueAt(const std::vector<bool>& values, size_t index) {
    return index < values.size() ? values[index] : false;
}

bool requestInspectionReject(const CliOptions& options) {
    return options.scenario == "reject" || options.fault == "reject" || options.inspection_result == "reject";
}

bool requestInspectionPass(const CliOptions& options) {
    return options.inspection_result == "pass";
}

void applyDiagnosticCoils(PlcStatus& status, const std::vector<bool>& diagnostics) {
    status.run_latch = valueAt(diagnostics, 0);
    status.machine_permissive = valueAt(diagnostics, 1);
    status.fault_latched = valueAt(diagnostics, 2);
    status.fault_acknowledged = valueAt(diagnostics, 3);
}

void printLiveTimeoutDiagnostics(const PlcOutputs& outputs, const PlcStatus& status, const DigitalPlant& plant) {
    const auto snap = plant.snapshot();
    const auto& inputs = plant.inputs();
    std::cout << "Live validation timeout reached\n";
    std::cout << "SequenceState: " << static_cast<int>(status.sequence_state) << " (" << toString(status.sequence_state) << ")\n";
    std::cout << "ActiveFaultCode: " << status.active_fault_code << '\n';
    std::cout << "ActiveFaultSeverity: " << status.active_fault_severity << '\n';
    std::cout << "FaultLatched: " << status.fault_latched << '\n';
    std::cout << "RunLatch: " << status.run_latch << '\n';
    std::cout << "MachinePermissive: " << status.machine_permissive << '\n';
    std::cout << "PLC outputs: ConveyorMotor=" << outputs.conveyor_motor
              << " ClampExtend=" << outputs.clamp_extend
              << " ClampRetract=" << outputs.clamp_retract
              << " ProcessStart=" << outputs.process_start
              << " InspectionTrigger=" << outputs.inspection_trigger
              << " RejectActuator=" << outputs.reject_actuator
              << " RedStackLight=" << outputs.red_stack_light << '\n';
    std::cout << "Plant sensors: EntrySensor=" << inputs.entry_sensor
              << " StationSensor=" << inputs.station_sensor
              << " ClampOpen=" << inputs.clamp_open
              << " ClampClosed=" << inputs.clamp_closed
              << " ProcessComplete=" << inputs.process_complete
              << " InspectionComplete=" << inputs.inspection_complete
              << " InspectionPass=" << inputs.inspection_pass
              << " ExitSensor=" << inputs.exit_sensor
              << " EStopOK=" << inputs.estop_ok
              << " GuardClosed=" << inputs.guard_closed
              << " RejectBinFull=" << inputs.reject_bin_full
              << " JamDetected=" << inputs.jam_detected << '\n';
    std::cout << "Plant position: part=" << snap.part_position << " clamp=" << snap.clamp_position << '\n';
}

void printHandshakeSnapshot(const std::string& label,
                            const std::vector<bool>& outputs,
                            const std::vector<bool>& commands,
                            const std::vector<bool>& diagnostics,
                            const std::vector<bool>& plant_inputs,
                            const PlcStatus& status) {
    const bool start = valueAt(commands, 0);
    const bool stop = valueAt(commands, 1);
    const bool auto_mode = valueAt(commands, 4);
    const bool entry = valueAt(plant_inputs, 0);
    const bool clamp_open = valueAt(plant_inputs, 2);
    const bool clamp_closed = valueAt(plant_inputs, 3);
    const bool guard_closed = valueAt(plant_inputs, 8);
    const bool estop_ok = valueAt(plant_inputs, 9);
    const bool reject_bin_full = valueAt(plant_inputs, 10);
    const bool part_present = valueAt(plant_inputs, 11);
    const bool jam_detected = valueAt(plant_inputs, 12);
    const bool expected_permissive = estop_ok && guard_closed && !reject_bin_full;

    std::cout << "\nPLC handshake diagnostics - " << label << '\n';
    std::cout << "StartCommand: " << start << '\n';
    std::cout << "StopCommand: " << stop << '\n';
    std::cout << "AutoMode: " << auto_mode << '\n';
    std::cout << "EStopOK: " << estop_ok << '\n';
    std::cout << "GuardClosed: " << guard_closed << '\n';
    std::cout << "ClampOpen: " << clamp_open << '\n';
    std::cout << "ClampClosed: " << clamp_closed << '\n';
    std::cout << "RejectBinFull: " << reject_bin_full << '\n';
    std::cout << "JamDetected: " << jam_detected << '\n';
    std::cout << "EntrySensor: " << entry << '\n';
    std::cout << "PartPresent: " << part_present << '\n';
    std::cout << "Expected MachinePermissive from located inputs: " << expected_permissive << '\n';
    std::cout << "RunLatch: " << valueAt(diagnostics, 0) << '\n';
    std::cout << "MachinePermissive: " << valueAt(diagnostics, 1) << '\n';
    std::cout << "FaultLatched: " << valueAt(diagnostics, 2) << '\n';
    std::cout << "FaultAcknowledged: " << valueAt(diagnostics, 3) << '\n';
    std::cout << "ConveyorMotor: " << valueAt(outputs, 0) << '\n';
    std::cout << "GreenStackLight: " << valueAt(outputs, 6) << '\n';
    std::cout << "YellowStackLight: " << valueAt(outputs, 7) << '\n';
    std::cout << "RedStackLight: " << valueAt(outputs, 8) << '\n';
    std::cout << "ActiveFaultCode: " << status.active_fault_code << '\n';
    std::cout << "ActiveFaultSeverity: " << status.active_fault_severity << '\n';
    std::cout << "SequenceState: " << static_cast<int>(status.sequence_state) << " (" << toString(status.sequence_state) << ")\n";
}

int runPlcDiagnostics(const CliOptions& options) {
    ModbusClient plc(options.plc_host, options.plc_port, static_cast<uint8_t>(options.modbus_unit));
    if (!plc.connect()) {
        std::cout << "OpenPLC Modbus TCP: DISCONNECTED\n";
        std::cout << "Error: " << plc.lastError() << '\n';
        return 1;
    }

    PlcInputs initial_inputs;
    initial_inputs.entry_sensor = true;
    initial_inputs.clamp_open = true;
    initial_inputs.clamp_closed = false;
    initial_inputs.guard_closed = true;
    initial_inputs.estop_ok = true;
    initial_inputs.reject_bin_full = false;
    initial_inputs.part_present = true;
    initial_inputs.jam_detected = false;

    PlcCommands commands;
    commands.auto_mode = true;
    commands.start = false;
    commands.stop = false;
    plc.writeMultipleCoils(PlcIoOffsets::PlantInputBase, packPlantInputs(initial_inputs));
    plc.writeMultipleCoils(PlcIoOffsets::CommandBase, packCommands(commands));
    std::this_thread::sleep_for(std::chrono::milliseconds(150));

    std::vector<bool> outputs, command_readback, diagnostic_readback, plant_readback;
    std::vector<uint16_t> regs;
    PlcStatus status;
    plc.readCoils(PlcIoOffsets::OutputBase, PlcIoOffsets::OutputCount, outputs);
    plc.readCoils(PlcIoOffsets::CommandBase, PlcIoOffsets::CommandCount, command_readback);
    plc.readCoils(PlcIoOffsets::DiagnosticBase, PlcIoOffsets::DiagnosticCount, diagnostic_readback);
    plc.readCoils(PlcIoOffsets::PlantInputBase, PlcIoOffsets::PlantInputCount, plant_readback);
    if (plc.readHoldingRegisters(PlcIoOffsets::StatusRegisterBase, PlcIoOffsets::StatusRegisterCount, regs)) {
        status = unpackStatusRegisters(regs, status);
    }
    printHandshakeSnapshot("before Start", outputs, command_readback, diagnostic_readback, plant_readback, status);

    commands.start = true;
    for (int i = 0; i < 10; ++i) {
        plc.writeMultipleCoils(PlcIoOffsets::CommandBase, packCommands(commands));
        std::this_thread::sleep_for(std::chrono::milliseconds(options.poll_ms));
    }

    plc.readCoils(PlcIoOffsets::OutputBase, PlcIoOffsets::OutputCount, outputs);
    plc.readCoils(PlcIoOffsets::CommandBase, PlcIoOffsets::CommandCount, command_readback);
    plc.readCoils(PlcIoOffsets::DiagnosticBase, PlcIoOffsets::DiagnosticCount, diagnostic_readback);
    plc.readCoils(PlcIoOffsets::PlantInputBase, PlcIoOffsets::PlantInputCount, plant_readback);
    if (plc.readHoldingRegisters(PlcIoOffsets::StatusRegisterBase, PlcIoOffsets::StatusRegisterCount, regs)) {
        status = unpackStatusRegisters(regs, status);
    }
    printHandshakeSnapshot("during Start", outputs, command_readback, diagnostic_readback, plant_readback, status);

    commands.start = false;
    plc.writeMultipleCoils(PlcIoOffsets::CommandBase, packCommands(commands));
    return status.sequence_state == PlcSequenceState::Idle ? 1 : 0;
}

int runLivePlc(const CliOptions& options) {
    ModbusClient plc(options.plc_host, options.plc_port, static_cast<uint8_t>(options.modbus_unit));
    if (options.health_check) return healthCheck(plc, options) ? 0 : 1;
    if (!livePreflight(plc, options)) return 1;

    MachineConfig config;
    config.defect_probability = 0.10;
    DigitalPlant plant(config, options.seed);
    if (requestInspectionReject(options)) plant.forceNextPartReject(true);
    else if (requestInspectionPass(options)) plant.forceNextPartReject(false);
    plant.setFaultMode(liveFaultFromString(options.fault == "none" ? options.scenario : options.fault));

    PlcCommands commands;
    commands.auto_mode = true;
    commands.start = true;
    PlcOutputs outputs;
    PlcStatus status;
    std::filesystem::create_directories("logs");
    std::ofstream log("logs/plc_plant_events.csv");
    log << "timestamp,source,plc_sequence,event,part_id,tag,value,fault_code,round_trip_ms\n";
    std::cout << "PLC live mode started\n";
    std::cout << "Target parts: " << options.parts << '\n';
    std::cout << "Fault injection: " << (options.fault == "none" ? options.scenario : options.fault) << '\n';
    std::cout << "Inspection result override: " << options.inspection_result << '\n';
    std::cout << "Live timeout: " << options.timeout_s << " s\n";
    std::cout << std::flush;

    const double dt_s = options.poll_ms / 1000.0;
    const int max_polls = std::max(1, static_cast<int>(options.timeout_s / dt_s));
    PlantSnapshot last_snapshot;
    PlcOutputs last_outputs;
    int last_fault_code = -1;
    bool start_command_active = true;
    bool plc_sequence_started = false;
    for (int poll = 0; poll < max_polls; ++poll) {
        commands.start = start_command_active;
        plc.writeMultipleCoils(PlcIoOffsets::CommandBase, packCommands(commands));

        std::vector<bool> coil_values;
        if (!plc.readCoils(PlcIoOffsets::OutputBase, PlcIoOffsets::OutputCount, coil_values)) {
            std::cout << "Modbus read outputs failed: " << plc.lastError() << '\n';
            return 1;
        }
        outputs = unpackPlcOutputs(coil_values);
        plant.step(outputs, status.sequence_state, dt_s);

        if (!plc.writeMultipleCoils(PlcIoOffsets::PlantInputBase, packPlantInputs(plant.inputs()))) {
            std::cout << "Modbus write plant inputs failed: " << plc.lastError() << '\n';
            return 1;
        }
        std::vector<uint16_t> regs;
        if (plc.readHoldingRegisters(PlcIoOffsets::StatusRegisterBase, PlcIoOffsets::StatusRegisterCount, regs)) {
            status = unpackStatusRegisters(regs, status);
        }
        std::vector<bool> diagnostic_readback;
        if (plc.readCoils(PlcIoOffsets::DiagnosticBase, PlcIoOffsets::DiagnosticCount, diagnostic_readback)) {
            applyDiagnosticCoils(status, diagnostic_readback);
        }
        if (status.sequence_state != PlcSequenceState::Idle || poll >= 25) {
            start_command_active = false;
        }

        auto snap = plant.snapshot();
        plc_sequence_started = plc_sequence_started || status.sequence_state != PlcSequenceState::Idle ||
                               outputs.conveyor_motor || outputs.clamp_extend || outputs.clamp_retract ||
                               outputs.process_start || outputs.inspection_trigger || outputs.reject_actuator ||
                               snap.total_parts > 0;
        bool output_changed = outputs.conveyor_motor != last_outputs.conveyor_motor ||
                              outputs.clamp_extend != last_outputs.clamp_extend ||
                              outputs.clamp_retract != last_outputs.clamp_retract ||
                              outputs.process_start != last_outputs.process_start ||
                              outputs.inspection_trigger != last_outputs.inspection_trigger ||
                              outputs.reject_actuator != last_outputs.reject_actuator;
        bool plant_changed = snap.total_parts != last_snapshot.total_parts || snap.part_loaded != last_snapshot.part_loaded;
        bool fault_changed = status.active_fault_code != last_fault_code;
        if (output_changed || plant_changed || fault_changed) {
            double rt = plc.timing().round_trip_ms.empty() ? 0.0 : plc.timing().round_trip_ms.back();
            log << snap.time_s << ",PLANT," << toString(status.sequence_state) << ",poll transition,,part_position,"
                << snap.part_position << ',' << status.active_fault_code << ',' << rt << '\n';
            if (plant_changed && snap.part_loaded) std::cout << "PART loaded into digital plant\n";
            if (output_changed) {
                std::cout << "PLC outputs changed: ConveyorMotor=" << outputs.conveyor_motor
                          << " ClampExtend=" << outputs.clamp_extend
                          << " ClampRetract=" << outputs.clamp_retract
                          << " ProcessStart=" << outputs.process_start
                          << " InspectionTrigger=" << outputs.inspection_trigger
                          << " RejectActuator=" << outputs.reject_actuator << '\n';
            }
            if (plant_changed && snap.total_parts > last_snapshot.total_parts) {
                std::cout << "Cycle complete in digital plant. Total parts=" << snap.total_parts << '\n';
            }
            if (fault_changed && status.active_fault_code != 0) {
                std::cout << "PLC fault detected. ActiveFaultCode=" << status.active_fault_code << '\n';
            }
            std::cout << std::flush;
        }
        last_snapshot = snap;
        last_outputs = outputs;
        last_fault_code = status.active_fault_code;
        if (snap.total_parts >= options.parts) break;
        if (status.active_fault_code != 0) break;
        if (!plc_sequence_started && snap.time_s >= 5.0) {
            std::cout << "PLC live mode did not start: no sequence or output transition observed after "
                      << snap.time_s << " s\n";
            printLiveTimeoutDiagnostics(outputs, status, plant);
            break;
        }
        if (poll + 1 >= max_polls && snap.total_parts < options.parts && status.active_fault_code == 0) {
            printLiveTimeoutDiagnostics(outputs, status, plant);
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(options.poll_ms));
    }

    plant.exportSnapshotJson("logs/hmi_snapshot.json", outputs, status);
    const auto snap = plant.snapshot();
    const auto& timing = plc.timing().round_trip_ms;
    std::cout << "\nLive PLC simulation summary\n";
    std::cout << "Mode: plc\n";
    std::cout << "Completed: " << (snap.total_parts >= options.parts ? "true" : "false") << '\n';
    std::cout << "Total parts: " << snap.total_parts << '\n';
    std::cout << "Good parts: " << snap.good_parts << '\n';
    std::cout << "Rejected parts: " << snap.rejected_parts << '\n';
    std::cout << "Active fault code: " << status.active_fault_code << '\n';
    std::cout << "Mean cycle time: " << snap.mean_cycle_time_s << " s\n";
    std::cout << "Poll count: " << plc.timing().poll_count << '\n';
    std::cout << "Average round trip: " << avg(timing) << " ms\n";
    std::cout << "Median round trip: " << percentile(timing, 0.50) << " ms\n";
    std::cout << "P95 round trip: " << percentile(timing, 0.95) << " ms\n";
    std::cout << "Max round trip: " << percentile(timing, 1.00) << " ms\n";
    std::cout << "Communication failures: " << plc.timing().failures << '\n';
    std::cout << "Reconnect count: " << plc.timing().reconnects << '\n';
    return (snap.total_parts >= options.parts || status.active_fault_code != 0) ? 0 : 1;
}

int main(int argc, char** argv) {
    CliOptions options = parseCliArgs(argc, argv);
    switch (executionPath(options)) {
        case CliExecutionPath::HelpOnly:
            printHelp();
            return 0;
        case CliExecutionPath::PlcHealthCheckOnly:
            return runLivePlc(options);
        case CliExecutionPath::PlcDiagnosticsOnly:
            return runPlcDiagnostics(options);
        case CliExecutionPath::PlcLiveSimulation:
            return runLivePlc(options);
        case CliExecutionPath::StandaloneSimulation:
            return runStandalone(options);
    }
    return 1;
}
