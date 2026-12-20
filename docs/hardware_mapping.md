# Hardware Mapping — Smart Irrigation System

## 1. Target Board

The project uses the STM32 NUCLEO-C031C6 board in the Wokwi simulation.

## 2. Components

- Two analog soil-moisture inputs representing two irrigation zones.
- One potentiometer to adjust the moisture threshold.
- Two LEDs representing the irrigation valves.
- One emergency pushbutton.
- One red LED indicating emergency-stop activation.
- UART serial output for system messages.

## 3. Pin Assignment

| Function | STM32 Pin | Purpose |
|---|---|---|
| Soil moisture sensor 1 | PA0 | Analog moisture input |
| Soil moisture sensor 2 | PA1 | Analog moisture input |
| UART TX | PA2 | Serial output |
| UART RX | PA3 | Serial input |
| Threshold potentiometer | PA4 | Adjustable threshold |
| Zone 1 valve LED | PA5 | Valve state indicator |
| Zone 2 valve LED | PA6 | Valve state indicator |
| Emergency pushbutton | PA7 | Emergency-stop input |
| Emergency indicator LED | PA8 | Emergency status |

## 4. Hardware Operation

The two moisture inputs represent separate garden zones. Their readings are compared with the adjustable threshold.

When a zone requires irrigation, its corresponding LED turns on. The LED turns off when the irrigation duration expires or an emergency stop is activated.

The emergency pushbutton requests an immediate shutdown of both irrigation outputs. The red LED indicates the emergency state.

The UART serial output displays sensor readings, threshold updates, valve events, and emergency messages.

## 5. Implementation Status

The pin assignments describe the Wokwi simulation design and its intended STM32 connections.

The Wokwi project is the main implementation submitted for this assignment. Physical-board testing and a separate STM32CubeMX/CubeIDE integration have not been completed and are not claimed as verified.

The Wokwi project provides the simulation environment and serial output for testing the system's irrigation logic. Runtime behavior should be considered verified only for the tests actually performed.

## 6. Wokwi wiring (component ids in diagram.json)

| Wokwi part | Role | Pin |
|---|---|---|
| pot1 | Humidity sensor zone 1 | PA0 |
| pot2 | Humidity sensor zone 2 | PA1 |
| pot3 | Threshold | PA4 |
| led1 (green) + 220 ohm | Valve zone 1 | PA5 |
| led2 (blue) + 220 ohm | Valve zone 2 | PA6 |
| btn1 (to GND, INPUT_PULLUP) | Emergency button, active LOW | PA7 |
| led3 (red) + 220 ohm | Emergency LED | PA8 |
| serial monitor | TX to PA3, RX to PA2 | PA2 / PA3 |

The potentiometers have no labels in Wokwi, so this table identifies them. Humidity and threshold are raw 12-bit ADC values (0 to 4095).

