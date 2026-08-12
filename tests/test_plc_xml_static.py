import csv
from pathlib import Path
from xml.etree import ElementTree as ET


ROOT = Path(__file__).resolve().parents[1]
XML_PATH = ROOT / "plc" / "automation_cell.xml"
IO_TAGS_PATH = ROOT / "plc" / "io_tags.csv"
MODBUS_MAP_PATH = ROOT / "plc" / "modbus_map.csv"
NS = {"p": "http://www.plcopen.org/xml/tc6_0201"}


def parse_xml():
    return ET.parse(XML_PATH).getroot()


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


def test_machine_permissive_has_one_authoritative_set_rung_and_expected_reset_rungs():
    root = parse_xml()
    coils = coil_variables(root, "MachinePermissive")
    set_coils = [coil for coil in coils if coil.attrib.get("storage") == "set"]
    reset_coils = [coil for coil in coils if coil.attrib.get("storage") == "reset"]
    assert len(set_coils) == 1
    assert len(reset_coils) == 4

    position = set_coils[0].find("p:position", NS)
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


def test_red_stack_light_has_fault_set_and_healthy_reset():
    root = parse_xml()
    set_coils = [coil for coil in coil_variables(root, "RedStackLight") if coil.attrib.get("storage") == "set"]
    reset_coils = [coil for coil in coil_variables(root, "RedStackLight") if coil.attrib.get("storage") == "reset"]
    assert len(set_coils) == 1
    assert len(reset_coils) == 1

    set_position = set_coils[0].find("p:position", NS)
    assert set(contacts_on_same_y(root, set_position.attrib["y"])) == {("FaultLatched", False)}

    reset_position = reset_coils[0].find("p:position", NS)
    assert set(contacts_on_same_y(root, reset_position.attrib["y"])) == {
        ("FaultLatched", True),
        ("EStopOK", False),
        ("GuardClosed", False),
    }


def test_no_duplicate_located_addresses():
    root = parse_xml()
    global_vars = variables(root.find(".//p:configuration/p:globalVars", NS))
    addresses = [address for address in global_vars.values() if address]
    assert len(addresses) == len(set(addresses))


def test_sequence_state_and_fault_registers_are_written():
    root = parse_xml()
    expressions = [expr.text for expr in root.findall(".//p:outVariable/p:expression", NS)]
    assert "SequenceState" in expressions
    assert "ActiveFaultCode" in expressions
    assert "ActiveFaultSeverity" in expressions


def test_move_blocks_have_openplc_generated_temporaries_declared():
    root = parse_xml()
    local_vars = variables(root.find(".//p:pou[@name='AutomationCell']/p:interface/p:localVars", NS))
    for block in root.findall(".//p:block", NS):
        if block.attrib.get("typeName") != "MOVE":
            continue
        local_id = block.attrib["localId"]
        assert f"_TMP_MOVE{local_id}_ENO" in local_vars
        assert f"_TMP_MOVE{local_id}_OUT" in local_vars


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
        test_machine_permissive_has_one_authoritative_set_rung_and_expected_reset_rungs,
        test_run_latch_start_rung_consumes_machine_permissive_and_has_safe_resets,
        test_red_stack_light_has_fault_set_and_healthy_reset,
        test_no_duplicate_located_addresses,
        test_sequence_state_and_fault_registers_are_written,
        test_move_blocks_have_openplc_generated_temporaries_declared,
        test_each_set_fault_coil_has_reset_path,
        test_csv_maps_match_xml_locations,
    ]
    for test in tests:
        test()
        print(f"[PASS] {test.__name__}")
    print(f"{len(tests)} XML/static PLC tests, 0 failures")
