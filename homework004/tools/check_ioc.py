#!/usr/bin/env python3
"""Cross-check homework004.ioc against the generated C code.

The .ioc file is what CubeMX opens; it has to describe exactly the hardware the
firmware actually uses.  CubeMX itself is not required for this check, it only
compares the two descriptions:

  * pin / IP list bookkeeping is consistent (Mcu.PinsNb, Mcu.IPNb)
  * every peripheral pin has a signal and every label used by main.h exists
  * TIM2 prescaler / period match Core/Src/tim.c and give exactly 50 Hz
  * USART1 baud rate matches Core/Src/usart.c
  * the forbidden pins of the assignment (PB6/PB7 = TIM4/I2C1) are untouched

Exit code 0 = all checks passed.
"""
import os
import re
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))


def read(path):
    with open(path, "r", encoding="utf-8") as f:
        return f.read()


def parse_ioc(text):
    data = {}
    for raw in text.splitlines():
        line = raw.strip()
        if not line or line.startswith("#"):
            continue
        if "=" not in line:
            continue
        key, value = line.split("=", 1)
        data[key] = value
    return data


def find_single(pattern, text, what):
    matches = re.findall(pattern, text)
    if len(matches) != 1:
        raise SystemExit("FAIL: %s not found exactly once in the source (%d)"
                         % (what, len(matches)))
    return matches[0]


def main():
    errors = []
    ioc_path = os.path.join(ROOT, "homework004.ioc")
    tim_c = read(os.path.join(ROOT, "Core", "Src", "tim.c"))
    usart_c = read(os.path.join(ROOT, "Core", "Src", "usart.c"))
    gpio_c = read(os.path.join(ROOT, "Core", "Src", "gpio.c"))
    main_h = read(os.path.join(ROOT, "Core", "Inc", "main.h"))
    ioc = parse_ioc(read(ioc_path))

    # ---- bookkeeping -------------------------------------------------------
    pins = sorted((int(k[7:]), v) for k, v in ioc.items()
                  if re.fullmatch(r"Mcu\.Pin\d+", k))
    ips = sorted((int(k[6:]), v) for k, v in ioc.items()
                 if re.fullmatch(r"Mcu\.IP\d+", k))
    if int(ioc["Mcu.PinsNb"]) != len(pins):
        errors.append("Mcu.PinsNb=%s but %d Mcu.PinN entries"
                      % (ioc["Mcu.PinsNb"], len(pins)))
    if int(ioc["Mcu.IPNb"]) != len(ips):
        errors.append("Mcu.IPNb=%s but %d Mcu.IPN entries"
                      % (ioc["Mcu.IPNb"], len(ips)))
    for idx, name in pins:
        if idx > 9 and ("Mcu.Pin%d" % (idx - 1)) not in ioc:
            errors.append("pin index %d is not contiguous" % idx)

    pin_names = [name for _, name in pins]
    for ip in ("TIM2", "USART1"):
        if ip not in ioc.values():
            errors.append("%s missing from Mcu.IP list" % ip)

    # ---- every pin has a signal -------------------------------------------
    for name in pin_names:
        if name.startswith("VP_"):
            if ("%s.Signal" % name) not in ioc:
                errors.append("%s has no Signal" % name)
            continue
        if ("%s.Signal" % name) not in ioc:
            errors.append("%s has no Signal" % name)

    # ---- pins that the firmware uses --------------------------------------
    used = {
        "PA0-WKUP": "S_TIM2_CH1_ETR",
        "PA1": "GPIO_Input",
        "PA2": "GPIO_Input",
        "PB8": "GPIO_Output",
        "PB9": "GPIO_Output",
        "PC13-TAMPER-RTC": "GPIO_Output",
        "PA9": "USART1_TX",
        "PA10": "USART1_RX",
        "PA13": "SYS_JTMS-SWDIO",
        "PA14": "SYS_JTCK-SWCLK",
    }
    for pin, signal in used.items():
        if pin not in pin_names:
            errors.append("%s used by the code but not in Mcu.Pin list" % pin)
        elif ioc.get("%s.Signal" % pin) != signal:
            errors.append("%s signal is %r, expected %r"
                          % (pin, ioc.get("%s.Signal" % pin), signal))

    # PB6/PB7 = TIM4_CH1/CH2 and I2C1: the assignment forbids using them
    for forbidden in ("PB6", "PB7", "TIM4"):
        if forbidden in pin_names or forbidden in ioc.values():
            errors.append("%s must not be configured (TIM4/I2C1 conflict)" % forbidden)

    # ---- labels used by main.h exist in the .ioc --------------------------
    labels = dict(re.findall(r"#define\s+(\w+)_Pin\s+GPIO_PIN_(\d+)", main_h))
    for label, number in labels.items():
        found = [name for name in pin_names
                 if ioc.get("%s.GPIO_Label" % name) == label]
        if not found:
            errors.append("main.h defines %s_Pin but no .ioc pin is labelled %s"
                          % (label, label))

    # ---- TIM2 matches tim.c and gives 50 Hz --------------------------------
    psc = int(ioc["TIM2.Prescaler"])
    arr = int(ioc["TIM2.Period"])
    psc_c = int(find_single(r"htim2\.Init\.Prescaler\s*=\s*72\s*-\s*1", tim_c,
                            "TIM2 prescaler in tim.c").split("-")[1])
    if psc != 71 or psc_c != 1:
        errors.append("TIM2.Prescaler is %d, expected 71" % psc)
    if arr != 19999:
        errors.append("TIM2.Period is %d, expected 19999" % arr)
    if not re.search(r"htim2\.Init\.Period\s*=\s*20000\s*-\s*1", tim_c):
        errors.append("tim.c does not set Period = 20000 - 1")
    freq = 72_000_000 / (psc + 1) / (arr + 1)
    if abs(freq - 50.0) > 1e-6:
        errors.append("PSC/ARR give %.3f Hz, expected 50 Hz" % freq)

    # ---- USART1 matches usart.c -------------------------------------------
    baud = int(ioc["USART1.BaudRate"])
    if ("huart1.Init.BaudRate = %d;" % baud) not in usart_c:
        errors.append("USART1.BaudRate is %d but usart.c uses something else" % baud)

    # ---- GPIO modes match gpio.c ------------------------------------------
    for pin, mode in (("PB8", "GPIO_MODE_OUTPUT_OD"), ("PB9", "GPIO_MODE_OUTPUT_OD"),
                      ("PA1", "GPIO_PULLUP"), ("PA2", "GPIO_PULLUP")):
        if ioc.get("%s.GPIO_ModeDefaultPP" % pin, ioc.get("%s.GPIO_PuPd" % pin)) != mode:
            errors.append("%s mode in .ioc is not %s" % (pin, mode))
    if "GPIO_MODE_OUTPUT_OD" not in gpio_c:
        errors.append("gpio.c does not configure the OLED pins as open drain")

    # ---- report ------------------------------------------------------------
    print("ioc pins      :", ", ".join(pin_names))
    print("ioc IPs       :", ", ".join(name for _, name in ips))
    print("TIM2          : PSC=%d ARR=%d -> %.3f Hz, 1 count = %.3f us"
          % (psc, arr, freq, 1e6 / (72_000_000 / (psc + 1))))
    print("USART1        : %d 8N1" % baud)
    print("labels in C   :", ", ".join(sorted(labels)))
    if errors:
        for err in errors:
            print("FAIL:", err)
        return 1
    print("OK: .ioc and C code describe the same hardware")
    return 0


if __name__ == "__main__":
    sys.exit(main())
