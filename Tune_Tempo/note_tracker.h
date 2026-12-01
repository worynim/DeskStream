// worynim@gmail.com
/**
 * @file note_tracker.h
 * @brief YIN 결과를 튜너 표시값으로 다듬는 음 추적기 (Arduino 의존 없음)
 * @details 실기 p0 시험(2026-12-01)에서 확인한 문제를 막는다.
 *          - 줄 진동이 잦아들면 YIN이 1/2~1/5 주파수(A2→A1, B3→B1, E4→C2)를 고른다
 *            → 튕긴 순간 잡은 음의 정확히 1/k이면 k배로 되돌리고, 다른 음은 2홉 연속일 때만 바꾼다.
 *          - 조용할 때도 잡음이 음으로 잡힌다 → 잡음 바닥을 스스로 재서 문턱값 아래는 무시한다.
 *          - 소리가 튕긴 순간 크기의 releaseRatio 아래로 떨어지면 표시를 멈춘다.
 *          - 튕긴 첫 프레임에 직전 줄 음·1/k 값이 섞인다 → 첫 프레임은 후보, 다음 프레임과 맞을 때 표시한다.
 */
#pragma once
#include <stdint.h>

#include "pitch_yin.h"

namespace tt {

struct TrackerConfig {
    float gateFactor = 2.5f;     ///< 문턱값 = 잡음 바닥 × 이 값
    float minGate = 20.0f;       ///< 문턱값 하한 (rms, 16kHz 샘플 LSB)
    float onsetRatio = 1.6f;     ///< 직전 홉보다 이 배 이상 커지면 새로 튕긴 것으로 본다
    float releaseRatio = 0.2f;   ///< 최대 크기의 이 비율 아래로 떨어지면 멈춘다
    float subTolerance = 0.03f;  ///< 1/k 판정 허용 오차 (3% ≈ 50센트)
    float sameNoteRatio = 1.06f; ///< 이 비율 안이면 같은 음 (약 1반음)
    int noiseBlockHops = 32;     ///< 잡음 바닥 블록 길이 (32홉 ≈ 1초)
    float initialNoise = 15.0f;  ///< 첫 블록이 끝나기 전 잡음 바닥 가정값
    float maxNoise = 40.0f;      ///< 오래 연주해 최솟값이 신호가 돼도 잡음 바닥은 이 값을 넘지 않는다
};

struct TrackOut {
    bool active = false;   ///< 표시할 음이 있는가
    float freqHz = 0.0f;   ///< 다듬은 주파수 (최근 3개 메디안)
    bool corrected = false;///< 이번 홉에 1/k 보정을 했는가
    float gate = 0.0f;     ///< 지금 문턱값
    float noiseFloor = 0.0f;
};

class NoteTracker {
public:
    explicit NoteTracker(const TrackerConfig& cfg = TrackerConfig());
    TrackOut update(const YinResult& r, float rms);
    void reset();
    /** @brief 잡음 측정 결과로 잡음 바닥을 직접 정한다 (BTN2) */
    void setNoiseFloor(float rms);

private:
    float median3() const;
    void push(float f);

    TrackerConfig _cfg;
    // 잡음 바닥: 두 블록의 최솟값
    float _blockMin;
    float _prevBlockMin;
    int _blockCount = 0;
    float _noise;

    bool _active = false;
    bool _waiting = false;   ///< 튕긴 뒤 확인 프레임을 기다리는 중
    float _anchor = 0.0f;    ///< 튕긴 순간 잡은 음 (1/k 판정 기준)
    float _peak = 0.0f;
    float _prevRms = 0.0f;
    float _pending = 0.0f;   ///< 다른 음 후보 (2홉 연속 확인용)
    float _candidate = 0.0f; ///< 튕긴 첫 프레임 값 (다음 프레임으로 확인)
    float _hist[3] = {0, 0, 0};
    int _histN = 0;
};

}  // namespace tt
