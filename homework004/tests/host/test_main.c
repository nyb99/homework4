/**
  ******************************************************************************
  * @file    test_main.c   (host test)
  * @brief   Runs the real application code (app.c, servo.c, bsp_key.c) on the
  *          PC against the stub HAL and checks:
  *
  *            * the 0/45/90/135/180 degree sequence, one step per second
  *            * CCR values of the sequence (550, 1000, 1500, 2000, 2450)
  *            * the three OLED lines of every step
  *            * the exact USART lines of every step
  *            * the two angle keys (debounce, 15 degree steps, 0..180 clamp)
  *            * that a key press stops the automatic sequence
  *
  *          Build and run with tests/host/run.sh.  The report goes to stderr,
  *          the firmware's own printf output is captured in host_stdout.log.
  ******************************************************************************
  */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "app.h"
#include "bsp_key.h"
#include "main.h"
#include "oled.h"
#include "servo.h"

/* from tim.h, the stub records writes to it */
TIM_HandleTypeDef htim2;

/* from fake_oled.c */
const char *FakeOLED_GetLine(unsigned line);

static int g_checks;
static int g_fails;

#define MAX_REPORTS 40
static char  s_expected[MAX_REPORTS][48];
static int   s_expected_count;

/*---------------------------------------------------------------------------*/
/* helpers                                                                   */
/*---------------------------------------------------------------------------*/
static void check(int condition, const char *what)
{
  g_checks++;
  if (!condition)
  {
    g_fails++;
    fprintf(stderr, "FAIL: %s\n", what);
  }
}

static void check_u32(const char *what, uint32_t got, uint32_t want)
{
  g_checks++;
  if (got != want)
  {
    g_fails++;
    fprintf(stderr, "FAIL: %s (got %u, want %u)\n", what, got, want);
  }
}

static void check_text(unsigned line, const char *expected, const char *what)
{
  char want[32];
  char got[32];

  snprintf(want, sizeof(want), "%-*.*s", (int)OLED_LINE_CHARS, (int)OLED_LINE_CHARS, expected);
  snprintf(got, sizeof(got), "%s", FakeOLED_GetLine(line));
  g_checks++;
  if (strcmp(want, got) != 0)
  {
    g_fails++;
    fprintf(stderr, "FAIL: %s (line %u)\n      got  \"%s\"\n      want \"%s\"\n",
            what, line, got, want);
  }
}

static void expect_screen(int angle, uint32_t ccr, const char *what)
{
  char line[32];

  snprintf(line, sizeof(line), "Target: %03ddeg", angle);
  check_text(1u, line, what);
  snprintf(line, sizeof(line), "CCR   : %04u", ccr);
  check_text(2u, line, what);
  snprintf(line, sizeof(line), "Pulse : %u.%03ums", ccr / 1000u, ccr % 1000u);
  check_text(3u, line, what);
}

/* expected UART line, collected in the same order as the application prints */
static void expect_uart(int angle, uint32_t ccr)
{
  if (s_expected_count < MAX_REPORTS)
  {
    snprintf(s_expected[s_expected_count], sizeof(s_expected[0]),
             "Target=%3d  CCR=%4u  Pulse=%u.%03ums",
             angle, ccr, ccr / 1000u, ccr % 1000u);
    s_expected_count++;
  }
}

/* one clean key press.  The main loop samples the pin, so the levels are
   presented for 21 ms each, which is more than the 20 ms debounce time. */
static void press_key(uint16_t pin)
{
  stub_set_pin(KEY_UP_GPIO_Port, pin, 0u);
  App_Loop();                     /* new level sampled, window starts */
  stub_advance_tick(21u);
  App_Loop();                     /* level stable -> press accepted */
  stub_set_pin(KEY_UP_GPIO_Port, pin, 1u);
  App_Loop();                     /* release sampled */
  stub_advance_tick(21u);
  App_Loop();                     /* release confirmed */
}

/*---------------------------------------------------------------------------*/
/* Error_Handler is referenced by servo.c                                     */
/*---------------------------------------------------------------------------*/
void Error_Handler(void)
{
  fprintf(stderr, "FAIL: Error_Handler() was reached\n");
  g_fails++;
}

/*---------------------------------------------------------------------------*/
int main(void)
{
  static const struct
  {
    int      angle;
    uint32_t ccr;
  } sequence[] =
  {
    {   0,  550u },
    {  45, 1000u },
    {  90, 1500u },
    { 135, 2000u },
    { 180, 2450u }
  };
  const unsigned seq_len = (unsigned)(sizeof(sequence) / sizeof(sequence[0]));
  FILE *log;

  if (freopen("host_stdout.log", "w", stdout) == NULL)
  {
    fprintf(stderr, "FAIL: cannot redirect stdout\n");
    return 2;
  }

  /* keys released before the application samples them for the first time */
  stub_set_pin(KEY_UP_GPIO_Port, KEY_UP_Pin, 1u);
  stub_set_pin(KEY_DOWN_GPIO_Port, KEY_DOWN_Pin, 1u);

  /* ---- boot ------------------------------------------------------------ */
  App_Init();
  check_u32("PWM started once", stub_tim_start_count(), 1u);
  check_u32("first CCR (0 deg)", stub_tim_last_compare(), sequence[0].ccr);
  expect_screen(sequence[0].angle, sequence[0].ccr, "boot screen");
  expect_uart(sequence[0].angle, sequence[0].ccr);

  /* ---- automatic sequence, 1 s per step -------------------------------- */
  for (unsigned i = 1u; i < seq_len; i++)
  {
    stub_advance_tick(1000u);
    App_Loop();
    check_u32("sequence CCR", stub_tim_last_compare(), sequence[i].ccr);
    expect_screen(sequence[i].angle, sequence[i].ccr, "sequence screen");
    expect_uart(sequence[i].angle, sequence[i].ccr);
  }

  /* the sequence is finished, one more second must not move the servo */
  stub_advance_tick(1000u);
  App_Loop();
  check_u32("sequence holds 180 deg", stub_tim_last_compare(), 2450u);

  /* ---- angle keys ------------------------------------------------------ */
  /* 180 -> 165 */
  expect_uart(165, 2333u);
  press_key(KEY_DOWN_Pin);
  check_u32("KEY_DOWN takes 15 deg off", stub_tim_last_compare(), 2333u);
  expect_screen(165, 2333u, "after first KEY_DOWN");

  /* bouncing contact: several edges, only one press may be accepted */
  stub_set_pin(KEY_DOWN_GPIO_Port, KEY_DOWN_Pin, 0u);
  App_Loop();
  stub_advance_tick(5u);
  stub_set_pin(KEY_DOWN_GPIO_Port, KEY_DOWN_Pin, 1u);
  App_Loop();
  stub_advance_tick(2u);
  stub_set_pin(KEY_DOWN_GPIO_Port, KEY_DOWN_Pin, 0u);
  App_Loop();
  stub_advance_tick(10u);
  stub_set_pin(KEY_DOWN_GPIO_Port, KEY_DOWN_Pin, 1u);
  App_Loop();
  stub_advance_tick(2u);
  stub_set_pin(KEY_DOWN_GPIO_Port, KEY_DOWN_Pin, 0u);
  App_Loop();                             /* last edge, window starts here */
  stub_advance_tick(19u);
  App_Loop();
  check_u32("no event before 20 ms of stable level", stub_tim_last_compare(), 2333u);
  stub_advance_tick(1u);
  App_Loop();
  expect_uart(150, 2167u);
  check_u32("one event after the bounce", stub_tim_last_compare(), 2167u);
  stub_set_pin(KEY_DOWN_GPIO_Port, KEY_DOWN_Pin, 1u);
  App_Loop();
  stub_advance_tick(21u);
  App_Loop();

  /* 150 -> 0, one press per step: 135 120 105 90 75 60 45 30 15 0 */
  {
    static const int      down_angle[10] = { 135, 120, 105,  90,  75,  60,  45,  30,  15,   0 };
    static const uint32_t down_ccr[10]   = { 2000u, 1833u, 1667u, 1500u, 1333u,
                                             1167u, 1000u,  833u,  667u,  550u };

    for (unsigned i = 0u; i < 10u; i++)
    {
      expect_uart(down_angle[i], down_ccr[i]);
      press_key(KEY_DOWN_Pin);
      check_u32("KEY_DOWN step", stub_tim_last_compare(), down_ccr[i]);
    }
    expect_screen(0, 550u, "screen at the lower limit");

    /* one more press must not go below 0 */
    expect_uart(0, 550u);
    press_key(KEY_DOWN_Pin);
    check_u32("KEY_DOWN is clamped at 0 deg", stub_tim_last_compare(), 550u);
  }

  /* 0 -> 15, then 15 -> 30 */
  expect_uart(15, 667u);
  press_key(KEY_UP_Pin);
  check_u32("KEY_UP adds 15 deg", stub_tim_last_compare(), 667u);
  expect_screen(15, 667u, "after KEY_UP");
  expect_uart(30, 833u);
  press_key(KEY_UP_Pin);
  check_u32("KEY_UP second step", stub_tim_last_compare(), 833u);

  /* ---- the servo never leaves the safe pulse range --------------------- */
  check_u32("Servo_AngleToCCR(-10)", Servo_AngleToCCR(-10.0f), 550u);
  check_u32("Servo_AngleToCCR(0)", Servo_AngleToCCR(0.0f), 550u);
  check_u32("Servo_AngleToCCR(2)", Servo_AngleToCCR(2.0f), 550u);
  check_u32("Servo_AngleToCCR(90)", Servo_AngleToCCR(90.0f), 1500u);
  check_u32("Servo_AngleToCCR(178)", Servo_AngleToCCR(178.0f), 2450u);
  check_u32("Servo_AngleToCCR(180)", Servo_AngleToCCR(180.0f), 2450u);
  check_u32("Servo_AngleToCCR(200)", Servo_AngleToCCR(200.0f), 2450u);

  /* ---- compare the captured USART output ------------------------------- */
  fflush(stdout);
  fclose(stdout);
  log = fopen("host_stdout.log", "r");
  if (log == NULL)
  {
    fprintf(stderr, "FAIL: cannot read host_stdout.log\n");
    g_fails++;
  }
  else
  {
    char line[128];
    int  index = 0;
    int  finished_marker = 0;

    while (fgets(line, sizeof(line), log) != NULL)
    {
      line[strcspn(line, "\r\n")] = '\0';
      if (strncmp(line, "Target=", 7) == 0)
      {
        if (index < s_expected_count)
        {
          g_checks++;
          if (strcmp(line, s_expected[index]) != 0)
          {
            g_fails++;
            fprintf(stderr, "FAIL: USART line %d\n      got  \"%s\"\n      want \"%s\"\n",
                    index, line, s_expected[index]);
          }
        }
        index++;
      }
      else if (strstr(line, "sequence finished") != NULL)
      {
        finished_marker = 1;
      }
      else
      {
        /* banner and other notes are not checked */
      }
    }
    fclose(log);

    check_u32("number of USART target lines", (uint32_t)index, (uint32_t)s_expected_count);
    check(finished_marker, "USART reports the end of the sequence");
  }

  fprintf(stderr, "\n%d checks, %d failure(s)\n", g_checks, g_fails);
  return (g_fails == 0) ? 0 : 1;
}
