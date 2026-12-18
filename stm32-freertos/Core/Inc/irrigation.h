#ifndef IRRIGATION_H
#define IRRIGATION_H

#include "main.h"
#include "FreeRTOS.h"
#include "task.h"
#include "queue.h"
#include "semphr.h"
#include <stdint.h>

/* Hardware labels to configure later in STM32CubeMX */
#if !defined(VALVE1_Pin) || !defined(VALVE2_Pin) || \
    !defined(EMERGENCY_LED_Pin) || !defined(EMERGENCY_BTN_Pin)
#error "Configure VALVE1, VALVE2, EMERGENCY_LED and EMERGENCY_BTN GPIO labels in CubeMX"
#endif

/* System configuration */
#define NUM_ZONES                       2U
#define SENSOR_PERIOD_MS                5000U
#define IRRIGATION_DEFAULT_DURATION_MS  10000U
#define THRESHOLD_PERIOD_MS             500U
#define THRESHOLD_DEADBAND              40U
#define THRESHOLD_DEFAULT               2048U
#define STARTUP_SETTLE_MS               200U
#define VALVE_POLL_MS                   50U
#define EMERGENCY_DEBOUNCE_MS           50U

/* History and communication */
#define HISTORY_LENGTH                  16U
#define VALVE_QUEUE_LENGTH              4U
#define LOG_QUEUE_LENGTH                12U
#define LOG_LINE_MAX                    96U

/* Timeouts */
#define UART_TX_TIMEOUT_MS              100U
#define ADC_POLL_TIMEOUT_MS             10U
#define ADC_MUTEX_TIMEOUT_MS            100U
#define LOCK_TIMEOUT_MS                 50U

/* ADC scan order */
#define ADC_CHANNEL_COUNT               3U
#define ADC_IDX_SENSOR1                 0U
#define ADC_IDX_SENSOR2                 1U
#define ADC_IDX_POT                     2U

/* Task priorities */
#define PRIO_EMERGENCY  (tskIDLE_PRIORITY + 4U)
#define PRIO_VALVE      (tskIDLE_PRIORITY + 3U)
#define PRIO_SENSOR     (tskIDLE_PRIORITY + 2U)
#define PRIO_THRESHOLD  (tskIDLE_PRIORITY + 2U)
#define PRIO_LOGGER     (tskIDLE_PRIORITY + 1U)

/* Initial stack estimates, in FreeRTOS words */
#define STACK_EMERGENCY_WORDS  128U
#define STACK_VALVE_WORDS      160U
#define STACK_SENSOR_WORDS     192U
#define STACK_THRESHOLD_WORDS  160U
#define STACK_LOGGER_WORDS     256U

/* Sensor-to-valve queue message */
typedef struct
{
    uint8_t zone;
    uint16_t moisture;
    uint16_t threshold;
    uint32_t duration_ms;
} IrrigationRequest_t;

/* Moisture history record */
typedef struct
{
    uint32_t tick_ms;
    uint16_t moisture[NUM_ZONES];
} MoistureSample_t;

/* UART log event types */
typedef enum
{
    LOG_BOOT = 0,
    LOG_SENSOR,
    LOG_HISTORY,
    LOG_VALVE_OPEN,
    LOG_VALVE_CLOSED_TIMEOUT,
    LOG_VALVE_CLOSED_EMERGENCY,
    LOG_REQUEST_IGNORED,
    LOG_EMERGENCY,
    LOG_THRESHOLD,
    LOG_QUEUE_FULL,
    LOG_ADC_ERROR
} LogEvent_t;

/* Message sent to LoggerTask */
typedef struct
{
    uint32_t tick_ms;
    int32_t a;
    int32_t b;
    int32_t c;
    LogEvent_t event;
} LogMsg_t;

/* Public functions */
BaseType_t Irrigation_Init(ADC_HandleTypeDef *hadc,
                           UART_HandleTypeDef *huart);

void Irrigation_EmergencyButtonISR(void);
uint8_t Irrigation_IsEmergencyActive(void);
void Irrigation_EnterSafeState(void);

#endif /* IRRIGATION_H */
