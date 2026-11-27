/**
  ******************************************************************************
  * @file    bsp_key.c
  * @brief   Debounced key driver, polled from the main loop.
  ******************************************************************************
  */
#include "bsp_key.h"

typedef struct
{
  GPIO_TypeDef *port;
  uint16_t      pin;
  uint8_t       raw;        /* last level that was read                     */
  uint8_t       stable;     /* level that passed the debounce time          */
  uint32_t      tick;       /* time of the last raw level change            */
} KeyObj_t;

static KeyObj_t s_keys[KEY_ID_COUNT] =
{
  { KEY_UP_GPIO_Port,   KEY_UP_Pin,   0u, 0u, 0u },
  { KEY_DOWN_GPIO_Port, KEY_DOWN_Pin, 0u, 0u, 0u }
};

/* One flag per key: "a press is waiting to be consumed by the application". */
static uint8_t s_press[KEY_ID_COUNT];

/**
  * @brief  Read the current level of one key.
  * @retval 1 when the key is pressed (pin low), 0 otherwise
  */
static uint8_t KEY_ReadLevel(const KeyObj_t *key)
{
  return (HAL_GPIO_ReadPin(key->port, key->pin) == GPIO_PIN_RESET) ? 1u : 0u;
}

/**
  * @brief  Reset the key driver. The GPIO pins are configured in MX_GPIO_Init().
  */
void KEY_Init(void)
{
  for (uint8_t i = 0u; i < (uint8_t)KEY_ID_COUNT; i++)
  {
    uint8_t level = KEY_ReadLevel(&s_keys[i]);

    s_keys[i].raw    = level;
    s_keys[i].stable = level;
    s_keys[i].tick   = 0u;
    s_press[i]       = 0u;
  }
}

/**
  * @brief  Debounce state machine, call it from the main loop every few ms.
  * @param  now_ms current HAL tick
  */
void KEY_Scan(uint32_t now_ms)
{
  for (uint8_t i = 0u; i < (uint8_t)KEY_ID_COUNT; i++)
  {
    KeyObj_t *key = &s_keys[i];
    uint8_t   level = KEY_ReadLevel(key);

    if (level != key->raw)
    {
      /* the level changed, the 20 ms confirmation window starts now */
      key->raw  = level;
      key->tick = now_ms;
    }
    else if ((level != key->stable) && ((uint32_t)(now_ms - key->tick) >= KEY_DEBOUNCE_MS))
    {
      /* the level stayed the same for the whole debounce time: accept it */
      key->stable = level;
      if (level != 0u)
      {
        s_press[i] = 1u;      /* only the pressing edge is an event */
      }
    }
    else
    {
      /* still bouncing or nothing happened */
    }
  }
}

/**
  * @brief  Consume one accepted press.
  * @param  id key to check
  * @retval 1 when a press happened since the last call, 0 otherwise
  */
uint8_t KEY_TakePress(KeyId_t id)
{
  if ((uint8_t)id >= (uint8_t)KEY_ID_COUNT)
  {
    return 0u;
  }
  if (s_press[id] == 0u)
  {
    return 0u;
  }
  s_press[id] = 0u;
  return 1u;
}
