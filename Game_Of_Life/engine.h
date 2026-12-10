#ifndef ENGINE_H
#define ENGINE_H

#include <Arduino.h>

#define GRID_WIDTH 512
#define GRID_HEIGHT 64
#define GRID_WIDTH_BYTES (GRID_WIDTH / 8)
#define GRID_BUFFER_SIZE (GRID_HEIGHT * GRID_WIDTH_BYTES)

class GameEngine {
public:
    GameEngine();
    /** 버퍼 2개(각 4KB)를 잡고 무작위로 채운다. 메모리가 모자라면 false (버퍼 없음) */
    bool init();
    void computeNextGeneration();
    void randomize();
    /**
     * 패턴이 멈췄는가 — 직전 세대와 같거나(고정) 2세대 전과 같다(2세대 주기 반복).
     * 세대마다 해시만 비교한다 (randomize() 뒤 두 세대는 false).
     */
    bool isStagnant() const { return _hashCount >= 3 && (_hash[0] == _hash[1] || _hash[0] == _hash[2]); }
    bool getCell(int x, int y) const;
    void setCell(int x, int y, bool alive);
    
    // 포인터 반환 (디스플레이 렌더링용)
    const uint8_t* getCurrentBuffer() const { return current_gen; }

private:
    uint8_t* current_gen;
    uint8_t* next_gen;
    uint32_t _hash[3] = {0, 0, 0};   ///< 지금·1세대 전·2세대 전 해시
    uint8_t _hashCount = 0;           ///< 쌓인 해시 수 (최대 3)

    void pushHash();

    inline bool getCellInternal(const uint8_t* buf, int x, int y) const {
        // Toroidal wrap (가장자리가 반대편과 이어지도록 처리)
        if (x < 0) x = GRID_WIDTH - 1;
        else if (x >= GRID_WIDTH) x = 0;
        if (y < 0) y = GRID_HEIGHT - 1;
        else if (y >= GRID_HEIGHT) y = 0;
        
        // MSB-first 포맷
        return (buf[y * GRID_WIDTH_BYTES + (x >> 3)] & (0x80 >> (x & 7))) != 0;
    }
};

extern GameEngine engine;

#endif
