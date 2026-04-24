#ifndef DHT11_H_
#define DHT11_H_

#include "main.h"

typedef enum
{
    DHT11_PHASE_IDLE = 0U,
    DHT11_PHASE_WAIT_RESPONSE_LOW,
    DHT11_PHASE_WAIT_RESPONSE_HIGH,
    DHT11_PHASE_WAIT_FIRST_DATA_LOW,
    DHT11_PHASE_WAIT_BIT_HIGH,
    DHT11_PHASE_WAIT_BIT_LOW,
    DHT11_PHASE_COMPLETE,
    DHT11_PHASE_FAULT
} DHT11_PhaseTypeDef;

typedef enum
{
    DHT11_STATUS_OK = 0U,
    DHT11_STATUS_TIMEOUT,
    DHT11_STATUS_CHECKSUM_ERROR,
    DHT11_STATUS_BAD_ARGUMENT
} DHT11_StatusTypeDef;

typedef void (*DHT11_PinModeCallback)(void *context);

typedef struct
{
    GPIO_TypeDef *port;
    uint16_t pin;
    TIM_HandleTypeDef *htim;

    void *pin_mode_context;
    DHT11_PinModeCallback set_pin_output_mode;
    DHT11_PinModeCallback set_pin_input_irq_mode;

    volatile DHT11_PhaseTypeDef phase;
    volatile uint8_t frame[5];
    volatile uint8_t bit_index;
    volatile uint16_t pulse_start_us;
    volatile uint8_t frame_received;
    volatile uint8_t checksum_error;

    uint8_t temperature;
    uint8_t humidity;
} DHT11_HandleTypeDef;

void DHT11_Initialize(
    DHT11_HandleTypeDef *dht,
    GPIO_TypeDef *port,
    uint16_t pin,
    TIM_HandleTypeDef *htim,
    DHT11_PinModeCallback set_pin_output_mode,
    DHT11_PinModeCallback set_pin_input_irq_mode,
    void *pin_mode_context
);

DHT11_StatusTypeDef DHT11_ReadMeasurement(DHT11_HandleTypeDef *dht);
void DHT11_HandleInterrupt(DHT11_HandleTypeDef *dht, uint16_t GPIO_Pin);

#endif /* DHT11_H_ */
