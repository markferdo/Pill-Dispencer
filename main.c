#include <stdio.h>
#include <string.h>
#include <sys/stat.h>

#include "pico/stdlib.h"
#include "hardware/pwm.h"
#include "hardware/gpio.h"
#include "pico/util/queue.h"
#include "eeprom.h"
#include "motor.h"
#include "time.h"
#include "hardware/i2c.h"

#define OPTO_FORK 28 //ADC_1
#define MOTOR_PIN_1 2
#define MOTOR_PIN_2 3
#define MOTOR_PIN_3 6
#define MOTOR_PIN_4 13
#define PIEZO_SENSOR 27
#define DELAY 3
#define SIZE 80

#define BUTTON_PIN2 7 // sw_2 button
#define BUTTON_PIN1 8 // sw_1 button
#define BUTTON_PIN0 9 // sw_0 button
#define LED_PIN0 22
#define LED_PIN1 21
#define LED_PIN2 20
#define ROTARY 12

#define I2C i2c0
#define I2C_SDA 16
#define I2C_SDL 17

#define EEPROM_ADDRESS 0x50
#define MAX_ADDRESS 0xFFFF
#define DISPENSE_STATE_ADDRESS 0x0000
#define COMPARTMENT_NO_ADDRESS 0X0002
#define COMPARTMENT_START_STOP_ADDRESS 0X0003
#define AVERAGE_STEPS_ADDRESS 0x0004
#define CALIBRATION_STATE_ADDRESS 0x0007

#define WRITE0 0xA5
#define WRITE1 0xBC
#define START 0x00
#define STOP 0x01
#define NODATA 0x02
#define CALIB_YES 0x00
#define CALIB_NO 0x01
#define CALIB_TEMP_ADD 0x02

#define FREQUENCY (100*1000)
#define ADDRESS_SIZE 2

volatile bool piezo_triggered = false;

void assign_pin_with_pull_ups(const uint pin) {
    gpio_init(pin);
    gpio_set_dir(pin, GPIO_IN);
    gpio_pull_up(pin);
}

void assign_LED(const uint led_pin) {
    gpio_init(led_pin);
    gpio_set_dir(led_pin, GPIO_OUT);
}

void assign_motor_pin(const uint pin) {
    gpio_init(pin);
    gpio_set_dir(pin, GPIO_OUT);
}

void led_blink(const u_int led_pin) { // implement time method to blink
    const uint32_t timeout = 200000;
    uint32_t start_time = time_us_32();
    bool done = true;

    gpio_put(led_pin,true);
    sleep_ms(200);
    /*
    while(done) { // time delay
        if (time_us_32() - start_time > timeout) {
            start_time = time_us_32();
            done = false;
        }
    }
    done = true;
    */
    gpio_put(led_pin,false);
    /*
    while(done) { // time delay
        if (time_us_32() - start_time > timeout) {
            start_time = time_us_32();
            done = false;
        }
    }*/
    sleep_ms(200);
}

void piezo_isr(uint gpio, uint32_t event_mask) {
    piezo_triggered = true;
}

int main() {
    timer_hw->dbgpause = 0;
    stdio_init_all();

    assign_pin_with_pull_ups(BUTTON_PIN0);
    assign_pin_with_pull_ups(BUTTON_PIN1);
    assign_pin_with_pull_ups(BUTTON_PIN2);

    assign_LED(LED_PIN0);
    assign_LED(LED_PIN1);
    assign_LED(LED_PIN2);

    assign_pin_with_pull_ups(OPTO_FORK);
    assign_motor_pin(MOTOR_PIN_1); // Assign motor pins
    assign_motor_pin(MOTOR_PIN_2);
    assign_motor_pin(MOTOR_PIN_3);
    assign_motor_pin(MOTOR_PIN_4);
    assign_pin_with_pull_ups(PIEZO_SENSOR);

    gpio_set_irq_enabled_with_callback(PIEZO_SENSOR,GPIO_IRQ_EDGE_RISE, true,&piezo_isr);

    i2c_init(I2C, FREQUENCY);
    gpio_set_function(I2C_SDA, GPIO_FUNC_I2C);
    gpio_set_function(I2C_SDL, GPIO_FUNC_I2C);
    gpio_pull_up(I2C_SDA);
    gpio_pull_up(I2C_SDL);

    bool button_state0 = false;
    bool button_state1 = false;
    uint16_t average_steps = 0;
    int state = 0;
    //printf("Program started\n");
    printf("\n");

    // checking state and not state
    dispense_state write_motor;
    dispense_state read_motor;

    eeprom_read_byte(DISPENSE_STATE_ADDRESS,&read_motor,2);

    if(dispense_state_is_valid(&read_motor)) {
        printf("Device is ready to use!\n");
    }else {
        set_dispense_state(&write_motor,WRITE0);
        save_dispense_state(DISPENSE_STATE_ADDRESS,&write_motor,sizeof(write_motor));
    }

    //Checking compartment no available or not in the memory. If not add with a temporary value
    uint8_t compartment_no;
    uint8_t initial_value = 0x00;
    eeprom_read_byte(COMPARTMENT_NO_ADDRESS,&compartment_no, sizeof(compartment_no)); // initially(when boot up) reading the compartment no
    printf("compartment no: %u\n",compartment_no);

    int compartment_no_check[8] ={0x00, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07};
    bool has_a_value = false;

    for(int i = 0; i<8; i++) {
        if(compartment_no_check[i]==compartment_no) {
            has_a_value = true;
            break;
        }
    }

    if(has_a_value) {
        //printf("we have a compartment no!\n");
    }else {
        eeprom_write_state(COMPARTMENT_NO_ADDRESS,&initial_value,sizeof(initial_value));
        eeprom_read_byte(COMPARTMENT_NO_ADDRESS, &compartment_no, sizeof(compartment_no));
        printf("Initialized the compartment no: 0x%02X\n", compartment_no);
    }


    // start stop checking
    uint8_t dispense_current_state;
    uint8_t start_command = START;
    uint8_t stop_command = STOP;
    uint8_t add_command = NODATA;

    eeprom_read_byte(COMPARTMENT_START_STOP_ADDRESS,&dispense_current_state,sizeof(dispense_current_state));
    printf("current state(start: 0x00 /stop: 0x01): 0x%02X\n", dispense_current_state);

    if(dispense_current_state==0x00) {
        printf("Power failure detected!\n");
    }else if(dispense_current_state==0x01) {
        printf("No Power failure detected!\n");
    }
    int compartment_state_check[2] ={0x00, 0x01};

    bool has_a_state = false;

    for(int i = 0; i<2; i++) {
        if(compartment_state_check[i] == dispense_current_state) {
            has_a_state = true;
            break;
        }
    }

    if(!has_a_state) {
        eeprom_write_state(COMPARTMENT_START_STOP_ADDRESS,&add_command,sizeof(add_command));
        eeprom_read_byte(COMPARTMENT_START_STOP_ADDRESS, &dispense_current_state, sizeof(dispense_current_state));
        printf("Initialized the dispense state: 0x%02X\n", dispense_current_state);
    }

    //calibration state
    uint8_t calibration_state;
    uint8_t calib_true = CALIB_YES;
    uint8_t calib_false = CALIB_NO;
    uint8_t calib_temp_add = CALIB_TEMP_ADD;

    eeprom_read_byte(CALIBRATION_STATE_ADDRESS,&calibration_state, sizeof(calibration_state));
    printf("Calibration state(0x00->calibration done / 0x00->Waiting for calibration): 0x%02X\n", calibration_state);

    int calibration_state_check[2] ={CALIB_YES, CALIB_NO};

    bool has_a_calib = false;

    for(int i = 0; i<2; i++) {
        if(calibration_state_check[i] == calibration_state) {
            has_a_calib = true;
            break;
        }
    }

    if(!has_a_calib) {
        eeprom_write_state(CALIBRATION_STATE_ADDRESS,&calib_temp_add,sizeof(calib_temp_add));
        eeprom_read_byte(CALIBRATION_STATE_ADDRESS, &calibration_state, sizeof(calibration_state));
        printf("Initialized the calibration temporary state: 0x%02X\n", calibration_state);
    }

    if(calibration_state == CALIB_YES && dispense_current_state==STOP) {
        eeprom_read_byte(AVERAGE_STEPS_ADDRESS,&average_steps,sizeof(average_steps));
        gpio_put(LED_PIN0, true);
        state = 4;
    }else if(calibration_state == CALIB_YES && dispense_current_state==START) {
        eeprom_read_byte(AVERAGE_STEPS_ADDRESS,&average_steps,sizeof(average_steps));
        state = 4;
    }else {
        state = 1;
    }

    bool reverse = false;
    while(true) {
        switch (state) {

            case 1: {
                bool current_button_state = gpio_get(BUTTON_PIN0);

                if (current_button_state != button_state0) {
                    button_state0 = current_button_state;
                    if (!button_state0) {
                        sleep_ms(50);
                        printf("Calib Button pressed!\n");
                        eeprom_read_byte(COMPARTMENT_START_STOP_ADDRESS,&dispense_current_state,sizeof(dispense_current_state));

                        average_steps = calibration(reverse);
                        compartment_alignment(reverse);

                        eeprom_write_state(CALIBRATION_STATE_ADDRESS, &calib_true, sizeof(calib_true));
                        eeprom_read_byte(CALIBRATION_STATE_ADDRESS, &calibration_state, sizeof(calibration_state));
                        //printf("Calibration state after calibration(0x00->calib true): 0x%02X\n", calibration_state);

                        eeprom_write_state(AVERAGE_STEPS_ADDRESS, &average_steps,sizeof(average_steps));
                        eeprom_read_byte(AVERAGE_STEPS_ADDRESS,&average_steps,sizeof(average_steps));
                        //printf("average steps after send: %u\n", average_steps);
                        gpio_put(LED_PIN0, true);
                        state = 2;
                    }
                }else {
                    led_blink(LED_PIN0);
                }
                break;
            }
            case 2: {
                bool current_dispense_button_state = gpio_get(BUTTON_PIN1);
                if (current_dispense_button_state != button_state1) {
                    button_state1 = current_dispense_button_state;
                    if (!button_state1) {
                        sleep_ms(50);
                        state = 3;
                    }
                }
                break;
            }
            case 3: {
                bool stop = false;

                // time to move 1 compartment in delay 1 is 553 ms, delay 2 is 1025
                const uint32_t timeout = 150000; // time need for pill to reach the sensor 84.5 ms
                const uint32_t timeout_30s = 5000000;

                uint32_t start_time1 = time_us_32();
                uint32_t start_time2 = time_us_32();

                while(!stop) {
                    int count = 0;
                    bool done = true;
                    bool done2 = true;

                    //send start command
                    eeprom_write_state(COMPARTMENT_START_STOP_ADDRESS,&start_command,sizeof(start_command));

                    run(1,average_steps,reverse);

                    // send stop command
                    eeprom_write_state(COMPARTMENT_START_STOP_ADDRESS,&stop_command,sizeof(stop_command));

                    while(done2) {
                        if(count == 0) {
                            start_time2 = time_us_32();
                        }

                        if (time_us_32() - start_time2 > timeout) {
                            for(int j=0; j<5; j++) {
                                led_blink(LED_PIN0);
                                sleep_ms(1000);
                            }

                            send_compartment_no(&compartment_no);
                            eeprom_write_state(COMPARTMENT_NO_ADDRESS,&compartment_no,sizeof(initial_value));
                            eeprom_read_byte(COMPARTMENT_NO_ADDRESS, &compartment_no, sizeof(compartment_no));
                            printf("Pill %u is not dispensed\n", compartment_no);
                            done2 = false;

                        }else if(piezo_triggered) {
                            send_compartment_no(&compartment_no);
                            eeprom_write_state(COMPARTMENT_NO_ADDRESS,&compartment_no,sizeof(compartment_no));
                            eeprom_read_byte(COMPARTMENT_NO_ADDRESS,&compartment_no,sizeof(compartment_no));
                            printf("Pill %u is dispensed\n", compartment_no);
                            piezo_triggered = false;
                            done2 = false;
                        }
                        count++;
                    }

                    if(compartment_no==7) {

                        printf("Dispense cycle completed! \n");
                        eeprom_write_state(COMPARTMENT_NO_ADDRESS,&initial_value,sizeof(initial_value));
                        eeprom_read_byte(COMPARTMENT_NO_ADDRESS, &compartment_no, sizeof(compartment_no));

                        eeprom_write_state(CALIBRATION_STATE_ADDRESS, &calib_false, sizeof(calib_false));
                        eeprom_read_byte(CALIBRATION_STATE_ADDRESS, &calibration_state, sizeof(calibration_state));

                        stop =true;
                        done = false;
                    }

                    while(done) { // time delay
                        if (time_us_32() - start_time1 > timeout_30s) {
                            start_time1 = time_us_32();
                            done = false;
                        }
                    }
                }
                state = 1;
                break;
            }
            case 4: {
                    if(dispense_current_state == start_command && calibration_state == CALIB_YES ) {

                        printf("Recalibrating\n");
                        reverse = true;
                        eeprom_read_byte(AVERAGE_STEPS_ADDRESS,&average_steps,sizeof(average_steps));
                        reverse_calibration(reverse);
                        compartment_alignment(reverse);
                        run(compartment_no,average_steps,false);
                        sleep_ms(1000);
                        reverse = false;
                        gpio_put(LED_PIN0, true);
                        
                        eeprom_write_state(COMPARTMENT_START_STOP_ADDRESS,&stop_command,sizeof(start_command));
                        eeprom_read_byte(COMPARTMENT_START_STOP_ADDRESS,&dispense_current_state,sizeof(dispense_current_state));
                        printf("dispense state: 0x%02X\n", dispense_current_state);
                        state = 3;
                        break;
                    }else if(dispense_current_state== stop_command) {
                        state = 3;
                        break;
                    }
                }
            }
        }
    return 0;
}