/**
  ******************************************************************************
  * @file    servo.c
  * @brief   SG90 (180 degree) servo driver on TIM2_CH1 / PA0.
  ******************************************************************************
  */
#include "servo.h"
#include "tim.h"

/**
  * @brief  Start the 50 Hz PWM and park the servo at 0 degree.
  */
void Servo_Init(void)
{
  if (HAL_TIM_PWM_Start(&htim2, TIM_CHANNEL_1) != HAL_OK)
  {
    Error_Handler();
  }
  Servo_SetAngle(0.0f);
}

/**
  * @brief  Convert an angle into the CCR value of TIM2 channel 1.
  *
  *         The timer is set up so that one counter step is exactly 1 us, which
  *         makes the CCR value equal to the pulse width in microseconds:
  *
  *             pulse[us] = 500 + angle / 180 * 2000
  *
  *         0 degree is 0.5 ms and 180 degree is 2.5 ms.  Two margins are
  *         applied so that the servo never stalls against its end stops:
  *
  *           1) TODO 1 of the assignment: keep 2 degree clear at both ends,
  *              i.e. the useful angle range is 2..178 degree,
  *           2) a final clamp to 550..2450 us, the range that is safe for
  *              practically every SG90.
  *
  *         For 0 degree the result is therefore 550 (the assignment asks to
  *         check that it lands near 550, not at the nominal 500).
  *
  * @param  angle requested angle in degrees, anything outside 0..180 is
  *               clamped instead of being trusted
  * @retval CCR value for TIM2 channel 1 (also the pulse width in microseconds)
  */
uint16_t Servo_AngleToCCR(float angle)
{
  float    pulse_us;
  uint16_t ccr;

  if (angle < SERVO_ANGLE_MIN) angle = SERVO_ANGLE_MIN;
  if (angle > SERVO_ANGLE_MAX) angle = SERVO_ANGLE_MAX;

  /* TODO 1: 两端各留 2° 余量，把 0 和 180 换成 2 和 178 */
  if (angle < SERVO_ANGLE_MARGIN)                   angle = SERVO_ANGLE_MARGIN;
  if (angle > (SERVO_ANGLE_MAX - SERVO_ANGLE_MARGIN)) angle = SERVO_ANGLE_MAX - SERVO_ANGLE_MARGIN;

  pulse_us = (float)SERVO_PULSE_MIN_US +
             angle / SERVO_ANGLE_MAX * (float)(SERVO_PULSE_MAX_US - SERVO_PULSE_MIN_US);

  /* round to the nearest microsecond, then apply the mechanical safety range */
  ccr = (uint16_t)(pulse_us + 0.5f);
  if (ccr < SERVO_SAFE_PULSE_MIN_US) ccr = SERVO_SAFE_PULSE_MIN_US;
  if (ccr > SERVO_SAFE_PULSE_MAX_US) ccr = SERVO_SAFE_PULSE_MAX_US;

  return ccr;
}

/**
  * @brief  Move the servo to the given angle.
  * @param  angle requested angle in degrees (0..180)
  */
void Servo_SetAngle(float angle)
{
  uint16_t ccr = Servo_AngleToCCR(angle);

  /* one write to the compare register, no delay, no busy waiting */
  __HAL_TIM_SET_COMPARE(&htim2, TIM_CHANNEL_1, ccr);
}
