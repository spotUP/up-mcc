/* Host test of the UP-Hyperlink URL percent-encoding (src/mui_url.c). */
#include "mui_url.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

int main(void) {
    char b[64];
    assert(url_encode("http://a.b/x y?q=1&r=\xe5", NULL) == 27);
    assert(url_encode("http://a.b/x y?q=1&r=\xe5", b) == 27 && !strcmp(b, "http://a.b/x%20y?q=1&r=%E5"));
    assert(url_decode(b, NULL) == 23);
    assert(url_decode(b, b) == 23 && !strcmp(b, "http://a.b/x y?q=1&r=\xe5")); /* in place: output never outruns input */
    assert(url_decode("50%", b) == 4 && !strcmp(b, "50%"));
    assert(url_decode("%zz%4a", b) == 5 && !strcmp(b, "%zzJ"));
    assert(url_encode("", b) == 1 && b[0] == 0);
    puts("mui-url OK");
    return 0;
}
