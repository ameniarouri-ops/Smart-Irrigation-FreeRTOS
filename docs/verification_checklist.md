# Verification checklist

This checklist separates source-code implementation from runtime verification. Record the Wokwi run date and attach a screenshot or serial log before marking a runtime case as verified.

| ID | Test | Procedure | Expected result | Status |
|---|---|---|---|---|
| T01 | Startup | Start Wokwi | Startup message appears; both valve LEDs and emergency LED are OFF | Not recorded |
| T02 | Dry zone 1 | Set zone 1 below threshold; keep zone 2 above it | Zone 1 request is logged and only valve LED 1 opens | Not recorded |
| T03 | Dry zone 2 | Set zone 2 below threshold; keep zone 1 above it | Zone 2 request is logged and only valve LED 2 opens | Not recorded |
| T04 | Two dry zones | Set both zones below threshold | Both zone LEDs open; their timers are managed independently | Not recorded |
| T05 | Valve timeout | Leave a zone dry after its valve opens | Its valve LED closes after the configured duration | Not recorded |
| T06 | Threshold update | Move threshold potentiometer | Threshold update is logged when the change exceeds the deadband | Not recorded |
| T07 | Emergency shutdown | Open both valves, then press the emergency button | Both valve LEDs turn OFF, red LED turns ON, pending requests are cleared | Not recorded |
| T08 | Latched emergency | Keep adjusting the potentiometers after emergency | Valve outputs remain OFF until simulation restart | Not recorded |
| T09 | Button bounce / hold | Press and hold the emergency button | The emergency state remains latched and no valve output reopens | Not recorded |

## Automated checks

The pytest suite checks that:
- The Wokwi circuit contains the expected board and component types.
- Key signal and output connections agree with the firmware pin map.
- All six documented tasks are both defined and created.
- The expected FreeRTOS queues, semaphore and mutexes exist in the source.
- The emergency code sets the latch, clears pending requests and commands both outputs OFF.

These are static repository checks. They do not compile the Arduino/FreeRTOS source, run Wokwi, measure timing jitter, or prove electrical behaviour.

## Remaining target validation

- Run every case above in Wokwi and retain evidence.
- Compile the Wokwi firmware using its configured STM32duino FreeRTOS library.
- Before a physical NUCLEO-C031C6 port, verify pin alternate functions, ADC configuration, scheduler memory use and board-specific FreeRTOS support.
- Do not describe the STM32CubeMX/HAL port as complete until it is integrated, compiled and tested.
