/**
  ******************************************************************************
  * @file    fake_uart.c   (host test double)
  * @brief   UART retarget stub: on the PC the printf output already goes to
  *          stdout, so only the buffering helper has to be neutralised.
  ******************************************************************************
  */
#include <stdio.h>

void UART_InitStdout(void)
{
  (void)setvbuf(stdout, NULL, _IOLBF, 0);
}
