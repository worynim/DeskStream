// worynim@gmail.com
/**
 * @file instruments.h
 * @brief 악기 프리셋과 줄 번호 판정 (Arduino 의존 없음)
 * @details 줄 번호는 악기 관례대로 가장 가는(높은) 줄이 1번이다.
 *          기타 6번 = E2 … 1번 = E4, 우쿨렐레 4번 = G4 … 1번 = A4 (리엔트런트 하이 G).
 */
#pragma once
#include <stdint.h>

namespace tt {

enum class Preset : uint8_t { Chromatic = 0, Guitar, Bass, Ukulele, Violin, Count };

struct Instrument {
    const char* name;      ///< 화면 표시용 (영문 대문자)
    uint8_t stringCount;   ///< 0 = 크로매틱
    int8_t midi[6];        ///< 줄 MIDI 번호, [0] = 1번 줄(가장 높은 음)
};

const Instrument& instrument(Preset p);
Preset nextPreset(Preset p);

struct StringMatch {
    int index = -1;        ///< midi[] 인덱스 (-1 = 크로매틱)
    int stringNo = 0;      ///< 1부터 (0 = 크로매틱)
    int midi = 0;          ///< 맞출 목표 음
    float cents = 0.0f;    ///< 목표 음 대비 센트 (±50을 넘을 수 있다)
};

/**
 * @brief 주파수에 가장 가까운 줄을 고른다 (센트 거리 기준).
 * @details 크로매틱이면 가장 가까운 평균율 음. 줄 사이 경계는 두 줄 음의 가운데(센트)다.
 */
StringMatch matchString(Preset p, float freqHz, float a4Hz);

/** @brief 음이름 (C, C#, …), 옥타브 (A4 → 4) */
const char* noteName(int midi);
int noteOctave(int midi);

}  // namespace tt
