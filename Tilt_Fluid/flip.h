// worynim@gmail.com
/**
 * @file flip.h
 * @brief 물 모드용 FLIP/PIC 격자 (순수 C++, 정수 연산만)
 * @details Matthias Müller의 "Ten Minute Physics — FLIP Water Simulator" 흐름을 고정소수점으로 옮겼다.
 *          알갱이가 움직인 뒤 한 단계마다:
 *            1. toGrid():      알갱이 속도를 엇갈린 격자(MAC) 면에 쌍선형 가중으로 모은다. 칸 종류(벽·물·공기)를 정한다.
 *            2. solve():       물 칸마다 "들어온 만큼 나간다"(발산 0)가 되도록 면 속도를 고친다 (가우스-자이델 + 과완화,
 *                              지난 단계 압력에서 시작).
 *                              알갱이가 몰린 칸은 더 밀어내 부피를 지킨다 (밀도 보정).
 *            3. toParticles(): 격자 속도 변화량을 알갱이에 돌려준다 (FLIP 0.9 + PIC 0.1).
 *          이것이 "압력" 역할을 해서, 한쪽을 밀면 물 전체가 함께 밀리고 출렁인다.
 *          알갱이끼리 겹치지 않게 하는 것(뮐러의 pushParticlesApart)은 Fluid의 "한 픽셀에 하나" 격자가 맡는다.
 *
 *          단위: 알갱이 위치 Q8 px, 속도 Q8 px/단계. 격자 칸 = kCell px, 바깥 한 칸은 벽.
 */
#ifndef TILT_FLUID_FLIP_H
#define TILT_FLUID_FLIP_H

#include <stdint.h>
#include "config.h"

namespace tf {

struct Particle;

class FlipGrid {
public:
    static constexpr int kCell = 4;                       ///< 격자 칸 크기 (px). 한 칸에 알갱이 최대 16개
    static constexpr int kNX = kWorldW / kCell + 2;       ///< 148 (양옆 벽 포함)
    static constexpr int kNY = kWorldH / kCell + 2;       ///< 18
    static constexpr int kFaces = (kNX + 1) * (kNY + 1);  ///< 면 배열 크기 (u·v 같은 크기로)

    /** 알갱이 속도를 격자로. 칸 종류와 칸별 알갱이 수도 이때 정한다. spray[k]가 1인 알갱이(홀로 튄 물방울)는 뺀다 */
    void toGrid(const Particle* p, int n, const uint8_t* spray);
    /** 발산 0 조건을 iters번 풀어 면 속도를 고친다 */
    void solve(int iters, int restDensity);
    /** 격자 속도를 알갱이로. flip = FLIP 비율 (/256, 나머지는 PIC). spray[k]가 1인 알갱이는 제 속도 그대로 */
    void toParticles(Particle* p, int n, int flip, const uint8_t* spray) const;

    int fluidCells() const { return _nFluid; }
    /** 물 칸 발산의 절댓값 최대 (Q8 px/단계) — 풀기가 수렴했는지 시험용 */
    int32_t maxDivergence() const;

private:
    enum : uint8_t { AIR = 0, FLUID = 1, SOLID = 2 };
    static int cell(int i, int j) { return j * kNX + i; }
    static int face(int i, int j) { return j * (kNX + 1) + i; }

    int32_t _u[kFaces], _v[kFaces];     ///< 면 속도 (Q8 px/단계). u(i,j) = 칸 (i-1,j)와 (i,j) 사이
    int32_t _pu[kFaces], _pv[kFaces];   ///< 풀기 전 속도 (FLIP 변화량용)
    int32_t _wu[kFaces], _wv[kFaces];   ///< 모을 때 가중치 합
    uint8_t _type[kNX * kNY];
    uint8_t _count[kNX * kNY];          ///< 칸별 알갱이 수 (밀도)
    int32_t _press[kNX * kNY] = {};     ///< 칸별 누적 압력 (다음 단계 시작값)
    uint16_t _fluid[kNX * kNY];         ///< 물 칸 목록 (풀기는 물 칸만 돈다)
    uint16_t _fluidFace[kNX * kNY];     ///< 그 칸의 왼쪽 u·위쪽 v 면 번호 (풀기에서 나눗셈을 피한다)
    uint8_t _validU[kFaces], _validV[kFaces];   ///< 물에 닿은 면 (격자→알갱이에서 쓴다)
    int _nFluid = 0;
};

}  // namespace tf

#endif
