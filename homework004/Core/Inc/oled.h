/**
  ******************************************************************************
  * @file    oled.h
  * @brief   SSD1306 128x64 OLED driver over a software (bit-banged) I2C bus.
  *
  *          Pins:  PB8 = SCL, PB9 = SDA, both open drain with the internal
  *          pull-ups enabled.  PB6/PB7 are deliberately NOT used: they are
  *          TIM4_CH1/CH2 and the I2C1 pins, i.e. the two pins this homework
  *          must keep free.
  *
  *          The driver keeps a 128x64 frame buffer in RAM.  Drawing functions
  *          only modify that buffer and mark the touched pages as dirty, the
  *          panel is updated by OLED_Refresh(), which sends nothing but the
  *          pages that really changed.  This is what keeps the display from
  *          flickering: no clear-then-redraw of the whole screen.
  *
  *          Text coordinates are 1 based, exactly like the assignment:
  *            line   1..4    (16 pixel high characters)
  *            column 1..16   (8 pixel wide characters)
  ******************************************************************************
  */
#ifndef __OLED_H
#define __OLED_H

#ifdef __cplusplus
extern "C" {
#endif

#include "main.h"

#define OLED_I2C_ADDR     0x3Cu   /* 7 bit address of the usual 0.96" module */
#define OLED_WIDTH        128u
#define OLED_HEIGHT       64u
#define OLED_PAGE_COUNT   (OLED_HEIGHT / 8u)                  /* 8 pages       */
#define OLED_LINE_COUNT   4u                                  /* 4 text lines  */
#define OLED_LINE_CHARS   (OLED_WIDTH / 8u)                   /* 16 characters */

void OLED_Init(void);
void OLED_Clear(void);
void OLED_ClearLine(uint8_t line);
void OLED_Refresh(void);
void OLED_ShowChar(uint8_t line, uint8_t column, char character);
void OLED_ShowString(uint8_t line, uint8_t column, const char *text);
void OLED_ShowNum(uint8_t line, uint8_t column, uint32_t number, uint8_t length);

#ifdef __cplusplus
}
#endif

#endif /* __OLED_H */
