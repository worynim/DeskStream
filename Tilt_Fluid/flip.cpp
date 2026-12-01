// worynim@gmail.com
/**
 * @file flip.cpp
 * @brief 물 모드용 FLIP/PIC 격자 구현 (flip.h 참조)
 */
#if defined(__GNUC__) && !defined(__clang__)
#pragma GCC optimize("O2")
#endif
#include "flip.h"
#include <string.h>
#include "fluid.h"

namespace tf {

namespace {
static_assert(FlipGrid::kCell == 4, "격자 좌표 변환이 >> 2를 쓴다");

/** 알갱이 위치(Q8 px) → 격자 좌표(Q8 칸). 바깥 벽 한 칸만큼 민다 */
inline int32_t toCellQ8(int32_t q) { return (q >> 2) + 256; }

constexpr int kOverRelax = 384;   ///< 과완화 1.5 (Q8). 1.9는 지난 압력에서 시작할 때 출렁임이 오래 남았다
/** 과완화 / 열린 면 수 (Q8) */
constexpr int32_t kRecip[5] = {0, kOverRelax, kOverRelax / 2, kOverRelax / 3, kOverRelax / 4};
constexpr int kStiffness = 32;    ///< 기준보다 알갱이가 하나 많을 때 더 밀어내는 속도 (Q8 px/단계)
constexpr int kFillBelow = 13;    ///< 물 속 칸 알갱이가 이보다 적으면 끌어모은다 (꽉 참 = 16)
constexpr int kFillStiffness = 24;   ///< 하나 모자랄 때 끌어모으는 속도 (Q8 px/단계)

/** 256으로 나누며 반올림 (>> 8만 쓰면 음수 쪽으로 치우쳐 평평해도 물이 한쪽으로 흐른다) */
inline int32_t div256(int32_t v) { return (v + 128) >> 8; }

/** 65536 / w (w = 1~256) */
struct RecipTable {
    uint32_t v[257];
    constexpr RecipTable() : v() {
        for (int w = 1; w <= 256; w++) v[w] = 65536u / w;
    }
};
constexpr RecipTable kRecipTable;
constexpr const uint32_t* kRecipW = kRecipTable.v;

inline int32_t clamp16(int32_t v) { return v < -32767 ? -32767 : (v > 32767 ? 32767 : v); }
}  // namespace

void FlipGrid::toGrid(const Particle* p, int n, const uint8_t* spray) {
    // 알갱이가 있는 칸 줄 범위 ±1만 다룬다 (얕게 깔린 물은 18줄 중 3~4줄). 범위 밖 값은 읽지 않는다:
    // 모으기·풀기·돌려주기가 모두 알갱이 칸과 그 이웃 줄만 보기 때문이다.
    int jmin = kNY, jmax = 0;
    for (int k = 0; k < n; k++) {
        const int j = toCellQ8(p[k].y) >> 8;
        if (j < jmin) jmin = j;
        if (j > jmax) jmax = j;
    }
    if (n == 0) jmin = jmax = 1;
    const int ja = jmin - 1, jb = jmax + 1;   // 0 ~ kNY-1 (바깥 벽 줄)
    const int f0 = face(0, ja), f1 = face(0, jb + 1);   // 면 줄 ja..jb
    memset(_u + f0, 0, (f1 - f0) * sizeof(int32_t));
    memset(_v + f0, 0, (f1 - f0) * sizeof(int32_t));
    memset(_wu + f0, 0, (f1 - f0) * sizeof(int32_t));
    memset(_wv + f0, 0, (f1 - f0) * sizeof(int32_t));
    for (int j = ja; j <= jb; j++) {
        for (int i = 0; i < kNX; i++) {
            const int c = cell(i, j);
            _type[c] = (i == 0 || j == 0 || i == kNX - 1 || j == kNY - 1) ? SOLID : AIR;
            _count[c] = 0;
        }
    }
    // 범위 밖 줄의 압력은 지운다 (물이 떠난 칸에 남은 압력이 나중에 다시 적용되지 않게)
    memset(_press, 0, cell(0, ja) * sizeof(int32_t));
    memset(_press + cell(0, jb + 1), 0, (kNX * kNY - cell(0, jb + 1)) * sizeof(int32_t));

    // 쌍선형 가중으로 네 면에 나눠 담는다
    auto splat = [](int32_t* arr, int32_t* wsum, int32_t fx, int32_t fy, int32_t vel) {
        const int i = fx >> 8, j = fy >> 8;
        const int32_t tx = fx & 255, ty = fy & 255;
        const int32_t w00 = ((256 - tx) * (256 - ty)) >> 8, w10 = (tx * (256 - ty)) >> 8;
        const int32_t w01 = ((256 - tx) * ty) >> 8, w11 = 256 - w00 - w10 - w01;   // 합이 정확히 256
        const int f = face(i, j);
        arr[f] += w00 * vel;               wsum[f] += w00;
        arr[f + 1] += w10 * vel;           wsum[f + 1] += w10;
        arr[f + kNX + 1] += w01 * vel;     wsum[f + kNX + 1] += w01;
        arr[f + kNX + 2] += w11 * vel;     wsum[f + kNX + 2] += w11;
    };

    for (int k = 0; k < n; k++) {
        if (spray[k]) continue;   // 홀로 튄 물방울은 격자에 넣지 않는다
        const int32_t gx = toCellQ8(p[k].x), gy = toCellQ8(p[k].y);
        const int c = cell(gx >> 8, gy >> 8);
        _type[c] = FLUID;
        if (_count[c] < 255) _count[c]++;
        splat(_u, _wu, gx, gy - 128, p[k].vx);   // u 면은 칸 왼쪽 가장자리 가운데 (x = i, y = j + 0.5)
        splat(_v, _wv, gx - 128, gy, p[k].vy);   // v 면은 칸 위쪽 가장자리 가운데
    }
    for (int f = f0; f < f1; f++) {
        if (_wu[f]) _u[f] /= _wu[f];
        if (_wv[f]) _v[f] /= _wv[f];
    }
    memcpy(_pu + f0, _u + f0, (f1 - f0) * sizeof(int32_t));
    memcpy(_pv + f0, _v + f0, (f1 - f0) * sizeof(int32_t));

    // 벽에 닿은 면은 벽을 뚫는 속도를 없애고, 물 칸 목록(가우스-자이델이 일정한 순서로 돌게 칸 순서대로)과
    // 물에 닿은 면을 만든다. 양쪽이 공기거나 양쪽이 벽인 면은 뺀다 (벽 속 면을 쓰면 바닥에서 미끄러지지 않는다)
    _nFluid = 0;
    for (int j = ja; j <= jb; j++) {
        for (int i = 0; i < kNX; i++) {
            const int c = cell(i, j), f = face(i, j);
            const uint8_t a = _type[c];
            const uint8_t l = i > 0 ? _type[c - 1] : SOLID;
            const uint8_t t = j > ja ? _type[c - kNX] : SOLID;   // ja 줄 위는 이번 범위 밖 (벽이거나 빈 줄)
            if (a == SOLID || l == SOLID) _u[f] = 0;
            if (a == SOLID || t == SOLID) _v[f] = 0;
            _validU[f] = !(a == l && a != FLUID);
            _validV[f] = !(a == t && a != FLUID);
            if (a == FLUID) {
                _fluid[_nFluid] = (uint16_t)c;
                _fluidFace[_nFluid++] = (uint16_t)f;
            } else {
                _press[c] = 0;
            }
        }
    }
}

void FlipGrid::solve(int iters, int restDensity) {
    // 지난 단계 압력을 먼저 적용한다 (warm start). 깊은 물은 압력이 바닥까지 쌓여야 해서 처음부터 풀면
    // 20회로는 모자라고(보드를 짧은 쪽으로 세우면 12칸 깊이), 고여 있는 물의 압력은 단계마다 거의 같다.
    for (int k = 0; k < _nFluid; k++) {
        const int c = _fluid[k], fu = _fluidFace[k];
        const int32_t pr = _press[c];
        if (!pr) continue;
        _u[fu] -= (_type[c - 1] != SOLID) * pr;
        _u[fu + 1] += (_type[c + 1] != SOLID) * pr;
        _v[fu] -= (_type[c - kNX] != SOLID) * pr;
        _v[fu + kNX + 1] += (_type[c + kNX] != SOLID) * pr;
    }
    for (int it = 0; it < iters; it++) {
        for (int kk = 0; kk < _nFluid; kk++) {
            // 홀짝 반복마다 훑는 방향을 바꾼다 — 한 방향으로만 훑으면 평평해도 물이 그쪽으로 흘러간다
            const int idx = (it & 1) ? _nFluid - 1 - kk : kk;
            const int c = _fluid[idx];
            const int sx0 = _type[c - 1] != SOLID, sx1 = _type[c + 1] != SOLID;
            const int sy0 = _type[c - kNX] != SOLID, sy1 = _type[c + kNX] != SOLID;
            const int s = sx0 + sx1 + sy0 + sy1;
            if (s == 0) continue;
            const int fu = _fluidFace[idx], fv = fu;   // u(i,j)와 v(i,j)는 같은 면 번호 체계
            int32_t div = _u[fu + 1] - _u[fu] + _v[fv + kNX + 1] - _v[fv];
            if (restDensity > 0) {
                if (_count[c] > restDensity) {
                    div -= kStiffness * (_count[c] - restDensity);   // 몰렸으면 밀어낸다
                } else if (_count[c] < kFillBelow && _type[c - 1] != AIR && _type[c + 1] != AIR &&
                           _type[c - kNX] != AIR && _type[c + kNX] != AIR) {
                    // 물 속(공기에 안 닿은 칸)이 성기면 끌어모은다 — 처음 뿌릴 때 생긴 빈 공간이 굳지 않게.
                    // 꽉 참(16)까지 당기면 겹침 옮기기와 서로 밀고 당겨 떨린다
                    div += kFillStiffness * (kFillBelow - _count[c]);
                }
            }
            const int32_t pr = -div * kRecip[s] / 256;   // / 256: 음수도 0 쪽으로 (>> 8은 한쪽으로 치우쳐 물이 흘러간다)
            _u[fu] -= sx0 * pr;
            _u[fu + 1] += sx1 * pr;
            _v[fv] -= sy0 * pr;
            _v[fv + kNX + 1] += sy1 * pr;
            _press[c] += pr;
        }
    }
}

int32_t FlipGrid::maxDivergence() const {
    int32_t m = 0;
    for (int k = 0; k < _nFluid; k++) {
        const int f = _fluidFace[k];
        int32_t d = _u[f + 1] - _u[f] + _v[f + kNX + 1] - _v[f];
        if (d < 0) d = -d;
        if (d > m) m = d;
    }
    return m;
}

void FlipGrid::toParticles(Particle* p, int n, int flip, const uint8_t* spray) const {
    // 네 면에서 모으되, 물에 닿지 않은 면은 뺀다. 네 면이 다 유효하면(물 속) 가중치 합이 256이라 나눗셈이 없다
    auto gather = [flip](const int32_t* arr, const int32_t* prev, const uint8_t* valid, int32_t fx, int32_t fy,
                         int32_t old) -> int32_t {
        const int i = fx >> 8, j = fy >> 8;
        const int32_t tx = fx & 255, ty = fy & 255;
        const int32_t w00 = ((256 - tx) * (256 - ty)) >> 8, w10 = (tx * (256 - ty)) >> 8;
        const int32_t w01 = ((256 - tx) * ty) >> 8, w11 = 256 - w00 - w10 - w01;
        const int f = face(i, j);
        const int fs[4] = {f, f + 1, f + kNX + 1, f + kNX + 2};
        const int32_t w[4] = {w00, w10, w01, w11};
        int32_t sw = 0, pic = 0, corr = 0;
        for (int k = 0; k < 4; k++) {
            if (!valid[fs[k]]) continue;
            sw += w[k];
            pic += w[k] * arr[fs[k]];
            corr += w[k] * (arr[fs[k]] - prev[fs[k]]);
        }
        if (sw == 0) return old;
        if (sw == 256) {
            pic = div256(pic);
            corr = div256(corr);
        } else {   // 나눗셈 대신 역수 곱 (C3의 나눗셈은 느리다)
            const int64_t r = kRecipW[sw];
            pic = (int32_t)((pic * r) >> 16);
            corr = (int32_t)((corr * r) >> 16);
        }
        return clamp16((flip * (old + corr) + (256 - flip) * pic) / 256);
    };

    for (int k = 0; k < n; k++) {
        const int32_t gx = toCellQ8(p[k].x), gy = toCellQ8(p[k].y);
        if (spray[k]) continue;   // 튄 물방울은 제 속도로 난다
        p[k].vx = (int16_t)gather(_u, _pu, _validU, gx, gy - 128, p[k].vx);
        p[k].vy = (int16_t)gather(_v, _pv, _validV, gx - 128, gy, p[k].vy);
    }
}

}  // namespace tf
