// worynim@gmail.com
/**
 * @file note_tracker.cpp
 * @brief 음 추적기 구현
 */
#include "note_tracker.h"

#include <math.h>

namespace tt {

NoteTracker::NoteTracker(const TrackerConfig& cfg) : _cfg(cfg) {
    _noise = _cfg.initialNoise;
    _blockMin = _prevBlockMin = 1e9f;
}

void NoteTracker::reset() {
    _active = false;
    _waiting = false;
    _anchor = _peak = _prevRms = _pending = _candidate = 0.0f;
    _histN = 0;
}

void NoteTracker::setNoiseFloor(float rms) {
    _noise = rms;
    _blockMin = _prevBlockMin = 1e9f;
    _blockCount = 0;
}

void NoteTracker::push(float f) {
    _hist[0] = _hist[1];
    _hist[1] = _hist[2];
    _hist[2] = f;
    if (_histN < 3) _histN++;
}

float NoteTracker::median3() const {
    if (_histN == 1) return _hist[2];
    if (_histN == 2) return 0.5f * (_hist[1] + _hist[2]);
    float a = _hist[0], b = _hist[1], c = _hist[2];
    if (a > b) { float t = a; a = b; b = t; }
    if (b > c) { float t = b; b = c; c = t; }
    if (a > b) { float t = a; a = b; b = t; }
    return b;
}

TrackOut NoteTracker::update(const YinResult& r, float rms) {
    TrackOut out;

    // 잡음 바닥: 블록마다 최소 rms, 직전 블록과 지금 블록 중 작은 값
    if (rms < _blockMin) _blockMin = rms;
    if (++_blockCount >= _cfg.noiseBlockHops) {
        float m = _blockMin < _prevBlockMin ? _blockMin : _prevBlockMin;
        _noise = m < _cfg.maxNoise ? m : _cfg.maxNoise;
        _prevBlockMin = _blockMin;
        _blockMin = 1e9f;
        _blockCount = 0;
    }
    float gate = _noise * _cfg.gateFactor;
    if (gate < _cfg.minGate) gate = _cfg.minGate;
    out.gate = gate;
    out.noiseFloor = _noise;

    const bool loud = rms >= gate;
    const bool onset = loud && rms > _prevRms * _cfg.onsetRatio;
    _prevRms = rms;

    if (!loud) {
        reset();
        _prevRms = rms;
        return out;
    }

    if (onset || (!_active && !_waiting)) {
        // 새로 튕김: 첫 프레임은 직전 줄의 남은 소리나 1/k 값일 수 있어 후보로만 둔다 (실기 p0 2차)
        _active = false;
        _waiting = true;
        _histN = 0;
        _peak = rms;
        _candidate = r.voiced ? r.freqHz : 0.0f;
        _prevRms = rms;
        return out;
    }

    if (_waiting) {
        // 확인 프레임: 후보와 같은 음이면 그 음, 정수배 관계면 높은 쪽(낮은 쪽은 1/k 오판), 아니면 새 값을 후보로
        if (!r.voiced) {
            if (rms > _peak) _peak = rms;
            return out;
        }
        float f = r.freqHz;
        bool ok = false;
        if (_candidate > 0.0f) {
            float hi = f > _candidate ? f : _candidate;
            float lo = f > _candidate ? _candidate : f;
            float ratio = hi / lo;
            int k = (int)lroundf(ratio);
            if (ratio <= _cfg.sameNoteRatio) {
                ok = true;
            } else if (k >= 2 && k <= 5 && fabsf(ratio - (float)k) / (float)k < _cfg.subTolerance) {
                f = hi;
                ok = true;
            }
        }
        if (!ok) {
            _candidate = f;
            if (rms > _peak) _peak = rms;
            return out;
        }
        _candidate = 0.0f;
        _waiting = false;
        _active = true;
        _anchor = f;
        _pending = 0.0f;
        push(f);
        if (rms > _peak) _peak = rms;
        out.active = true;
        out.freqHz = f;
        return out;
    }

    if (rms > _peak) _peak = rms;
    if (rms < _peak * _cfg.releaseRatio) {
        reset();
        _prevRms = rms;
        return out;
    }

    if (r.voiced) {
        float f = r.freqHz;
        float ratio = _anchor / f;
        int k = (int)lroundf(ratio);
        if (k >= 2 && k <= 5 && fabsf(ratio - (float)k) / (float)k < _cfg.subTolerance) {
            f *= (float)k;  // 1/k로 떨어진 결과를 원래 옥타브로
            out.corrected = true;
        }
        float rel = f > _anchor ? f / _anchor : _anchor / f;
        if (rel <= _cfg.sameNoteRatio) {
            push(f);
            _pending = 0.0f;
        } else {
            // 튕김 없이 다른 음: 2홉 연속 같은 후보일 때만 바꾼다
            float prel = (_pending > 0) ? (f > _pending ? f / _pending : _pending / f) : 99.0f;
            if (prel <= _cfg.sameNoteRatio) {
                _anchor = f;
                _histN = 0;
                push(f);
                _pending = 0.0f;
            } else {
                _pending = f;
            }
        }
    }

    out.active = _histN > 0;
    out.freqHz = out.active ? median3() : 0.0f;
    return out;
}

}  // namespace tt
