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
