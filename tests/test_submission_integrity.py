import json
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
SOURCE = (ROOT / "wokwi-submission" / "sketch.ino").read_text(encoding="utf-8")
DIAGRAM = json.loads(
    (ROOT / "wokwi-submission" / "diagram.json").read_text(encoding="utf-8")
)


def test_wokwi_diagram_contains_expected_board_and_parts():
    part_types = [part["type"] for part in DIAGRAM["parts"]]
    assert "board-st-nucleo-c031c6" in part_types
    assert part_types.count("wokwi-potentiometer") >= 3
    assert part_types.count("wokwi-led") >= 3
    assert "wokwi-pushbutton" in part_types


def test_analog_and_output_pin_wiring_matches_firmware():
    connections = {tuple(connection[:2]) for connection in DIAGRAM["connections"]}
    expected = {
        ("pot1:SIG", "nucleo:PA0"),
        ("pot2:SIG", "nucleo:PA1"),
        ("pot3:SIG", "nucleo:PA4"),
        ("nucleo:PA5", "r1:1"),
        ("nucleo:PA6", "r2:1"),
        ("nucleo:PA8", "r3:1"),
        ("btn1:1.l", "nucleo:PA7"),
        ("btn1:2.l", "nucleo:GND"),
    }
    assert expected <= connections
    for pin in ("PA0", "PA1", "PA4", "PA5", "PA6", "PA7", "PA8"):
        assert pin in SOURCE


def test_six_documented_freertos_tasks_are_defined_and_started():
    tasks = (
        "TaskSensor", "TaskValve", "TaskButton",
        "TaskEmergency", "TaskThreshold", "TaskLogger",
    )
    for task in tasks:
        assert f"static void {task}(" in SOURCE
        assert f"createTask({task}," in SOURCE


def test_required_synchronization_primitives_are_present():
    for symbol in (
        "valveQueue", "logQueue", "emergencySem",
        "thresholdMutex", "historyMutex", "adcMutex",
    ):
        assert symbol in SOURCE
    assert "xSemaphoreCreateBinary()" in SOURCE
    assert "xSemaphoreCreateMutex()" in SOURCE
    assert "xQueueCreate(" in SOURCE


def test_emergency_path_is_latched_and_clears_pending_requests():
    assert "emergencyActive = true" in SOURCE
    assert "xQueueReset(valveQueue)" in SOURCE
    assert "setValve(z, false)" in SOURCE
    assert "digitalWrite(PIN_EMERG_LED, HIGH)" in SOURCE
    assert "INPUT_PULLUP" in SOURCE
