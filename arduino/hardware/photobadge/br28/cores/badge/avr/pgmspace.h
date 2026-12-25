#pragma once
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

/* The badge reads constants like any other memory, so these are the plain functions. */
#define PROGMEM
#define PGM_P const char *
#define PGM_VOID_P const void *
#define PSTR(s) (s)

#define pgm_read_byte(p) (*(const uint8_t *)(p))
#define pgm_read_word(p) (*(const uint16_t *)(p))
#define pgm_read_dword(p) (*(const uint32_t *)(p))
#define pgm_read_float(p) (*(const float *)(p))
#define pgm_read_ptr(p) (*(const void *const *)(p))
#define pgm_read_byte_near pgm_read_byte
#define pgm_read_word_near pgm_read_word

#define memcpy_P memcpy
#define memcmp_P memcmp
#define strcpy_P strcpy
#define strncpy_P strncpy
#define strcat_P strcat
#define strcmp_P strcmp
#define strncmp_P strncmp
#define strlen_P strlen
#define strstr_P strstr
#define sprintf_P sprintf
#define snprintf_P snprintf

#ifdef __cplusplus
extern "C" {
#endif
char *dtostrf(double value, signed char width, unsigned char precision, char *out);
static inline char *ltoa(long v, char *s, int base) { return itoa((int)v, s, base); }
static inline char *ultoa(unsigned long v, char *s, int base) { return utoa((unsigned)v, s, base); }
#ifdef __cplusplus
}
#endif
