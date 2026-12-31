# Smart Irrigation System — STM32 NUCLEO-C031C6 + FreeRTOS

[![repository checks](https://github.com/ameniarouri-ops/Smart-Irrigation-FreeRTOS/actions/workflows/repository-checks.yml/badge.svg)](https://github.com/ameniarouri-ops/Smart-Irrigation-FreeRTOS/actions/workflows/repository-checks.yml)

A two-zone automatic irrigation prototype developed for the FST course project *Gestion d'un système d'arrosage automatique intelligent*.

**Author:** Amani Arouri  
**Main deliverable:** STM32duino FreeRTOS implementation simulated in Wokwi  
**Wokwi simulation:** https://wokwi.com/projects/483892386908803073

## What it does

Two potentiometers simulate soil-moisture sensors. A third potentiometer sets the dry-soil threshold. When a zone's reading falls below the threshold, a FreeRTOS task sends an irrigation request through a queue. A dedicated task controls the two valve LEDs and closes each after its configured duration. A separate emergency-button task signals a high-priority shutdown task.

## FreeRTOS architecture

Six tasks are used:

| Task | Responsibility |
|---|---|
| `TaskSensor` | Reads both simulated moisture inputs every 5 seconds |
| `TaskValve` | Processes irrigation requests and controls valve timers |
| `TaskButton` | Polls and debounces the active-LOW emergency button |
| `TaskEmergency` | Latches emergency state, closes both outputs and clears pending requests |
| `TaskThreshold` | Reads the threshold potentiometer every 500 ms |
| `TaskLogger` | Sole UART writer; receives log events through a queue |

Synchronization uses two queues, one binary semaphore and three mutexes. The history buffer is currently written but not consumed by another task; this is documented as a future extension rather than a claimed feature.

## Repository structure

- `wokwi-submission/sketch.ino` — canonical six-task FreeRTOS implementation.
- `wokwi-submission/diagram.json` — Wokwi NUCLEO-C031C6 circuit and wiring.
- `wokwi-submission/libraries.txt` — required Wokwi library.
- `docs/` — architecture, synchronization, hardware mapping, requirements traceability and verification checklist.
- `tests/` — automated checks for source/circuit consistency.

The root-level `sketch.ino` is an earlier single-loop prototype. Use the `wokwi-submission/` version for the documented six-task FreeRTOS design.

## Run the simulation

1. Open the [Wokwi project](https://wokwi.com/projects/483892386908803073).
2. Start the simulation and open the serial monitor.
3. Adjust the two sensor potentiometers and the threshold potentiometer.
4. Press the red emergency button and confirm that both valve LEDs turn off and the red indicator turns on.

The emergency behaviour must be checked against the steps in [the verification checklist](docs/verification_checklist.md). A full controlled test campaign has not yet been recorded.

## Run repository checks

Requires Python 3.10+ and pytest:

```bash
python -m pip install pytest
pytest
```

These tests validate repository integrity and pin/task consistency. They do **not** compile the firmware or prove runtime behaviour in Wokwi.

## Pin mapping

| Function | Pin |
|---|---|
| Moisture input — zone 1 | PA0 |
| Moisture input — zone 2 | PA1 |
| UART | PA2 / PA3 |
| Threshold potentiometer | PA4 |
| Valve LED — zone 1 | PA5 |
| Valve LED — zone 2 | PA6 |
| Emergency button (active LOW) | PA7 |
| Emergency indicator LED | PA8 |

## Status and limitations

- [x] Six-task STM32duino FreeRTOS source and Wokwi circuit.
- [x] Queue-based irrigation requests and centralized logging.
- [x] Debounced emergency-button task and latched shutdown implementation.
- [x] Automated repository-integrity tests and CI workflow.
- [ ] Complete controlled Wokwi test evidence, including emergency-stop timing and repeated button presses.
- [ ] Physical NUCLEO-C031C6 validation.
- [ ] Separate STM32CubeMX/CubeIDE HAL port and compilation.

Only the Wokwi-oriented STM32duino implementation is included as the main deliverable. The project has not been validated on a physical board and does not claim a completed STM32CubeIDE/HAL integration. The emergency stop is a latched software action in this prototype, not a certified safety function.
