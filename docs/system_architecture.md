# System Architecture

## 1. Overview

Two-zone irrigation system on a simulated STM32 NUCLEO-C031C6, written with STM32duino FreeRTOS in a single file (`wokwi-submission/sketch.ino`). The file is organised in sections: pins and parameters, types, FreeRTOS objects, helper functions, one function per task, and `setup()`.

## 2. Hardware

Two potentiometers simulate the humidity sensors, a third sets the threshold, two LEDs simulate the valves, a push button is the emergency stop, a red LED shows the emergency state. See `hardware_mapping.md`.

## 3. System operation

1. In `setup()`, the threshold is read once from the potentiometer, then the FreeRTOS objects and six tasks are created and the scheduler starts.
2. TaskSensor reads both sensors every 5 s and compares each value with the threshold (read under thresholdMutex).
3. If a zone is below the threshold, TaskSensor sends an irrigation request to valveQueue.
4. TaskValve receives the request, lights that zone's LED and starts a timer for that zone. It closes the valve when `valveDurationMs` (10 s by default) has elapsed.
5. If a request arrives for a zone that is already open, it is ignored and logged. If the zone is still dry after closing, it is reopened at the next 5 s reading.
6. TaskThreshold reads the threshold potentiometer every 500 ms. A change smaller than 30 ADC counts is ignored to filter noise.
7. TaskButton polls the button every 20 ms and gives emergencySem after two consecutive LOW readings (about 40 ms).
8. TaskEmergency, the highest priority task, takes the semaphore, sets the emergency flag, switches both valves OFF, lights the red LED and empties valveQueue.
9. Every task sends its events to logQueue. TaskLogger prints them on the UART.

## 4. Tasks

| Task | Priority | Period / trigger |
|---|---|---|
| TaskEmergency | 4 | blocked on emergencySem |
| TaskValve | 3 | queue receive with 50 ms timeout |
| TaskButton | 3 | 20 ms |
| TaskSensor | 2 | 5 s (vTaskDelayUntil) |
| TaskThreshold | 2 | 500 ms |
| TaskLogger | 1 | blocked on logQueue |

## 5. Synchronization summary

See `synchronization.md` for the reasoning behind each mechanism.

- valveQueue: TaskSensor to TaskValve. logQueue: all tasks to TaskLogger.
- emergencySem (binary semaphore): TaskButton to TaskEmergency.
- thresholdMutex, historyMutex, adcMutex.

## 6. Safety behaviour

After the emergency task runs, both valve outputs are switched OFF, the red LED is switched ON, and pending irrigation requests are removed. The emergency flag prevents valve outputs from being reopened. The state is latched: it lasts until the simulation is restarted. The valve output function also tests the emergency flag inside a critical section, so no task can reopen a valve after the emergency started.

## 7. Verification status

Wokwi simulation runs were attempted and serial output was observed. A complete controlled test campaign and clean supporting evidence have not been collected. Emergency-stop behavior has not been fully verified end-to-end. Physical-board testing and STM32CubeIDE/CubeMX integration were not performed.

