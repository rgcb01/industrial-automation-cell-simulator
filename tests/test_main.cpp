#include <cmath>
#include <functional>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

#include "cli/CliOptions.h"
#include "control/CellController.h"
#include "control/Interlocks.h"
#include "faults/FaultManager.h"
#include "integration/VirtualPlcCell.h"
#include "plant/DigitalPlant.h"
#include "plc/LadderController.h"
#include "plc/PlcIoMap.h"
#include "simulation/CellSimulator.h"

using namespace cell;

struct TestCase {
    std::string name;
    std::function<void()> fn;
};

#define REQUIRE_TRUE(expr) do { if (!(expr)) throw std::runtime_error("REQUIRE_TRUE failed: " #expr); } while (0)
#define REQUIRE_FALSE(expr) do { if ((expr)) throw std::runtime_error("REQUIRE_FALSE failed: " #expr); } while (0)
#define REQUIRE_EQ(a, b) do { if (!((a) == (b))) throw std::runtime_error("REQUIRE_EQ failed: " #a " == " #b); } while (0)
#define REQUIRE_NEAR(a, b, eps) do { if (std::fabs((a) - (b)) > (eps)) throw std::runtime_error("REQUIRE_NEAR failed"); } while (0)

MachineConfig fastConfig() {
    MachineConfig cfg;
    cfg.conveyor_index_time_s = 0.2;
    cfg.clamp_extend_time_s = 0.1;
    cfg.clamp_retract_time_s = 0.1;
    cfg.process_time_s = 0.2;
    cfg.inspection_time_s = 0.1;
    cfg.exit_time_s = 0.2;
    cfg.reject_actuation_time_s = 0.1;
    cfg.part_index_timeout_s = 0.6;
    cfg.clamp_close_timeout_s = 0.4;
    cfg.clamp_open_timeout_s = 0.4;
    cfg.process_timeout_s = 0.6;
    cfg.inspection_timeout_s = 0.4;
    cfg.exit_timeout_s = 0.6;
    cfg.defect_probability = 0.0;
    return cfg;
}

CliOptions parseTestArgs(const std::vector<const char*>& args) {
    return parseCliArgs(static_cast<int>(args.size()), const_cast<char**>(args.data()));
}

int main() {
    std::vector<TestCase> tests;

    tests.push_back({"cli help exits before simulation dispatch", [] {
        auto options = parseTestArgs({"cell_simulator", "--help"});
        REQUIRE_EQ(executionPath(options), CliExecutionPath::HelpOnly);
    }});

    tests.push_back({"cli plc health-check uses health-only dispatch", [] {
        auto options = parseTestArgs({"cell_simulator", "--mode", "plc", "--health-check", "--plc-host", "127.0.0.1"});
        REQUIRE_TRUE(options.health_check);
        REQUIRE_EQ(executionPath(options), CliExecutionPath::PlcHealthCheckOnly);
    }});

    tests.push_back({"cli plc diagnostics uses diagnostics-only dispatch", [] {
        auto options = parseTestArgs({"cell_simulator", "--mode", "plc", "--plc-diagnostics"});
        REQUIRE_TRUE(options.plc_diagnostics);
        REQUIRE_EQ(executionPath(options), CliExecutionPath::PlcDiagnosticsOnly);
    }});

    tests.push_back({"cli plc parts enters live plant dispatch", [] {
        auto options = parseTestArgs({"cell_simulator", "--mode", "plc", "--parts", "1", "--seed", "42"});
        REQUIRE_FALSE(options.health_check);
        REQUIRE_EQ(options.parts, 1);
        REQUIRE_EQ(executionPath(options), CliExecutionPath::PlcLiveSimulation);
    }});

    tests.push_back({"cli plc fault still enters live plant dispatch", [] {
        auto options = parseTestArgs({"cell_simulator", "--mode", "plc", "--parts", "1", "--fault", "clamp-sensor-off"});
        REQUIRE_FALSE(options.health_check);
        REQUIRE_EQ(options.fault, std::string("clamp-sensor-off"));
        REQUIRE_EQ(executionPath(options), CliExecutionPath::PlcLiveSimulation);
    }});

    tests.push_back({"cli plc reject fault remains live inspection scenario", [] {
        auto options = parseTestArgs({"cell_simulator", "--mode", "plc", "--parts", "1", "--fault", "reject"});
        REQUIRE_EQ(options.fault, std::string("reject"));
        REQUIRE_EQ(executionPath(options), CliExecutionPath::PlcLiveSimulation);
    }});

    tests.push_back({"cli parses live timeout and inspection result override", [] {
        auto options = parseTestArgs({"cell_simulator", "--mode", "plc", "--timeout-s", "12.5",
                                      "--inspection-result", "reject"});
        REQUIRE_NEAR(options.timeout_s, 12.5, 0.001);
        REQUIRE_EQ(options.inspection_result, std::string("reject"));
    }});

    tests.push_back({"normal pass cycle completes", [] {
        CellSimulator sim(fastConfig(), 42);
        auto result = sim.run(1, 20.0, 0.02);
        REQUIRE_TRUE(result.completed);
        REQUIRE_EQ(result.metrics.total_parts, 1);
        REQUIRE_EQ(result.metrics.good_parts, 1);
    }});

    tests.push_back({"reject cycle completes", [] {
        CellSimulator sim(fastConfig(), 42);
        sim.forceNextPartReject(true);
        auto result = sim.run(1, 20.0, 0.02);
        REQUIRE_TRUE(result.completed);
        REQUIRE_EQ(result.metrics.rejected_parts, 1);
    }});

    tests.push_back({"many cycles are repeatable", [] {
        CellSimulator sim(fastConfig(), 42);
        auto result = sim.run(5, 60.0, 0.02);
        REQUIRE_TRUE(result.completed);
        REQUIRE_EQ(result.metrics.total_parts, 5);
    }});

    tests.push_back({"process blocked without clamp", [] {
        Inputs in;
        in.I01_StationSensor = true;
        in.I02_ClampClosed = false;
        REQUIRE_FALSE(Interlocks::processAllowed(in).allowed);
    }});

    tests.push_back({"process allowed with part clamp and guard", [] {
        Inputs in;
        in.I01_StationSensor = true;
        in.I02_ClampClosed = true;
        in.I03_ClampOpen = false;
        in.I10_SafetyGuardClosed = true;
        REQUIRE_TRUE(Interlocks::processAllowed(in).allowed);
    }});

    tests.push_back({"conveyor blocked with clamp closed", [] {
        Inputs in;
        in.I02_ClampClosed = true;
        REQUIRE_FALSE(Interlocks::conveyorAllowed(in).allowed);
    }});

    tests.push_back({"unsafe manual conveyor command blocked", [] {
        CellController controller(fastConfig());
        Inputs in;
        in.I02_ClampClosed = true;
        controller.setMode(MachineMode::Manual);
        controller.setInputs(in);
        REQUIRE_FALSE(controller.manualCommand(ManualCommand::JogConveyor));
    }});

    tests.push_back({"safe manual conveyor command allowed", [] {
        CellController controller(fastConfig());
        Inputs in;
        in.I10_SafetyGuardClosed = true;
        in.I03_ClampOpen = true;
        controller.setMode(MachineMode::Manual);
        controller.setInputs(in);
        REQUIRE_TRUE(controller.manualCommand(ManualCommand::JogConveyor));
        REQUIRE_TRUE(controller.outputs().Q00_ConveyorMotor);
    }});

    tests.push_back({"clamp close timeout faults", [] {
        CellSimulator sim(fastConfig(), 42);
        sim.setFaultMode(FaultInjectionMode::ClampSensorStuckOff);
        auto result = sim.run(1, 20.0, 0.02);
        REQUIRE_FALSE(result.completed);
        REQUIRE_EQ(sim.controller().state(), MachineState::Fault);
        REQUIRE_TRUE(sim.controller().faults().hasActiveFault());
    }});

    tests.push_back({"process timeout faults", [] {
        CellSimulator sim(fastConfig(), 42);
        sim.setFaultMode(FaultInjectionMode::ProcessTooLong);
        auto result = sim.run(1, 20.0, 0.02);
        REQUIRE_FALSE(result.completed);
        REQUIRE_EQ(sim.controller().state(), MachineState::Fault);
    }});

    tests.push_back({"exit timeout faults on jam", [] {
        CellSimulator sim(fastConfig(), 42);
        sim.setFaultMode(FaultInjectionMode::PartJam);
        auto result = sim.run(1, 20.0, 0.02);
        REQUIRE_FALSE(result.completed);
        REQUIRE_EQ(sim.controller().state(), MachineState::Fault);
    }});

    tests.push_back({"fault latches and acknowledges", [] {
        FaultManager faults;
        faults.raise(1.0, FaultCode::ClampCloseTimeout, MachineState::Clamping, "PART-0001");
        REQUIRE_TRUE(faults.hasActiveFault());
        faults.acknowledge();
        REQUIRE_TRUE(faults.acknowledged());
        faults.clearActive();
        REQUIRE_FALSE(faults.hasActiveFault());
    }});

    tests.push_back({"emergency stop forces safe outputs", [] {
        CellSimulator sim(fastConfig(), 42);
        sim.setFaultMode(FaultInjectionMode::EmergencyStop);
        auto result = sim.run(1, 20.0, 0.02);
        REQUIRE_FALSE(result.completed);
        REQUIRE_EQ(sim.controller().state(), MachineState::EmergencyStop);
        REQUIRE_FALSE(sim.controller().outputs().Q00_ConveyorMotor);
        REQUIRE_FALSE(sim.controller().outputs().Q03_ProcessCommand);
    }});

    tests.push_back({"emergency reset requires released estop", [] {
        CellController controller(fastConfig());
        Inputs in;
        in.I07_EmergencyStop = true;
        controller.setInputs(in);
        controller.tick(0.1);
        REQUIRE_EQ(controller.state(), MachineState::EmergencyStop);
        controller.emergencyReset();
        REQUIRE_EQ(controller.state(), MachineState::EmergencyStop);
    }});

    tests.push_back({"sensor conflict detected", [] {
        Inputs in;
        Outputs out;
        in.I02_ClampClosed = true;
        in.I03_ClampOpen = true;
        REQUIRE_TRUE(Interlocks::sensorConflict(in, out));
    }});

    tests.push_back({"sensor conflict scenario faults", [] {
        CellSimulator sim(fastConfig(), 42);
        sim.setFaultMode(FaultInjectionMode::SensorConflict);
        auto result = sim.run(1, 10.0, 0.02);
        REQUIRE_FALSE(result.completed);
        REQUIRE_TRUE(sim.controller().faults().hasActiveFault());
    }});

    tests.push_back({"invalid auto process transition blocked by interlock", [] {
        Inputs in;
        in.I01_StationSensor = false;
        in.I02_ClampClosed = true;
        REQUIRE_FALSE(Interlocks::processAllowed(in).allowed);
    }});

    tests.push_back({"recovery returns to waiting when fault cleared", [] {
        CellController controller(fastConfig());
        controller.faults().raise(1.0, FaultCode::ClampCloseTimeout, MachineState::Clamping, "PART-0001");
        controller.tick(0.1);
        controller.faultAcknowledge();
        Inputs in;
        in.I03_ClampOpen = true;
        controller.setInputs(in);
        controller.reset();
        controller.tick(0.1);
        REQUIRE_EQ(controller.state(), MachineState::WaitingForPart);
    }});

    tests.push_back({"metrics record completed part count", [] {
        CellSimulator sim(fastConfig(), 42);
        auto result = sim.run(2, 40.0, 0.02);
        REQUIRE_EQ(result.metrics.total_parts, 2);
        REQUIRE_TRUE(result.metrics.average_cycle_time_s > 0.0);
    }});

    tests.push_back({"metrics record reject count", [] {
        CycleMetrics metrics;
        metrics.recordCycle(false, 5.0, 5.0);
        auto snap = metrics.snapshot(5.0);
        REQUIRE_EQ(snap.rejected_parts, 1);
        REQUIRE_NEAR(snap.last_cycle_time_s, 5.0, 0.001);
    }});

    tests.push_back({"same seed creates same outcome count", [] {
        MachineConfig cfg = fastConfig();
        cfg.defect_probability = 0.3;
        CellSimulator a(cfg, 42);
        CellSimulator b(cfg, 42);
        auto ra = a.run(20, 120.0, 0.02);
        auto rb = b.run(20, 120.0, 0.02);
        REQUIRE_EQ(ra.metrics.rejected_parts, rb.metrics.rejected_parts);
        REQUIRE_EQ(ra.metrics.good_parts, rb.metrics.good_parts);
    }});

    tests.push_back({"reject bin full raises fault", [] {
        CellSimulator sim(fastConfig(), 42);
        sim.setFaultMode(FaultInjectionMode::RejectBinFull);
        auto result = sim.run(1, 10.0, 0.02);
        REQUIRE_FALSE(result.completed);
        REQUIRE_TRUE(sim.controller().faults().hasActiveFault());
    }});

    tests.push_back({"stop command performs controlled idle transition", [] {
        CellController controller(fastConfig());
        controller.start();
        controller.tick(0.1);
        REQUIRE_EQ(controller.state(), MachineState::WaitingForPart);
        controller.stop();
        controller.tick(0.1);
        REQUIRE_EQ(controller.state(), MachineState::Idle);
    }});

    tests.push_back({"virtual PLC normal cycle completes", [] {
        VirtualPlcCell cell(fastConfig(), 42);
        auto result = cell.run(1, 20.0, 0.02);
        REQUIRE_TRUE(result.completed);
        REQUIRE_EQ(result.total_parts, 1);
        REQUIRE_EQ(result.fault_code, 0);
    }});

    tests.push_back({"virtual PLC reject cycle completes", [] {
        VirtualPlcCell cell(fastConfig(), 42);
        cell.forceNextPartReject(true);
        auto result = cell.run(1, 20.0, 0.02);
        REQUIRE_TRUE(result.completed);
        REQUIRE_EQ(result.rejected_parts, 1);
    }});

    tests.push_back({"digital plant reject override exposes failed inspection feedback", [] {
        DigitalPlant plant(fastConfig(), 42);
        plant.forceNextPartReject(true);
        PlcOutputs outputs;
        outputs.inspection_trigger = true;
        for (int i = 0; i < 20; ++i) plant.step(outputs, PlcSequenceState::Inspecting, 0.02);
        REQUIRE_TRUE(plant.inputs().inspection_complete);
        REQUIRE_FALSE(plant.inputs().inspection_pass);
        REQUIRE_FALSE(plant.snapshot().current_part_good);
    }});

    tests.push_back({"virtual PLC blocks conveyor with clamp closed", [] {
        LadderController plc(fastConfig());
        PlcInputs inputs;
        inputs.estop_ok = true;
        inputs.guard_closed = true;
        inputs.clamp_closed = true;
        inputs.clamp_open = false;
        PlcCommands commands;
        commands.manual_mode = true;
        commands.auto_mode = false;
        commands.manual_conveyor_jog = true;
        plc.setCommands(commands);
        plc.scan(inputs, 0.02);
        REQUIRE_FALSE(plc.outputs().conveyor_motor);
    }});

    tests.push_back({"virtual PLC process permissive requires clamp", [] {
        LadderController plc(fastConfig());
        PlcInputs inputs;
        inputs.estop_ok = true;
        inputs.guard_closed = true;
        inputs.station_sensor = true;
        inputs.clamp_closed = false;
        PlcCommands commands;
        commands.manual_mode = true;
        commands.auto_mode = false;
        commands.manual_process = true;
        plc.setCommands(commands);
        plc.scan(inputs, 0.02);
        REQUIRE_FALSE(plc.outputs().process_start);
    }});

    tests.push_back({"virtual PLC e-stop clears unsafe outputs", [] {
        LadderController plc(fastConfig());
        PlcInputs inputs;
        inputs.estop_ok = false;
        PlcCommands commands;
        commands.start = true;
        plc.setCommands(commands);
        plc.scan(inputs, 0.02);
        REQUIRE_TRUE(plc.status().fault_latched);
        REQUIRE_EQ(plc.status().active_fault_code, 1);
        REQUIRE_FALSE(plc.outputs().conveyor_motor);
        REQUIRE_FALSE(plc.outputs().process_start);
    }});

    tests.push_back({"virtual PLC clamp timeout detected", [] {
        VirtualPlcCell cell(fastConfig(), 42);
        cell.setFaultMode(FaultInjectionMode::ClampSensorStuckOff);
        auto result = cell.run(1, 20.0, 0.02);
        REQUIRE_FALSE(result.completed);
        REQUIRE_EQ(result.fault_code, 4);
    }});

    tests.push_back({"virtual PLC process timeout detected", [] {
        VirtualPlcCell cell(fastConfig(), 42);
        cell.setFaultMode(FaultInjectionMode::ProcessTooLong);
        auto result = cell.run(1, 20.0, 0.02);
        REQUIRE_FALSE(result.completed);
        REQUIRE_EQ(result.fault_code, 6);
    }});

    tests.push_back({"virtual PLC sensor conflict detected", [] {
        VirtualPlcCell cell(fastConfig(), 42);
        cell.setFaultMode(FaultInjectionMode::SensorConflict);
        auto result = cell.run(1, 20.0, 0.02);
        REQUIRE_FALSE(result.completed);
        REQUIRE_EQ(result.fault_code, 9);
    }});

    tests.push_back({"modbus plant input packing follows documented order", [] {
        PlcInputs inputs;
        inputs.entry_sensor = true;
        inputs.clamp_open = true;
        inputs.estop_ok = true;
        inputs.part_present = true;
        auto packed = packPlantInputs(inputs);
        REQUIRE_EQ(static_cast<int>(packed.size()), PlcIoOffsets::PlantInputCount);
        REQUIRE_TRUE(packed[0]);
        REQUIRE_TRUE(packed[2]);
        REQUIRE_TRUE(packed[9]);
        REQUIRE_TRUE(packed[11]);
        REQUIRE_FALSE(packed[1]);
    }});

    tests.push_back({"modbus output unpacking follows documented order", [] {
        std::vector<bool> coils = {true, false, true, false, true, false, true, false, true};
        auto outputs = unpackPlcOutputs(coils);
        REQUIRE_TRUE(outputs.conveyor_motor);
        REQUIRE_TRUE(outputs.clamp_retract);
        REQUIRE_TRUE(outputs.inspection_trigger);
        REQUIRE_TRUE(outputs.green_stack_light);
        REQUIRE_TRUE(outputs.red_stack_light);
        REQUIRE_FALSE(outputs.clamp_extend);
    }});

    int failures = 0;
    for (const auto& test : tests) {
        try {
            test.fn();
            std::cout << "[PASS] " << test.name << '\n';
        } catch (const std::exception& exc) {
            ++failures;
            std::cout << "[FAIL] " << test.name << " | " << exc.what() << '\n';
        }
    }
    std::cout << "\n" << tests.size() << " tests, " << failures << " failures\n";
    return failures == 0 ? 0 : 1;
}
