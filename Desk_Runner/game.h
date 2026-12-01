// worynim@gmail.com
/**
 * @file game.h
 * @brief Desk_Runner 게임 로직 — 점프 물리, 장애물 생성·이동, 충돌, 점수
 * @details Arduino에 의존하지 않는 순수 C++이다. 펌웨어는 50Hz마다 tick()을 부르고,
 *          상태를 읽어 그린다. 호스트 테스트: bash test/run_all.sh
 *
 *          좌표는 384x64 "게임 세계" 기준이다 (화면 3개). 오른손 모드에서 세계 x가 곧 화면 1~3의 x이고,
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
    Gap,        ///< 책상 틈 (폭 24~40) — 틈 앞에서 점프
    PlaneLow,   ///< 낮게 나는 종이비행기 — 뛰어넘는다
    PlaneHigh,  ///< 높게 나는 종이비행기 — 뛰지 않고 지나간다
    Count
};

/** tick()이 돌려주는 이벤트 비트 */
enum : uint8_t {
    EV_NONE = 0,
    EV_JUMP = 0x01,
    EV_LAND = 0x02,
    EV_MILESTONE = 0x04,   ///< kMilestonePoints 점마다
    EV_CRASH = 0x08,
    EV_NEW_RECORD = 0x10,  ///< EV_CRASH와 함께, 최고 점수를 넘었을 때
};

struct Obstacle {
    bool active = false;
    ObstacleType type = ObstacleType::Eraser;
    int32_t x = 0;      ///< 왼쪽 x (Q8)
    int16_t y = 0;      ///< 위쪽 y (px). Gap은 kGroundY
    uint8_t w = 0, h = 0;
};

/** 장애물 종류별 크기·높이·등장 점수 */
struct ObstacleSpec {
    uint8_t w, h;
    int16_t y;          ///< 위쪽 y (px)
    uint32_t unlockScore;
};
const ObstacleSpec& specOf(ObstacleType t);

/** 사각형 겹침 (반열린 구간 [x, x+w)) */
bool rectsOverlap(int ax, int ay, int aw, int ah, int bx, int by, int bw, int bh);

class Game {
public:
    static constexpr int kMaxObstacles = 6;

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
    uint8_t tick(bool pressed, bool held);

    State state() const { return _state; }
    bool canRestart() const { return _state == State::Over && _overTicks >= kRestartDelayTicks; }

    // ── 그리기용 ──
    int robotY() const { return (int)(_robotY / kQ); }   ///< 로봇 위쪽 y (px)
    bool onGround() const { return _onGround; }
    uint8_t runFrame() const { return _runFrame; }       ///< 0 또는 1
    const Obstacle& obstacle(int i) const { return _obs[i]; }
    uint32_t score() const { return _score; }
    uint32_t hiScore() const { return _hiScore; }
    void setHiScore(uint32_t v) { _hiScore = v; }
    bool newRecord() const { return _newRecord; }
    int32_t speed() const { return _speed; }             ///< Q8 px/틱
    uint32_t distancePx() const { return (uint32_t)(_distance / kQ); }
    /** 로봇 발이 책상 틈 위에 있는가 */
    bool overGap() const;

    // ── 테스트용 ──
    void setAutoSpawn(bool on) { _autoSpawn = on; }
    void setSpeed(int32_t q8) { _speed = q8; }
    /** 장애물을 세계 x(px)에 직접 놓는다. Gap의 폭은 w로 준다 (0이면 기본 32) */
    bool spawnAt(ObstacleType t, int xPx, uint8_t gapW = 0);
    void clearObstacles();
    /** 최소 장애물 간격 (px) — 현재 속도에서 가장 긴 점프가 끝나고 여유를 두는 거리 */
    int minSpawnGapPx(ObstacleType next) const;

private:
    uint32_t rand32();
    void spawnRandom();
    void crash(uint8_t& ev);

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
