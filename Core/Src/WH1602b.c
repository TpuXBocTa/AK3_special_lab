#include "WH1602b.h"
#include <stddef.h>

#ifndef GET_BIT
#define GET_BIT(number, bit) (((number) >> (bit)) & 0x01U)
#endif

static const struct disp_bus *DISPLAY_BUS = NULL;
static uint8_t DISPLAY_BUS_MODE = DISP_8_BIT_BUS_MODE;

static uint8_t is_pin_configured(const struct disp_pin *pin);
static uint8_t is_bus_valid(const struct disp_bus *display_bus, uint8_t bus_mode);
static void write_into_display_data_pins(uint8_t data);
static void send_enable_signal(void);
static void set_display_mode(uint8_t mode);
static void send_to_display(uint8_t data, uint8_t write_mode);
static void sleep_us(uint32_t us);
static void make_4_bit_bus_pre_initialization(void);
static void write_into_GPIOx_pin(uint8_t state, uint16_t gpio_pin, GPIO_TypeDef *gpio_port);

static uint8_t is_pin_configured(const struct disp_pin *pin)
{
    if (pin == NULL) {
        return 0U;
    }

    if (pin->gpio_port == NULL) {
        return 0U;
    }

    if (pin->gpio_pin == 0U) {
        return 0U;
    }

    return 1U;
}

static uint8_t is_bus_valid(const struct disp_bus *display_bus, uint8_t bus_mode)
{
    if (display_bus == NULL) {
        return 0U;
    }

    if (!is_pin_configured(&display_bus->rs)  ||
        !is_pin_configured(&display_bus->rw)  ||
        !is_pin_configured(&display_bus->ena) ||
        !is_pin_configured(&display_bus->db4) ||
        !is_pin_configured(&display_bus->db5) ||
        !is_pin_configured(&display_bus->db6) ||
        !is_pin_configured(&display_bus->db7)) {
        return 0U;
    }

    if (bus_mode == DISP_8_BIT_BUS_MODE) {
        if (!is_pin_configured(&display_bus->db0) ||
            !is_pin_configured(&display_bus->db1) ||
            !is_pin_configured(&display_bus->db2) ||
            !is_pin_configured(&display_bus->db3)) {
            return 0U;
        }
    }

    return 1U;
}

void initialize_display(
    const struct disp_bus *display_bus,
    uint8_t bus_mode,
    uint8_t line_mode,
    uint8_t font_type,
    uint8_t display_state,
    uint8_t cursor_state,
    uint8_t cursor_blink_state,
    uint8_t direction,
    uint8_t shift_display
)
{
    if (!is_bus_valid(display_bus, bus_mode)) {
        return;
    }

    DISPLAY_BUS = display_bus;
    DISPLAY_BUS_MODE = bus_mode;

    write_into_GPIOx_pin(0U, DISPLAY_BUS->rs.gpio_pin, DISPLAY_BUS->rs.gpio_port);
    write_into_GPIOx_pin(0U, DISPLAY_BUS->rw.gpio_pin, DISPLAY_BUS->rw.gpio_port);
    write_into_GPIOx_pin(0U, DISPLAY_BUS->ena.gpio_pin, DISPLAY_BUS->ena.gpio_port);

    sleep_us(20000U);

    if (DISPLAY_BUS_MODE == DISP_4_BIT_BUS_MODE) {
        make_4_bit_bus_pre_initialization();
    }

    configure_function_set(bus_mode, line_mode, font_type);
    sleep_us(100U);

    set_display_and_cursor_state(display_state, cursor_state, cursor_blink_state);
    sleep_us(100U);

    clear_display();
    sleep_us(2000U);

    set_entry_mode(direction, shift_display);
    sleep_us(100U);
}

void clear_display(void)
{
    if (DISPLAY_BUS == NULL) {
        return;
    }

    send_to_display(0x01U, DISP_WRITE_COMMAND_MODE);
    sleep_us(2000U);
}

void return_home(void)
{
    if (DISPLAY_BUS == NULL) {
        return;
    }

    send_to_display(0x02U, DISP_WRITE_COMMAND_MODE);
    sleep_us(2000U);
}

void send_string_to_display(const char *string)
{
    if ((DISPLAY_BUS == NULL) || (string == NULL)) {
        return;
    }

    while (*string != '\0') {
        send_to_display((uint8_t)(*string), DISP_WRITE_DATA_MODE);
        string++;
    }
}

void send_character_to_display(char character)
{
    if (DISPLAY_BUS == NULL) {
        return;
    }

    send_to_display((uint8_t)character, DISP_WRITE_DATA_MODE);
}

void set_entry_mode(uint8_t direction, uint8_t shift_display)
{
    uint8_t command;

    if (DISPLAY_BUS == NULL) {
        return;
    }

    command = (uint8_t)(0x04U |
                        ((direction & 0x01U) << 1) |
                        (shift_display & 0x01U));

    send_to_display(command, DISP_WRITE_COMMAND_MODE);
}

void set_display_and_cursor_state(
    uint8_t display_state,
    uint8_t cursor_state,
    uint8_t cursor_blink_state
)
{
    uint8_t command;

    if (DISPLAY_BUS == NULL) {
        return;
    }

    command = (uint8_t)(
        0x08U |
        ((display_state & 0x01U) << 2) |
        ((cursor_state & 0x01U) << 1) |
        (cursor_blink_state & 0x01U)
    );

    send_to_display(command, DISP_WRITE_COMMAND_MODE);
}

void shift_cursor_or_display(uint8_t shift_type, uint8_t direction, uint8_t how_many_times)
{
    uint8_t command;

    if (DISPLAY_BUS == NULL) {
        return;
    }

    command = (uint8_t)(0x10U |
                        ((shift_type & 0x01U) << 3) |
                        ((direction & 0x01U) << 2));

    for (uint8_t i = 0U; i < how_many_times; i++) {
        send_to_display(command, DISP_WRITE_COMMAND_MODE);
        sleep_us(16000U);
    }
}

void configure_function_set(uint8_t bus_mode, uint8_t line_mode, uint8_t font_type)
{
    uint8_t command;

    if (DISPLAY_BUS == NULL) {
        return;
    }

    DISPLAY_BUS_MODE = bus_mode;

    command = (uint8_t)(
        0x20U |
        ((bus_mode & 0x01U) << 4) |
        ((line_mode & 0x01U) << 3) |
        ((font_type & 0x01U) << 2)
    );

    send_to_display(command, DISP_WRITE_COMMAND_MODE);
}

void set_CGRAM_address(uint8_t addr)
{
    uint8_t command;

    if (DISPLAY_BUS == NULL) {
        return;
    }

    command = (uint8_t)(0x40U | (addr & 0x3FU));
    send_to_display(command, DISP_WRITE_COMMAND_MODE);
}

void set_DDRAM_address(uint8_t addr)
{
    uint8_t command;

    if (DISPLAY_BUS == NULL) {
        return;
    }

    command = (uint8_t)(0x80U | (addr & 0x7FU));
    send_to_display(command, DISP_WRITE_COMMAND_MODE);
}

static void make_4_bit_bus_pre_initialization(void)
{
    write_into_display_data_pins(0x03U);
    send_enable_signal();
    sleep_us(5000U);

    write_into_display_data_pins(0x03U);
    send_enable_signal();
    sleep_us(200U);

    write_into_display_data_pins(0x03U);
    send_enable_signal();
    sleep_us(200U);

    write_into_display_data_pins(0x02U);
    send_enable_signal();
    sleep_us(200U);
}

static void write_into_display_data_pins(uint8_t data)
{
    const struct disp_pin data_pins[8] = {
        DISPLAY_BUS->db0,
        DISPLAY_BUS->db1,
        DISPLAY_BUS->db2,
        DISPLAY_BUS->db3,
        DISPLAY_BUS->db4,
        DISPLAY_BUS->db5,
        DISPLAY_BUS->db6,
        DISPLAY_BUS->db7
    };

    uint8_t first_pin = (DISPLAY_BUS_MODE == DISP_4_BIT_BUS_MODE) ? 4U : 0U;

    for (int pin_num = 7; pin_num >= (int)first_pin; pin_num--) {
        write_into_GPIOx_pin(
            GET_BIT(data, (uint8_t)(pin_num - first_pin)),
            data_pins[pin_num].gpio_pin,
            data_pins[pin_num].gpio_port
        );
    }
}

static void send_enable_signal(void)
{
    write_into_GPIOx_pin(1U, DISPLAY_BUS->ena.gpio_pin, DISPLAY_BUS->ena.gpio_port);
    sleep_us(1U);

    write_into_GPIOx_pin(0U, DISPLAY_BUS->ena.gpio_pin, DISPLAY_BUS->ena.gpio_port);
    sleep_us(50U);
}

static void set_display_mode(uint8_t mode)
{
    write_into_GPIOx_pin(
        GET_BIT(mode, 1U),
        DISPLAY_BUS->rs.gpio_pin,
        DISPLAY_BUS->rs.gpio_port
    );

    write_into_GPIOx_pin(
        GET_BIT(mode, 0U),
        DISPLAY_BUS->rw.gpio_pin,
        DISPLAY_BUS->rw.gpio_port
    );
}

static void send_to_display(uint8_t data, uint8_t write_mode)
{
    if (DISPLAY_BUS == NULL) {
        return;
    }

    set_display_mode(write_mode);

    if (DISPLAY_BUS_MODE == DISP_4_BIT_BUS_MODE) {
        write_into_display_data_pins(GET_4_HIGHEST_BITS_OF_8_BIT_NUM(data));
        send_enable_signal();

        write_into_display_data_pins(GET_4_LOWEST_BITS_OF_8_BIT_NUM(data));
        send_enable_signal();
    } else {
        write_into_display_data_pins(data);
        send_enable_signal();
    }

    sleep_us(50U);
}

static void sleep_us(uint32_t us)
{
    volatile uint32_t count;

    while (us--) {
        count = 8U;
        while (count--) {
            __NOP();
        }
    }
}

static void write_into_GPIOx_pin(uint8_t state, uint16_t gpio_pin, GPIO_TypeDef *gpio_port)
{
    HAL_GPIO_WritePin(
        gpio_port,
        gpio_pin,
        state ? GPIO_PIN_SET : GPIO_PIN_RESET
    );
}
