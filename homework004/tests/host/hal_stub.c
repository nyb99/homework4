/**
  ******************************************************************************
  * @file    hal_stub.c   (host test stub)
  * @brief   Implementation of the fake HAL used by tests/host/run.sh.
  ******************************************************************************
  */
#include "stm32f1xx_hal.h"

/* index = port_id, 0 is unused so a wrong index is easy to spot */
GPIO_TypeDef s_stub_gpio[5] = { {0u}, {1u}, {2u}, {3u}, {4u} };

/* pin levels: [port index][pin index] */
static uint8_t s_pin_level[5][16];

/* recorded timer state */
static uint32_t s_last_compare;
static uint32_t s_start_count;
static uint32_t s_tick;

void stub_set_pin(GPIO_TypeDef *port, uint16_t pin, uint8_t level)
{
  uint32_t bit = 0u;

  while (((uint32_t)1u << bit) != (uint32_t)pin)
  {
    bit++;
  }
  s_pin_level[port->port_id][bit] = level;
}

void stub_advance_tick(uint32_t ms)
{
  s_tick += ms;
}

uint32_t stub_get_tick(void)
{
  return s_tick;
}

void stub_tim_set_compare(TIM_HandleTypeDef *htim, uint32_t channel, uint32_t compare)
{
  (void)htim;
  (void)channel;
  s_last_compare = compare;
}

uint32_t stub_tim_last_compare(void)
{
  return s_last_compare;
}

uint32_t stub_tim_start_count(void)
{
  return s_start_count;
}

HAL_StatusTypeDef HAL_TIM_PWM_Start(TIM_HandleTypeDef *htim, uint32_t channel)
{
  (void)htim;
  (void)channel;
  s_start_count++;
  return HAL_OK;
}

HAL_StatusTypeDef HAL_TIM_PWM_Stop(TIM_HandleTypeDef *htim, uint32_t channel)
{
  (void)htim;
  (void)channel;
  return HAL_OK;
}

void HAL_GPIO_Init(GPIO_TypeDef *port, GPIO_InitTypeDef *init)
{
  (void)port;
  (void)init;
}

void HAL_GPIO_WritePin(GPIO_TypeDef *port, uint16_t pin, GPIO_PinState state)
{
  stub_set_pin(port, pin, (uint8_t)state);
}

GPIO_PinState HAL_GPIO_ReadPin(GPIO_TypeDef *port, uint16_t pin)
{
  uint32_t bit = 0u;

  while (((uint32_t)1u << bit) != (uint32_t)pin)
  {
    bit++;
  }
  return (s_pin_level[port->port_id][bit] != 0u) ? GPIO_PIN_SET : GPIO_PIN_RESET;
}

void HAL_GPIO_DeInit(GPIO_TypeDef *port, uint32_t pin)
{
  (void)port;
  (void)pin;
}

HAL_StatusTypeDef HAL_UART_Init(UART_HandleTypeDef *huart)
{
  (void)huart;
  return HAL_OK;
}

HAL_StatusTypeDef HAL_UART_Transmit(UART_HandleTypeDef *huart, uint8_t *data,
                                    uint16_t size, uint32_t timeout)
{
  (void)huart;
  (void)data;
  (void)size;
  (void)timeout;
  return HAL_OK;
}

void HAL_UART_DeInit(UART_HandleTypeDef *huart)
{
  (void)huart;
}

uint32_t HAL_GetTick(void)
{
  return s_tick;
}

void HAL_Delay(uint32_t ms)
{
  s_tick += ms;
}
