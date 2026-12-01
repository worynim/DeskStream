// worynim@gmail.com
/**
 * @file game.cpp
 * @brief Desk_Runner 게임 로직 구현 (Arduino 의존 없음)
 */
#include "game.h"

namespace dr {

namespace {
constexpr int32_t kGroundTopQ = (kGroundY - kRobotH) * kQ;   // 서 있을 때 로봇 위쪽 y (Q8)
constexpr uint8_t kDefaultGapW = 32;
constexpr uint8_t kGapMinW = 24;
constexpr uint8_t kGapMaxW = 40;

const ObstacleSpec kSpecs[(int)ObstacleType::Count] = {
    /* Eraser    */ {12, 8, kGroundY - 8, 0},
    /* Pencil    */ {6, 32, kGroundY - 32, 100},
    /* Cup       */ {28, 14, kGroundY - 14, 200},
    /* Gap       */ {kDefaultGapW, 0, kGroundY, 300},
    /* PlaneLow  */ {14, 6, kGroundY - 16, 500},
    /* PlaneHigh */ {14, 6, kGroundY - 26, 500},
};

bool isPlane(ObstacleType t) { return t == ObstacleType::PlaneLow || t == ObstacleType::PlaneHigh; }
}  // namespace

const ObstacleSpec& specOf(ObstacleType t) { return kSpecs[(int)t]; }

int pickupW(PickupType t) { return t == PickupType::Star ? kStarW : kNutW; }
int pickupH(PickupType t) { return t == PickupType::Star ? kStarH : kNutH; }

bool rectsOverlap(int ax, int ay, int aw, int ah, int bx, int by, int bw, int bh) {
    return ax < bx + bw && bx < ax + aw && ay < by + bh && by < ay + ah;
}

uint32_t Game::rand32() {
    // xorshift32 — 시드가 0이면 멈추므로 1로 바꾼다
    uint32_t x = _rng ? _rng : 1;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    _rng = x;
    return x;
}

void Game::clearObstacles() {
    for (auto& o : _obs) o.active = false;
    for (auto& p : _pickups) p.active = false;
}

void Game::reset(uint32_t seed) {
    _state = State::Idle;
    _rng = seed ? seed : 1;
    _robotY = kGroundTopQ;
    _vy = 0;
    _onGround = true;
    _holding = false;
    _holdTicks = 0;
    _jumpBuffer = 0;
    _runFrame = 0;
    _runAcc = 0;
    clearObstacles();
    _sinceSpawn = 0;
    _speed = kSpeedStart;
    _speedTicks = 0;
    _distance = 0;
    _score = 0;
    _newRecord = false;
    _overTicks = 0;
    _shield = false;
    _invincibleTicks = 0;
    _nuts = 0;
    _bonus = 0;
    _distScore = 0;
    // 첫 장애물은 화면 오른쪽 끝에서 바로 나오지 않게 조금 늦춘다
    _nextSpawn = (int32_t)kWorldW / 2 * kQ;
    _nextType = randomType();
    _nextStarScore = kStarUnlockScore + rand32() % kStarUnlockScore;
}

void Game::start(uint32_t seed) {
    const bool autoSpawn = _autoSpawn;
    reset(seed);
    _autoSpawn = autoSpawn;
    _state = State::Play;
}

int Game::minSpawnGapPx(ObstacleType next) const {
    // 가장 긴 점프 동안 세상이 흐르는 거리 + 여유. 비행기는 더 빨리 다가오므로 그만큼 늘린다.
    int32_t closing = _speed + (isPlane(next) ? kPlaneExtraSpeed : 0);
    return (int)(closing * kMaxAirTicks / kQ) + kSpawnMarginPx;
}

bool Game::spawnAt(ObstacleType t, int xPx, uint8_t gapW) {
    for (auto& o : _obs) {
        if (o.active) continue;
        const ObstacleSpec& s = specOf(t);
        o.active = true;
        o.type = t;
        o.x = (int32_t)xPx * kQ;
        o.y = s.y;
        o.w = (t == ObstacleType::Gap) ? (gapW ? gapW : kDefaultGapW) : s.w;
        o.h = s.h;
        return true;
    }
    return false;
}

bool Game::spawnPickupAt(PickupType t, int xPx, int yPx) {
    for (auto& p : _pickups) {
        if (p.active) continue;
        p.active = true;
        p.type = t;
        p.x = (int32_t)xPx * kQ;
        p.y = (int16_t)yPx;
        return true;
    }
    return false;
}

ObstacleType Game::randomType() {
    // 지금 점수에서 열린 종류 중 하나를 고른다
    ObstacleType pool[(int)ObstacleType::Count];
    int n = 0;
    for (int i = 0; i < (int)ObstacleType::Count; i++) {
        if (_score >= kSpecs[i].unlockScore) pool[n++] = (ObstacleType)i;
    }
    return pool[rand32() % (uint32_t)n];
}

void Game::spawnRandom() {
    const ObstacleType t = _nextType;
    _nextType = randomType();
    // 비행기는 바닥보다 빨라 앞에 놓인 너트를 따라잡아 겹칠 수 있다 → 다음이 비행기면 줍는 것을 놓지 않는다
    const bool pickups = !isPlane(_nextType);
    const bool arch = pickups && t == ObstacleType::Eraser && _score < _nextStarScore &&
                      (int)(rand32() % 100) < kNutArchPct;
    // 아치 왼쪽 너트가 화면 안에서 갑자기 나타나지 않게, 아치가 있을 땐 지우개를 그만큼 오른쪽에 놓는다
    const int lead = arch ? kNutSpacing : 0;

    uint8_t gapW = 0;
    if (t == ObstacleType::Gap) gapW = (uint8_t)(kGapMinW + rand32() % (uint32_t)(kGapMaxW - kGapMinW + 1));
    if (!spawnAt(t, kWorldW + lead, gapW)) return;   // 칸이 없으면 다음 기회에

    // 다음 장애물까지: 이번 장애물 폭 + 최소 간격 + 무작위
    const uint8_t w = (t == ObstacleType::Gap) ? gapW : specOf(t).w;
    _sinceSpawn = 0;
    // 간격은 비행기 기준(더 긴 쪽)으로 잡는다 — 다음 종류에 따라 난이도가 바뀌지 않게
    const int gapPx = w + minSpawnGapPx(ObstacleType::PlaneLow) + (int)(rand32() % (uint32_t)(kSpawnRandomPx + 1));
    _nextSpawn = (int32_t)(lead + gapPx) * kQ;

    // 이번 장애물 오른쪽 끝 ~ 다음 장애물 왼쪽 끝 사이 빈 구간
    if (pickups) spawnPickupsAfter(kWorldW + lead + w, kWorldW + lead + gapPx, arch, kWorldW + lead);
}

void Game::spawnPickupsAfter(int gapL, int gapR, bool arch, int archX) {
    const int mid = (gapL + gapR) / 2;
    if (_score >= _nextStarScore) {
        spawnPickupAt(PickupType::Star, mid - kStarW / 2, kStarY);
        _nextStarScore = _score + kStarEveryMin + rand32() % (kStarEveryRand + 1);
        return;
    }
    if (arch) {
        // 지우개(12px) 가운데 위로 3개: 넘으면서 먹는다
        const int cx = archX + specOf(ObstacleType::Eraser).w / 2 - kNutW / 2;
        spawnPickupAt(PickupType::Nut, cx - kNutSpacing, kNutArchSideY);
        spawnPickupAt(PickupType::Nut, cx, kNutArchY);
        spawnPickupAt(PickupType::Nut, cx + kNutSpacing, kNutArchSideY);
        return;
    }
    if ((int)(rand32() % 100) >= kNutRowPct) return;
    static const int kLevels[] = {kNutYGround, kNutYMid, kNutYHigh};
    const int n = 3 + (int)(rand32() % 3);
    const int y = kLevels[rand32() % 3];
    const int x0 = mid - ((n - 1) * kNutSpacing + kNutW) / 2;
    for (int i = 0; i < n; i++) spawnPickupAt(PickupType::Nut, x0 + i * kNutSpacing, y);
}

bool Game::overGap() const {
    // 발(가운데 8px)이 모두 틈 안에 있을 때만 떨어진다 — 모서리에 걸친 건 봐준다
    const int footL = kRobotX + 4;
    const int footR = kRobotX + kRobotW - 4;
    for (const auto& o : _obs) {
        if (!o.active || o.type != ObstacleType::Gap) continue;
        const int gx = (int)(o.x / kQ);
        if (gx <= footL && footR <= gx + o.w) return true;
    }
    return false;
}

void Game::useShield(uint8_t& ev) {
    _shield = false;
    _invincibleTicks = kInvincibleTicks;
    ev |= EV_SHIELD_USED;
}

void Game::bounce() {
    // 책상 틈에서 튀어 오른다 (보호막·무적)
    _robotY = kGroundTopQ + (int32_t)kFallCrashPx * kQ;
    _vy = kJumpV;
    _onGround = false;
    _holding = false;
    _jumpBuffer = 0;
}

void Game::crash(uint8_t& ev) {
    _state = State::Over;
    _overTicks = 0;
    ev |= EV_CRASH;
    if (_score > _hiScore) {
        _hiScore = _score;
        _newRecord = true;
        ev |= EV_NEW_RECORD;
    }
}

uint8_t Game::tick(bool pressed, bool held) {
    uint8_t ev = EV_NONE;
    if (_state == State::Over) {
        if (_overTicks < kRestartDelayTicks) _overTicks++;
        return ev;
    }
    if (_state != State::Play) return ev;

    // ── 1. 점프 입력 (착지 직전 입력은 버퍼에 담아 둔다) ──
    if (pressed) _jumpBuffer = kJumpBufferTicks;
    if (_onGround && _jumpBuffer > 0) {
        _onGround = false;
        _vy = kJumpV;
        _holding = true;
        _holdTicks = 0;
        _jumpBuffer = 0;
        ev |= EV_JUMP;
    } else if (_jumpBuffer > 0) {
        _jumpBuffer--;
    }

    // ── 2. 공중 물리: 누르고 있는 동안(최대 kHoldMaxTicks) 상승 중이면 약한 중력 ──
    if (!_onGround) {
        if (!held) _holding = false;
        const bool weak = _holding && _holdTicks < kHoldMaxTicks && _vy < 0;
        const int32_t prevY = _robotY;
        _robotY += _vy;
        _vy += weak ? kGravityHold : kGravity;
        if (_holding) _holdTicks++;

        if (_vy >= 0 && _robotY >= kGroundTopQ && prevY <= kGroundTopQ && !overGap()) {
            _robotY = kGroundTopQ;   // 착지
            _vy = 0;
            _onGround = true;
            ev |= EV_LAND;
        }
    } else if (overGap()) {
        _onGround = false;           // 틈 위로 걸어 들어갔다 → 떨어지기 시작
        _vy = 0;
    }

    // ── 3. 장애물 이동·정리 ──
    for (auto& o : _obs) {
        if (!o.active) continue;
        o.x -= _speed + (isPlane(o.type) ? kPlaneExtraSpeed : 0);
        if (o.x + (int32_t)o.w * kQ < 0) o.active = false;
    }

    for (auto& p : _pickups) {
        if (!p.active) continue;
        p.x -= _speed;
        if (p.x + (int32_t)pickupW(p.type) * kQ < 0) p.active = false;
    }

    // ── 4. 생성 ──
    _sinceSpawn += _speed;
    if (_autoSpawn && _sinceSpawn >= _nextSpawn) spawnRandom();

    // ── 5. 줍기 (충돌보다 먼저: 같은 틱에 먹은 별의 보호막이 바로 막아 준다) ──
    const int rx = kRobotX + kRobotInset;
    const int ry = robotY() + kRobotInset;
    const int rw = kRobotW - kRobotInset * 2;
    const int rh = kRobotH - kRobotInset * 2;
    for (auto& p : _pickups) {
        if (!p.active) continue;
        if (!rectsOverlap(rx, ry, rw, rh, (int)(p.x / kQ), p.y, pickupW(p.type), pickupH(p.type))) continue;
        p.active = false;
        if (p.type == PickupType::Star) {
            _bonus += kStarPoints;
            _shield = true;
            ev |= EV_STAR;
        } else {
            _bonus += kNutPoints;
            _nuts++;
            ev |= EV_NUT;
        }
    }

    // ── 6. 충돌 (틈에 빠짐 포함). 무적이면 무시, 보호막이 있으면 한 번 막는다 ──
    if (_robotY > kGroundTopQ + (int32_t)kFallCrashPx * kQ) {
        if (_invincibleTicks == 0 && !_shield) {
            crash(ev);
            return ev;
        }
        if (_invincibleTicks == 0) useShield(ev);
        bounce();
    }
    for (auto& o : _obs) {
        if (!o.active || o.type == ObstacleType::Gap || _invincibleTicks > 0) continue;
        const int ox = (int)(o.x / kQ) + kObstacleInset;
        const int oy = o.y + kObstacleInset;
        if (rectsOverlap(rx, ry, rw, rh, ox, oy, o.w - kObstacleInset * 2, o.h - kObstacleInset * 2)) {
            if (!_shield) {
                crash(ev);
                return ev;
            }
            o.active = false;   // 보호막에 부딪힌 장애물은 사라진다
            useShield(ev);
        }
    }
    if (_invincibleTicks > 0 && !(ev & EV_SHIELD_USED)) _invincibleTicks--;

    // ── 7. 거리·점수·속도·달리기 그림 (100점 효과음은 거리 점수 기준) ──
    _distance += _speed;
    const uint32_t newDist = (uint32_t)(_distance / ((int64_t)kPxPerPoint * kQ));
    if (newDist / kMilestonePoints > _distScore / kMilestonePoints) ev |= EV_MILESTONE;
    _distScore = newDist;
    _score = _distScore + _bonus;

    if (++_speedTicks >= kSpeedStepTicks) {
        _speedTicks = 0;
        _speed += kSpeedStep;
        if (_speed > kSpeedMax) _speed = kSpeedMax;
    }

    if (_onGround) {
        _runAcc += _speed;
        if (_runAcc >= (int32_t)kRunFramePx * kQ) {
            _runAcc = 0;
            _runFrame ^= 1;
        }
    }
    return ev;
}

}  // namespace dr
