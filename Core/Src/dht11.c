#include "DHT11.h"

static inline GPIO_PinState DHT11_GetPinStateFast(const DHT11_HandleTypeDef *dht);
static inline uint16_t DHT11_GetTimerUs(const DHT11_HandleTypeDef *dht);
static inline uint16_t DHT11_CalculateElapsedUs(uint16_t start, uint16_t end);
static void DHT11_ResetReception(DHT11_HandleTypeDef *dht);

static inline GPIO_PinState DHT11_GetPinStateFast(const DHT11_HandleTypeDef *dht)
{
    return ((dht->port->IDR & dht->pin) != 0U) ? GPIO_PIN_SET : GPIO_PIN_RESET;
}

static inline uint16_t DHT11_GetTimerUs(const DHT11_HandleTypeDef *dht)
{
    return (uint16_t)__HAL_TIM_GET_COUNTER(dht->htim);
}

static inline uint16_t DHT11_CalculateElapsedUs(uint16_t start, uint16_t end)
{
    return (uint16_t)(end - start);
}

static void DHT11_ResetReception(DHT11_HandleTypeDef *dht)
{
    dht->phase = DHT11_PHASE_WAIT_RESPONSE_LOW;
    dht->bit_index = 0U;
    dht->pulse_start_us = 0U;
    dht->frame_received = 0U;
    dht->checksum_error = 0U;

    for (uint8_t i = 0U; i < 5U; i++) {
        dht->frame[i] = 0U;
    }

    dht->temperature = 0U;
    dht->humidity = 0U;
}

void DHT11_Initialize(
    DHT11_HandleTypeDef *dht,
    GPIO_TypeDef *port,
    uint16_t pin,
    TIM_HandleTypeDef *htim,
    DHT11_PinModeCallback set_pin_output_mode,
    DHT11_PinModeCallback set_pin_input_irq_mode,
    void *pin_mode_context
)
{
    if ((dht == NULL) ||
        (port == NULL) ||
        (htim == NULL) ||
        (set_pin_output_mode == NULL) ||
        (set_pin_input_irq_mode == NULL)) {
        return;
    }

    dht->port = port;
    dht->pin = pin;
    dht->htim = htim;

    dht->pin_mode_context = pin_mode_context;
    dht->set_pin_output_mode = set_pin_output_mode;
    dht->set_pin_input_irq_mode = set_pin_input_irq_mode;

    dht->phase = DHT11_PHASE_IDLE;
    dht->bit_index = 0U;
    dht->pulse_start_us = 0U;
    dht->frame_received = 0U;
    dht->checksum_error = 0U;
    dht->temperature = 0U;
    dht->humidity = 0U;

    for (uint8_t i = 0U; i < 5U; i++) {
        dht->frame[i] = 0U;
    }

    HAL_TIM_Base_Start(dht->htim);
}

void DHT11_HandleInterrupt(DHT11_HandleTypeDef *dht, uint16_t GPIO_Pin)
{
    uint16_t now_us;
    uint16_t high_pulse_width;
    GPIO_PinState current_level;
    uint8_t byte_index;
    uint8_t bit_position;
    uint8_t checksum;

    if ((dht == NULL) || (GPIO_Pin != dht->pin)) {
        return;
    }

    if ((dht->phase == DHT11_PHASE_IDLE) ||
        (dht->phase == DHT11_PHASE_COMPLETE) ||
        (dht->phase == DHT11_PHASE_FAULT)) {
        return;
    }

    now_us = DHT11_GetTimerUs(dht);
    current_level = DHT11_GetPinStateFast(dht);

    switch (dht->phase) {

    case DHT11_PHASE_WAIT_RESPONSE_LOW:
        if (current_level == GPIO_PIN_RESET) {
            dht->phase = DHT11_PHASE_WAIT_RESPONSE_HIGH;
        }
        break;

    case DHT11_PHASE_WAIT_RESPONSE_HIGH:
        if (current_level == GPIO_PIN_SET) {
            dht->phase = DHT11_PHASE_WAIT_FIRST_DATA_LOW;
        }
        break;

    case DHT11_PHASE_WAIT_FIRST_DATA_LOW:
        if (current_level == GPIO_PIN_RESET) {
            dht->phase = DHT11_PHASE_WAIT_BIT_HIGH;
        }
        break;

    case DHT11_PHASE_WAIT_BIT_HIGH:
        if (current_level == GPIO_PIN_SET) {
            dht->pulse_start_us = now_us;
            dht->phase = DHT11_PHASE_WAIT_BIT_LOW;
        }
        break;

    case DHT11_PHASE_WAIT_BIT_LOW:
        if (current_level == GPIO_PIN_RESET) {
            high_pulse_width = DHT11_CalculateElapsedUs(dht->pulse_start_us, now_us);

            byte_index = (uint8_t)(dht->bit_index / 8U);
            bit_position = (uint8_t)(7U - (dht->bit_index % 8U));

            if (high_pulse_width > 45U) {
                dht->frame[byte_index] |= (uint8_t)(1U << bit_position);
            }

            dht->bit_index++;

            if (dht->bit_index >= 40U) {
                checksum = (uint8_t)(dht->frame[0] +
                                     dht->frame[1] +
                                     dht->frame[2] +
                                     dht->frame[3]);

                if (checksum == dht->frame[4]) {
                    dht->humidity = dht->frame[0];
                    dht->temperature = dht->frame[2];
                    dht->frame_received = 1U;
                    dht->phase = DHT11_PHASE_COMPLETE;
                } else {
                    dht->checksum_error = 1U;
                    dht->phase = DHT11_PHASE_FAULT;
                }
            } else {
                dht->phase = DHT11_PHASE_WAIT_BIT_HIGH;
            }
        }
        break;

    default:
        break;
    }
}

DHT11_StatusTypeDef DHT11_ReadMeasurement(DHT11_HandleTypeDef *dht)
{
    uint32_t start_tick;
    const uint32_t timeout_ms = 10U;

    if (dht == NULL) {
        return DHT11_STATUS_BAD_ARGUMENT;
    }

    if ((dht->set_pin_output_mode == NULL) ||
        (dht->set_pin_input_irq_mode == NULL) ||
        (dht->htim == NULL) ||
        (dht->port == NULL)) {
        return DHT11_STATUS_BAD_ARGUMENT;
    }

    DHT11_ResetReception(dht);

    __HAL_GPIO_EXTI_CLEAR_IT(dht->pin);

    dht->set_pin_output_mode(dht->pin_mode_context);
    HAL_GPIO_WritePin(dht->port, dht->pin, GPIO_PIN_RESET);
    HAL_Delay(18U);

    HAL_GPIO_WritePin(dht->port, dht->pin, GPIO_PIN_SET);

    dht->set_pin_input_irq_mode(dht->pin_mode_context);
    __HAL_GPIO_EXTI_CLEAR_IT(dht->pin);

    start_tick = HAL_GetTick();

    while ((dht->frame_received == 0U) &&
           (dht->checksum_error == 0U) &&
           ((HAL_GetTick() - start_tick) < timeout_ms)) {
    }

    dht->phase = DHT11_PHASE_IDLE;

    if (dht->frame_received != 0U) {
        return DHT11_STATUS_OK;
    }

    if (dht->checksum_error != 0U) {
        return DHT11_STATUS_CHECKSUM_ERROR;
    }

    return DHT11_STATUS_TIMEOUT;
}
