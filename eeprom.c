#include <stdio.h>
#include <string.h>
#include <ctype.h>
#include "pico/stdlib.h"
#include "pico/binary_info.h"
#include "hardware/i2c.h"

#define BUTTON_PIN2 7 // sw_2 button
#define BUTTON_PIN1 8 // sw_1 button
#define BUTTON_PIN0 9 // sw_0 button
#define LED_PIN0 22 // D1
#define LED_PIN1 21 // D2
#define LED_PIN2 20 // D3

#define I2C i2c0
#define I2C_SDA 16
#define I2C_SDL 17
#define EEPROM_ADDRESS 0x50
#define MAX_ADDRESS 0xFFFF
#define DISPENSE_STATE_ADDRESS 0x0000
#define COMPARTMENT_ADDRESS 0X0001
#define WRITE0 0xA5
#define WRITE1 0xBC
#define FREQUENCY (100*1000)
#define COMPARTMENT_NO 0x00
#define ADDRESS_SIZE 2

typedef struct dispense_state {
    uint8_t state;
    uint8_t not_state;
} dispense_state;

void set_dispense_state (dispense_state *ds, uint8_t value) {
    ds ->state = value;
    ds ->not_state = ~value;
}

bool dispense_state_is_valid(dispense_state *ds) {
    return ds->state == (uint8_t)(~ds->not_state);
}

void eeprom_write_state(uint16_t address, const void *data, size_t length ) {
    uint8_t buffer[ADDRESS_SIZE + length];

    buffer[0] = (address >> 8) & 0xFF;
    buffer[1] = address & 0xFF;

    memcpy(&buffer[2], data, ADDRESS_SIZE);

    i2c_write_blocking(I2C,EEPROM_ADDRESS, buffer, sizeof(buffer),false);
    sleep_ms(50);
}

void eeprom_read_byte(uint16_t address, const void *data, size_t length) {
    uint8_t addr_buffer[ADDRESS_SIZE];

    addr_buffer[0] = (address >> 8) & 0xFF;
    addr_buffer[1] = address & 0xFF;

    i2c_write_blocking(I2C, EEPROM_ADDRESS, addr_buffer, 2, true);

    i2c_read_blocking(I2C, EEPROM_ADDRESS, (uint8_t *)data, length, false);
}

void save_dispense_state(uint16_t address, const void *data, size_t length) {
    eeprom_write_state(address, data, length);
}

void send_compartment_no(uint8_t *compartment_no) {
    if(*compartment_no >= 0x00 && *compartment_no <0x07) {
        (*compartment_no)++;
    }else {
        *compartment_no = 0x00;
    }
}