// worynim@gmail.com
/**
 * @file text_log.cpp
 * @brief 풀이된 글자 기록 구현
 */
#include "text_log.h"

#include <string.h>

namespace mt {

void TextLog::clear() {
    _len = 0;
    _buf[0] = 0;
}

void TextLog::add(char c) {
    if (c == ' ' && (_len == 0 || _buf[_len - 1] == ' ')) return;
    if (_len >= kCap) {   // 앞 1/4을 버린다 (자주 옮기지 않게)
        const int drop = kCap / 4;
        memmove(_buf, _buf + drop, (size_t)(_len - drop));
        _len -= drop;
    }
    _buf[_len++] = c;
    _buf[_len] = 0;
}

void TextLog::backspace() {
    while (_len > 0 && _buf[_len - 1] == ' ') _len--;
    if (_len > 0) _len--;
    _buf[_len] = 0;
}

int TextLog::tailLines(char out[][kTextCols + 1], int maxLines) const {
    // 앞에서부터 줄을 나누며 마지막 maxLines줄만 링으로 남긴다
    int count = 0;
    int i = 0;
    while (i < _len) {
        while (i < _len && _buf[i] == ' ') i++;   // 줄 머리 띄어쓰기 건너뜀
        if (i >= _len) break;
        int end = i + kTextCols;
        if (end >= _len) {
            end = _len;
        } else if (_buf[end] != ' ') {   // 단어 중간에서 잘리면 앞 띄어쓰기에서 끊는다
            int sp = end;
            while (sp > i && _buf[sp] != ' ') sp--;
            if (sp > i) end = sp;
        }
        char* line = out[count % maxLines];
        int n = end - i;
        while (n > 0 && _buf[i + n - 1] == ' ') n--;
        memcpy(line, _buf + i, (size_t)n);
        line[n] = 0;
        count++;
        i = end;
    }
    if (count <= maxLines) return count;
    // 링을 오래된 순서로 돌린다
    char tmp[16][kTextCols + 1];
    const int start = count % maxLines;
    for (int k = 0; k < maxLines; k++) memcpy(tmp[k], out[(start + k) % maxLines], kTextCols + 1);
    for (int k = 0; k < maxLines; k++) memcpy(out[k], tmp[k], kTextCols + 1);
    return maxLines;
}

const char* TextLog::tail(int n) const {
    if (_len <= n) return _buf;
    int s = _len - n;
    while (s < _len && _buf[s] != ' ') s++;   // 단어 중간이면 다음 단어부터
    while (s < _len && _buf[s] == ' ') s++;
    if (s >= _len) s = _len - n;               // 한 단어가 n보다 길면 그냥 자른다
    return _buf + s;
}

}  // namespace mt
