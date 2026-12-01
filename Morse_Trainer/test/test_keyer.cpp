// worynim@gmail.com
/** @file test_keyer.cpp  @brief 키 판정 — 점·선, 글자 끝, 띄어쓰기, 자동 속도, 정정 부호 */
#include <string.h>
#include <string>
#include "check.h"
#include "keyer.h"
using namespace mt;

/** 사람이 치는 것처럼: 문자열의 각 글자를 unit 속도로 친다 (지터 비율 jit%) */
struct Sim {
    Keyer k;
    uint32_t t = 1000;
    std::string out;
    int errors = 0;
    uint32_t seed = 12345;
    int rnd(int pct) {   // -pct..+pct %
        seed = seed * 1103515245u + 12345u;
        return (int)((seed >> 16) % (2 * pct + 1)) - pct;
    }
    void pump(uint32_t until) {
        for (; t < until; t++) {
            KeyEvent e = k.poll(t);
            if (e.type == KeyEv::Char) out += e.ch ? e.ch : '*';
            else if (e.type == KeyEv::Space) out += ' ';
            else if (e.type == KeyEv::Error) errors++;
        }
    }
    void press(uint32_t ms) {
        k.down(t);
        pump(t + ms);
        k.up(t);
    }
    void send(const char* code, uint32_t unit, int jit = 0) {
        for (const char* e = code; *e; e++) {
            uint32_t d = (*e == '-' ? 3 : 1) * unit;
            press((uint32_t)((int)d + (int)d * rnd(jit) / 100));
            pump(t + (uint32_t)((int)unit + (int)unit * rnd(jit) / 100));
        }
        pump(t + 2 * unit);   // 글자 간격 3단위
    }
    void word(uint32_t unit) { pump(t + 4 * unit); }   // 3 + 4 = 7단위
    void sendText(const char* s, uint32_t unit, int jit = 0);
};

#include "morse_code.h"
void Sim::sendText(const char* s, uint32_t unit, int jit) {
    for (const char* p = s; *p; p++) {
        if (*p == ' ') word(unit);
        else send(morseEncode(*p), unit, jit);
    }
    pump(t + 10 * unit);
}

int main() {
    // 1) 고정 15 WPM: 점 80ms
    {
        Sim s;
        s.k.setFixedWpm(15);
        s.k.reset(100);
        CHECK_EQ(s.k.dotMs(), 80);
        CHECK_EQ(s.k.wpm(), 15);
        s.sendText("CQ DE K", 80);
        CHECK(s.out == "CQ DE K ");
    }
    // 2) 자동: 출발 12 WPM인데 실제로 6 WPM(200ms)으로 쳐도 몇 글자 뒤엔 맞는다
    {
        Sim s;
        s.k.reset(100);
        s.sendText("PARIS PARIS", 200, 10);
        CHECK(s.out.size() >= 11);
        // 두 번째 PARIS는 정확해야 한다
        CHECK(s.out.substr(s.out.size() - 6) == "PARIS ");
        CHECK(s.k.wpm() >= 5 && s.k.wpm() <= 7);
    }
    // 3) 자동: 빠른 25 WPM(48ms)
    {
        Sim s;
        s.k.reset(100);
        s.sendText("TEST HELLO WORLD", 48, 10);
        CHECK(s.out.size() > 6);
        CHECK(s.out.substr(s.out.size() - 12) == "HELLO WORLD ");
        CHECK(s.k.wpm() >= 23 && s.k.wpm() <= 27);
    }
    // 4) 속도가 바뀌어도 따라간다 (20 → 8 WPM)
    {
        Sim s;
        s.k.reset(60);
        s.sendText("PARIS", 60, 5);
        s.sendText("THE QUICK FOX", 150, 5);
        CHECK(s.out.substr(s.out.size() - 4) == "FOX ");
        CHECK(s.k.wpm() >= 7 && s.k.wpm() <= 9);
    }
    // 5) 정정 부호: 점 8개 → Error, 띄어쓰기 없음
    {
        Sim s;
        s.k.setFixedWpm(12);
        s.k.reset(100);
        s.send("........", 100);
        s.pump(s.t + 2000);
        CHECK_EQ(s.errors, 1);
        CHECK(s.out == "");
    }
    // 6) 표에 없는 부호 → ch 0, 너무 긴 부호 → ch 0
    {
        Sim s;
        s.k.setFixedWpm(12);
        s.k.reset(100);
        s.send("..--", 100);
        s.send("----------", 100);
        s.pump(s.t + 2000);
        CHECK(s.out == "** ");
    }
    // 7) 잡음(짧은 누름)은 무시
    {
        Keyer k;
        k.setFixedWpm(12);
        k.reset(100);
        k.down(0);
        CHECK(k.up(5).type == KeyEv::None);
        CHECK_EQ(k.patternLen(), 0);
        k.down(10);
        KeyEvent e = k.up(110);
        CHECK(e.type == KeyEv::Element && e.element == '.');
        CHECK(strcmp(k.pattern(), ".") == 0);
        k.clearPattern();
        CHECK(k.poll(10000).type == KeyEv::None);
    }
    // 8) 경계: 기하평균
    {
        Keyer k;
        k.setFixedWpm(12);
        k.reset(100);
        CHECK_EQ(k.thresholdMs(), 173);
        CHECK_EQ(k.charGapMs(), 250);
        CHECK_EQ(k.wordGapMs(), 500);
        CHECK_EQ(isqrt32(30000), 173);
        CHECK_EQ(isqrt32(0), 0);
        CHECK_EQ(isqrt32(4294967295u), 65535);
    }
    // 9) 고정 → 자동 전환 후 속도 유지
    {
        Keyer k;
        k.setFixedWpm(20);
        k.reset(100);
        k.setFixedWpm(0);
        CHECK_EQ(k.wpm(), 20);
    }
    return g_fail ? 1 : 0;
}
