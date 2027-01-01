/* What a song file says about itself: FLAC and MP3. SPDX-License-Identifier: MIT */
#ifndef TAGS_H
#define TAGS_H
#include <stddef.h>

typedef struct {
    char artist[256], title[256];
    char genres[256];                /* "Rock;Jazz" */
    int seconds;                     /* 0: not known */
} tags;

/* Reads from `fd` and closes it. What isn't there stays empty. */
void tags_read(int fd, tags *);
/* The cover inside, a JPEG or PNG file to free(), or NULL. Closes `fd`. */
char *tags_cover(int fd, size_t *size);
#endif
