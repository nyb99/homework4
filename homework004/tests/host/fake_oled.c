/**
  ******************************************************************************
  * @file    fake_oled.c   (host test double)
  * @brief   Text level replacement for the SSD1306 driver.
  *
  *          It implements exactly the coordinate rules of oled.c (1 based line
  *          and column, fixed width numbers) but keeps a 16x4 character grid
  *          instead of pixels, so the test can check what the application puts
  *          on the screen.
  ******************************************************************************
  */
#include <string.h>

#include "oled.h"

static char s_text[4][OLED_LINE_CHARS + 1u];

const char *FakeOLED_GetLine(unsigned line)
{
  if ((line < 1u) || (line > 4u))
  {
    return "";
  }
  return s_text[line - 1u];
}

void OLED_Init(void)
{
  memset(s_text, ' ', sizeof(s_text));
  for (unsigned i = 0u; i < 4u; i++)
  {
    s_text[i][OLED_LINE_CHARS] = '\0';
  }
}

void OLED_Clear(void)
{
  for (unsigned i = 0u; i < 4u; i++)
  {
    memset(s_text[i], ' ', OLED_LINE_CHARS);
  }
}

void OLED_ClearLine(uint8_t line)
{
  if ((line >= 1u) && (line <= 4u))
  {
    memset(s_text[line - 1u], ' ', OLED_LINE_CHARS);
  }
}

void OLED_Refresh(void)
{
  /* nothing to flush in the text model */
}

void OLED_ShowChar(uint8_t line, uint8_t column, char character)
{
  if ((line < 1u) || (line > 4u) || (column < 1u) || (column > OLED_LINE_CHARS))
  {
    return;
  }
  if ((character < 0x20) || (character > 0x7E))
  {
    character = '?';
  }
  s_text[line - 1u][column - 1u] = character;
}

void OLED_ShowString(uint8_t line, uint8_t column, const char *text)
{
  if (text == 0)
  {
    return;
  }
  for (unsigned i = 0u; (text[i] != '\0') && ((column + i) <= OLED_LINE_CHARS); i++)
  {
    OLED_ShowChar(line, (uint8_t)(column + i), text[i]);
  }
}

void OLED_ShowNum(uint8_t line, uint8_t column, uint32_t number, uint8_t length)
{
  for (uint8_t i = 0u; i < length; i++)
  {
    uint32_t divisor = 1u;

    for (uint8_t k = 0u; k < (uint8_t)(length - i - 1u); k++)
    {
      divisor *= 10u;
    }
    OLED_ShowChar(line, (uint8_t)(column + i),
                  (char)('0' + (uint8_t)((number / divisor) % 10u)));
  }
}
