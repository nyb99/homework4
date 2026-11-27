# RM-2027 电控培训 · 作业4：PWM 驱动 SG90 转到指定角度

- 姓名：宁彦博
- 学号：20253003139

用 TIM2_CH1 输出 50 Hz PWM 驱动一只 180° 型 SG90，按 0° → 45° → 90° → 135° → 180° 的序列
依次转动（每点停 1 秒），同时把「目标角度 / CCR 值 / 脉宽」三行显示在 OLED 上，并用同样的
内容从 USART1 打印到串口助手。进阶 A（PA1 / PA2 两个按键，±15°，0°~180° 限幅）也已完成。

![三行显示效果](docs/OLED.png)
![串口助手截图](docs/屏幕截图%202026-11-27%20162148.png)

---

## 1. 完成情况

| 层级 | 要求 | 状态 | 在哪 |
| --- | --- | --- | --- |
| 必做 | 0° → 45° → 90° → 135° → 180°，每点停 1 秒 | 完成，非阻塞状态机 | `Core/Src/app.c` `App_Loop()` |
| 必做 | OLED 三行：目标角度 / CCR / 脉宽 | 完成，格式与 9.4 节 Step 6 一致 | `Core/Src/app.c` `App_ShowOled()` |
| 必做 | 串口打印同样内容（115200 8N1） | 完成，`_write` 重定向 + `printf` | `Core/Src/app.c` `App_PrintUart()`、`Core/Src/usart.c` |
| 必做 | 自己算 PSC / ARR，50 Hz | 完成：PSC = 71，ARR = 19999 | `Core/Src/tim.c`、`homework004.ioc` |
| 必做 | 角度 → CCR，两端限幅，上电不顶限位 | 完成：0° → 550 µs，180° → 2450 µs | `Core/Src/servo.c` |
| 进阶 A | PA1 +15°、PA2 −15°，0~180 限幅，20 ms 消抖 | 完成（按键可随时接管序列） | `Core/Src/bsp_key.c`、`Core/Src/app.c` |
| 附加 | PC13 板载 LED 心跳、OLED 帧缓存刷新不闪 | 完成 | `Core/Src/app.c`、`Core/Src/oled.c` |

---

## 2. 硬件与接线

| 信号 | 接到 | 说明 |
| --- | --- | --- |
| 舵机 橙线（信号） | **PA0** | TIM2_CH1，50 Hz PWM |
| 舵机 红线（VCC） | **独立 5 V ≥ 1 A** | 不要用板子的 5 V（堵转 ~700 mA 会拉垮单片机） |
| 舵机 棕线（GND） | 独立电源 GND | **必须和板子 GND 连在一起**，否则 PA0 的信号对方看不懂 |
| OLED SCL | **PB8** | 软件 IIC，开漏 + 内部上拉 |
| OLED SDA | **PB9** | 软件 IIC，开漏 + 内部上拉 |
| CH340 TX / RX | **PA10 / PA9** | 交叉接，115200 8N1，共地 |
| 按键 KEY_UP | **PA1** | 输入上拉，按下为低（+15°） |
| 按键 KEY_DOWN | **PA2** | 输入上拉，按下为低（−15°） |
| 板载 LED | PC13 | 低电平点亮，500 ms 翻转一次，表示主循环还活着 |

**为什么是这些引脚**：PA0 是 TIM2_CH1，和别的不冲突；OLED 走 PB8/PB9 就把 PB6/PB7（TIM4_CH1/CH2
与 I2C1）完整让出来，作业要求的「别碰 TIM4」自然满足；PA9/PA10 是 USART1；PA13/PA14 留给 SWD
下载口，绝对不占用。`tools/check_ioc.py` 会检查 `.ioc` 里确实没有 PB6/PB7/TIM4。

---

## 3. 参数：PSC 和 ARR 是怎么算出来的

TIM2 挂在 APB1 上。APB1 的分频是 2（36 MHz），但定时器时钟在 APB1 分频≠1 时会被 ×2，
所以：

```
TIM2 时钟 = 36 MHz × 2 = 72 MHz
```

先想清楚一件事：**让 1 个计数正好等于 1 µs**，后面 CCR 就等于脉宽微秒数，全部换算都变简单。

| 参数 | 值 | 怎么来 |
| --- | --- | --- |
| 目标频率 | 50 Hz（周期 20 ms） | 舵机只认这个 |
| 定时器时钟 | **72 MHz** | TIM2 在 APB1，定时器时钟 = APB1 × 2 |
| 1 个计数的时长 | **1 µs** | 计数频率取 1 MHz |
| PSC | **71** | 72 000 000 / 1 000 000 − 1 = 71（不能写 72：分频是 PSC+1） |
| ARR | **19999** | 20 000 µs / 1 µs − 1 = 19999 |

代回公式验一遍：

```
72 000 000 ÷ (71 + 1) ÷ (19 999 + 1) = 72 000 000 ÷ 72 ÷ 20 000 = 50.000 Hz  ✅
```

这也是 `Core/Src/tim.c` 里 `Prescaler = 72 - 1`、`Period = 20000 - 1` 的来历，
`tools/preview_display.py` 会把这条算式再算一遍，`tools/check_ioc.py` 会核对
`.ioc` 与 `tim.c` 是不是同一组数。

---

## 4. 角度 → CCR，以及「别顶到限位」

因为确实是 1 计数 = 1 µs，SG90 的名义关系可以写成一条直线：

```
脉宽[µs] = 500 + 角度 / 180 × 2000        （0° = 0.5 ms，180° = 2.5 ms）
CCR      = 脉宽[µs]
```

限幅分三层，层层都有原因：

1. **0°~180°**（`App_ClampAngle`，`Core/Src/app.c`）：按键连按也不会跑出这个范围。
2. **两端各留 2°**（`SERVO_ANGLE_MARGIN`，Step 4 的 TODO 1）：把 0 和 180 换成 2 和 178，
   换完 0° 代进去是 522 µs。
3. **550~2450 µs**（`SERVO_SAFE_PULSE_MIN/MAX_US`）：9.5 节给的保险区间。真实的 SG90 行程
   比标称窄，给满 500/2500 µs 会「咔咔」顶限位、堵转发热。所以最终 0° 落在 **550 µs**，
   180° 落在 **2450 µs**。

结果（`Core/Src/servo.c` 的 `Servo_AngleToCCR()`）：

| 命令角度 | 0° | 45° | 90° | 135° | 180° |
| --- | --- | --- | --- | --- | --- |
| CCR（= µs） | **550** | 1000 | 1500 | 2000 | **2450** |
| 脉宽 | 0.550 ms | 1.000 ms | 1.500 ms | 2.000 ms | 2.450 ms |

> 注意：显示的 0°~180° 是**命令角度**，机械上会差几度，这几度就是刻意留的余量。
> 目标是「不顶限位」，不是「标定出厂参数」。上电第一个动作就是 0°（550 µs），
> 不会顶到端限位。

---

## 5. OLED 三行格式

坐标是 1 起（`line` 1~4，`column` 1~16），和作业里给的代码完全对应：

| 行 | 内容示例 | 代码 |
| --- | --- | --- |
| 第 1 行 | `Target: 090deg` | `OLED_ShowString(1,1,"Target:")` + `OLED_ShowNum(1,9,angle,3)` + `OLED_ShowString(1,12,"deg")` |
| 第 2 行 | `CCR   : 1500` | `OLED_ShowString(2,1,"CCR   :")` + `OLED_ShowNum(2,9,ccr,4)` |
| 第 3 行 | `Pulse : 1.500ms` | 整数位 1 位 + `.` + 小数位 3 位 + `ms`，全程不打印浮点 |

**刷新策略**：软件 IIC 全屏重画要几十毫秒，主循环里反复刷屏会明显闪。所以驱动里放了一块
128×64 的**帧缓存**（`Core/Src/oled.c`），画字符只改内存并给对应页打「脏」标记，
`OLED_Refresh()` 只把真正变过的页推给屏。角度不变时一帧都不发，屏幕自然不闪。

---

## 6. 主循环：为什么不用 `HAL_Delay(1000)`

作业里说这里用 `HAL_Delay` 也行，但第 3 课已经讲过它的代价：等待期间按不到键、收不了串口、
什么都不能做。所以这里写成了**非阻塞状态机**（`Core/Src/app.c`）：

```
每次 App_Loop():
  1. 采样按键（20 ms 消抖，只在「按下沿」产生一次事件）
  2. 有按键 -> 立刻 ±15°、立刻 Servo_SetAngle、立刻刷新 OLED 和串口，并停止自动序列
  3. 序列还没跑完且距上一步 >= 1000 ms -> 走下一个角度
  4. 每 500 ms 翻转 PC13，做一次心跳
```

序列结束时停在 180°，之后随时可以按键接管；`printf` 在串口上补一行
`--- sequence finished, PA1/PA2 = +/-15 deg ---` 提示已经不考自动序列了。

---

## 7. 串口输出

```
RM-2027 electric control training - homework 4
SG90 on PA0 (TIM2_CH1), 50 Hz PWM
PSC=71  ARR=19999  72MHz/(71+1)=1MHz  1 count=1us  20ms=50Hz
angle sequence: 0 45 90 135 180 degree, 1 s per step
PA1 = +15 deg, PA2 = -15 deg
----------------------------------------------
Target=  0  CCR= 550  Pulse=0.550ms
Target= 45  CCR=1000  Pulse=1.000ms
Target= 90  CCR=1500  Pulse=1.500ms
Target=135  CCR=2000  Pulse=2.000ms
Target=180  CCR=2450  Pulse=2.450ms
--- sequence finished, PA1/PA2 = +/-15 deg ---
Target=165  CCR=2333  Pulse=2.333ms
```

完整的一串（含进阶 A 的按键记录）见 [docs/serial_example.txt](docs/serial_example.txt)，
那是用同一套公式在 PC 上算出来的**预期输出**，用于对照串口助手；实拍截图请自己保存成
`docs/serial.png` 并在本节引用。

实现上做了两件事（`Core/Src/usart.c`）：

* **`_write` 重定向**：GCC / newlib 的 `printf` 走 `_write`，`syscalls.c` 里那份是 `weak` 的，
  这里给一份强定义，直接用 `HAL_UART_Transmit` 阻塞发送（一行 ~40 字节，115200 下不到 4 ms）。
* **`setvbuf(stdout, NULL, _IOLBF, 0)`**：不设的话 stdout 默认整块缓存，`printf` 会攒到 1 KB
  才发出去，串口看上去「半天出一堆」。设成行缓存后每行立刻出去，和 OLED 同步。

---

## 8. 代码结构

```
homework004/
├── homework004.ioc          CubeMX 工程：TIM2_CH1 / USART1 / GPIO，PSC=71 ARR=19999
├── CMakeLists.txt           CLion 模板生成的构建脚本（Core/ 与 Drivers/ 全量 glob，无需改动）
├── README.md                本文件（参数表 / 推导过程 / 验收要点）
├── .gitignore               挡住 build/、cmake-build-*/、.idea/
├── Core/
│   ├── Inc/
│   │   ├── main.h           引脚标签（SERVO_PWM / KEY_UP / KEY_DOWN / OLED_SCL / OLED_SDA / LED）
│   │   ├── tim.h  usart.h   CubeMX 风格的外设头文件
│   │   ├── servo.h          PSC/ARR 常量、脉宽与角度限幅常量
│   │   ├── oled.h           SSD1306 API（1 起的 line / column）
│   │   ├── oledfont.h       8×16 ASCII 字库（8 页/字符，由 tools/gen_oled_font.py 生成）
│   │   ├── bsp_key.h        按键 ID 与消抖接口
│   │   └── app.h            应用层接口
│   └── Src/
│       ├── main.c           HAL_Init → 时钟 72 MHz → GPIO/TIM2/USART1 → App_Init/App_Loop
│       ├── tim.c            TIM2：PWM1 模式、CH1、PSC=71、ARR=19999、PA0 复用输出
│       ├── usart.c          USART1 115200 8N1 + `_write` 重定向 + 行缓存
│       ├── gpio.c           PC13 LED、PA1/PA2 上拉输入、PB8/PB9 开漏（软件 IIC）
│       ├── servo.c          Servo_AngleToCCR / Servo_SetAngle / Servo_Init
│       ├── oled.c           软件 IIC + 帧缓存 + 只刷脏页
│       ├── bsp_key.c        20 ms 消抖状态机，只在按下沿出事件
│       └── app.c            角度序列状态机、三行显示、串口打印、心跳
├── Drivers/                 ST HAL（F1 V1.8.7，含本作业新启用的 TIM / UART 驱动）
├── docs/
│   ├── oled_preview.png     PC 端用同一字库合成的三行显示预览
│   └── serial_example.txt   预期串口输出
├── tests/host/              在 PC 上跑的自动化测试（见第 10 节）
└── tools/
    ├── gen_oled_font.py     由 Consolas 生成 8×16 字库 → Core/Inc/oledfont.h
    ├── preview_display.py   复现显示与串口内容的 PC 模型，生成 docs/ 里的两个文件
    └── check_ioc.py         交叉核对 .ioc 与 C 代码（引脚、PSC/ARR、波特率、禁忌引脚）
```