// worynim@gmail.com
/**
 * @file fluid.h
 * @brief 기울기 알갱이 유체 시뮬레이션 (순수 C++, 정수 연산만)
 * @details 모드가 두 갈래다.
 *          [모래·꿀] 수조(kWorldW x kWorldH 픽셀)의 한 칸에 알갱이는 하나만 들어간다. 단계마다:
 *            1. 속도에 중력·흔들림을 더하고 감쇠·최대 속력을 적용한다 (Q8).
 *            2. 1px 이하 조각으로 나눠 옮긴다. 막혔으면 한 축씩 옮겨 보고, 그래도 막히면 튕기고 멈춘다.
 *            3. 중력 쪽 칸이 막혀 있으면 비스듬히 아래(모래 더미 경사)·옆으로 미끄러진다.
 *               두 방향 중 어느 쪽으로 갈지는 중력의 옆 성분 쪽에 무게를 두고 무작위로 고른다.
 *          [물] FLIP (flip.h). 알갱이를 모두 막힘 없이 움직인 뒤, 겹친 알갱이만 가까운 빈칸으로 옮기고
 *               (claimCells), 격자 압력이 속도를 고친다. 움직이는 도중에 막으면 줄지어 막혀 압력 흐름이 생기지 않는다.
 *          화면 사이 틈(보이지 않는 칸)도 수조의 일부다 — 그리기만 하지 않는다.
 */
#ifndef TILT_FLUID_FLUID_H
#define TILT_FLUID_FLUID_H

#include <stdint.h>
#include "config.h"
#include "flip.h"

namespace tf {

struct Particle {
    int32_t x, y;     ///< Q8 위치 (x >> 8 = 픽셀 열)
    int16_t vx, vy;   ///< Q8 속도 (px/단계)
};

class Fluid {
public:
    explicit Fluid(uint32_t seed = 1);

    /** 난수 씨앗을 바꾼다 (객체가 커서 새로 만들어 대입하지 않고 이것을 쓴다) */
    void seed(uint32_t s) { _rng = s ? s : 1; }
    /** 알갱이를 모두 지운다 */
    void clear();
    /** 알갱이 수를 맞춘다. 늘리면 수조 위쪽 빈칸에 무작위로 넣고, 줄이면 마지막 것부터 뺀다 */
    void setCount(int n);
    /** 모든 알갱이를 수조 전체의 무작위 빈칸으로 다시 뿌린다 (속도 0) */
    void pour();
    /** 특정 칸에 알갱이 하나 (테스트·배치용). 칸이 차 있거나 밖이거나 가득이면 false */
    bool place(int px, int py);
    /** 모든 알갱이에 ±strength(Q8) 무작위 속도를 더한다 */
    void shake(int strength);

    /** 물에서 다른 모드로 바뀌면 겹친 알갱이를 가까운 빈칸으로 옮겨 한 칸에 하나로 되돌린다 */
    void setMode(Mode m);
    Mode mode() const { return _mode; }

    /**
     * @brief 물리 한 단계
     * @param ax, ay 수조 좌표의 가속도 (Q8 g, 256 = 1g — 오른쪽·아래가 +)
     */
    void step(int ax, int ay);
    /** 한 프레임: 모드의 steps만큼 step() */
    void update(int ax, int ay) {
        for (int s = 0; s < kModes[(int)_mode].steps; s++) step(ax, ay);
    }

    int count() const { return _count; }
    const FlipGrid& flipGrid() const { return _flip; }
    const Particle& particle(int i) const { return _p[i]; }
    static constexpr int kRowBytes = (kWorldW + 7) / 8;
    /**
     * @brief 그릴 픽셀 비트맵 (줄마다 kRowBytes, 비트 i = x & 7)
     * @details 물은 알갱이 사이에 낀 한 픽셀 틈(좌우 또는 위아래가 모두 찬 빈 픽셀)을 채워 그린다.
     *          알갱이는 물의 표본일 뿐이라, 한 픽셀 틈은 물 속 빈 공간이 아니라 표본 사이 간격이다.
     */
    void drawMask(uint8_t out[kWorldH][kRowBytes]) const;
    /** 칸이 차 있는가 (수조 밖은 벽 = 참). 물 모드에서는 겹친 알갱이가 한 칸을 함께 쓸 수 있다 */
    bool occupied(int px, int py) const;

private:
    void setCell(int px, int py, bool on);
    uint32_t rnd();
    /** 0~n-1 (나눗셈 대신 곱셈 상위 32비트 — C3의 나눗셈은 느리다) */
    int rndRange(int n) { return (int)(((uint64_t)rnd() * (uint32_t)n) >> 32); }
    bool addRandom(int maxY);
    void move(Particle& p, int32_t nx, int32_t ny);
    bool advance(Particle& p, int32_t nx, int32_t ny, int& vx, int& vy, uint8_t bounce);
    void slide(Particle& p, int ox, int oy, int gx, int gy, const ModeParams& mp);

    void stepFlip(int ax, int ay, const ModeParams& mp);
    void claimCells();
    void separate();

    uint8_t _grid[kWorldH][kRowBytes];
    Particle _p[kMaxParticles];
    int _count = 0;
    Mode _mode = Mode::Water;
    uint32_t _rng;
    bool _reverse = false;   ///< 단계마다 처리 순서를 뒤집어 한쪽으로 쏠리지 않게

    int _lastAx = 0, _lastAy = 0;   ///< 물: 지난 단계 기울기
    uint16_t _calmSteps = 0;       ///< 물: 기울기가 그대로인 단계 수
    uint8_t _spray[kMaxParticles] = {};   ///< 물: 홀로 튄 물방울 (둘레 5x5픽셀이 빔)
    FlipGrid _flip;          ///< 물 압력 격자 (약 80KB)
};

}  // namespace tf

#endif
