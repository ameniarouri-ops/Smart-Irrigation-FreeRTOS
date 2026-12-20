# Smart Irrigation System - STM32 NUCLEO-C031C6 (FreeRTOS, Wokwi)

Course project: "Gestion d'un systeme d'arrosage automatique intelligent".
Authors: AMENI AROURI

**Wokwi simulation (main deliverable): https://wokwi.com/projects/483892386908803073**

## What it does

A two-zone automatic irrigation system running six FreeRTOS tasks on a simulated NUCLEO-C031C6 (STM32duino FreeRTOS). Two simulated humidity sensors are read every 5 s. When a zone is below the threshold set by a potentiometer, a request goes through a queue to a valve task that opens that zone's valve LED for 10 s (configurable). An emergency button closes both valves at once and lights a red LED. All events are printed on the serial monitor.

## Repository content

| Path | Content |
|---|---|
| `wokwi-submission/sketch.ino` | Complete commented source code |
| `wokwi-submission/diagram.json` | Wokwi circuit |
| `wokwi-submission/libraries.txt` | Library used: STM32duino FreeRTOS |
| `docs/task_diagram.md`, `docs/task_diagram.png` | Task diagram (roles and interactions) |
| `docs/system_architecture.md` | System logic |
| `docs/synchronization.md` | Queues, semaphore and mutexes, with justification |
| `docs/hardware_mapping.md` | Components and pins |
| `docs/requirements_traceability.md` | Requirement to code mapping |
| `evidence/` | Optional supporting evidence (not required by the assignment) |

## How to run

1. Open the Wokwi link above and press the green Play button.
2. Open the serial monitor under the circuit. Move the three potentiometers (humidity zone 1, humidity zone 2, threshold) and press the red button to test.

## Hardware and pins

| Function | Wokwi part | STM32 pin |
|---|---|---|
| Soil moisture sensor 1 | pot1 | PA0 |
| Soil moisture sensor 2 | pot2 | PA1 |
| UART TX / RX | serial monitor | PA2 / PA3 |
| Threshold potentiometer | pot3 | PA4 |
| Zone 1 valve LED (green) | led1 | PA5 |
| Zone 2 valve LED (blue) | led2 | PA6 |
| Emergency button (active LOW) | btn1 | PA7 |
| Emergency LED (red) | led3 | PA8 |

## FreeRTOS design

| Task | Priority | Role |
|---|---|---|
| TaskEmergency | 4 | Waits on the binary semaphore, closes both valves, lights the red LED |
| TaskValve | 3 | Reads valveQueue, opens and closes valves (10 s default, one timer per zone) |
| TaskButton | 3 | Polls the button every 20 ms with debounce, gives the semaphore |
| TaskSensor | 2 | Reads both sensors every 5 s, sends a request when a zone is dry |
| TaskThreshold | 2 | Reads the potentiometer every 500 ms, updates the shared threshold |
| TaskLogger | 1 | Only task that writes to the UART |

| Mechanism | Object | Purpose |
|---|---|---|
| Queue | valveQueue | TaskSensor to TaskValve (irrigation requests) |
| Queue | logQueue | all tasks to TaskLogger |
| Binary semaphore | emergencySem | TaskButton to TaskEmergency |
| Mutex | thresholdMutex | shared humidity threshold |
| Mutex | historyMutex | humidity history buffer |
| Mutex | adcMutex | analogRead shared by two tasks |

Details: `docs/synchronization.md`.

## Simulation status

Wokwi project: https://wokwi.com/projects/483892386908803073

Simulation runs were attempted. Serial output was observed, but a complete set of controlled test results has not been collected. Emergency-stop behavior has not been fully verified end-to-end.
## Design decisions and limits

- The emergency stop is latched: the system stays in emergency until the simulation is restarted.
- The humidity history is written under its mutex but no task reads it in this version.
- Humidity and threshold are raw 12-bit ADC values (0 to 4095).
- The valve duration is a constant (`valveDurationMs`) changed in the source code.
- The threshold is read once in `setup()` before the tasks start, then updated every 500 ms.
- Only the Wokwi simulation was done. No physical board test and no STM32CubeIDE integration were performed.
