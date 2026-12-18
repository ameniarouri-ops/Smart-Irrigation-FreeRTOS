# Smart Irrigation System — STM32 NUCLEO-C031C6

An intelligent two-zone irrigation project developed for an embedded systems / FreeRTOS assignment.

## Project links

- **Wokwi project:** https://wokwi.com/projects/483749306862914561
- **GitHub repository:** https://github.com/ameniarouri-ops/Smart-Irrigation-FreeRTOS

## Hardware

- STM32 NUCLEO-C031C6
- Two analog soil-moisture inputs (simulated with potentiometers)
- Two LEDs representing irrigation valves
- One emergency pushbutton
- One potentiometer for the moisture threshold
- Separate red emergency LED

## Current pin plan

| Signal | Pin |
|---|---|
| Soil sensor 1 | PA0 |
| Soil sensor 2 | PA1 |
| Threshold potentiometer | PA4 |
| Zone 1 valve LED | PA5 |
| Zone 2 valve LED | PA6 |
| Emergency button (active LOW) | PA7 |
| Emergency LED | PA8 |
| UART RX / TX (planned USART2) | PA2 / PA3 |

Pin alternate functions and ADC channel mappings must be confirmed in STM32CubeMX for the exact board configuration before hardware validation.

## FreeRTOS design

Planned tasks:
- `SensorTask`: reads the two soil sensors every 5 seconds and sends a `SensorData` structure to a queue.
- `ValveTask`: receives sensor data and controls the two valve LEDs; default maximum activation duration is 10 seconds.
- `EmergencyTask`: monitors the emergency button and signals the emergency event using a binary semaphore.
- `ThresholdTask`: periodically reads the threshold potentiometer and updates the shared threshold.

Synchronization objects:
- Sensor queue: transfers readings from `SensorTask` to `ValveTask`.
- Binary semaphore: signals emergency stop.
- Data mutex: protects the shared threshold and humidity history.
- ADC mutex: serializes access to ADC configuration and conversion.
- UART mutex: prevents concurrent log output from interleaving.

## Development status

- The Arduino-style Wokwi prototype has been exercised as a functional prototype.
- The FreeRTOS implementation is currently a source draft and has **not yet been compiled or validated on the STM32**.
- STM32CubeIDE / STM32CubeMX integration, peripheral configuration, compilation, and FreeRTOS runtime testing remain to be completed.
- UART pin routing, ADC channels, GPIO configuration, HAL definitions, and FreeRTOS startup must be verified in the generated STM32 project.

## Repository contents

Add the actual Wokwi project files to this repository (including `sketch.ino`, `diagram.json`, `smart_irrigation_design.cpp`, `project_notes.txt`, and `freertos_source.txt`). Do not treat a text draft as code compiled by the Wokwi Arduino simulation.

## Assignment deliverables

1. Commented source code.
2. Task interaction diagram.
3. Documentation of system logic and synchronization.
4. Functional Wokwi simulation and shared project link.
5. STM32 FreeRTOS build and test evidence (to be added after CubeIDE integration).
