# Synchronization and Inter-Task Communication

This document describes the six-task STM32duino FreeRTOS implementation in `wokwi-submission/sketch.ino`.

## 1. Queues

### valveQueue (TaskSensor to TaskValve)
Carries an `IrrigationRequest_t` (zone, humidity, threshold). It is sent only when a zone is below the threshold. A queue decouples the two tasks: the sensor task never waits for a valve, and the valve task sleeps until a request arrives. The send has a timeout of 0, and a full queue is logged.

### logQueue (all tasks to TaskLogger)
Carries `LogMsg_t` event messages. TaskLogger is the only task that writes to the UART, so no UART mutex is needed and lines are never mixed. The send does not block, so a task is never delayed by logging; if the queue is full, the message is dropped.

## 2. Binary semaphore

### emergencySem (TaskButton to TaskEmergency)
TaskButton polls the active-LOW button every 20 ms and gives the semaphore after two consecutive LOW readings. TaskEmergency blocks on `xSemaphoreTake` with an infinite timeout and uses no CPU until the event occurs. It has the highest priority (4), so it runs immediately when the semaphore is given and preempts the other tasks. It then sets `emergencyActive`, switches both valves OFF, lights the red LED, empties valveQueue and logs the event. A binary semaphore fits because the event is a signal with no data.

## 3. Mutexes

### thresholdMutex
Protects `moistureThreshold`. TaskThreshold writes it, TaskSensor reads it. FreeRTOS mutexes use priority inheritance.

### historyMutex
Protects the circular history buffer `history[]` (16 samples). TaskSensor writes one sample per reading under this mutex. No task reads the buffer in this version, so the mutex is correct but protects a single writer for now. It is there so a future reader is safe.

### adcMutex
TaskSensor and TaskThreshold both call `analogRead`. The mutex makes sure only one conversion runs at a time.

### Critical section in setValve
The function that drives the valve pins checks `emergencyActive` and writes the pin inside `taskENTER_CRITICAL()`. This prevents a task from reopening a valve just after the emergency started.

## 4. Task priorities

| Task | Priority | Responsibility |
|---|---:|---|
| TaskEmergency | 4 | Emergency shutdown |
| TaskValve | 3 | Valve outputs and timers |
| TaskButton | 3 | Button polling |
| TaskSensor | 2 | Sensor reading every 5 s |
| TaskThreshold | 2 | Threshold reading every 500 ms |
| TaskLogger | 1 | UART output |

## 5. Timing

- The sensor period is kept exact with `vTaskDelayUntil`.
- The valve duration is `valveDurationMs`, 10000 ms by default, configurable by editing this constant. TaskValve checks every 50 ms, and each zone has its own timer.
- The button is a polling task. No interrupt service routine is used.

## 6. Design decisions and limits

- The emergency stop is latched: after the button is pressed, the system stays in emergency until the simulation is restarted.
- The humidity history is written under `historyMutex` but is not read by any task in this version.
- The threshold is read once in `setup()` before the tasks start, so the first sensor reading already uses the potentiometer value.
- A request for a zone that is already open is ignored and logged.
- Stack overflow checking is not enabled in the library.
- Only the Wokwi simulation was done. The separate STM32CubeMX/HAL draft is not part of this submission.