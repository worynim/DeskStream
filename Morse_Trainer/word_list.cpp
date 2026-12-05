// worynim@gmail.com
/**
 * @file word_list.cpp
 * @brief 단어 목록 데이터
 */
#include "word_list.h"

#include "config.h"

namespace mt {

static const char* const kL1[] = {   // 2~3글자
    "IT",  "ON",  "THE", "CAT", "DOG", "AND", "YOU", "ARE", "FOR", "NOT", "BUT", "HAS", "HIS", "HER", "SUN",
    "RUN", "SEA", "SKY", "RED", "ONE", "TWO", "TEN", "BOX", "CUP", "HAT", "MAP", "PEN", "BIG", "HOT", "NEW",
    "OLD", "YES", "NO",  "GO",  "TO",  "UP",  "IN",  "AT",  "AS",  "BE",  "DO",  "WE",  "ME",  "MY",  "SO",
    "OR",  "IF",  "OF",  "BY",  "AN",  "AM",  "HE",  "US",  "OK",  "EAT", "FUN", "JOY", "KEY", "ZOO", "WAY",
};
static const char* const kL2[] = {   // 4글자
    "TIME", "WORK", "LOVE", "MAKE", "GOOD", "BOOK", "HOME", "FISH", "BIRD", "TREE", "STAR", "MOON",
    "RAIN", "SNOW", "WIND", "FIRE", "GOLD", "BLUE", "PINK", "DARK", "WARM", "COLD", "FAST", "SLOW",
    "HELP", "CALL", "SEND", "TONE", "BEAM", "WAVE", "BAND", "MAST", "CODE", "DASH", "WORD", "NAME",
    "CITY", "ROAD", "SHIP", "BOAT", "LAKE", "HILL", "DESK", "LAMP", "CAKE", "MILK", "SALT", "JUMP",
    "PLAY", "SING", "READ", "WALK", "TALK", "OPEN", "EASY", "HARD", "QUIZ", "ZERO", "FIVE", "NINE",
};
static const char* const kL3[] = {   // 5글자
    "RADIO", "MORSE", "SOUND", "LIGHT", "WATER", "EARTH", "OCEAN", "RIVER", "GREEN", "BLACK",
    "WHITE", "HAPPY", "SMILE", "PEACE", "MUSIC", "PIANO", "TABLE", "CHAIR", "HOUSE", "PHONE",
    "CLOCK", "TIMER", "POWER", "NORTH", "SOUTH", "SPEED", "QUICK", "BRAVE", "STORM", "CLOUD",
    "SUNNY", "NIGHT", "DREAM", "HEART", "PAPER", "FRUIT", "APPLE", "LEMON", "GRAPE", "BREAD",
    "SUGAR", "HONEY", "TIGER", "ZEBRA", "HORSE", "MOUSE", "EAGLE", "PILOT", "TRAIN", "PLANE",
};
static const char* const kL4[] = {   // 6~7글자
    "SIGNAL",  "ANTENNA", "STATION", "CONTACT", "MESSAGE", "LETTER",  "NUMBER",  "SUMMER",  "WINTER",
    "SPRING",  "AUTUMN",  "ORANGE",  "PURPLE",  "YELLOW",  "SILVER",  "BRIDGE",  "CASTLE",  "GARDEN",
    "FOREST",  "ISLAND",  "PLANET",  "ROCKET",  "SPIRIT",  "TRAVEL",  "WEATHER", "KITCHEN", "WINDOW",
    "PICTURE", "CAPTAIN", "BATTERY", "CIRCUIT", "FREEDOM", "JOURNEY", "THUNDER", "RAINBOW", "MORNING",
    "EVENING", "PUZZLE",  "RHYTHM",  "SCHOOL",  "FRIEND",  "FAMILY",  "DOCTOR",  "CAMERA",  "MARKET",
    "OFFICE",  "COFFEE",  "BUTTER",  "CHEESE",  "MONKEY",  "RABBIT",  "DRAGON",
};
static const char* const kL5[] = {   // 무전 약어·Q부호
    "CQ",  "DE",  "QTH", "QSL", "QRZ", "QRM", "QRN", "QSB", "QSY", "QRT", "QRL", "QRS", "QRQ", "QRV",
    "QSO", "RST", "73",  "88",  "599", "TNX", "TU",  "FB",  "OM",  "YL",  "XYL", "SOS", "KN",  "AR",
    "SK",  "BK",  "GM",  "GE",  "GN",  "UR",  "HR",  "ES",  "WX",  "ANT", "PWR", "RIG", "OP",  "CUL",
    "HW",  "AGN", "PSE", "BTU",
};

struct Level {
    const char* const* words;
    int count;
    const char* name;
};
#define MT_LEVEL(a, name) {a, (int)(sizeof(a) / sizeof(a[0])), name}
static const Level kLevels[kWordLevels] = {
    MT_LEVEL(kL1, "2-3 LETTERS"), MT_LEVEL(kL2, "4 LETTERS"),   MT_LEVEL(kL3, "5 LETTERS"),
    MT_LEVEL(kL4, "6-7 LETTERS"), MT_LEVEL(kL5, "HAM ABBREV"),
};

int wordCount(uint8_t level) { return level >= 1 && level <= kWordLevels ? kLevels[level - 1].count : 0; }

const char* wordAt(uint8_t level, int i) {
    if (i < 0 || i >= wordCount(level)) return "";
    return kLevels[level - 1].words[i];
}

const char* wordLevelName(uint8_t level) { return wordCount(level) ? kLevels[level - 1].name : ""; }

}  // namespace mt
