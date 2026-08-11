from __future__ import annotations

import json
from pathlib import Path

import pandas as pd
import streamlit as st


ROOT = Path(__file__).resolve().parents[1]
SNAPSHOT = ROOT / "logs" / "hmi_snapshot.json"
ALARM_HISTORY = ROOT / "logs" / "alarm_history.csv"
MACHINE_LOG = ROOT / "logs" / "machine_log.csv"


def main() -> None:
    st.set_page_config(page_title="Automation Cell HMI", layout="wide")
    st.title("Industrial Automation Cell HMI")
    st.caption("Engineering HMI for a C++ PLC-style automation-cell simulator.")

    snapshot = load_snapshot()
    if not snapshot:
        st.warning("No simulator snapshot found. Run `cell_simulator --scenario normal` first.")
        return

    render_summary(snapshot)
    render_cell_diagram(snapshot)
    render_io(snapshot)
    render_faults()
    render_metrics(snapshot)
    render_controls()
    render_logs()


def load_snapshot() -> dict:
    if not SNAPSHOT.exists():
        return {}
    return json.loads(SNAPSHOT.read_text(encoding="utf-8"))


def render_summary(snapshot: dict) -> None:
    cols = st.columns(4)
    cols[0].metric("Machine Mode", snapshot.get("mode", "UNKNOWN"))
    cols[1].metric("Machine State", snapshot.get("state", "UNKNOWN"))
    cols[2].metric("Current Part", snapshot.get("current_part") or "-")
    cols[3].metric("Stack Light", snapshot.get("stack_light", "OFF"))


def render_cell_diagram(snapshot: dict) -> None:
    st.subheader("Cell Diagram")
    inputs = snapshot.get("inputs", {})
    outputs = snapshot.get("outputs", {})
    active = "#16a34a"
    idle = "#e5e7eb"
    fault = "#dc2626"
    html = f"""
    <div style="font-family:Segoe UI, sans-serif; border:1px solid #cbd5e1; padding:18px; border-radius:6px;">
      <div style="display:grid; grid-template-columns:1fr 1fr 1fr; gap:16px; text-align:center;">
        <div style="background:{active if inputs.get('EntrySensor') else idle}; padding:14px;">INFEED<br>Entry Sensor</div>
        <div style="background:{active if outputs.get('ConveyorMotor') else idle}; padding:14px;">CONVEYOR<br>Motor</div>
        <div style="background:{active if inputs.get('StationSensor') else idle}; padding:14px;">STATION<br>Presence</div>
        <div style="background:{active if inputs.get('ClampClosed') else idle}; padding:14px;">CLAMP<br>Closed</div>
        <div style="background:{active if outputs.get('ProcessCommand') else idle}; padding:14px;">PROCESS<br>Command</div>
        <div style="background:{active if outputs.get('RejectActuator') else idle}; padding:14px;">REJECT<br>Actuator</div>
        <div style="background:{active if inputs.get('SafetyGuardClosed') else fault}; padding:14px;">SAFETY GUARD</div>
        <div style="background:{fault if inputs.get('EmergencyStop') else active}; padding:14px;">E-STOP</div>
        <div style="background:{active if inputs.get('ClampOpen') else idle}; padding:14px;">OUTFEED<br>Clamp Open</div>
      </div>
    </div>
    """
    st.html(html)


def render_io(snapshot: dict) -> None:
    st.subheader("Inputs / Outputs")
    left, right = st.columns(2)
    left.dataframe(to_table(snapshot.get("inputs", {}), "Input"), use_container_width=True)
    right.dataframe(to_table(snapshot.get("outputs", {}), "Output"), use_container_width=True)


def render_faults() -> None:
    st.subheader("Active Faults / Alarm History")
    if ALARM_HISTORY.exists():
        alarms = pd.read_csv(ALARM_HISTORY)
        st.dataframe(alarms.tail(20), use_container_width=True)
    else:
        st.info("No alarm history exported yet.")


def render_metrics(snapshot: dict) -> None:
    st.subheader("Cycle Metrics")
    metrics = snapshot.get("metrics", {})
    cols = st.columns(5)
    cols[0].metric("Total Parts", metrics.get("total_parts", 0))
    cols[1].metric("Good Parts", metrics.get("good_parts", 0))
    cols[2].metric("Rejected Parts", metrics.get("rejected_parts", 0))
    cols[3].metric("Fault Count", metrics.get("fault_count", 0))
    cols[4].metric("Avg Cycle Time", f"{metrics.get('average_cycle_time_s', 0):.2f} s")


def render_controls() -> None:
    st.subheader("Control Panel")
    cols = st.columns(6)
    for col, label in zip(cols, ["Start", "Stop", "Reset", "Fault Ack", "Manual", "Auto"]):
        col.button(label, disabled=True)
    st.caption("Controls are shown for HMI layout. In this portfolio version, commands are executed through the C++ CLI scenarios.")


def render_logs() -> None:
    with st.expander("Machine Log"):
        if MACHINE_LOG.exists():
            st.dataframe(pd.read_csv(MACHINE_LOG).tail(50), use_container_width=True)
        else:
            st.info("No machine log exported yet.")


def to_table(values: dict, label: str) -> pd.DataFrame:
    return pd.DataFrame([{label: key, "State": bool(value)} for key, value in values.items()])


if __name__ == "__main__":
    main()
