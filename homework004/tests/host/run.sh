#!/usr/bin/env bash
# Compile the control logic of homework 4 for the PC and run the checks.
#
#   ./tests/host/run.sh
#
# The real app.c / servo.c / bsp_key.c are compiled unchanged; only the HAL,
# the OLED driver and the UART retarget are replaced by the stubs in this
# directory.  Exit code 0 means every check passed.
set -u

cd "$(dirname "$0")/../.." || exit 1

CC=${CC:-gcc}
OUT=tests/host/host_test.exe

$CC -std=c11 -Wall -Wextra -Werror -O1 \
    -Itests/host -ICore/Inc \
    Core/Src/app.c Core/Src/servo.c Core/Src/bsp_key.c \
    tests/host/hal_stub.c tests/host/fake_oled.c tests/host/fake_uart.c \
    tests/host/test_main.c \
    -o "$OUT" || exit 1

# run from tests/host so host_stdout.log stays next to the test binary
(cd tests/host && ./host_test.exe)
status=$?

exit $status
