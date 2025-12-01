

#ifndef EERPOM_H
#define EERPOM_H

// call functions that you created in the eeprom.c
typedef struct dispense_state {
    uint8_t state;
    uint8_t not_state;
} dispense_state;

void set_dispense_state (dispense_state *ds, uint8_t value);
bool dispense_state_is_valid(dispense_state *ds);
void eeprom_write_state(uint16_t address, const void *data, size_t length );
void eeprom_read_byte(uint16_t address, const void *data, size_t length);
void save_dispense_state(uint16_t address, const void *data, size_t length);
void send_compartment_no(uint8_t *compartment_no);
bool load_dispense_state(uint16_t address, const void *data, dispense_state *ds);

#endif //EERPOM_H
