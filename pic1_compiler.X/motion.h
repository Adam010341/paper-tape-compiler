/* Take-up motor (28BYJ-48) and the two punch solenoids. */
#ifndef MOTION_H
#define MOTION_H
#include <stdint.h>

void motion_init(void);         /* Timer2 tick for the motor, Timer1 + CCP1/CCP2 for the solenoids */
void feed_cells(uint8_t n);     /* wind the tape on by n cells; returns when the motor has stopped */
void punch(uint8_t track);      /* one hole in track 0 or 1: fire, wait, let the pin come back */

#endif
