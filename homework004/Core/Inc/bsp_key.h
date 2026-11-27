/**
  ******************************************************************************
  * @file    bsp_key.h
  * @brief   Debounced key driver for the two angle keys of exercise A.
  *
  *          KEY_UP   = PA1  (+15 degree)
  *          KEY_DOWN = PA2  (-15 degree)
  *
  *          Both pins are inputs with the internal pull-up enabled, so a
  *          pressed key reads as a low level.  No EXTI is used: the state
  *          machine below is polled from the main loop and needs the current
  *          HAL tick as its time base.  After a level change the new level has
  *          to be stable for KEY_DEBOUNCE_MS (20 ms) before it is accepted,
  *          and only the pressing edge produces an event.
  ******************************************************************************
  */
#ifndef __BSP_KEY_H
#define __BSP_KEY_H

#ifdef __cplusplus
extern "C" {
#endif

#include "main.h"

#define KEY_DEBOUNCE_MS   20u

typedef enum
{
  KEY_ID_UP = 0,      /* PA1, +15 degree */
  KEY_ID_DOWN = 1,    /* PA2, -15 degree */
  KEY_ID_COUNT
} KeyId_t;

void    KEY_Init(void);
void    KEY_Scan(uint32_t now_ms);
uint8_t KEY_TakePress(KeyId_t id);

#ifdef __cplusplus
}
#endif

#endif /* __BSP_KEY_H */
