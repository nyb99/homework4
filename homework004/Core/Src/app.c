/**
  ******************************************************************************
  * @file    app.c
  * @brief   Application layer of homework 4.
  ******************************************************************************
  */
#include "app.h"
#include "bsp_key.h"
#include "oled.h"
#include "servo.h"
#include "usart.h"

#include <stdio.h>

/* One angle per second, exactly the sequence of the assignment. */
#define APP_SEQUENCE_STEP_MS   1000u
/* On-board LED blinks while the main loop is alive. */
#define APP_LED_BLINK_MS       500u

static const float s_sequence[] = {0.0f, 45.0f, 90.0f, 135.0f, 180.0f};
#define APP_SEQUENCE_LEN       (sizeof(s_sequence) / sizeof(s_sequence[0]))

static float    s_target;        /* requested angle, 0..180 degree            */
static uint8_t  s_seq_index;     /* index inside s_sequence[]                 */
static uint8_t  s_seq_running;   /* 1 while the automatic sequence runs       */
static uint32_t s_step_tick;     /* time of the last sequence step            */
static uint32_t s_led_tick;      /* time of the last heartbeat toggle         */
static uint8_t  s_led_level;     /* current level of PC13                     */

/**
  * @brief  Keep the requested angle inside the mechanical range.
  */
static float App_ClampAngle(float angle)
{
  if (angle < SERVO_ANGLE_MIN) return SERVO_ANGLE_MIN;
  if (angle > SERVO_ANGLE_MAX) return SERVO_ANGLE_MAX;
  return angle;
}

/**
  * @brief  Step 6: the three lines of the OLED, in the format of the
  *         assignment (target angle / CCR / pulse width).
  */
static void App_ShowOled(float target, uint16_t ccr)
{
  uint16_t target_deg = (uint16_t)(target + 0.5f);

  /* every line is redrawn completely, so clear it first to avoid leftovers */
  OLED_ClearLine(1u);
  OLED_ClearLine(2u);
  OLED_ClearLine(3u);

  /* line 1: target angle, always 3 digits */
  OLED_ShowString(1u, 1u,  "Target:");
  OLED_ShowNum(1u, 9u, (uint32_t)target_deg, 3u);
  OLED_ShowString(1u, 12u, "deg");

  /* line 2: CCR value */
  OLED_ShowString(2u, 1u,  "CCR   :");
  OLED_ShowNum(2u, 9u, (uint32_t)ccr, 4u);

  /* line 3: pulse width, split into integer and fraction to avoid float
     formatting in the C library */
  OLED_ShowString(3u, 1u,  "Pulse :");
  OLED_ShowNum(3u, 9u, (uint32_t)(ccr / 1000u), 1u);
  OLED_ShowString(3u, 10u, ".");
  OLED_ShowNum(3u, 11u, (uint32_t)(ccr % 1000u), 3u);
  OLED_ShowString(3u, 14u, "ms");

  /* only the pages that changed are pushed to the panel -> no flicker */
  OLED_Refresh();
}

/**
  * @brief  Step 7: the same three values on USART1 (115200 8N1).
  */
static void App_PrintUart(float target, uint16_t ccr)
{
  printf("Target=%3d  CCR=%4d  Pulse=%d.%03dms\r\n",
         (int)(target + 0.5f), (int)ccr,
         (int)(ccr / 1000u), (int)(ccr % 1000u));
}

/**
  * @brief  Apply one angle to the servo and report it on OLED and UART.
  * @note   Both reports use the very same ccr value, so screen and terminal
  *         can never disagree.
  */
static void App_Apply(float angle, uint8_t report)
{
  uint16_t ccr;

  s_target = App_ClampAngle(angle);
  Servo_SetAngle(s_target);

  if (report != 0u)
  {
    ccr = Servo_AngleToCCR(s_target);
    App_ShowOled(s_target, ccr);
    App_PrintUart(s_target, ccr);
  }
}

void App_Init(void)
{
  uint32_t now;

  UART_InitStdout();   /* printf leaves the chip line by line */
  OLED_Init();
  Servo_Init();
  KEY_Init();

  now         = HAL_GetTick();
  s_seq_index  = 0u;
  s_seq_running = 1u;
  s_step_tick  = now;
  s_led_tick   = now;
  s_led_level  = 0u;

  printf("\r\n");
  printf("RM-2027 electric control training - homework 4\r\n");
  printf("SG90 on PA0 (TIM2_CH1), 50 Hz PWM\r\n");
  printf("PSC=71  ARR=19999  72MHz/(71+1)=1MHz  1 count=1us  20ms=50Hz\r\n");
  printf("angle sequence: 0 45 90 135 180 degree, 1 s per step\r\n");
  printf("PA1 = +15 deg, PA2 = -15 deg\r\n");
  printf("----------------------------------------------\r\n");

  /* first point of the sequence, reported before the loop starts */
  App_Apply(s_sequence[0], 1u);
}

void App_Loop(void)
{
  uint32_t now = HAL_GetTick();

  /* ---- keys of exercise A ------------------------------------------------ */
  KEY_Scan(now);

  if (KEY_TakePress(KEY_ID_UP) != 0u)
  {
    s_seq_running = 0u;                 /* a key stops the automatic sequence */
    App_Apply(s_target + SERVO_STEP_DEG, 1u);
  }

  if (KEY_TakePress(KEY_ID_DOWN) != 0u)
  {
    s_seq_running = 0u;
    App_Apply(s_target - SERVO_STEP_DEG, 1u);
  }

  /* ---- automatic sequence: one step every second, no HAL_Delay ----------- */
  if ((s_seq_running != 0u) && ((uint32_t)(now - s_step_tick) >= APP_SEQUENCE_STEP_MS))
  {
    s_step_tick = now;

    if ((uint8_t)(s_seq_index + 1u) < (uint8_t)APP_SEQUENCE_LEN)
    {
      s_seq_index++;
      App_Apply(s_sequence[s_seq_index], 1u);

      if (s_seq_index == (uint8_t)(APP_SEQUENCE_LEN - 1u))
      {
        /* the last point (180 degree) has been reached, stay there */
        s_seq_running = 0u;
        printf("--- sequence finished, PA1/PA2 = +/-15 deg ---\r\n");
      }
    }
  }

  /* ---- heartbeat on PC13 (active low), shows that the loop still runs ---- */
  if ((uint32_t)(now - s_led_tick) >= APP_LED_BLINK_MS)
  {
    s_led_tick  = now;
    s_led_level = (uint8_t)(s_led_level ^ 1u);
    HAL_GPIO_WritePin(LED_GPIO_Port, LED_Pin,
                      (s_led_level != 0u) ? GPIO_PIN_RESET : GPIO_PIN_SET);
  }
}
