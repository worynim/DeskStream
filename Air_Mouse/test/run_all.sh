#!/usr/bin/env bash
# Air_Mouse 호스트(g++) 테스트 — Arduino에 의존하지 않는 움직임 계산만 검증한다.
# 사용: bash test/run_all.sh
set -uo pipefail
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ROOT="$(dirname "$HERE")"
BUILD="$HERE/.build"
mkdir -p "$BUILD"
if ! g++ -std=c++17 -O2 -Wall -Wextra -I"$ROOT" "$HERE/test_air.cpp" "$ROOT/air_math.cpp" -o "$BUILD/test_air"; then
  echo "❌ test_air — 빌드 실패"; exit 1
fi
if "$BUILD/test_air"; then echo "✅ test_air"; echo "전체 통과"; else echo "❌ test_air"; exit 1; fi
