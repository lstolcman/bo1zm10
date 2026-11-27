#include "str_fold.h"

struct StrFoldEntry { unsigned int code; const char *ascii; };
static const StrFoldEntry str_fold_table[] = {
#include "str_fold_table.inc"
};

// Decode one UTF-8 code point; malformed bytes yield U+FFFD and advance one byte.
static void Str_FoldNext(const unsigned char **p, unsigned int *code)
{
    const unsigned char *s = *p;
    unsigned int c = 0xFFFD, v;
    int n, i;

    if (s[0] < 0x80)                { *code = s[0]; *p = s + 1; return; }
    else if ((s[0] & 0xE0) == 0xC0) { v = s[0] & 0x1F; n = 1; }
    else if ((s[0] & 0xF0) == 0xE0) { v = s[0] & 0x0F; n = 2; }
    else if ((s[0] & 0xF8) == 0xF0) { v = s[0] & 0x07; n = 3; }
    else                            { *p = s + 1; *code = c; return; }
    for (i = 1; i <= n; ++i) {
        if (!s[i] || (s[i] & 0xC0) != 0x80) { *p = s + i; *code = c; return; }
        v = (v << 6) | (s[i] & 0x3F);
    }
    *p = s + n + 1;
    *code = v;
}

static const char *Str_FoldLookup(unsigned int code)
{
    int lo = 0, hi = (int)(sizeof(str_fold_table) / sizeof(str_fold_table[0])) - 1;

    while (lo <= hi) {
        int mid = (lo + hi) / 2;
        if (str_fold_table[mid].code == code) return str_fold_table[mid].ascii;
        if (str_fold_table[mid].code < code) lo = mid + 1; else hi = mid - 1;
    }
    return 0;
}

void Str_FoldToAscii(const char *utf8, char *out, int outSize)
{
    const unsigned char *p;
    int o = 0;

    if (!out || outSize <= 0) return;
    out[0] = 0;
    if (!utf8) return;
    p = (const unsigned char *)utf8;
    while (*p && o < outSize - 1) {
        unsigned int code;
        const char *rep;
        Str_FoldNext(&p, &code);
        if (code < 0x80) { out[o++] = (char)code; continue; }
        rep = Str_FoldLookup(code);
        if (!rep) rep = "?";
        while (*rep && o < outSize - 1) out[o++] = *rep++;
    }
    out[o] = 0;
}
