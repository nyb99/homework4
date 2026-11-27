/**
  ******************************************************************************
  * @file    app.h
  * @brief   Application layer of homework 4:
  *          angle sequence -> SG90, OLED and UART, plus the two angle keys of
  *          the optional exercise A.
  *
  *          Everything runs from one non blocking state machine: the sequence
  *          steps and the key scan are driven by HAL_GetTick(), so the main
  *          loop never sits in HAL_Delay() and stays responsive while the
  *          servo holds its position.
  ******************************************************************************
  */
#ifndef __APP_H
#define __APP_H

#ifdef __cplusplus
extern "C" {
#endif

#include "main.h"

void App_Init(void);
void App_Loop(void);

#ifdef __cplusplus
}
#endif

#endif /* __APP_H */
