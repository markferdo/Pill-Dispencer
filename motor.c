#include <stdio.h>
#include <string.h>
#include "pico/stdlib.h"
#include "hardware/pwm.h"
#include "hardware/gpio.h"
#include "pico/util/queue.h"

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

void set_motor_pins(bool reverse) {
    const int half_step_sequence[8][4] = {
        {1, 0, 0, 0},
        {1, 1, 0, 0},
        {0, 1, 0, 0},
        {0, 1, 1, 0},
        {0, 0, 1, 0},
        {0, 0, 1, 1},
        {0, 0, 0, 1},
        {1, 0, 0, 1}
    };

    static int step_index = 0;

    if (reverse) {
        step_index = (step_index - 1 + 8) % 8;
    } else {
        step_index = (step_index + 1) % 8;
    }

    gpio_put(MOTOR_PIN_1, half_step_sequence[step_index][0]);
    gpio_put(MOTOR_PIN_2, half_step_sequence[step_index][1]);
    gpio_put(MOTOR_PIN_3, half_step_sequence[step_index][2]);
    gpio_put(MOTOR_PIN_4, half_step_sequence[step_index][3]);

    sleep_ms(DELAY);// Controlling the speed of the motor
}

void reverse_calibration(bool reverse) {
    bool calibration_completed = false;

    while(!calibration_completed) {
        set_motor_pins(reverse);
        bool current_state = gpio_get(OPTO_FORK);
        if(!current_state) {
            calibration_completed = true;
            printf("Recalibration completed\n");
        }
    }
}


int calibration(bool reverse) {
    int no_of_steps = 0;
    int total_steps = 0;
    int count = 0;
    bool sensor_trigger = false;
    bool prev_state = true;
    bool calibration_completed = false;
    int average_steps = 0;

    while(!calibration_completed) {
        set_motor_pins(reverse);
        bool current_state = gpio_get(OPTO_FORK);

        if(!current_state && prev_state) {
            count++;
            sensor_trigger = true;

            if(count==1) {
                //printf("Sensor triggered!\n");
            }else if(count>1){
                total_steps += no_of_steps;
            }
            no_of_steps = 0;

            if(count ==2) {
                printf("Calibration completed\n");
                average_steps = total_steps / (count-1);
                //printf("Average steps in 2 rounds: %d\n", average_steps);
                calibration_completed = true;
            }
        }
        if(!calibration_completed) {
            if(sensor_trigger) {
                no_of_steps++;
            }
            prev_state = current_state;

        }
    }
    return average_steps;
}

void status(int steps) {
    if(steps == 0) {
        printf("Not Calibrated!\n");
    }else {
        printf("Number of steps: %d\n", steps);
    }
}

void run(int n, int no_of_steps, bool reverse) {

    int count = 0;
    bool stop = false;
    int rotation = (n*no_of_steps)/8;
    while (!stop) {
        if(rotation == count) {
            stop = true;
        }
        else {
            set_motor_pins(reverse);
        }
        count++;
    }
}

void compartment_alignment(bool reverse){
    int count = 0;
    bool stop = false;
    int rotation = 150;
    while (!stop) {
        if(rotation == count) {
            stop = true;
        }
        else {
            set_motor_pins(reverse);
        }
        count++;
    }
}