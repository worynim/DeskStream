// worynim@gmail.com
/**
 * @file game.h
 * @brief Desk_Runner 게임 로직 — 점프 물리, 장애물 생성·이동, 충돌, 점수
 * @details Arduino에 의존하지 않는 순수 C++이다. 펌웨어는 50Hz마다 tick()을 부르고,
 *          상태를 읽어 그린다. 호스트 테스트: bash test/run_all.sh
 *
 *          좌표는 432x64 "게임 세계" 기준이다 (화면 3개와 그 사이 틈 2개, config.h 참고).
 *          오른손 모드에서 세계 x는 왼쪽부터 화면 1·틈·화면 2·틈·화면 3 순서이고,
 *          왼손 모드는 그리는 쪽(.ino)이 좌우를 뒤집는다 — 로직은 방향을 모른다.
 */
#ifndef DESK_RUNNER_GAME_H
#define DESK_RUNNER_GAME_H

#include <stdint.h>
#include "config.h"

namespace dr {

enum class State : uint8_t { Idle, Play, Over };

enum class ObstacleType : uint8_t {
    Eraser,     ///< 지우개 12x8 — 짧은 점프
    Pencil,     ///< 세워 둔 연필 6x32 — 길게 눌러 높이
    Cup,        ///< 컵 28x14 — 넓어서 점프 타이밍이 중요
    Gap,        ///< 책상 틈 (폭 24~40, LV3부터 24~48) — 틈 앞에서 점프
    PlaneLow,   ///< 낮게 나는 종이비행기 — 뛰어넘는다
    PlaneHigh,  ///< 높게 나는 종이비행기 — 뛰지 않고 지나간다
    Count
};

/** 조합 장애물 (LV2부터) — 장애물 여러 개를 붙여 놓고 "장애물 하나"처럼 다음 간격을 잡는다 */
enum class Combo : uint8_t {
    None,
    EraserPair,     ///< 지우개 2개 — 한 번의 긴 점프
    EraserPencil,   ///< 지우개 바로 뒤 연필
    PlanePair,      ///< 낮은 비행기 2대 연속
    Count
};

enum class PickupType : uint8_t {
    Nut,        ///< 너트 6x6 — +10점
    Star,       ///< 별 8x8 — +50점, 보호막 1회
};

/** tick()이 돌려주는 이벤트 비트 */
enum : uint16_t {
    EV_NONE = 0,
    EV_JUMP = 0x01,
    EV_LAND = 0x02,
    EV_MILESTONE = 0x04,   ///< kMilestonePoints 점마다
    EV_CRASH = 0x08,
    EV_NEW_RECORD = 0x10,  ///< EV_CRASH와 함께, 최고 점수를 넘었을 때
    EV_NUT = 0x20,         ///< 너트를 먹었다
    EV_STAR = 0x40,        ///< 별을 먹었다 (보호막 생김)
    EV_SHIELD_USED = 0x80, ///< 보호막이 장애물 충돌이나 책상 틈 추락을 한 번 막았다
    EV_LEVEL_UP = 0x100,   ///< 레벨이 올랐다 (EV_MILESTONE과 함께 온다)
};

struct Obstacle {
    bool active = false;
    ObstacleType type = ObstacleType::Eraser;
    int32_t x = 0;      ///< 왼쪽 x (Q8)
    int16_t y = 0;      ///< 위쪽 y (px). Gap은 kGroundY
    uint8_t w = 0, h = 0;
};

/** 줍는 것 (장애물과 같은 속도로 흐른다) */
struct Pickup {
    bool active = false;
    PickupType type = PickupType::Nut;
    int32_t x = 0;      ///< 왼쪽 x (Q8)
    int16_t y = 0;      ///< 위쪽 y (px)
};
int pickupW(PickupType t);
int pickupH(PickupType t);

/** 장애물 종류별 크기·높이·등장 점수 */
struct ObstacleSpec {
    uint8_t w, h;
    int16_t y;          ///< 위쪽 y (px)
    uint32_t unlockScore;
};
const ObstacleSpec& specOf(ObstacleType t);

/** 사각형 겹침 (반열린 구간 [x, x+w)) */
bool rectsOverlap(int ax, int ay, int aw, int ah, int bx, int by, int bw, int bh);

/** 레벨에서 최소 간격 위에 더하는 무작위 여유 최대값 (px) */
int spawnRandomPx(int level);
/** 레벨에서 책상 틈 최대 폭 (px) */
int gapMaxW(int level);
/** 조합 장애물 전체 폭 (px, 첫 장애물 왼쪽 ~ 마지막 장애물 오른쪽) */
int comboSpanPx(Combo c);

class Game {
public:
    static constexpr int kMaxObstacles = 8;
    static constexpr int kMaxPickups = 24;

    /** 대기 상태로 되돌린다 (최고 점수는 유지) */
    void reset(uint32_t seed);
    /** 판을 시작한다 */
    void start(uint32_t seed);
    /**
     * @brief 한 틱(20ms) 진행
     * @param pressed 이번 틱에 새로 눌렸는가 (누르는 순간)
     * @param held    지금 누르고 있는가
     * @return EV_* 비트
     */
    uint16_t tick(bool pressed, bool held);

    State state() const { return _state; }
    bool canRestart() const { return _state == State::Over && _overTicks >= kRestartDelayTicks; }

    // ── 그리기용 ──
    int robotY() const { return (int)(_robotY / kQ); }   ///< 로봇 위쪽 y (px)
    bool onGround() const { return _onGround; }
    uint8_t runFrame() const { return _runFrame; }       ///< 0 또는 1
    const Obstacle& obstacle(int i) const { return _obs[i]; }
    const Pickup& pickup(int i) const { return _pickups[i]; }
    uint32_t score() const { return _score; }            ///< 거리 점수 + 너트·별 보너스
    uint32_t nuts() const { return _nuts; }              ///< 이번 판에 먹은 너트 수
    bool hasShield() const { return _shield; }
    int invincibleTicks() const { return _invincibleTicks; }
    uint32_t hiScore() const { return _hiScore; }
    void setHiScore(uint32_t v) { _hiScore = v; }
    bool newRecord() const { return _newRecord; }
    int32_t speed() const { return _speed; }             ///< Q8 px/틱
    int level() const { return (int)(_distScore / kLevelPoints) + 1; }  ///< LV1부터
    uint32_t distancePx() const { return (uint32_t)(_distance / kQ); }
    /** 로봇 발이 책상 틈 위에 있는가 */
    bool overGap() const;

    // ── 테스트용 ──
    void setAutoSpawn(bool on) { _autoSpawn = on; }
    void setSpeed(int32_t q8) { _speed = q8; }
    /** 장애물을 세계 x(px)에 직접 놓는다. Gap의 폭은 w로 준다 (0이면 기본 32) */
    bool spawnAt(ObstacleType t, int xPx, uint8_t gapW = 0);
    /** 조합 장애물을 세계 x(px)에 직접 놓는다 */
    bool spawnComboAt(Combo c, int xPx);
    void clearObstacles();
    /** 줍는 것을 세계 x(px), y(px)에 직접 놓는다 */
    bool spawnPickupAt(PickupType t, int xPx, int yPx);
    void setInvincibleTicks(int ticks) { _invincibleTicks = ticks; }
    /** 최소 장애물 간격 (px) — 현재 속도에서 가장 긴 점프가 끝나고 여유를 두는 거리 */
    int minSpawnGapPx(ObstacleType next) const;

private:
    uint32_t rand32();
    ObstacleType randomType();
    void pickNext();
    bool nextHasPlane() const;
    void spawnRandom();
    void spawnPickupsAfter(int gapL, int gapR, bool arch, int archX);
    void useShield(uint16_t& ev);
    void bounce();
    void crash(uint16_t& ev);

    State _state = State::Idle;
    uint32_t _rng = 1;
    int32_t _robotY = (kGroundY - kRobotH) * kQ;
    int32_t _vy = 0;
    bool _onGround = true;
    bool _holding = false;
    int _holdTicks = 0;
    int _jumpBuffer = 0;
    uint8_t _runFrame = 0;
    int32_t _runAcc = 0;

    Obstacle _obs[kMaxObstacles];
    int32_t _sinceSpawn = 0;     ///< 마지막 생성 뒤 흐른 거리 (Q8)
    int32_t _nextSpawn = 0;      ///< 다음 생성까지 필요한 거리 (Q8)
    ObstacleType _nextType = ObstacleType::Eraser;  ///< 다음에 나올 장애물 (줍는 것 배치를 정하려고 미리 고른다)
    Combo _nextCombo = Combo::None;                 ///< None이 아니면 _nextType 대신 이 조합이 나온다
    Pickup _pickups[kMaxPickups];
    uint32_t _nextStarScore = 0;
    bool _shield = false;
    int _invincibleTicks = 0;
    uint32_t _nuts = 0;
    uint32_t _bonus = 0;         ///< 너트·별 점수 합
    uint32_t _distScore = 0;     ///< 거리 점수 (100점 효과음 기준)
    bool _autoSpawn = true;

    int32_t _speed = kSpeedStart;
    int _speedTicks = 0;
    int64_t _distance = 0;       ///< Q8
    uint32_t _score = 0;
    uint32_t _hiScore = 0;
    bool _newRecord = false;
    int _overTicks = 0;
};

}  // namespace dr

#endif
