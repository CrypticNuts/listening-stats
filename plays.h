/* The plays Reborn wrote down, and what can be counted in them. SPDX-License-Identifier: MIT */
#ifndef PLAYS_H
#define PLAYS_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef struct {
    int64_t at;                      /* when it began, seconds since 1970, UTC */
    int seconds;                     /* the song's length */
    const char *artist, *album, *title;
    const char *logged;              /* the artist as written down; the tags may have been corrected since */
} play;
typedef struct { char *text; play *all; int count; } history;     /* oldest first; the strings are in `text` */
typedef struct { const play *all; int count; } span;              /* a part of it */

/* Read a log in the format AUDIOSCROBBLER/1.1. `text` ends with a 0 and belongs to the history from then on. */
bool history_read(history *, char *text);
void history_free(history *);

/* Days since 1970 where the owner is; `zone` is that place's distance from UTC in seconds. */
int day_of(int64_t at, int zone);
int weekday_of(int day);                                          /* 0: Monday */
int hour_of(int64_t at, int zone);
int month_of(int day);                                            /* months since the year 0 */
span history_days(const history *, int first, int last, int zone);

typedef struct { const char *name; int days; } period;            /* 0 days: everything */
enum { PERIODS = 4 };
extern const period periods[PERIODS];

typedef enum { BY_SONG, BY_ARTIST, BY_ALBUM, BY_GENRE } rank_by;
typedef struct {
    const char *name, *artist;                                    /* `artist` of a song or an album, or "" */
    const play *first, *last;
    int plays;
    int64_t seconds;
} ranked;
/* One play under one name; a play has several genres. */
typedef struct { const char *name, *artist; const play *play; } entry;

/* The entries of one name added up, most played first. How many; `out` is to free(). Sorts `entries`. */
int rank_entries(entry *entries, int count, ranked **out);
/* Songs, artists or albums. */
int rank_plays(span, rank_by, ranked **out);

int64_t seconds_of(span);
/* The longest run of days with music, and the one that still goes on. */
void streaks_of(span, int today, int zone, int *longest, int *now);
#endif
