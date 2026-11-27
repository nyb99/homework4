/**
  ******************************************************************************
  * @file    stm32f1xx_hal.h   (host test stub)
  * @brief   Minimal stand-in for the ST HAL, used by tests/host/run.sh so the
  *          application logic can be compiled and executed on a PC.
  *
  *          Only the symbols that Core/Src/servo.c, bsp_key.c and app.c really
  *          use are declared here.  The stub never talks to hardware: pin
  *          levels, the HAL tick and the CCR values are recorded so the test
  *          can inspect them.
  ******************************************************************************
  */
#ifndef STM32F1XX_HAL_STUB_H
#define STM32F1XX_HAL_STUB_H

#include <stdint.h>

typedef enum
{
  HAL_OK = 0x00u,
  HAL_ERROR = 0x01u,
  HAL_BUSY = 0x02u,
  HAL_TIMEOUT = 0x03u
} HAL_StatusTypeDef;

typedef enum
{
  GPIO_PIN_RESET = 0u,
  GPIO_PIN_SET = 1u
} GPIO_PinState;

typedef struct
{
  uint32_t port_id;
} GPIO_TypeDef;

typedef struct
{
  uint32_t Pin;
  uint32_t Mode;
  uint32_t Pull;
  uint32_t Speed;
} GPIO_InitTypeDef;

typedef struct
{
  void *Instance;
  struct
  {
    uint32_t Prescaler;
    uint32_t CounterMode;
    uint32_t Period;
    uint32_t ClockDivision;
    uint32_t AutoReloadPreload;
  } Init;
} TIM_HandleTypeDef;

typedef struct
{
  void *Instance;
  struct
  {
    uint32_t BaudRate;
  } Init;
} UART_HandleTypeDef;

/* pin numbers */
#define GPIO_PIN_0   ((uint16_t)0x0001)
#define GPIO_PIN_1   ((uint16_t)0x0002)
#define GPIO_PIN_2   ((uint16_t)0x0004)
#define GPIO_PIN_3   ((uint16_t)0x0008)
#define GPIO_PIN_8   ((uint16_t)0x0100)
#define GPIO_PIN_9   ((uint16_t)0x0200)
#define GPIO_PIN_10  ((uint16_t)0x0400)
#define GPIO_PIN_13  ((uint16_t)0x2000)

/* ports, one struct per port so the test can tell them apart.
   Same style as the real HAL: a constant expression, so it can be used in
   static initialisers (bsp_key.c does exactly that). */
extern GPIO_TypeDef s_stub_gpio[5];
#define GPIOA ((GPIO_TypeDef *)&s_stub_gpio[1])
#define GPIOB ((GPIO_TypeDef *)&s_stub_gpio[2])
#define GPIOC ((GPIO_TypeDef *)&s_stub_gpio[3])
#define GPIOD ((GPIO_TypeDef *)&s_stub_gpio[4])

#define __HAL_RCC_GPIOA_CLK_ENABLE()   do { } while (0)
#define __HAL_RCC_GPIOB_CLK_ENABLE()   do { } while (0)
#define __HAL_RCC_GPIOC_CLK_ENABLE()   do { } while (0)
#define __HAL_RCC_GPIOD_CLK_ENABLE()   do { } while (0)
#define __HAL_RCC_AFIO_CLK_ENABLE()    do { } while (0)
#define __HAL_RCC_PWR_CLK_ENABLE()     do { } while (0)
#define __HAL_RCC_USART1_CLK_ENABLE()  do { } while (0)
#define __HAL_RCC_TIM2_CLK_ENABLE()    do { } while (0)

#define __HAL_AFIO_REMAP_SWJ_NOJTAG()  do { } while (0)

#define __NOP()                        do { } while (0)

/* TIM channel compare register, recorded by the stub */
void stub_tim_set_compare(TIM_HandleTypeDef *htim, uint32_t channel, uint32_t compare);
uint32_t stub_tim_last_compare(void);
uint32_t stub_tim_start_count(void);

#define __HAL_TIM_SET_COMPARE(__HANDLE__, __CHANNEL__, __COMPARE__) \
  stub_tim_set_compare((__HANDLE__), (__CHANNEL__), (__COMPARE__))

#define TIM_CHANNEL_1                  0x00000000u

HAL_StatusTypeDef HAL_TIM_PWM_Start(TIM_HandleTypeDef *htim, uint32_t channel);
HAL_StatusTypeDef HAL_TIM_PWM_Stop(TIM_HandleTypeDef *htim, uint32_t channel);

/* GPIO */
void          HAL_GPIO_Init(GPIO_TypeDef *port, GPIO_InitTypeDef *init);
void          HAL_GPIO_WritePin(GPIO_TypeDef *port, uint16_t pin, GPIO_PinState state);
GPIO_PinState HAL_GPIO_ReadPin(GPIO_TypeDef *port, uint16_t pin);
void          HAL_GPIO_DeInit(GPIO_TypeDef *port, uint32_t pin);

/* UART */
HAL_StatusTypeDef HAL_UART_Init(UART_HandleTypeDef *huart);
HAL_StatusTypeDef HAL_UART_Transmit(UART_HandleTypeDef *huart, uint8_t *data,
                                    uint16_t size, uint32_t timeout);
void              HAL_UART_DeInit(UART_HandleTypeDef *huart);

/* time base */
uint32_t HAL_GetTick(void);
void     HAL_Delay(uint32_t ms);

/* test helpers, not part of the HAL */
void     stub_set_pin(GPIO_TypeDef *port, uint16_t pin, uint8_t level);
void     stub_advance_tick(uint32_t ms);
uint32_t stub_get_tick(void);

#endif /* STM32F1XX_HAL_STUB_H */
