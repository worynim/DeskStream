#!/usr/bin/env bash
# Tune_Tempo 순수 로직 호스트 테스트 (g++ C++17)
# 사용: bash Tune_Tempo/test/run_all.sh   (경로에 공백이 있어도 된다)
set -euo pipefail
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
SRC="$(dirname "$HERE")"
OUT="$(mktemp -d)"
CXX=(g++ -std=c++17 -O2 -Wall -Wextra "-I$SRC")
"${CXX[@]}" "$HERE/test_pitch.cpp" "$SRC/pitch_yin.cpp" "$SRC/note_math.cpp" "$SRC/fir_decimator.cpp" -o "$OUT/test_pitch"
"${CXX[@]}" "$HERE/test_tracker.cpp" "$SRC/note_tracker.cpp" "$SRC/pitch_yin.cpp" -o "$OUT/test_tracker"
"${CXX[@]}" "$HERE/test_app_logic.cpp" "$SRC/instruments.cpp" "$SRC/metronome.cpp" "$SRC/note_math.cpp" -o "$OUT/test_app_logic"
"$OUT/test_pitch"
"$OUT/test_tracker"
"$OUT/test_app_logic"
