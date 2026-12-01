/* URL percent-encoding (see mui_url.h). Host tested in tests/mui_url_test.c. */
#include "mui_url.h"

#include <string.h>

static int url_keep(unsigned char c) {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || (c != 0 && strchr("-._~:/?#[]@!$&'()*+,;=%", c) != NULL);
}

static int url_hex(unsigned char c) {
    return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1;
}

unsigned long url_encode(const char* in, char* out) {
    static const char hex[] = "0123456789ABCDEF";
    unsigned long n = 0;
    const unsigned char* s;
    for (s = (const unsigned char*)in; *s; s++) {
        if (url_keep(*s)) {
            if (out) out[n] = (char)*s;
            n++;
        } else {
            if (out) out[n] = '%', out[n + 1] = hex[*s >> 4], out[n + 2] = hex[*s & 15];
            n += 3;
        }
    }
    if (out) out[n] = '\0';
    return n + 1;
}

unsigned long url_decode(const char* in, char* out) {
    unsigned long n = 0;
    const unsigned char* s = (const unsigned char*)in;
    while (*s) {
        int hi = s[0] == '%' ? url_hex(s[1]) : -1;
        int lo = hi >= 0 ? url_hex(s[2]) : -1;
        if (lo >= 0) {
            if (out) out[n] = (char)(hi * 16 + lo);
            s += 3;
        } else {
            if (out) out[n] = (char)*s;
            s++;
        }
        n++;
    }
    if (out) out[n] = '\0';
    return n + 1;
}
