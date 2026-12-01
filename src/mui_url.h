/* Pure-C URL percent-encoding for UP-Hyperlink (MUIM_Hyperlink_Encode / _Decode). No Amiga headers, no allocation. */
#ifndef MUI_URL_H
#define MUI_URL_H

/* Encode in into out: every byte outside the RFC 3986 unreserved and reserved sets (and '%') becomes %XX. out == NULL only counts.
 * Returns the bytes the result needs, the terminating NUL included. */
unsigned long url_encode(const char* in, char* out);
/* Decode %XX escapes of in into out (a malformed escape is copied as is). out == NULL only counts. Returns bytes needed, NUL included. */
unsigned long url_decode(const char* in, char* out);

#endif
