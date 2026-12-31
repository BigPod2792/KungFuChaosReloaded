#ifndef PAD_ICONS_H
#define PAD_ICONS_H
#include <stdint.h>

/* See pad_icons.c. */
enum { ICONS_AUTO, ICONS_PS5, ICONS_XBOX, ICONS_ORIGINAL };
void pad_icons_choose(int choice);
void pad_icons_rows(int rows);          /* the picture's height */
int  pad_icons_swap(uint64_t hash, uint32_t w, uint32_t h, uint32_t **argb, uint32_t *size);

#endif
