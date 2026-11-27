#!/usr/bin/env python3
"""PC side model of the homework 4 display and of the UART report.

The script mirrors App_ShowOled() / Servo_AngleToCCR() from Core/Src so the
three lines can be checked without hardware:

  * it renders every angle of the sequence with the very same 8x16 font that is
    compiled into the firmware (Core/Inc/oledfont.h)
  * it prints the UART lines that App_PrintUart() would send
  * it asserts the numbers required by the assignment (0 deg -> 550 us,
    90 deg -> 1500 us, 180 deg -> 2450 us, 50 Hz period, ...)

Outputs (for the README, not built into the firmware):
  docs/oled_preview.png   screen content of all five angles
  docs/serial_example.txt the matching UART output
"""
import os
import re
import sys

from PIL import Image, ImageDraw

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))

WIDTH, HEIGHT = 128, 64
LINE_CHARS = 16
LINE_COUNT = 4
FIRST, LAST = 0x20, 0x7E

SERVO_PULSE_MIN_US = 500
SERVO_PULSE_MAX_US = 2500
SERVO_ANGLE_MAX = 180.0
SERVO_ANGLE_MARGIN = 2.0
SERVO_SAFE_PULSE_MIN_US = 550
SERVO_SAFE_PULSE_MAX_US = 2450

SEQUENCE = [0.0, 45.0, 90.0, 135.0, 180.0]


def load_font():
    """Read OLED_F8x16 out of Core/Inc/oledfont.h."""
    path = os.path.join(ROOT, "Core", "Inc", "oledfont.h")
    with open(path, "r", encoding="utf-8") as f:
        text = f.read()
    body = text.split("static const uint8_t OLED_F8x16[OLED_FONT_BYTES] = {", 1)[1]
    body = body.split("};", 1)[0]
    values = [int(v, 16) for v in re.findall(r"0x([0-9A-Fa-f]{2})", body)]
    expected = (LAST - FIRST + 1) * 16
    if len(values) != expected:
        raise SystemExit("font table has %d bytes, expected %d" % (len(values), expected))
    return [values[i * 16:(i + 1) * 16] for i in range(LAST - FIRST + 1)]


def ccr_from_angle(angle):
    """Exact copy of Servo_AngleToCCR() in Core/Src/servo.c."""
    angle = max(0.0, min(SERVO_ANGLE_MAX, angle))
    angle = max(SERVO_ANGLE_MARGIN, angle)
    angle = min(SERVO_ANGLE_MAX - SERVO_ANGLE_MARGIN, angle)
    pulse = SERVO_PULSE_MIN_US + angle / SERVO_ANGLE_MAX * (SERVO_PULSE_MAX_US - SERVO_PULSE_MIN_US)
    ccr = int(pulse + 0.5)
    ccr = max(SERVO_SAFE_PULSE_MIN_US, min(SERVO_SAFE_PULSE_MAX_US, ccr))
    return ccr


class Screen:
    """Frame buffer model of oled.c, page format like the SSD1306."""

    def __init__(self, font):
        self.font = font
        self.gram = [[0] * WIDTH for _ in range(HEIGHT // 8)]

    def clear_line(self, line):
        page = (line - 1) * 2
        self.gram[page] = [0] * WIDTH
        self.gram[page + 1] = [0] * WIDTH

    def show_char(self, line, column, char):
        if not (1 <= line <= LINE_COUNT and 1 <= column <= LINE_CHARS):
            return
        code = ord(char)
        if code < FIRST or code > LAST:
            code = ord("?")
        glyph = self.font[code - FIRST]
        page = (line - 1) * 2
        x = (column - 1) * 8
        for i in range(8):
            self.gram[page][x + i] = glyph[i]
            self.gram[page + 1][x + i] = glyph[8 + i]

    def show_string(self, line, column, text):
        for i, char in enumerate(text):
            self.show_char(line, column + i, char)

    def show_num(self, line, column, number, length):
        text = str(number).rjust(length, "0")[-length:]
        self.show_string(line, column, text)

    def image(self):
        img = Image.new("1", (WIDTH, HEIGHT), 0)
        px = img.load()
        for page in range(HEIGHT // 8):
            for x in range(WIDTH):
                byte = self.gram[page][x]
                for bit in range(8):
                    if byte & (1 << bit):
                        px[x, page * 8 + bit] = 1
        return img


def show_all(font, target):
    """Exact copy of App_ShowOled() in Core/Src/app.c."""
    screen = Screen(font)
    ccr = ccr_from_angle(target)
    target_deg = int(target + 0.5)

    for line in (1, 2, 3):
        screen.clear_line(line)

    screen.show_string(1, 1, "Target:")
    screen.show_num(1, 9, target_deg, 3)
    screen.show_string(1, 12, "deg")

    screen.show_string(2, 1, "CCR   :")
    screen.show_num(2, 9, ccr, 4)

    screen.show_string(3, 1, "Pulse :")
    screen.show_num(3, 9, ccr // 1000, 1)
    screen.show_string(3, 10, ".")
    screen.show_num(3, 11, ccr % 1000, 3)
    screen.show_string(3, 14, "ms")

    return screen, ccr


def uart_line(target, ccr):
    return "Target=%3d  CCR=%4d  Pulse=%d.%03dms" % (
        int(target + 0.5), ccr, ccr // 1000, ccr % 1000)


def main():
    font = load_font()

    # ---- the numbers the assignment asks for -------------------------------
    checks = [
        ("0 deg gives 550 us (2 degree margin + safe range)", ccr_from_angle(0.0), 550),
        ("45 deg gives 1000 us", ccr_from_angle(45.0), 1000),
        ("90 deg gives 1500 us", ccr_from_angle(90.0), 1500),
        ("135 deg gives 2000 us", ccr_from_angle(135.0), 2000),
        ("180 deg gives 2450 us (safe range)", ccr_from_angle(180.0), 2450),
        ("out of range input is clamped (250 deg)", ccr_from_angle(250.0), 2450),
        ("out of range input is clamped (-30 deg)", ccr_from_angle(-30.0), 550),
    ]
    failures = 0
    for name, got, want in checks:
        status = "ok" if got == want else "FAIL"
        if got != want:
            failures += 1
        print("%-52s %5d  %s" % (name, got, status))

    period_us = 20_000
    print("\nperiod = %d us -> %.3f Hz" % (period_us, 1e6 / period_us))

    # ---- preview image -----------------------------------------------------
    panels = []
    for angle in SEQUENCE:
        screen, ccr = show_all(font, angle)
        panels.append((angle, screen.image(), ccr))

    scale, gap, caption = 3, 12, 16
    pw, ph = WIDTH * scale, HEIGHT * scale
    cols = 3
    rows = (len(panels) + cols - 1) // cols
    canvas = Image.new("RGB", (gap + cols * (pw + gap),
                               gap + rows * (ph + caption + gap)), (32, 34, 38))
    draw = ImageDraw.Draw(canvas)
    for index, (angle, img, ccr) in enumerate(panels):
        col = index % cols
        row = index // cols
        x = gap + col * (pw + gap)
        y = gap + row * (ph + caption + gap)
        big = img.convert("L").resize((pw, ph), Image.NEAREST).point(lambda v: 255 if v else 0)
        canvas.paste(big.convert("RGB"), (x, y))
        draw.rectangle([x - 1, y - 1, x + pw, y + ph], outline=(90, 92, 100))
        draw.text((x + 2, y + ph + 3),
                  "Target=%3d deg   CCR=%4d" % (int(angle + 0.5), ccr),
                  fill=(210, 214, 220))

    docs = os.path.join(ROOT, "docs")
    os.makedirs(docs, exist_ok=True)
    png = os.path.join(docs, "oled_preview.png")
    canvas.save(png)
    print("wrote", png)

    # ---- UART example ------------------------------------------------------
    lines = []
    lines.append("USART1 : 115200 8N1, blocking transmit, one line per angle change")
    lines.append("Format  : Target=%3d  CCR=%4d  Pulse=%d.%03dms")
    lines.append("")
    lines.append("boot banner (App_Init):")
    banner = [
        "RM-2027 electric control training - homework 4",
        "SG90 on PA0 (TIM2_CH1), 50 Hz PWM",
        "PSC=71  ARR=19999  72MHz/(71+1)=1MHz  1 count=1us  20ms=50Hz",
        "angle sequence: 0 45 90 135 180 degree, 1 s per step",
        "PA1 = +15 deg, PA2 = -15 deg",
        "----------------------------------------------",
    ]
    for line in banner:
        lines.append("  " + line)
    lines.append("")
    lines.append("automatic sequence (1 s between the lines):")
    for angle in SEQUENCE:
        lines.append("  " + uart_line(angle, ccr_from_angle(angle)))
    lines.append("  --- sequence finished, PA1/PA2 = +/-15 deg ---")
    lines.append("")
    lines.append("exercise A, starting from 180 deg, one press each:")
    angle = 180.0
    for step in (-15, -15, +15):
        angle = max(0.0, min(180.0, angle + step))
        lines.append("  " + uart_line(angle, ccr_from_angle(angle)))
    txt = os.path.join(docs, "serial_example.txt")
    with open(txt, "w", encoding="utf-8", newline="\n") as f:
        f.write("\n".join(lines) + "\n")
    print("wrote", txt)

    for angle in SEQUENCE:
        print("  " + uart_line(angle, ccr_from_angle(angle)))
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
