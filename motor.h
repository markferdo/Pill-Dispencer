
#ifndef MOTOR_H
#define MOTOR_H

void set_motor_pins(bool reverse); //bool reverse = false add this as a parameter
int calibration(bool reverse);
void status(int steps, bool reverse);
void run(int n, int no_of_steps, bool reverse);
void compartment_alignment(bool reverse);
void reverse_calibration(bool reverse);

#endif //MOTOR_H
