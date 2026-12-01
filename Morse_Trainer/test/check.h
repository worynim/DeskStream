// worynim@gmail.com
/** @file check.h  @brief 호스트 테스트용 아주 작은 검사 매크로 */
#ifndef MORSE_TRAINER_TEST_CHECK_H
#define MORSE_TRAINER_TEST_CHECK_H
#include <stdio.h>
static int g_fail = 0;
#define CHECK(cond)                                                              \
    do {                                                                         \
        if (!(cond)) {                                                           \
            printf("  FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond);             \
            g_fail++;                                                            \
        }                                                                        \
    } while (0)
#define CHECK_EQ(a, b)                                                           \
    do {                                                                         \
        long _a = (long)(a), _b = (long)(b);                                     \
        if (_a != _b) {                                                          \
            printf("  FAIL %s:%d  %s == %s  (%ld vs %ld)\n", __FILE__, __LINE__, \
                   #a, #b, _a, _b);                                              \
            g_fail++;                                                            \
        }                                                                        \
    } while (0)
#endif
