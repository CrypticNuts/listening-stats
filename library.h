/* The songs on the player: the play log knows no genres, and not what was never played. SPDX-License-Identifier: MIT */
#ifndef LIBRARY_H
#define LIBRARY_H
#include "plays.h"
#include "y2ui.h"

typedef struct { const char *path, *artist, *title, *genres; int seconds; } song;
typedef struct { char *text; song *all; int count; bool read; } library;    /* by title; the strings are in `text` */

/* Find all songs, and read the tags of those that weren't there last time or that the plays know by another artist;
 * `afresh`: of all. Then give each play the artist its song has now.
 * 0, or Y2_WENT_BACK or Y2_MUST_END when the owner stopped it: then nothing changes. */
int library_read(y2_program *, library *, history *, bool afresh);
void library_free(library *);

/* The song that was played, or NULL when it isn't on the player any more. */
const song *library_find(const library *, const play *);
/* Plays by genre, as rank_plays(). */
int rank_genres(const library *, span, ranked **out);
bool song_has_genre(const song *, const char *genre);
/* How many songs on the player have been played. */
int library_heard(const library *, span);
#endif
