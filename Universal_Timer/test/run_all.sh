#!/usr/bin/env bash
# Universal_Timer 호스트(g++) 테스트 — TimerLogic을 stub/의 Arduino·Preferences 대역으로 빌드해 검증한다.
# 사용: bash test/run_all.sh
set -uo pipefail

HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ROOT="$(dirname "$HERE")"
BUILD="$HERE/.build"
mkdir -p "$BUILD"

if ! g++ -std=c++17 -O2 -Wall -Wextra -I"$HERE/stub" -I"$ROOT" "$HERE/test_timer_logic.cpp" "$ROOT/TimerLogic.cpp" \
    -o "$BUILD/test_timer_logic"; then
  echo "❌ test_timer_logic — 빌드 실패"; exit 1
fi
if "$BUILD/test_timer_logic"; then echo "✅ test_timer_logic"; echo "전체 통과"; else echo "❌ test_timer_logic"; exit 1; fi
