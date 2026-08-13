import csv
from pathlib import Path
from xml.etree import ElementTree as ET


ROOT = Path(__file__).resolve().parents[1]
XML_PATH = ROOT / "plc" / "automation_cell.xml"
IO_TAGS_PATH = ROOT / "plc" / "io_tags.csv"
MODBUS_MAP_PATH = ROOT / "plc" / "modbus_map.csv"
NS = {"p": "http://www.plcopen.org/xml/tc6_0201"}
PHYSICAL_OUTPUTS = {
    "ConveyorMotor",
    "ClampExtend",
    "ClampRetract",
    "ProcessStart",
    "InspectionTrigger",
    "RejectActuator",
    "GreenStackLight",
    "YellowStackLight",
    "RedStackLight",
}
AUTO_COMMANDS = {
    "AutoConveyorCmd",
    "AutoClampExtendCmd",
    "AutoClampRetractCmd",
    "AutoProcessStartCmd",
    "AutoInspectionTriggerCmd",
    "AutoRejectActuatorCmd",
    "AutoGreenLightCmd",
    "AutoYellowLightCmd",
    "AutoRedLightCmd",
}
MANUAL_COMMANDS = {
    "ManualConveyorCmd",
    "ManualClampExtendCmd",
    "ManualClampRetractCmd",
    "ManualProcessStartCmd",
    "ManualRejectActuatorCmd",
}
FINAL_COMMANDS = {
    "FinalConveyorCmd",
    "FinalClampExtendCmd",
    "FinalClampRetractCmd",
    "FinalProcessStartCmd",
    "FinalInspectionTriggerCmd",
    "FinalRejectActuatorCmd",
    "FinalGreenLightCmd",
    "FinalYellowLightCmd",
    "FinalRedLightCmd",
}
FAULT_BITS = {
    "F001_EStopActive",
    "F002_GuardOpen",
    "F003_IndexTimeout",
    "F004_ClampCloseTimeout",
    "F005_ClampOpenTimeout",
    "F006_ProcessTimeout",
    "F007_InspectionTimeout",
    "F008_ExitTimeout",
    "F009_SensorConflict",
    "F010_RejectBinFull",
    "F011_PartJam",
}
FAULT_SET_IDS = {"168", "173", "290", "292", "302", "294", "296", "300", "178", "182", "186"}
FAULT_RESET_IDS = {"907", "915", "923", "931", "939", "947", "955", "963", "971", "1526", "979", "987"}
FAULT_DIAGNOSTIC_IDS = {
    "1404",
    "1409",
    "1414",
    "1419",
    "1424",
    "1429",
    "1434",
    "1439",
    "1444",
    "1449",
    "1454",
    "1459",
    "1464",
}
RUN_LATCH_WRITER_IDS = {"6", "11", "15", "1219", "1223"}
STEP_WRITER_IDS = {
    "32",
    "39",
    "43",
    "55",
    "73",
    "77",
    "96",
    "113",
    "118",
    "129",
    "298",
    "157",
    "1234",
    "1238",
    "1242",
    "1246",
    "1250",
    "1254",
    "1258",
}
SEQUENCE_STATE_IDS = {"1469", "1474", "1479", "1484", "1489", "1494", "1499", "1504", "1509", "1514"}


def parse_xml():
    return ET.parse(XML_PATH).getroot()


def ld_body(root):
    return root.find(".//p:pou[@name='AutomationCell']/p:body/p:LD", NS)


def body_index_by_local_id(root):
    return {
        element.attrib["localId"]: index
        for index, element in enumerate(list(ld_body(root)))
        if "localId" in element.attrib
    }


def execution_index(root, local_id):
    return body_index_by_local_id(root)[str(local_id)]


def variables(parent):
    return {var.attrib["name"]: var.attrib.get("address", "") for var in parent.findall("p:variable", NS)}


def test_diagnostic_variables_are_located_globals_and_external():
    root = parse_xml()
    global_vars = variables(root.find(".//p:configuration/p:globalVars", NS))
    external_vars = variables(root.find(".//p:pou[@name='AutomationCell']/p:interface/p:externalVars", NS))
    local_vars = variables(root.find(".//p:pou[@name='AutomationCell']/p:interface/p:localVars", NS))

    expected = {
        "RunLatch": "%MX1.3",
        "MachinePermissive": "%MX1.4",
        "FaultLatched": "%MX1.5",
        "FaultAcknowledged": "%MX1.6",
    }
    for tag, address in expected.items():
        assert global_vars[tag] == address
        assert tag in external_vars
        assert tag not in local_vars


def coil_variables(root, tag_name):
    matches = []
    for coil in root.findall(".//p:coil", NS):
        variable = coil.find("p:variable", NS)
        if variable is not None and variable.text == tag_name:
            matches.append(coil)
    return matches


def contacts_on_same_y(root, y_position):
    contacts = []
    for contact in root.findall(".//p:contact", NS):
        position = contact.find("p:position", NS)
        variable = contact.find("p:variable", NS)
        if position is None or variable is None:
            continue
        if position.attrib.get("y") == str(y_position):
            contacts.append((variable.text, contact.attrib.get("negated") == "true"))
    return contacts


def contact_by_id(root):
    return {contact.attrib["localId"]: contact for contact in root.findall(".//p:contact", NS)}


def contacts_upstream_of(root, local_id):
    contacts = contact_by_id(root)
    current = contacts.get(local_id)
    result = []
    while current is not None:
        variable = current.find("p:variable", NS)
        if variable is not None:
            result.append((variable.text, current.attrib.get("negated") == "true"))
        connection = current.find("./p:connectionPointIn/p:connection", NS)
        current = contacts.get(connection.attrib["refLocalId"]) if connection is not None else None
    return set(result)


def normal_coils(root, tag_name):
    return [coil for coil in coil_variables(root, tag_name) if coil.attrib.get("storage") == "none"]


def reset_coils(root, tag_name):
    return [coil for coil in coil_variables(root, tag_name) if coil.attrib.get("storage") == "reset"]


def contacts_for_coil(root, coil):
    position = coil.find("p:position", NS)
    return set(contacts_on_same_y(root, position.attrib["y"]))


def rung_is_true(contacts, values):
    for name, negated in contacts:
        value = values.get(name, False)
        if negated == value:
            return False
    return True


def out_variables(root, expression_name):
    return [
        out_var
        for out_var in root.findall(".//p:outVariable", NS)
        if out_var.find("p:expression", NS) is not None
        and out_var.find("p:expression", NS).text == expression_name
    ]


def sel_writer(root, expression_name):
    writers = out_variables(root, expression_name)
    assert len(writers) == 1, expression_name
    connection = writers[0].find(".//p:connection", NS)
    block = root.find(f".//p:block[@localId='{connection.attrib['refLocalId']}']", NS)
    assert block is not None
    assert block.attrib.get("typeName") == "SEL"
    return block


def block_input_expression(block, formal_parameter):
    expression = block.find(f"./p:inputVariables/p:variable[@formalParameter='{formal_parameter}']/p:expression", NS)
    return expression.text if expression is not None else None


def block_gate_contacts(root, block):
    connection = block.find("./p:inputVariables/p:variable[@formalParameter='G']//p:connection", NS)
    return contacts_upstream_of(root, connection.attrib["refLocalId"])


def test_machine_permissive_has_one_authoritative_combinational_writer():
    root = parse_xml()
    coils = coil_variables(root, "MachinePermissive")
    assert len(coils) == 1
    assert coils[0].attrib.get("storage") == "none"

    position = coils[0].find("p:position", NS)
    contacts = set(contacts_on_same_y(root, position.attrib["y"]))
    assert contacts == {
        ("EStopOK", False),
        ("GuardClosed", False),
        ("RejectBinFull", True),
        ("FaultLatched", True),
    }


def test_run_latch_start_rung_consumes_machine_permissive_and_has_safe_resets():
    root = parse_xml()
    set_coils = [coil for coil in coil_variables(root, "RunLatch") if coil.attrib.get("storage") == "set"]
    reset_coils = [coil for coil in coil_variables(root, "RunLatch") if coil.attrib.get("storage") == "reset"]
    assert len(set_coils) == 1

    position = set_coils[0].find("p:position", NS)
    contacts = set(contacts_on_same_y(root, position.attrib["y"]))
    assert ("StartCommand", False) in contacts
    assert ("AutoMode", False) in contacts
    assert ("MachinePermissive", False) in contacts

    reset_contact_sets = [set(contacts_on_same_y(root, coil.find("p:position", NS).attrib["y"])) for coil in reset_coils]
    assert {("StopCommand", False)} in reset_contact_sets
    assert {("FaultLatched", False)} in reset_contact_sets
    assert {("EStopOK", True)} in reset_contact_sets
    assert {("GuardClosed", True)} in reset_contact_sets


def test_fault_detection_and_reset_execute_before_fault_latched_aggregate():
    root = parse_xml()
    fault_latched_index = execution_index(root, "1581")

    for local_id in FAULT_SET_IDS | FAULT_RESET_IDS:
        assert execution_index(root, local_id) < fault_latched_index, local_id


def test_derived_fault_state_executes_before_fault_consumers():
    root = parse_xml()
    fault_latched_index = execution_index(root, "1581")
    machine_permissive_index = execution_index(root, "1557")

    assert fault_latched_index < machine_permissive_index
    for local_id in FAULT_DIAGNOSTIC_IDS:
        assert fault_latched_index < execution_index(root, local_id), local_id

    assert fault_latched_index < execution_index(root, "15")
    assert machine_permissive_index < execution_index(root, "6")
    for local_id in RUN_LATCH_WRITER_IDS:
        assert machine_permissive_index < execution_index(root, local_id), local_id


def test_sequence_and_command_execution_order_matches_scan_phases():
    root = parse_xml()
    max_run_latch_writer = max(execution_index(root, local_id) for local_id in RUN_LATCH_WRITER_IDS)
    min_step_writer = min(execution_index(root, local_id) for local_id in STEP_WRITER_IDS)
    max_step_writer = max(execution_index(root, local_id) for local_id in STEP_WRITER_IDS)
    min_sequence_state = min(execution_index(root, local_id) for local_id in SEQUENCE_STATE_IDS)
    max_sequence_state = max(execution_index(root, local_id) for local_id in SEQUENCE_STATE_IDS)
    command_writers = {
        normal_coils(root, command)[0].attrib["localId"]
        for command in AUTO_COMMANDS | MANUAL_COMMANDS
        if normal_coils(root, command)
    }
    final_writers = {normal_coils(root, command)[0].attrib["localId"] for command in FINAL_COMMANDS}
    physical_writers = {normal_coils(root, output)[0].attrib["localId"] for output in PHYSICAL_OUTPUTS}

    assert max_run_latch_writer < min_step_writer
    assert max_step_writer < min_sequence_state
    assert max_sequence_state < min(execution_index(root, local_id) for local_id in command_writers)
    assert max(execution_index(root, local_id) for local_id in command_writers) < min(
        execution_index(root, local_id) for local_id in final_writers
    )
    assert max(execution_index(root, local_id) for local_id in final_writers) < min(
        execution_index(root, local_id) for local_id in physical_writers
    )


def test_fault_bits_are_the_only_persistent_fault_latches():
    root = parse_xml()
    fault_prefixes = {f"F{i:03d}" for i in range(1, 12)}
    persistent_fault_writers = set()
    for coil in root.findall(".//p:coil", NS):
        variable = coil.find("p:variable", NS)
        if variable is None or not variable.text:
            continue
        if coil.attrib.get("storage") in {"set", "reset"} and (
            variable.text.split("_", 1)[0] in fault_prefixes or variable.text == "FaultLatched"
        ):
            persistent_fault_writers.add(variable.text)

    assert persistent_fault_writers == FAULT_BITS
    assert not [coil for coil in coil_variables(root, "FaultLatched") if coil.attrib.get("storage") in {"set", "reset"}]


def test_healthy_idle_structurally_produces_no_fault_and_permissive_true():
    root = parse_xml()
    fault_latched = normal_coils(root, "FaultLatched")[0]
    machine_permissive = normal_coils(root, "MachinePermissive")[0]
    final_red = normal_coils(root, "FinalRedLightCmd")[0]
    fault_input_refs = {
        connection.attrib["refLocalId"]
        for connection in fault_latched.findall("./p:connectionPointIn/p:connection", NS)
    }
    fault_inputs = set()
    for ref in fault_input_refs:
        contact = root.find(f".//p:contact[@localId='{ref}']", NS)
        variable = contact.find("p:variable", NS)
        fault_inputs.add((variable.text, contact.attrib.get("negated") == "true"))

    assert fault_inputs == {(fault, False) for fault in FAULT_BITS}
    assert contacts_for_coil(root, machine_permissive) == {
        ("EStopOK", False),
        ("GuardClosed", False),
        ("RejectBinFull", True),
        ("FaultLatched", True),
    }
    assert contacts_for_coil(root, final_red) == {("FaultLatched", False)}
    assert execution_index(root, "1581") < execution_index(root, "1557")


def test_stack_lights_are_derived_with_single_normal_writers():
    root = parse_xml()
    expected = {
        "AutoGreenLightCmd": {("RunLatch", False), ("FaultLatched", True)},
        "AutoYellowLightCmd": {("RunLatch", True), ("FaultLatched", True)},
        "FinalRedLightCmd": {("FaultLatched", False)},
    }
    for tag, expected_contacts in expected.items():
        writers = normal_coils(root, tag)
        assert len(writers) == 1
        assert not [coil for coil in coil_variables(root, tag) if coil.attrib.get("storage") in {"set", "reset"}]
        assert expected_contacts <= contacts_for_coil(root, writers[0])

    for output in ("GreenStackLight", "YellowStackLight", "RedStackLight"):
        physical_writers = normal_coils(root, output)
        assert len(physical_writers) == 1


def test_no_duplicate_located_addresses():
    root = parse_xml()
    global_vars = variables(root.find(".//p:configuration/p:globalVars", NS))
    addresses = [address for address in global_vars.values() if address]
    assert len(addresses) == len(set(addresses))


def test_ld_local_ids_are_unique():
    root = parse_xml()
    local_ids = [element.attrib["localId"] for element in root.findall(".//*[@localId]")]
    assert len(local_ids) == len(set(local_ids))


def test_located_variables_are_not_declared_as_pou_inputs_or_outputs():
    root = parse_xml()
    for section_name in ("inputVars", "outputVars"):
        section = root.find(f".//p:pou[@name='AutomationCell']/p:interface/p:{section_name}", NS)
        if section is None:
            continue
        for variable in section.findall("p:variable", NS):
            assert not variable.attrib.get("address")


def test_sequence_state_and_fault_registers_are_written():
    root = parse_xml()
    expressions = [expr.text for expr in root.findall(".//p:outVariable/p:expression", NS)]
    assert "SequenceState" in expressions
    assert "ActiveFaultCode" in expressions
    assert "ActiveFaultSeverity" in expressions


def test_each_physical_output_has_exactly_one_normal_writer():
    root = parse_xml()
    for output in PHYSICAL_OUTPUTS:
        coils = coil_variables(root, output)
        normal_writers = [coil for coil in coils if coil.attrib.get("storage") == "none"]
        assert len(normal_writers) == 1, output
        assert len(coils) == 1, output


def test_intermediate_commands_have_one_authoritative_normal_writer():
    root = parse_xml()
    for command in AUTO_COMMANDS | MANUAL_COMMANDS:
        writers = normal_coils(root, command)
        assert len(writers) <= 1, command

    assert len(normal_coils(root, "AutoConveyorCmd")) == 1
    auto_conveyor = normal_coils(root, "AutoConveyorCmd")[0]
    input_refs = {
        connection.attrib["refLocalId"]
        for connection in auto_conveyor.findall("./p:connectionPointIn/p:connection", NS)
    }
    assert input_refs == {"49", "152"}
    assert {
        ("STEP_INDEXING", False),
        ("MachinePermissive", False),
        ("ClampClosed", True),
    } <= contacts_upstream_of(root, "49")
    assert {
        ("STEP_RELEASING", False),
        ("ClampOpen", False),
        ("ClampClosed", True),
    } <= contacts_upstream_of(root, "152")


def test_final_commands_are_arbitrated_before_physical_outputs():
    root = parse_xml()
    for command in FINAL_COMMANDS:
        assert len(normal_coils(root, command)) == 1, command
        assert not [coil for coil in coil_variables(root, command) if coil.attrib.get("storage") in {"set", "reset"}]


def test_step_indexing_can_energize_conveyor_motor():
    root = parse_xml()
    auto_conveyor = normal_coils(root, "AutoConveyorCmd")[0]
    final_writer = normal_coils(root, "FinalConveyorCmd")[0]
    physical = normal_coils(root, "ConveyorMotor")[0]

    assert ("AutoConveyorCmd", False) in contacts_for_coil(root, final_writer)
    assert ("FinalConveyorCmd", False) in contacts_upstream_of(
        root,
        physical.find("./p:connectionPointIn/p:connection", NS).attrib["refLocalId"],
    )
    assert {
        ("STEP_INDEXING", False),
        ("MachinePermissive", False),
        ("ClampClosed", True),
    } <= contacts_upstream_of(
        root,
        auto_conveyor.find("./p:connectionPointIn/p:connection[@refLocalId='49']", NS).attrib["refLocalId"],
    )


def test_timeout_fault_rungs_include_step_timer_and_missing_feedback():
    root = parse_xml()
    expected = {
        "F003_IndexTimeout": {"STEP_INDEXING", "T_IndexDone", "StationSensor"},
        "F004_ClampCloseTimeout": {"STEP_CLAMPING", "T_ClampCloseDone", "ClampClosed"},
        "F005_ClampOpenTimeout": {"STEP_RELEASING", "T_ClampOpenDone", "ClampOpen"},
        "F006_ProcessTimeout": {"STEP_PROCESSING", "T_ProcessDone", "ProcessComplete"},
        "F007_InspectionTimeout": {"STEP_INSPECTING", "T_InspectionDone", "InspectionComplete"},
        "F008_ExitTimeout": {"STEP_RELEASING", "T_ExitDone", "ExitSensor"},
    }
    for fault, contacts in expected.items():
        set_coils = [coil for coil in coil_variables(root, fault) if coil.attrib.get("storage") == "set"]
        assert set_coils, fault
        found = False
        for coil in set_coils:
            position = coil.find("p:position", NS)
            rung_contacts = {name for name, _ in contacts_on_same_y(root, position.attrib["y"])}
            if contacts <= rung_contacts:
                found = True
        assert found, fault


def test_ton_inputs_are_driven_by_sequence_steps():
    root = parse_xml()
    expected = {
        "T_Index": "STEP_INDEXING",
        "T_ClampClose": "STEP_CLAMPING",
        "T_Process": "STEP_PROCESSING",
        "T_Inspection": "STEP_INSPECTING",
        "T_Reject": "STEP_REJECTING",
        "T_Exit": "STEP_RELEASING",
        "T_ClampOpen": "STEP_RELEASING",
    }
    contacts_by_id = {}
    for contact in root.findall(".//p:contact", NS):
        variable = contact.find("p:variable", NS)
        if variable is not None:
            contacts_by_id[contact.attrib["localId"]] = variable.text

    for timer, expected_step in expected.items():
        block = root.find(f".//p:block[@instanceName='{timer}']", NS)
        assert block is not None, timer
        input_var = block.find(".//p:variable[@formalParameter='IN']", NS)
        connection = input_var.find(".//p:connection", NS)
        assert contacts_by_id[connection.attrib["refLocalId"]] == expected_step


def test_step_transitions_reset_previous_step():
    root = parse_xml()
    required_resets = {
        "STEP_WAITING",
        "STEP_INDEXING",
        "STEP_CLAMPING",
        "STEP_PROCESSING",
        "STEP_INSPECTING",
        "STEP_ACCEPTING",
        "STEP_REJECTING",
        "STEP_RELEASING",
    }
    for step in required_resets:
        resets = [coil for coil in coil_variables(root, step) if coil.attrib.get("storage") == "reset"]
        assert resets, step


def test_sequence_state_has_deterministic_state_writers_only():
    root = parse_xml()
    final_writer = sel_writer(root, "SequenceState")
    assert block_input_expression(final_writer, "IN1") == "110"
    assert {("F001_EStopActive", False)} <= block_gate_contacts(root, final_writer)

    expected_pairs = {
        "SequenceStateP1": ("STEP_WAITING", "10"),
        "SequenceStateP2": ("STEP_INDEXING", "20"),
        "SequenceStateP3": ("STEP_CLAMPING", "40"),
        "SequenceStateP4": ("STEP_PROCESSING", "50"),
        "SequenceStateP5": ("STEP_INSPECTING", "60"),
        "SequenceStateP6": ("STEP_ACCEPTING", "70"),
        "SequenceStateP7": ("STEP_REJECTING", "80"),
        "SequenceStateP8": ("STEP_RELEASING", "90"),
        "SequenceStateP9": ("FaultLatched", "100"),
    }
    for temp, (gate, value) in expected_pairs.items():
        block = sel_writer(root, temp)
        assert block_input_expression(block, "IN1") == value
        assert {(gate, False)} <= block_gate_contacts(root, block)


def test_fault_status_registers_have_single_priority_writers():
    root = parse_xml()
    assert sel_writer(root, "ActiveFaultCode") is not None
    assert sel_writer(root, "ActiveFaultSeverity") is not None
    assert sel_writer(root, "SequenceState") is not None


def test_active_fault_code_priority_chain_and_expected_codes():
    root = parse_xml()
    expected_codes = {
        "FaultCodeP1": ("F011_PartJam", "11"),
        "FaultCodeP2": ("F010_RejectBinFull", "10"),
        "FaultCodeP3": ("F009_SensorConflict", "9"),
        "FaultCodeP4": ("F008_ExitTimeout", "8"),
        "FaultCodeP5": ("F007_InspectionTimeout", "7"),
        "FaultCodeP6": ("F006_ProcessTimeout", "6"),
        "FaultCodeP7": ("F005_ClampOpenTimeout", "5"),
        "FaultCodeP8": ("F004_ClampCloseTimeout", "4"),
        "FaultCodeP9": ("F003_IndexTimeout", "3"),
        "FaultCodeP10": ("F002_GuardOpen", "2"),
        "ActiveFaultCode": ("F001_EStopActive", "1"),
    }
    for output, (gate, value) in expected_codes.items():
        block = sel_writer(root, output)
        assert block_input_expression(block, "IN1") == value
        assert {(gate, False)} <= block_gate_contacts(root, block)


def test_fault_latched_is_combinational_aggregate_of_reported_fault_bits():
    root = parse_xml()
    reported_fault_bits = {
        "F001_EStopActive",
        "F002_GuardOpen",
        "F003_IndexTimeout",
        "F004_ClampCloseTimeout",
        "F005_ClampOpenTimeout",
        "F006_ProcessTimeout",
        "F007_InspectionTimeout",
        "F008_ExitTimeout",
        "F009_SensorConflict",
        "F010_RejectBinFull",
        "F011_PartJam",
    }
    writers = normal_coils(root, "FaultLatched")
    assert len(writers) == 1
    assert not [coil for coil in coil_variables(root, "FaultLatched") if coil.attrib.get("storage") in {"set", "reset"}]
    input_refs = {
        connection.attrib["refLocalId"]
        for connection in writers[0].findall("./p:connectionPointIn/p:connection", NS)
    }
    actual_fault_contacts = set()
    for ref in input_refs:
        contact = root.find(f".//p:contact[@localId='{ref}']", NS)
        variable = contact.find("p:variable", NS)
        actual_fault_contacts.add((variable.text, contact.attrib.get("negated") == "true"))
    assert actual_fault_contacts == {(fault, False) for fault in reported_fault_bits}


def test_active_fault_severity_priority():
    root = parse_xml()
    fault_severity = sel_writer(root, "FaultSeverityP1")
    assert block_input_expression(fault_severity, "IN1") == "2"
    assert {("FaultLatched", False)} <= block_gate_contacts(root, fault_severity)

    emergency_severity = sel_writer(root, "ActiveFaultSeverity")
    assert block_input_expression(emergency_severity, "IN1") == "3"
    assert {("F001_EStopActive", False)} <= block_gate_contacts(root, emergency_severity)


def test_fault_resets_do_not_require_transient_success_sensors():
    root = parse_xml()
    forbidden_positive_contacts = {
        "F003_IndexTimeout": ("StationSensor", False),
        "F004_ClampCloseTimeout": ("ClampClosed", False),
        "F006_ProcessTimeout": ("ProcessComplete", False),
        "F007_InspectionTimeout": ("InspectionComplete", False),
        "F008_ExitTimeout": ("ExitSensor", False),
    }
    for fault, forbidden_contact in forbidden_positive_contacts.items():
        for coil in reset_coils(root, fault):
            assert forbidden_contact not in contacts_for_coil(root, coil)


def test_recoverable_fault_reset_semantics_match_idle_recovery():
    root = parse_xml()
    expected_contacts = {
        "F001_EStopActive": {("ResetCommand", False), ("FaultAcknowledged", False), ("EStopOK", False), ("GuardClosed", False)},
        "F002_GuardOpen": {("ResetCommand", False), ("FaultAcknowledged", False), ("EStopOK", False), ("GuardClosed", False)},
        "F003_IndexTimeout": {("ResetCommand", False), ("FaultAcknowledged", False), ("EStopOK", False), ("GuardClosed", False), ("STEP_INDEXING", True)},
        "F004_ClampCloseTimeout": {("ResetCommand", False), ("FaultAcknowledged", False), ("EStopOK", False), ("GuardClosed", False), ("ClampOpen", False), ("STEP_CLAMPING", True)},
        "F005_ClampOpenTimeout": {("ResetCommand", False), ("FaultAcknowledged", False), ("EStopOK", False), ("GuardClosed", False), ("STEP_RELEASING", True)},
        "F006_ProcessTimeout": {("ResetCommand", False), ("FaultAcknowledged", False), ("EStopOK", False), ("GuardClosed", False), ("STEP_PROCESSING", True)},
        "F007_InspectionTimeout": {("ResetCommand", False), ("FaultAcknowledged", False), ("EStopOK", False), ("GuardClosed", False), ("STEP_INSPECTING", True)},
        "F008_ExitTimeout": {("ResetCommand", False), ("FaultAcknowledged", False), ("EStopOK", False), ("GuardClosed", False), ("STEP_RELEASING", True)},
        "F010_RejectBinFull": {("ResetCommand", False), ("FaultAcknowledged", False), ("EStopOK", False), ("GuardClosed", False), ("RejectBinFull", True)},
        "F011_PartJam": {("ResetCommand", False), ("FaultAcknowledged", False), ("EStopOK", False), ("GuardClosed", False), ("JamDetected", True)},
    }
    for fault, contacts in expected_contacts.items():
        assert any(contacts <= contacts_for_coil(root, coil) for coil in reset_coils(root, fault)), fault


def test_healthy_idle_can_reset_recoverable_historical_faults():
    root = parse_xml()
    healthy_idle = {
        "ResetCommand": True,
        "FaultAcknowledged": True,
        "EStopOK": True,
        "GuardClosed": True,
        "ClampOpen": True,
        "ClampClosed": False,
        "StationSensor": False,
        "ProcessComplete": False,
        "InspectionComplete": False,
        "ExitSensor": False,
        "RejectBinFull": False,
        "JamDetected": False,
        "STEP_INDEXING": False,
        "STEP_CLAMPING": False,
        "STEP_RELEASING": False,
        "STEP_PROCESSING": False,
        "STEP_INSPECTING": False,
    }
    recoverable_faults = [
        "F001_EStopActive",
        "F002_GuardOpen",
        "F003_IndexTimeout",
        "F004_ClampCloseTimeout",
        "F005_ClampOpenTimeout",
        "F006_ProcessTimeout",
        "F007_InspectionTimeout",
        "F008_ExitTimeout",
        "F009_SensorConflict",
        "F010_RejectBinFull",
        "F011_PartJam",
    ]
    for fault in recoverable_faults:
        assert any(rung_is_true(contacts_for_coil(root, coil), healthy_idle) for coil in reset_coils(root, fault)), fault


def test_fault_latched_has_no_independent_memory():
    root = parse_xml()
    assert len(normal_coils(root, "FaultLatched")) == 1
    assert reset_coils(root, "FaultLatched") == []
    assert [coil for coil in coil_variables(root, "FaultLatched") if coil.attrib.get("storage") == "set"] == []


def test_move_blocks_have_openplc_generated_temporaries_declared():
    root = parse_xml()
    local_vars = variables(root.find(".//p:pou[@name='AutomationCell']/p:interface/p:localVars", NS))
    for block in root.findall(".//p:block", NS):
        if block.attrib.get("typeName") != "MOVE":
            continue
        local_id = block.attrib["localId"]
        assert f"_TMP_MOVE{local_id}_ENO" in local_vars
        assert f"_TMP_MOVE{local_id}_OUT" in local_vars


def test_sel_blocks_have_openplc_generated_temporaries_declared():
    root = parse_xml()
    local_vars = variables(root.find(".//p:pou[@name='AutomationCell']/p:interface/p:localVars", NS))
    for block in root.findall(".//p:block", NS):
        if block.attrib.get("typeName") != "SEL":
            continue
        local_id = block.attrib["localId"]
        assert f"_TMP_SEL{local_id}_OUT" in local_vars


def test_ld_connections_reference_existing_local_ids():
    root = parse_xml()
    local_ids = {element.attrib["localId"] for element in root.findall(".//*[@localId]")}
    missing_refs = []
    for connection in root.findall(".//p:connection", NS):
        ref = connection.attrib.get("refLocalId")
        if ref and ref not in local_ids:
            missing_refs.append(ref)
    assert missing_refs == []


def test_each_set_fault_coil_has_reset_path():
    root = parse_xml()
    coils = root.findall(".//p:coil", NS)
    fault_names = {f"F{i:03d}" for i in range(1, 12)}
    set_faults = set()
    reset_faults = set()
    for coil in coils:
        variable = coil.find("p:variable", NS)
        if variable is None or not variable.text:
            continue
        fault_prefix = variable.text.split("_", 1)[0]
        if fault_prefix not in fault_names:
            continue
        if coil.attrib.get("storage") == "set":
            set_faults.add(variable.text)
        if coil.attrib.get("storage") == "reset":
            reset_faults.add(variable.text)

    assert set_faults == reset_faults


def test_csv_maps_match_xml_locations():
    root = parse_xml()
    global_vars = variables(root.find(".//p:configuration/p:globalVars", NS))

    for csv_path in (IO_TAGS_PATH, MODBUS_MAP_PATH):
        with csv_path.open(newline="") as handle:
            for row in csv.DictReader(handle):
                tag = row["tag_name"]
                if tag in global_vars:
                    assert row["iec_location"] == global_vars[tag]


if __name__ == "__main__":
    tests = [
        test_diagnostic_variables_are_located_globals_and_external,
        test_machine_permissive_has_one_authoritative_combinational_writer,
        test_run_latch_start_rung_consumes_machine_permissive_and_has_safe_resets,
        test_fault_detection_and_reset_execute_before_fault_latched_aggregate,
        test_derived_fault_state_executes_before_fault_consumers,
        test_sequence_and_command_execution_order_matches_scan_phases,
        test_fault_bits_are_the_only_persistent_fault_latches,
        test_healthy_idle_structurally_produces_no_fault_and_permissive_true,
        test_stack_lights_are_derived_with_single_normal_writers,
        test_no_duplicate_located_addresses,
        test_ld_local_ids_are_unique,
        test_located_variables_are_not_declared_as_pou_inputs_or_outputs,
        test_sequence_state_and_fault_registers_are_written,
        test_each_physical_output_has_exactly_one_normal_writer,
        test_intermediate_commands_have_one_authoritative_normal_writer,
        test_final_commands_are_arbitrated_before_physical_outputs,
        test_step_indexing_can_energize_conveyor_motor,
        test_timeout_fault_rungs_include_step_timer_and_missing_feedback,
        test_ton_inputs_are_driven_by_sequence_steps,
        test_step_transitions_reset_previous_step,
        test_sequence_state_has_deterministic_state_writers_only,
        test_fault_status_registers_have_single_priority_writers,
        test_active_fault_code_priority_chain_and_expected_codes,
        test_fault_latched_is_combinational_aggregate_of_reported_fault_bits,
        test_active_fault_severity_priority,
        test_fault_resets_do_not_require_transient_success_sensors,
        test_recoverable_fault_reset_semantics_match_idle_recovery,
        test_healthy_idle_can_reset_recoverable_historical_faults,
        test_fault_latched_has_no_independent_memory,
        test_move_blocks_have_openplc_generated_temporaries_declared,
        test_sel_blocks_have_openplc_generated_temporaries_declared,
        test_ld_connections_reference_existing_local_ids,
        test_each_set_fault_coil_has_reset_path,
        test_csv_maps_match_xml_locations,
    ]
    for test in tests:
        test()
        print(f"[PASS] {test.__name__}")
    print(f"{len(tests)} XML/static PLC tests, 0 failures")
