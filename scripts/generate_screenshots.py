from __future__ import annotations

import json
from pathlib import Path

import pandas as pd
from PIL import Image, ImageDraw, ImageFont


ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT / "assets" / "screenshots"
LOGS = ROOT / "logs"

BG = "#f8fafc"
PANEL = "#ffffff"
INK = "#111827"
MUTED = "#64748b"
GREEN = "#16a34a"
YELLOW = "#ca8a04"
RED = "#dc2626"
BLUE = "#2563eb"


def font(size: int, bold: bool = False):
    path = "C:/Windows/Fonts/segoeuib.ttf" if bold else "C:/Windows/Fonts/segoeui.ttf"
    try:
        return ImageFont.truetype(path, size)
    except OSError:
        return ImageFont.load_default()


def canvas(title: str, subtitle: str):
    img = Image.new("RGB", (1600, 1000), BG)
    draw = ImageDraw.Draw(img)
    draw.text((70, 50), title, fill=INK, font=font(44, True))
    draw.text((72, 108), subtitle, fill=MUTED, font=font(22))
    return img, draw


def panel(draw, box, title):
    draw.rounded_rectangle(box, radius=12, fill=PANEL, outline="#dbe3ef", width=2)
    draw.text((box[0] + 24, box[1] + 20), title, fill=INK, font=font(25, True))


def metric(draw, x, y, label, value, note=""):
    draw.text((x, y), label, fill=MUTED, font=font(18))
    draw.text((x, y + 28), str(value), fill=INK, font=font(34, True))
    if note:
        draw.text((x, y + 74), note, fill=MUTED, font=font(15))


def load_snapshot():
    return json.loads((LOGS / "hmi_snapshot.json").read_text(encoding="utf-8"))


def draw_overview():
    snap = load_snapshot()
    img, draw = canvas("Automation Cell Overview", "PLC-style C++ simulator with state machine, I/O, interlocks and metrics")
    panel(draw, (60, 155, 1540, 360), "Machine Summary")
    metric(draw, 100, 225, "Mode", snap["mode"])
    metric(draw, 380, 225, "State", snap["state"])
    metric(draw, 760, 225, "Current Part", snap["current_part"])
    metric(draw, 1120, 225, "Stack Light", snap["stack_light"])
    panel(draw, (60, 420, 1540, 900), "Cell Diagram")
    boxes = [
        ("INFEED", "Entry sensor", 120, 545, GREEN),
        ("CONVEYOR", "Motor/indexing", 420, 545, BLUE),
        ("STATION", "Part present", 720, 545, GREEN),
        ("PROCESS", "Clamp + actuator", 1020, 545, GREEN),
        ("OUTFEED", "Pass / reject", 1320, 545, YELLOW),
    ]
    for title, subtitle, x, y, color in boxes:
        draw.rounded_rectangle((x, y, x + 190, y + 120), radius=10, fill=color, outline=color)
        draw.text((x + 22, y + 28), title, fill="white", font=font(22, True))
        draw.text((x + 22, y + 68), subtitle, fill="white", font=font(14))
    for x in [315, 615, 915, 1215]:
        draw.line((x, 605, x + 80, 605), fill=INK, width=4)
        draw.polygon([(x + 80, 605), (x + 65, 595), (x + 65, 615)], fill=INK)
    img.save(OUT / "cell-overview.png")


def draw_normal_cycle():
    img, draw = canvas("Normal Cycle", "Nominal pass cycle sequence and machine log")
    panel(draw, (60, 155, 1540, 500), "Sequence")
    steps = ["WAIT", "INDEX", "CLAMP", "PROCESS", "INSPECT", "RELEASE"]
    for i, step in enumerate(steps):
        x = 110 + i * 235
        draw.rounded_rectangle((x, 260, x + 170, 335), radius=8, fill=BLUE)
        draw.text((x + 24, 282), step, fill="white", font=font(20, True))
        if i < len(steps) - 1:
            draw.line((x + 175, 298, x + 225, 298), fill=INK, width=3)
    panel(draw, (60, 550, 1540, 920), "Machine Log")
    log = pd.read_csv(LOGS / "machine_log.csv").tail(8)
    y = 620
    for _, row in log.iterrows():
        draw.text((100, y), f"{row.timestamp_s:>5.2f}", fill=MUTED, font=font(16))
        draw.text((210, y), row.level, fill=GREEN if row.level == "INFO" else RED, font=font(16, True))
        draw.text((330, y), row.state, fill=INK, font=font(16))
        draw.text((600, y), row.part_id if isinstance(row.part_id, str) else "-", fill=INK, font=font(16))
        draw.text((780, y), row.message, fill=INK, font=font(16))
        y += 34
    img.save(OUT / "normal-cycle.png")


def draw_faults():
    img, draw = canvas("Fault Diagnostics", "Latched faults, severity, state and recommended recovery")
    panel(draw, (60, 155, 1540, 900), "Alarm History")
    alarms = pd.read_csv(LOGS / "alarm_history.csv")
    headers = ["Time", "Code", "Message", "State", "Part", "Severity", "Recovery"]
    xs = [100, 210, 310, 610, 820, 990, 1160]
    for x, header in zip(xs, headers):
        draw.text((x, 230), header, fill=INK, font=font(17, True))
    y = 285
    for _, row in alarms.iterrows():
        values = [row.timestamp_s, row.code, row.message, row.state, row.part_id, row.severity, row.recommended_recovery]
        for x, value in zip(xs, values):
            draw.text((x, y), str(value)[:42], fill=RED if value == "FAULT" else INK, font=font(15))
        y += 58
    img.save(OUT / "fault-diagnostics.png")


def draw_manual():
    img, draw = canvas("Manual Mode", "Maintenance commands shown with safety interlock constraints")
    panel(draw, (60, 155, 760, 900), "Manual Commands")
    commands = [
        ("Jog Conveyor", "Blocked if E-stop, guard open or clamp closed"),
        ("Clamp Extend", "Requires station part and safety OK"),
        ("Clamp Retract", "Blocked while process command is active"),
        ("Process Pulse", "Requires part present and clamp closed"),
        ("Reject Pulse", "Requires rejected part and reject bin available"),
    ]
    y = 240
    for title, text in commands:
        draw.text((105, y), title, fill=INK, font=font(21, True))
        draw.text((105, y + 32), text, fill=MUTED, font=font(16))
        y += 105
    panel(draw, (820, 155, 1540, 900), "Safety Priority")
    priorities = [
        "Emergency stop forces immediate safe outputs",
        "Manual mode still honors interlocks",
        "Fault acknowledgement does not auto-resume",
        "Recovery clears station before production",
        "Sensor conflicts latch diagnostic faults",
    ]
    y = 245
    for item in priorities:
        draw.ellipse((870, y + 8, 890, y + 28), fill=GREEN)
        draw.text((910, y), item, fill=INK, font=font(20))
        y += 82
    img.save(OUT / "manual-mode.png")


def main():
    OUT.mkdir(parents=True, exist_ok=True)
    draw_overview()
    draw_normal_cycle()
    draw_faults()
    draw_manual()


if __name__ == "__main__":
    main()
