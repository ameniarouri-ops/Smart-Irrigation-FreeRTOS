# Requirements Traceability

This document maps each requirement of the assignment "Gestion d'un systeme d'arrosage automatique intelligent" to the Wokwi implementation (`wokwi-submission/sketch.ino`, `diagram.json`, `libraries.txt`). It describes only the six-task STM32duino FreeRTOS project.

Status values: **Implemented** means the feature is present in the source code. Runtime behavior has not been fully verified through a complete controlled test campaign. Source implementation and runtime verification are reported separately.

## Hardware

| Requirement | Evidence | Status |
|---|---|---|
| NUCLEO-C031C6 board | `diagram.json` part `board-st-nucleo-c031c6` | Implemented |
| 2 simulated humidity sensors (analog) | pot1 on PA0, pot2 on PA1, read with `analogRead` | Implemented |
| 2 LEDs as valves (one per zone) | LED1 on PA5 (zone 1), LED2 on PA6 (zone 2) | Implemented |
| 1 push button as emergency stop | btn1 on PA7 to GND, `INPUT_PULLUP`, active LOW | Implemented |
| 1 potentiometer for the threshold | pot3 on PA4 | Implemented |
| Red emergency LED | LED3 on PA8 | Implemented |

## Functional requirements

| Requirement | Evidence in `sketch.ino` | Status |
|---|---|---|
| Task reads sensors every 5 s | `TaskSensor`, `vTaskDelayUntil` with 5000 ms | Implemented |
| Message sent to a queue when humidity is below the threshold | `TaskSensor` calls `xQueueSend` on `valveQueue` only when `moisture < threshold` | Implemented |
| Dedicated task reads the queue and drives the LEDs | `TaskValve` calls `xQueueReceive` on `valveQueue` and `setValve` | Implemented |
| Valve stays open for a configurable duration (default 10 s) | `valveDurationMs = 10000`, one timer per zone in `TaskValve` | Implemented (changed by editing the constant) |
| Button monitored by a task | `TaskButton` polls the button every 20 ms with a 2-sample debounce | Implemented |
| Binary semaphore for the emergency | `emergencySem` (`xSemaphoreCreateBinary`): given by `TaskButton`, taken by `TaskEmergency` | Implemented |
| Emergency closes all valves and lights the red LED | `TaskEmergency` sets `emergencyActive`, closes both valves, lights PA8, resets `valveQueue` | Implemented |
| Task reads the potentiometer periodically | `TaskThreshold`, every 500 ms | Implemented |
| Threshold is a shared resource protected by a mutex | `moistureThreshold` protected by `thresholdMutex` (read in `TaskSensor`, written in `TaskThreshold`) | Implemented |
| Humidity history protected by a mutex | `history[]` written by `TaskSensor` under `historyMutex` | Implemented (no task reads it in this version) |
| Events logged over UART | `TaskLogger` is the only task using `Serial`; events arrive through `logQueue` | Implemented |

## FreeRTOS usage

| Mechanism | Objects |
|---|---|
| Tasks (6) | `TaskSensor`, `TaskValve`, `TaskButton`, `TaskEmergency`, `TaskThreshold`, `TaskLogger` |
| Queues (2) | `valveQueue` (sensor to valve), `logQueue` (all tasks to logger) |
| Binary semaphore (1) | `emergencySem` |
| Mutexes (3) | `thresholdMutex`, `historyMutex`, `adcMutex` |

## Deliverables

| Deliverable | Location |
|---|---|
| Commented source code | `wokwi-submission/sketch.ino` |
| Task diagram | `docs/task_diagram.md` |
| Logic and synchronization documentation | `docs/system_architecture.md`, `docs/synchronization.md`, `docs/hardware_mapping.md` |
| Wokwi simulation link | `README.md`: https://wokwi.com/projects/483892386908803073 |

## Design decisions and limits

- The emergency stop is latched: the system stays in emergency until the simulation is restarted.
- The humidity history is written under `historyMutex` but is not read by any task in this version.
- Humidity and threshold are raw 12-bit ADC values (0 to 4095). A zone is dry when humidity is below the threshold.
- The project was simulated in Wokwi only. Physical-board testing and STM32CubeIDE/CubeMX integration were not performed and are not claimed.
