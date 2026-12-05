#!/usr/bin/env bash
# Morse_Trainer 호스트(g++) 테스트 — Arduino에 의존하지 않는 로직만 검증한다.
# 사용: bash test/run_all.sh
set -uo pipefail

HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ROOT="$(dirname "$HERE")"
BUILD="$HERE/.build"
mkdir -p "$BUILD"

# 테스트 이름 | 링크할 순수 모듈 .cpp (ROOT 기준)
TESTS=(
  "test_morse|morse_code.cpp"
  "test_keyer|keyer.cpp morse_code.cpp"
  "test_practice|practice.cpp"
  "test_text_log|text_log.cpp"
  "test_words|word_list.cpp word_practice.cpp morse_code.cpp"
)

fail=0
for entry in "${TESTS[@]}"; do
  name="${entry%%|*}"
  deps="${entry#*|}"
  srcs=("$HERE/$name.cpp")
  for d in $deps; do srcs+=("$ROOT/$d"); done
  if ! g++ -std=c++17 -O2 -Wall -Wextra -I"$ROOT" "${srcs[@]}" -o "$BUILD/$name"; then
    echo "❌ $name — 빌드 실패"; fail=$((fail + 1)); continue
  fi
  if "$BUILD/$name"; then echo "✅ $name"; else echo "❌ $name"; fail=$((fail + 1)); fi
done

[ "$fail" -eq 0 ] && echo "전체 통과" || { echo "실패 $fail개"; exit 1; }
