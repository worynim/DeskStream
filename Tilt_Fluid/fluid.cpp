// worynim@gmail.com
/**
 * @file fluid.cpp
 * @brief 기울기 알갱이 유체 시뮬레이션 구현 (fluid.h 참조)
 */
// 보드 기본 -Os 대신 속도 우선 (매 프레임 수천 번 도는 코드)
#if defined(__GNUC__) && !defined(__clang__)
#pragma GCC optimize("O2")
#endif
#include "fluid.h"
#include <string.h>

namespace tf {

namespace {
constexpr int32_t kMaxX = kWorldW * 256 - 1;
constexpr int32_t kMaxY = kWorldH * 256 - 1;

inline int iabs(int v) { return v < 0 ? -v : v; }
inline int sgn(int v) { return (v > 0) - (v < 0); }
inline int clampi(int v, int lo, int hi) { return v < lo ? lo : (v > hi ? hi : v); }
/** Q8 좌표를 cell 칸 안으로 묶는다 (막혔을 때 칸을 넘지 않게) */
inline int32_t clampToCell(int32_t q, int cell) { return clampi(q, cell * 256, cell * 256 + 255); }
inline int bounceOf(int v, uint8_t bounce) { return -v * bounce / 256; }
}  // namespace

Fluid::Fluid(uint32_t seed) : _rng(seed ? seed : 1) { clear(); }

uint32_t Fluid::rnd() {
    // xorshift32
    _rng ^= _rng << 13;
    _rng ^= _rng >> 17;
    _rng ^= _rng << 5;
    return _rng;
}

void Fluid::clear() {
    memset(_grid, 0, sizeof(_grid));
    _count = 0;
}

bool Fluid::occupied(int px, int py) const {
    if (px < 0 || px >= kWorldW || py < 0 || py >= kWorldH) return true;
    return _grid[py][px >> 3] & (1 << (px & 7));
}

void Fluid::setCell(int px, int py, bool on) {
    if (on) _grid[py][px >> 3] |= (uint8_t)(1 << (px & 7));
    else _grid[py][px >> 3] &= (uint8_t)~(1 << (px & 7));
}

bool Fluid::place(int px, int py) {
    if (_count >= kMaxParticles || occupied(px, py)) return false;
    Particle& p = _p[_count++];
    p.x = px * 256 + 128;
    p.y = py * 256 + 128;
    p.vx = p.vy = 0;
    setCell(px, py, true);
    return true;
}

/** y < maxY 범위의 무작위 빈칸에 하나. 몇 번 실패하면 수조 전체를 훑어 빈칸을 찾는다 */
bool Fluid::addRandom(int maxY) {
    for (int t = 0; t < 64; t++) {
        if (place(rndRange(kWorldW), rndRange(maxY))) return true;
    }
    for (int y = 0; y < kWorldH; y++) {
        for (int x = 0; x < kWorldW; x++) {
            if (place(x, y)) return true;
        }
    }
    return false;
}

void Fluid::setCount(int n) {
    n = clampi(n, 0, kMaxParticles);
    while (_count > n) {
        const Particle& p = _p[--_count];
        setCell(p.x >> 8, p.y >> 8, false);
    }
    while (_count < n && addRandom(kWorldH / 2)) {}
}

void Fluid::pour() {
    const int n = _count;
    clear();
    for (int i = 0; i < n; i++) addRandom(kWorldH);
}

void Fluid::shake(int strength) {
    for (int i = 0; i < _count; i++) {
        _p[i].vx = (int16_t)clampi(_p[i].vx + rndRange(2 * strength + 1) - strength, -256, 256);
        _p[i].vy = (int16_t)clampi(_p[i].vy + rndRange(2 * strength + 1) - strength, -256, 256);
    }
}

void Fluid::move(Particle& p, int32_t nx, int32_t ny) {
    setCell(p.x >> 8, p.y >> 8, false);
    p.x = nx;
    p.y = ny;
    setCell(nx >> 8, ny >> 8, true);
}

/** 미끄러진 방향(ux, uy)의 속도 성분이 v보다 작으면 v로 올린다 */
static void push(Particle& p, int ux, int uy, int v) {
    if (ux * p.vx < v * (ux != 0)) p.vx = (int16_t)(ux * v);
    if (uy * p.vy < v * (uy != 0)) p.vy = (int16_t)(uy * v);
}

/**
 * 중력 쪽 칸이 막혀 있으면 비스듬히 아래 → 옆(최대 spread칸) 순으로 빈칸을 찾아 미끄러진다.
 * 중력 방향은 8방향으로 어림한다 (한 축이 다른 축의 0.4배 이하이면 그 축은 0).
 */
void Fluid::slide(Particle& p, int ox, int oy, int gx, int gy, const ModeParams& mp) {
    const int agx = iabs(gx), agy = iabs(gy);
    // 거의 평평하면 "아래"가 없다 — 이때 방향을 어림하면 잡음에 따라 아래가 휙휙 바뀌어 알갱이가 튄다
    if ((agx + agy) * 256 < kSlideMinG * mp.gravity) return;
    const int dx = (agx * 5 > agy * 2) ? sgn(gx) : 0;
    const int dy = (agy * 5 > agx * 2) ? sgn(gy) : 0;
    if (!occupied(ox + dx, oy + dy)) return;   // 받쳐 주는 것이 없으면 그냥 떨어진다

    // 옆 방향 L = 아래 방향을 90° 돌린 것. 빈칸 여부를 먼저 보고(대부분은 안쪽 알갱이라 여기서 끝난다),
    // 갈 곳이 있을 때만 난수를 쓴다.
    const int lx = -dy, ly = dx;
    const int ax = ox + clampi(dx + lx, -1, 1), ay = oy + clampi(dy + ly, -1, 1);   // 비스듬히 아래 (+L 쪽)
    const int bx = ox + clampi(dx - lx, -1, 1), by = oy + clampi(dy - ly, -1, 1);   // 비스듬히 아래 (-L 쪽)
    const bool diagA = !occupied(ax, ay), diagB = !occupied(bx, by);
    const bool sideA = !occupied(ox + lx, oy + ly), sideB = !occupied(ox - lx, oy - ly);
    if (!(diagA || diagB || sideA || sideB)) return;

    // 둘 다 비었으면 중력의 L 성분이 클수록 +L 쪽을 더 자주 고른다
    const int mag = agx + agy;
    const int tang = gx * lx + gy * ly;
    const bool preferA = (rndRange(2 * mag + 1) - mag) < tang;

    if ((diagA || diagB) && rndRange(100) < mp.diagPct) {
        const bool useA = diagA && (preferA || !diagB);
        const int cx = useA ? ax : bx, cy = useA ? ay : by;
        move(p, p.x + (cx - ox) * 256, p.y + (cy - oy) * 256);
        push(p, useA ? lx : -lx, useA ? ly : -ly, mp.slideV);
        return;
    }
    if ((sideA || sideB) && rndRange(100) < mp.sidePct) {
        const int side = (sideA && (preferA || !sideB)) ? 1 : -1;
        int dist = 1;   // 빈칸이 이어지는 만큼 최대 spread칸까지
        while (dist < mp.spread && !occupied(ox + side * lx * (dist + 1), oy + side * ly * (dist + 1))) dist++;
        move(p, p.x + side * lx * dist * 256, p.y + side * ly * dist * 256);
        push(p, side * lx, side * ly, mp.slideV);
    }
}

/**
 * 이웃 칸(같은 칸 또는 1px 옆)의 (nx, ny)로 옮긴다. 막혔으면 한 축씩 옮겨 보고, 막힌 축의 속도는 튕긴다.
 * @return 막혀서 목표까지 못 갔으면 true
 */
bool Fluid::advance(Particle& p, int32_t nx, int32_t ny, int& vx, int& vy, uint8_t bounce) {
    const int ox = p.x >> 8, oy = p.y >> 8;
    const int px = nx >> 8, py = ny >> 8;
    if (px == ox && py == oy) {
        p.x = nx;
        p.y = ny;
        return false;
    }
    if (!occupied(px, py)) {
        move(p, nx, ny);
        return false;
    }
    if (px != ox && py != oy) {   // 대각선이 막혔으면 빠른 축부터 한 축씩
        const bool xFirst = iabs(vx) >= iabs(vy);
        for (int t = 0; t < 2; t++) {
            if ((t == 0) == xFirst) {
                if (!occupied(px, oy)) { move(p, nx, clampToCell(ny, oy)); vy = bounceOf(vy, bounce); return true; }
            } else {
                if (!occupied(ox, py)) { move(p, clampToCell(nx, ox), ny); vx = bounceOf(vx, bounce); return true; }
            }
        }
    }
    if (px != ox) vx = bounceOf(vx, bounce);
    if (py != oy) vy = bounceOf(vy, bounce);
    p.x = clampToCell(nx, ox);
    p.y = clampToCell(ny, oy);
    return true;
}

void Fluid::step(int ax, int ay) {
    const ModeParams& mp = kModes[(int)_mode];
    const int gx = ax * mp.gravity / 256;
    const int gy = ay * mp.gravity / 256;
    const int n = _count;

    if (mp.flip) {
        stepFlip(ax, ay, mp);
        return;
    }
    for (int k = 0; k < n; k++) {
        Particle& p = _p[_reverse ? n - 1 - k : k];

        // 1. 속도
        int vx = p.vx + gx, vy = p.vy + gy;
        if (mp.noise) {   // 난수 하나의 위·아래 16비트로 두 축
            const uint32_t r = rnd();
            const int span = 2 * mp.noise + 1;
            vx += (int)(((r & 0xFFFF) * (uint32_t)span) >> 16) - mp.noise;
            vy += (int)(((r >> 16) * (uint32_t)span) >> 16) - mp.noise;
        }
        vx = clampi(vx * mp.keep / 256, -mp.maxV, mp.maxV);
        vy = clampi(vy * mp.keep / 256, -mp.maxV, mp.maxV);

        // 2. 벽 (끝점을 수조 안으로)
        int32_t nx = p.x + vx, ny = p.y + vy;
        if (nx < 0) { nx = 0; vx = bounceOf(vx, mp.bounce); }
        else if (nx > kMaxX) { nx = kMaxX; vx = bounceOf(vx, mp.bounce); }
        if (ny < 0) { ny = 0; vy = bounceOf(vy, mp.bounce); }
        else if (ny > kMaxY) { ny = kMaxY; vy = bounceOf(vy, mp.bounce); }

        // 3. 다른 알갱이: 1px 이하 조각으로 나눠 옮기다가 막히면 멈춘다 (빨라도 알갱이를 뚫지 않게)
        const int ox = p.x >> 8, oy = p.y >> 8;
        const int32_t sx = p.x, sy = p.y, dxq = nx - sx, dyq = ny - sy;
        const int span = iabs(dxq) > iabs(dyq) ? iabs(dxq) : iabs(dyq);
        if (span <= 256) {
            advance(p, nx, ny, vx, vy, mp.bounce);
        } else {
            const int pieces = (span + 255) >> 8;
            const int32_t stx = dxq / pieces, sty = dyq / pieces;   // 나머지는 마지막 조각에서 끝점으로 맞춘다
            for (int i = 1; i <= pieces; i++) {
                const bool last = i == pieces;
                if (advance(p, last ? nx : sx + stx * i, last ? ny : sy + sty * i, vx, vy, mp.bounce)) break;
            }
        }
        p.vx = (int16_t)vx;
        p.vy = (int16_t)vy;
        const bool movedCell = (p.x >> 8) != ox || (p.y >> 8) != oy;

        // 4. 쌓여 있으면 미끄러지기
        if (!movedCell) slide(p, ox, oy, gx, gy, mp);
    }
    _reverse = !_reverse;
}

// ---------------------------------------------------------------- 물 (FLIP)

/** 물 한 단계: 중력(속도) → 격자 압력 → 이동(모두 동시에)·벽 → 겹친 알갱이를 옆 빈칸으로 */
void Fluid::stepFlip(int ax, int ay, const ModeParams& mp) {
    const int gx = ax * mp.gravity / 256;
    const int gy = ay * mp.gravity / 256;
    // 기울기가 그대로면(센서 쪽 데드밴드로 값이 정확히 같다) 잠시 뒤부터 감쇠를 키운다. 압력 보정(겹침 밀어내기·
    // 성긴 칸 끌어모으기)이 맞물려 고인 물 안에서 흐름이 끝없이 도는 경우가 있어, 가만히 두면 확실히 멈추게 한다.
    // 기울이는 동안에는 약한 감쇠라 출렁임·소용돌이가 산다.
    if (ax == _lastAx && ay == _lastAy) {
        if (_calmSteps < 0xFFFF) _calmSteps++;
    } else {
        _calmSteps = 0;
        _lastAx = ax;
        _lastAy = ay;
    }
    const int keep = _calmSteps > kCalmSteps ? kCalmKeep : mp.keep;
    // 1. 중력을 속도에만 더한다
    for (int k = 0; k < _count; k++) {
        Particle& p = _p[k];
        p.vx = (int16_t)clampi((p.vx + gx) * keep / 256, -mp.maxV, mp.maxV);
        p.vy = (int16_t)clampi((p.vy + gy) * keep / 256, -mp.maxV, mp.maxV);
    }
    // 2. 압력으로 속도를 고친 뒤에 움직인다. 먼저 움직이면(뮐러 순서) 중력만큼 알갱이가 서로 파고들어,
    //    깊은 물(보드를 짧은 쪽으로 세웠을 때 약 12칸)에서 겹침이 풀리지 않고 계속 출렁였다.
    // 둘레 5x5픽셀에 다른 알갱이가 없는 알갱이는 튄 물방울 (3x3로 보면 수면 알갱이가 물방울과 물을 오가며 떨렸다): 압력을 주지 않는다. 물 칸으로 두면 벽 모서리에
    // 홀로 남은 알갱이가 "부피 유지" 조건에 붙잡혀 떨어지지 않았다 (칸 비트맵은 지난 단계 끝 것)
    for (int k = 0; k < _count; k++) {
        const int px = _p[k].x >> 8, py = _p[k].y >> 8;
        int nb = 0;
        for (int dy = -2; dy <= 2 && !nb; dy++)
            for (int dx = -2; dx <= 2 && !nb; dx++)
                if ((dx | dy) && px + dx >= 0 && px + dx < kWorldW && py + dy >= 0 && py + dy < kWorldH)
                    nb = occupied(px + dx, py + dy);
        _spray[k] = !nb;
    }
    _flip.toGrid(_p, _count, _spray);
    _flip.solve(kFlipIters, kFlipRestDensity);
    _flip.toParticles(_p, _count, mp.flip, _spray);
    // 아주 느린 알갱이는 멈춘다 — 고인 물의 잔떨림(풀기 오차·겹침 옮기기에서 생김)이 화면에서 반짝이지 않게
    for (int k = 0; k < _count; k++) {
        Particle& p = _p[k];
        if (iabs(p.vx) < kFlipStillV && iabs(p.vy) < kFlipStillV) p.vx = p.vy = 0;
    }
    // 3. 이동 · 벽(안으로 넣고 벽을 향한 속도를 없앤다) · 겹친 알갱이 옮기기
    for (int k = 0; k < _count; k++) {
        Particle& p = _p[k];
        p.x += p.vx;
        p.y += p.vy;
        if (p.x < 0) { p.x = 0; if (p.vx < 0) p.vx = 0; }
        else if (p.x > kMaxX) { p.x = kMaxX; if (p.vx > 0) p.vx = 0; }
        if (p.y < 0) { p.y = 0; if (p.vy < 0) p.vy = 0; }
        else if (p.y > kMaxY) { p.y = kMaxY; if (p.vy > 0) p.vy = 0; }
    }
    claimCells();
}


/**
 * 물: 모두 움직인 뒤 칸 비트맵을 다시 만들며, 이미 찬 칸에 온 알갱이는 가장 가까운 빈칸(8방향 → 반경 2)으로 옮긴다.
 * 움직이는 동안 막지 않으므로 줄지어 흐르는 데 문제가 없다. 옮겨진 물방울(격자 밖 알갱이)만 속도를 0으로 한다
 * (물 속 알갱이까지 멈추면 흐름의 기세·소용돌이가 사라졌다).
 * 알갱이 쌍마다 거리를 재는 밀어내기(뮐러)보다 훨씬 싸다 — 알갱이마다 비트 몇 개만 본다.
 */
void Fluid::claimCells() {
    // 가까운 순서: 상하좌우, 대각선, 반경 2
    static const int8_t kNear[][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}, {1, 1}, {-1, 1}, {1, -1}, {-1, -1},
                                      {2, 0}, {-2, 0}, {0, 2}, {0, -2}, {2, 1}, {-2, 1}, {2, -1}, {-2, -1},
                                      {1, 2}, {-1, 2}, {1, -2}, {-1, -2}, {2, 2}, {-2, 2}, {2, -2}, {-2, -2}};
    memset(_grid, 0, sizeof(_grid));
    for (int k = 0; k < _count; k++) {
        Particle& p = _p[k];
        const int px = p.x >> 8, py = p.y >> 8;
        if (!occupied(px, py)) { setCell(px, py, true); continue; }
        // 칸 안 위치 쪽 이웃부터 보도록 부호를 뒤집는다 (오른쪽 절반에 있으면 오른쪽 먼저)
        const int sx = (p.x & 255) >= 128 ? 1 : -1, sy = (p.y & 255) >= 128 ? 1 : -1;
        for (const auto& d : kNear) {
            const int cx = px + d[0] * sx, cy = py + d[1] * sy;
            if (occupied(cx, cy)) continue;
            p.x += (cx - px) * 256;
            p.y += (cy - py) * 256;
            if (_spray[k]) p.vx = p.vy = 0;   // 밀려난 물방울은 멈춘다 — 안 그러면 물 위에서 중력을 쌓아 계속 파고들었다 튕긴다
            setCell(cx, cy, true);
            break;
        }   // 다 찼으면 겹친 채로 둔다 (다음 단계에 다시 시도)
    }
}

/** 겹친 알갱이를 가까운 빈칸(최대 반경 12px)으로 옮겨 한 칸에 하나로 만든다 */
void Fluid::separate() {
    memset(_grid, 0, sizeof(_grid));
    int kept = 0;
    for (int k = 0; k < _count; k++) {
        Particle p = _p[k];
        const int ox = p.x >> 8, oy = p.y >> 8;
        bool done = false;
        for (int r = 0; r <= 12 && !done; r++) {
            for (int dy = -r; dy <= r && !done; dy++) {
                for (int dx = -r; dx <= r && !done; dx++) {
                    if (iabs(dx) != r && iabs(dy) != r) continue;   // 반경 r 테두리만
                    if (occupied(ox + dx, oy + dy)) continue;
                    p.x = (ox + dx) * 256 + 128;
                    p.y = (oy + dy) * 256 + 128;
                    p.vx = p.vy = 0;
                    setCell(ox + dx, oy + dy, true);
                    _p[kept++] = p;
                    done = true;
                }
            }
        }
    }
    _count = kept;   // 빈칸을 못 찾은 알갱이는 버린다 (최대 3000개라 실제로는 일어나지 않는다)
}

void Fluid::drawMask(uint8_t out[kWorldH][kRowBytes]) const {
    const bool fill = kModes[(int)_mode].flip;
    for (int y = 0; y < kWorldH; y++) {
        const uint8_t* r = _grid[y];
        const uint8_t* up = y > 0 ? _grid[y - 1] : nullptr;
        const uint8_t* dn = y < kWorldH - 1 ? _grid[y + 1] : nullptr;
        for (int b = 0; b < kRowBytes; b++) {
            uint8_t v = r[b];
            if (fill) {
                // 비트 i = 픽셀 x. lft 비트 i = 픽셀 x-1이 찼는가, rgt = x+1
                const uint8_t lft = (uint8_t)((r[b] << 1) | (b > 0 ? r[b - 1] >> 7 : 0));
                const uint8_t rgt = (uint8_t)((r[b] >> 1) | (b + 1 < kRowBytes ? (r[b + 1] & 1) << 7 : 0));
                v |= lft & rgt;
                if (up && dn) v |= up[b] & dn[b];
            }
            out[y][b] = v;
        }
    }
}

void Fluid::setMode(Mode m) {
    const bool wasFlip = kModes[(int)_mode].flip;
    _mode = m;
    if (wasFlip && !kModes[(int)m].flip) separate();
}

}  // namespace tf
