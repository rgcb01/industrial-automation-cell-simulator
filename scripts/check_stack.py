from __future__ import annotations

import json
import socket
from pathlib import Path


ROOT = Path(__file__).resolve().parents[1]


def tcp_open(host: str, port: int, timeout: float = 1.0) -> bool:
    try:
        with socket.create_connection((host, port), timeout=timeout):
            return True
    except OSError:
        return False


def main() -> int:
    snapshot_path = ROOT / "logs" / "hmi_snapshot.json"
    print("Stack health check")
    print(f"OpenPLC Modbus TCP 127.0.0.1:5020: {'reachable' if tcp_open('127.0.0.1', 5020) else 'not reachable'}")
    print(f"Streamlit HMI 127.0.0.1:8504: {'reachable' if tcp_open('127.0.0.1', 8504) else 'not reachable'}")
    print(f"Plant snapshot: {'present' if snapshot_path.exists() else 'missing'}")
    if snapshot_path.exists():
        snapshot = json.loads(snapshot_path.read_text(encoding="utf-8"))
        print(f"Architecture: {snapshot.get('architecture', 'unknown')}")
        print(f"PLC state: {snapshot.get('plc_state', snapshot.get('state', 'unknown'))}")
        print(f"Active fault: {snapshot.get('active_fault_code', 0)}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
