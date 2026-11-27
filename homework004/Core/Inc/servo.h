/**
  ******************************************************************************
  * @file    servo.h
  * @brief   SG90 (180 degree) servo driver on TIM2_CH1 / PA0.
  *
  *          TIM2 runs at 72 MHz and is configured as:
  *            PSC = 71      -> 1 MHz counter, one step = 1 us
  *            ARR = 19999   -> 20 ms period, 50 Hz
  *          so the CCR value of the channel is the pulse width in microseconds.
  *
  *          Pulse width vs angle (nominal values of a 180 degree SG90):
  *            0 deg   -> 0.5 ms  (CCR =  500)
  *            180 deg -> 2.5 ms  (CCR = 2500)
  ******************************************************************************
  */
#ifndef __SERVO_H
#define __SERVO_H

#ifdef __cplusplus
extern "C" {
#endif

#include "main.h"

/* Pulse width range of a 180 degree SG90, in microseconds = CCR counts. */
#define SERVO_PULSE_MIN_US       500u
#define SERVO_PULSE_MAX_US       2500u

/* Mechanical safety range: 0.5/2.5 ms are nominal values, a real SG90 stops a
   little earlier at both ends. 550..2450 us never pushes against the end stops
   (see section 9.5 of the assignment). */
#define SERVO_SAFE_PULSE_MIN_US  550u
#define SERVO_SAFE_PULSE_MAX_US  2450u

/* Angle limits.  The 2 degree margin keeps the mechanics away from the end
   stops even when the pulse range above is fully used. */
#define SERVO_ANGLE_MIN          0.0f
#define SERVO_ANGLE_MAX          180.0f
#define SERVO_ANGLE_MARGIN       2.0f
#define SERVO_STEP_DEG           15.0f

void     Servo_Init(void);
uint16_t Servo_AngleToCCR(float angle);
void     Servo_SetAngle(float angle);

#ifdef __cplusplus
}
#endif

#endif /* __SERVO_H */
