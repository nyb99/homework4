/**
  ******************************************************************************
  * @file    oled.c
  * @brief   SSD1306 128x64 OLED driver over a software (bit-banged) I2C bus.
  *
  *          PB8 = SCL, PB9 = SDA.  The pins are configured as open drain
  *          outputs with pull-up in MX_GPIO_Init(); the bus is driven by
  *          toggling the port registers, no I2C peripheral is involved.
  *
  *          Command set: SSD1306 datasheet, the well known 江科大 OLED tutorial
  *          uses the same sequence for the same chip.
  ******************************************************************************
  */
#include "oled.h"
#include "oledfont.h"

#include <string.h>

/* Control byte of an I2C transfer: 0x00 = commands follow, 0x40 = pixel data. */
#define OLED_CTRL_CMD     0x00u
#define OLED_CTRL_DATA    0x40u

/* 7 bit address shifted left, the extra bit tells the panel "write". */
#define OLED_ADDR_WRITE   ((uint8_t)(OLED_I2C_ADDR << 1))

/* Software I2C: one call of OLED_DELAY() per half bit.  72 MHz / ~35 cycles
   gives roughly 300-400 kHz, i.e. inside the 400 kHz limit of the SSD1306. */
#define OLED_DELAY()      do { for (volatile uint32_t oled_i = 0u; oled_i < 10u; oled_i++) { __NOP(); } } while (0)

#define OLED_SCL_HIGH()   (OLED_SCL_GPIO_Port->BSRR = (uint32_t)OLED_SCL_Pin)
#define OLED_SCL_LOW()    (OLED_SCL_GPIO_Port->BRR  = (uint32_t)OLED_SCL_Pin)
#define OLED_SDA_HIGH()   (OLED_SDA_GPIO_Port->BSRR = (uint32_t)OLED_SDA_Pin)
#define OLED_SDA_LOW()    (OLED_SDA_GPIO_Port->BRR  = (uint32_t)OLED_SDA_Pin)

/* 128x64 frame buffer, one byte per 8 vertical pixels (page format). */
static uint8_t s_gram[OLED_PAGE_COUNT][OLED_WIDTH];

/* One bit per page: the page changed in RAM and still has to be sent. */
static uint8_t s_dirty_mask;

/*---------------------------------------------------------------------------*/
/* Software I2C                                                              */
/*---------------------------------------------------------------------------*/
static void OLED_I2C_Start(void)
{
  OLED_SDA_HIGH();
  OLED_SCL_HIGH();
  OLED_DELAY();
  OLED_SDA_LOW();     /* SDA falls while SCL is high -> start condition */
  OLED_DELAY();
  OLED_SCL_LOW();
  OLED_DELAY();
}

static void OLED_I2C_Stop(void)
{
  OLED_SDA_LOW();
  OLED_DELAY();
  OLED_SCL_HIGH();
  OLED_DELAY();
  OLED_SDA_HIGH();    /* SDA rises while SCL is high -> stop condition */
  OLED_DELAY();
}

/**
  * @brief  Send one byte, MSB first, followed by the acknowledge clock.
  * @note   The acknowledge bit is not evaluated: a missing panel only means
  *         that nothing is displayed, it can never block the main loop.
  */
static void OLED_I2C_WriteByte(uint8_t byte)
{
  for (uint8_t i = 0u; i < 8u; i++)
  {
    if ((byte & 0x80u) != 0u)
    {
      OLED_SDA_HIGH();
    }
    else
    {
      OLED_SDA_LOW();
    }
    OLED_DELAY();
    OLED_SCL_HIGH();
    OLED_DELAY();
    OLED_SCL_LOW();
    OLED_DELAY();
    byte = (uint8_t)(byte << 1);
  }

  /* 9th clock: release SDA and let the panel pull it low if it is there */
  OLED_SDA_HIGH();
  OLED_DELAY();
  OLED_SCL_HIGH();
  OLED_DELAY();
  OLED_SCL_LOW();
  OLED_DELAY();
}

/**
  * @brief  Send a list of SSD1306 commands in a single I2C transaction.
  */
static void OLED_WriteCommands(const uint8_t *commands, uint16_t count)
{
  if ((commands == 0) || (count == 0u))
  {
    return;
  }

  OLED_I2C_Start();
  OLED_I2C_WriteByte(OLED_ADDR_WRITE);
  OLED_I2C_WriteByte(OLED_CTRL_CMD);
  for (uint16_t i = 0u; i < count; i++)
  {
    OLED_I2C_WriteByte(commands[i]);
  }
  OLED_I2C_Stop();
}

/**
  * @brief  Point the panel at the first column of one page.
  */
static void OLED_SetPosition(uint8_t page)
{
  uint8_t commands[3];

  commands[0] = (uint8_t)(0xB0u | (page & 0x07u));   /* page start address   */
  commands[1] = 0x00u;                                /* column low nibble =0 */
  commands[2] = 0x10u;                                /* column high nibble=0 */
  OLED_WriteCommands(commands, sizeof(commands));
}

/**
  * @brief  Send one page (8 pixel rows, 128 columns) of the frame buffer.
  */
static void OLED_WritePage(uint8_t page)
{
  if (page >= OLED_PAGE_COUNT)
  {
    return;
  }

  OLED_SetPosition(page);

  OLED_I2C_Start();
  OLED_I2C_WriteByte(OLED_ADDR_WRITE);
  OLED_I2C_WriteByte(OLED_CTRL_DATA);
  for (uint8_t x = 0u; x < OLED_WIDTH; x++)
  {
    OLED_I2C_WriteByte(s_gram[page][x]);
  }
  OLED_I2C_Stop();
}

static void OLED_MarkDirty(uint8_t page)
{
  s_dirty_mask = (uint8_t)(s_dirty_mask | (uint8_t)(1u << page));
}

/*---------------------------------------------------------------------------*/
/* Public API                                                                */
/*---------------------------------------------------------------------------*/
void OLED_Init(void)
{
  /* SSD1306 needs a little time after power up before it accepts commands. */
  static const uint8_t init_commands[] =
  {
    0xAEu,              /* display off                                        */
    0xD5u, 0x80u,       /* clock divide ratio / oscillator frequency          */
    0xA8u, 0x3Fu,       /* multiplex ratio = 64 rows                          */
    0xD3u, 0x00u,       /* display offset = 0                                 */
    0x40u,              /* start line = 0                                     */
    0x8Du, 0x14u,       /* charge pump enabled (the module runs from 3.3 V)   */
    0x20u, 0x02u,       /* page addressing mode                               */
    0xA1u,              /* segment remap, column 127 -> SEG0                  */
    0xC8u,              /* COM scan direction, top to bottom                  */
    0xDAu, 0x12u,       /* COM pins hardware configuration                    */
    0x81u, 0xCFu,       /* contrast                                           */
    0xD9u, 0xF1u,       /* pre-charge period                                  */
    0xDBu, 0x40u,       /* VCOMH deselect level                               */
    0xA4u,              /* display follows RAM content                        */
    0xA6u,              /* normal (not inverted) display                      */
    0x2Eu,              /* deactivate scrolling                               */
    0xAFu               /* display on                                         */
  };

  HAL_Delay(100u);      /* power up settling time                             */
  OLED_WriteCommands(init_commands, sizeof(init_commands));
  OLED_Clear();
  OLED_Refresh();
}

/**
  * @brief  Clear the whole frame buffer and the panel.
  */
void OLED_Clear(void)
{
  memset(s_gram, 0x00, sizeof(s_gram));
  s_dirty_mask = (uint8_t)((1u << OLED_PAGE_COUNT) - 1u);
}

/**
  * @brief  Clear one text line in the frame buffer (sent with OLED_Refresh).
  * @param  line 1..4
  */
void OLED_ClearLine(uint8_t line)
{
  uint8_t page;

  if ((line < 1u) || (line > OLED_LINE_COUNT))
  {
    return;
  }
  page = (uint8_t)((line - 1u) * 2u);
  memset(s_gram[page], 0x00, OLED_WIDTH);
  memset(s_gram[page + 1u], 0x00, OLED_WIDTH);
  OLED_MarkDirty(page);
  OLED_MarkDirty((uint8_t)(page + 1u));
}

/**
  * @brief  Send every page that changed since the last call to the panel.
  */
void OLED_Refresh(void)
{
  for (uint8_t page = 0u; page < OLED_PAGE_COUNT; page++)
  {
    if ((s_dirty_mask & (uint8_t)(1u << page)) != 0u)
    {
      OLED_WritePage(page);
    }
  }
  s_dirty_mask = 0u;
}

/**
  * @brief  Return the bitmap of one 8x16 character.
  */
static const uint8_t *OLED_GetGlyph(char character)
{
  uint8_t code = (uint8_t)character;

  if ((code < OLED_FONT_FIRST) || (code > OLED_FONT_LAST))
  {
    code = (uint8_t)'?';
  }
  return &OLED_F8x16[(uint16_t)(code - OLED_FONT_FIRST) * 16u];
}

/**
  * @brief  Draw one character into the frame buffer.
  * @param  line   1..4
  * @param  column 1..16
  */
void OLED_ShowChar(uint8_t line, uint8_t column, char character)
{
  const uint8_t *glyph;
  uint8_t page;
  uint8_t x;

  if ((line < 1u) || (line > OLED_LINE_COUNT) ||
      (column < 1u) || (column > OLED_LINE_CHARS))
  {
    return;
  }

  glyph = OLED_GetGlyph(character);
  page  = (uint8_t)((line - 1u) * 2u);
  x     = (uint8_t)((column - 1u) * 8u);

  for (uint8_t i = 0u; i < 8u; i++)
  {
    s_gram[page][x + i]        = glyph[i];
    s_gram[page + 1u][x + i]   = glyph[8u + i];
  }
  OLED_MarkDirty(page);
  OLED_MarkDirty((uint8_t)(page + 1u));
}

/**
  * @brief  Draw a zero terminated string into the frame buffer.
  * @param  line   1..4
  * @param  column 1..16, the text is cut when it reaches the right border
  */
void OLED_ShowString(uint8_t line, uint8_t column, const char *text)
{
  uint8_t i = 0u;

  if (text == 0)
  {
    return;
  }
  while ((text[i] != '\0') && ((uint16_t)(column + i) <= OLED_LINE_CHARS))
  {
    OLED_ShowChar(line, (uint8_t)(column + i), text[i]);
    i++;
  }
}

/**
  * @brief  Draw an unsigned decimal number with a fixed number of digits.
  * @param  length number of digits, leading zeros are shown on purpose
  *                (the assignment wants "Target:090deg" and "CCR   :1500")
  */
void OLED_ShowNum(uint8_t line, uint8_t column, uint32_t number, uint8_t length)
{
  for (uint8_t i = 0u; i < length; i++)
  {
    uint32_t divisor = 1u;
    uint8_t  digit;

    for (uint8_t k = 0u; k < (uint8_t)(length - i - 1u); k++)
    {
      divisor *= 10u;
    }
    digit = (uint8_t)((number / divisor) % 10u);
    OLED_ShowChar(line, (uint8_t)(column + i), (char)('0' + digit));
  }
}
