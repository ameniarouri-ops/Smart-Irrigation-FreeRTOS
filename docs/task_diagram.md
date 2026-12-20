# Task Diagram

![Task diagram](task_diagram.png)

The diagram shows the six tasks of `sketch.ino`, the two queues, the binary semaphore, the three mutexes and the hardware.

## Roles and interactions

| Task | Priority | Reads from | Writes to |
|---|---|---|---|
| TaskSensor | 2 | pot1 (PA0), pot2 (PA1), thresholdMutex, adcMutex | valveQueue, logQueue, history under historyMutex |
| TaskThreshold | 2 | pot3 (PA4), adcMutex | moistureThreshold under thresholdMutex, logQueue |
| TaskValve | 3 | valveQueue | valve LEDs (PA5, PA6), logQueue |
| TaskButton | 3 | button (PA7) | emergencySem (give) |
| TaskEmergency | 4 | emergencySem (take) | valve LEDs OFF, red LED (PA8), empties valveQueue, logQueue |
| TaskLogger | 1 | logQueue | UART (PA2/PA3) |

- Sensor to valve: valveQueue carries a request only when a zone is dry.
- Emergency: TaskButton gives the binary semaphore and TaskEmergency takes it.
- Threshold: written by TaskThreshold and read by TaskSensor, both under thresholdMutex.
- History: written by TaskSensor under historyMutex. No task reads it in this version.
- Logging: all tasks send to logQueue, and only TaskLogger uses the UART.