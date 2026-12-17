#!/usr/bin/env sh
set -eu
cd "$(dirname "$0")/.."
mkdir -p build
cc -std=c11 -Wall -Wextra -Werror -pedantic \
   -Iinclude -Ilib/dsp_logic test/test_dsp/test_main.c lib/dsp_logic/dsp_logic.c lib/dsp_logic/sample_window.c \
   -lm -o build/test_dsp
./build/test_dsp
