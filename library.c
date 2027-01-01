/* SPDX-License-Identifier: MIT */
#define _GNU_SOURCE
#include "library.h"
#include "tags.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#define SAVED "songs"                           /* path, seconds, artist, title, genres; a line for each song */
enum { DEEPEST = 12 };

typedef struct { char **all; int count, room; } paths;

static bool is_song(const char *name) {
    static const char *const kinds[] = {"flac", "mp3", "m4a", "aac", "ogg", "oga", "opus", "wav", "aif", "aiff", "ape", "wv"};
    const char *kind = strrchr(name, '.');
    for (size_t i = 0; kind && i < sizeof(kinds) / sizeof(*kinds); i++) if (!strcasecmp(kind + 1, kinds[i])) return true;
    return false;
}
/* What Reborn keeps apart from music. */
static bool is_other(const char *folder) {
    return !strcasecmp(folder, "Audiobooks") || !strcasecmp(folder, "Podcasts") || !strcasecmp(folder, "Apps");
}

/* 0, or what the owner wants instead of waiting. */
static int asked_to_stop(y2_program *p) {
    for (y2_event e; (e = y2_wait(p, 0)).kind != Y2_NOTHING;) {
        if (e.kind == Y2_END) return Y2_MUST_END;
        if (e.kind == Y2_RELEASED && e.button == Y2_BACK) return Y2_WENT_BACK;
    }
    return 0;
}

/* 0, or what asked_to_stop() said before one of the folders. */
static int find_songs(y2_program *p, paths *to, const char *folder, int depth) {
    y2_entry *entries = NULL;
    int stopped = asked_to_stop(p), count = stopped ? 0 : y2_list(p, folder, &entries);
    for (int i = 0; i < count && !stopped; i++) {
        char *path;
        if (strpbrk(entries[i].name, "\t\n") || asprintf(&path, "%s/%s", folder, entries[i].name) < 0) continue;
        if (entries[i].folder) {
            if (depth < DEEPEST && !(depth == 0 && is_other(entries[i].name))) stopped = find_songs(p, to, path, depth + 1);
        } else if (is_song(entries[i].name)) {
            if (to->count == to->room) {
                char **more = realloc(to->all, (size_t)(to->room = to->room * 2 + 64) * sizeof(char *));
                if (!more) { to->room = to->count; free(path); continue; }
                to->all = more;
            }
            to->all[to->count++] = path;
            continue;
        }
        free(path);
    }
    free(entries);
    return stopped;
}

static int by_title(const void *a, const void *b) { return strcasecmp(((const song *)a)->title, ((const song *)b)->title); }
static int by_path(const void *a, const void *b) { return strcmp(((const song *)a)->path, ((const song *)b)->path); }

/* Takes `text` as it was saved. */
static void take_text(library *l, char *text) {
    int lines = 1;
    for (const char *at = text; *at; at++) lines += *at == '\n';
    *l = (library){.text = text, .all = malloc((size_t)lines * sizeof(song))};
    for (char *line; l->all && (line = strsep(&text, "\n"));) {
        char *field[5];
        int i = 0;
        while (i < 5 && (field[i] = strsep(&line, "\t"))) i++;
        if (i == 5) l->all[l->count++] = (song){field[0], field[2], field[3], field[4], atoi(field[1])};
    }
}
void library_free(library *l) {
    free(l->all);
    free(l->text);
    *l = (library){0};
}

/* The first song with this title, or NULL; those after it may have it too. `l` is sorted by title. */
static song *first_titled(const library *l, const char *title) {
    int low = 0, high = l->count;
    while (low < high) {
        int middle = (low + high) / 2;
        if (strcasecmp(l->all[middle].title, title) < 0) low = middle + 1; else high = middle;
    }
    return low < l->count && !strcasecmp(l->all[low].title, title) ? &l->all[low] : NULL;
}
static bool same_artist(const song *s, const play *p) { return !strcasecmp(s->artist, p->logged); }
/* The length settles it where the artist was corrected after the play. */
static bool is_played(const song *s, const play *p) {
    return same_artist(s, p) || (s->seconds && abs(s->seconds - p->seconds) <= 1);
}
const song *library_find(const library *l, const play *p) {
    const song *found = NULL;
    for (const song *s = first_titled(l, p->title); s && s < l->all + l->count && !strcasecmp(s->title, p->title); s++) {
        if (same_artist(s, p)) return s;
        if (!found && is_played(s, p)) found = s;
    }
    return found;
}

static void no_breaks(char *text) { for (; *text; text++) if (*text == '\t' || *text == '\n' || *text == '\r') *text = ' '; }

static void write_new(y2_program *p, const char *path, FILE *out) {
    tags t = {0};
    int fd = y2_open_file(p, path);
    if (fd >= 0) tags_read(fd, &t);
    if (!*t.title) {
        const char *name = strrchr(path, '/') + 1;
        snprintf(t.title, sizeof(t.title), "%.*s", (int)(strrchr(name, '.') - name), name);
    }
    no_breaks(t.artist); no_breaks(t.title); no_breaks(t.genres);
    fprintf(out, "%s\t%d\t%s\t%s\t%s\n", path, t.seconds, t.artist, t.title, t.genres);
}

/* What was saved of a song that the plays know by another artist may be out of date: forget it. */
static void forget_doubtful(library *old, const history *plays) {
    int kept = 0;
    qsort(old->all, (size_t)old->count, sizeof(song), by_title);
    bool *doubtful = calloc((size_t)old->count + 1, 1);
    for (int i = 0; doubtful && i < plays->count; i++) {
        const song *s = library_find(old, &plays->all[i]);
        if (s && !same_artist(s, &plays->all[i])) doubtful[s - old->all] = true;
    }
    for (int i = 0; i < old->count; i++) if (!doubtful || !doubtful[i]) old->all[kept++] = old->all[i];
    old->count = kept;
    free(doubtful);
    qsort(old->all, (size_t)old->count, sizeof(song), by_path);
}

/* Write a line for each path, from `old` where it's known. Stopped early, it has what was read so far. */
static int write_songs(y2_program *p, const paths *found, const library *old, FILE *out) {
    int fresh = 0;
    for (int i = 0; i < found->count; i++) {
        const song key = {.path = found->all[i]};
        const song *known = old->count ? bsearch(&key, old->all, (size_t)old->count, sizeof(song), by_path) : NULL;
        if (known) {
            fprintf(out, "%s\t%d\t%s\t%s\t%s\n", known->path, known->seconds, known->artist, known->title, known->genres);
            continue;
        }
        if (fresh++ % 16 == 0) {
            int stop = asked_to_stop(p);
            if (stop) return stop;
            y2_working(p, "Reading your songs …", 100 * i / found->count);
        }
        write_new(p, found->all[i], out);
    }
    return 0;
}

int library_read(y2_program *p, library *l, history *plays, bool afresh) {
    paths found = {0};
    library old = {0};
    char *saved = afresh ? NULL : y2_load(p, SAVED, NULL), *text = NULL;
    size_t size = 0;
    y2_working(p, "Looking for songs …", -1);
    int stopped = find_songs(p, &found, "internal", 0);
    if (!stopped) stopped = find_songs(p, &found, "sd", 0);
    if (saved) take_text(&old, saved);
    if (old.count) forget_doubtful(&old, plays);
    FILE *out = stopped ? NULL : open_memstream(&text, &size);
    if (!stopped) stopped = out ? write_songs(p, &found, &old, out) : Y2_WENT_BACK;
    if (out && fclose(out)) stopped = Y2_WENT_BACK;
    for (int i = 0; i < found.count; i++) free(found.all[i]);
    free(found.all);
    library_free(&old);
    if (text && size && !(afresh && stopped)) y2_save(p, SAVED, text, size);     /* goes on from here next time */
    if (stopped) { free(text); return stopped; }
    library_free(l);
    take_text(l, text);
    l->read = l->all != NULL;
    if (l->count) qsort(l->all, (size_t)l->count, sizeof(song), by_title);
    for (play *one = plays->all; one < plays->all + plays->count; one++) {
        const song *s = library_find(l, one);
        one->artist = s && *s->artist ? s->artist : one->logged;
    }
    return 0;
}

int rank_genres(const library *l, span plays, ranked **out) {
    int count = 0, room = 0;
    entry *entries = NULL;
    static char names[64][64];                  /* each genre once; the library has them in lists */
    int known = 0;
    for (const play *p = plays.all; p < plays.all + plays.count; p++) {
        const song *s = library_find(l, p);
        for (const char *at = s ? s->genres : ""; *at; at += strcspn(at, ";"), at += *at == ';') {
            int length = (int)strcspn(at, ";"), i = 0;
            if (length >= (int)sizeof(names[0])) continue;
            while (i < known && ((int)strlen(names[i]) != length || strncasecmp(names[i], at, (size_t)length))) i++;
            if (i == 64) continue;
            if (i == known) snprintf(names[known++], sizeof(names[0]), "%.*s", length, at);
            if (count == room) {
                entry *more = realloc(entries, (size_t)(room = room * 2 + 256) * sizeof(entry));
                if (!more) { room = count; continue; }
                entries = more;
            }
            entries[count++] = (entry){names[i], "", p};
        }
    }
    *out = NULL;
    count = entries ? rank_entries(entries, count, out) : 0;
    free(entries);
    return count;
}

bool song_has_genre(const song *s, const char *genre) {
    size_t length = strlen(genre);
    for (const char *at = s->genres; *at; at += strcspn(at, ";"), at += *at == ';')
        if (strcspn(at, ";") == length && !strncasecmp(at, genre, length)) return true;
    return false;
}

int library_heard(const library *l, span plays) {
    bool *heard = calloc((size_t)l->count + 1, 1);
    ranked *songs;
    int count = rank_plays(plays, BY_SONG, &songs), all = 0;
    for (int i = 0; heard && i < count; i++) {
        song *s = first_titled(l, songs[i].name);
        for (; s && s < l->all + l->count && !strcasecmp(s->title, songs[i].name); s++)
            if (is_played(s, songs[i].first)) heard[s - l->all] = true;
    }
    for (int i = 0; heard && i < l->count; i++) all += heard[i];
    free(songs);
    free(heard);
    return all;
}
