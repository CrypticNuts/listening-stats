/* Pages with a list of songs, artists, albums or genres. SPDX-License-Identifier: MIT */
#include "app.h"
#include <stdio.h>
#include <stdlib.h>
#include <strings.h>

enum { ROW = 60, SHOWN = 5 };

/* Only what belongs to one artist, album or genre; `name` NULL: everything. */
typedef struct { rank_by by; const char *name, *artist; } part;

typedef struct {
    const char *name, *value;
    char note[160];
    int share;                       /* of 1000, or -1 for no bar */
    const play *cover;               /* whose cover to show, or NULL */
} line;

static void draw_line(const app *a, int y, const line *l, bool on) {
    int right = y2_width(a->p) - EDGE, left = EDGE + (l->cover ? COVER + 12 : 0);
    int room = right - 14 - y2_text_width(l->value, Y2_SMALL) - left;
    uint32_t quiet = on ? look->row_note : y2_style.dim;
    if (on) draw_chosen(a, y, ROW - 2, look->row);
    if (on && !look->cut_out) y2_fill(a->p, EDGE - 10, y, 4, ROW - 2, y2_style.accent);
    if (l->cover) draw_cover(a, EDGE, y + 4, l->cover, false);
    cut_text(a, left, y + 1, l->name, right - left, y2_style.text, Y2_NORMAL);
    cut_text(a, left, y + 32, l->note, room, quiet, Y2_SMALL);
    right_text(a, right, y + 32, l->value, quiet, Y2_SMALL);
    if (l->share >= 0) draw_bar(a, left, y + ROW - 7, 4 + (right - left - 4) * l->share / 1000, 4, on ? look->row_bar : look->bar);
}

/* As next(), but while nothing happens it reads a cover that `shown` still lacks, and has the page drawn again. */
static did next_or_cover(app *a, int *at, int count, bool has_period, const play *const shown[SHOWN]) {
    const play *missing = NULL;
    for (int i = SHOWN - 1; i >= 0; i--) if (shown[i] && cover_missing(a, shown[i], false)) missing = shown[i];
    did what = next(a, at, count, has_period, missing ? 60 : -1);     /* longer than between two steps of the wheel */
    if (what != DID_NOTHING || !missing) return what;
    cover_read(a, missing, false);
    return DID_REDRAW;
}

static int first_shown(int at, int first) { return at < first ? at : at >= first + SHOWN ? at - SHOWN + 1 : first; }

static bool belongs(const app *a, const play *p, const part *to) {
    if (to->by == BY_ARTIST) return !strcasecmp(p->artist, to->name);
    if (to->by == BY_ALBUM) return !strcasecmp(p->album, to->name) && !strcasecmp(p->artist, to->artist);
    const song *s = library_find(&a->songs, p);
    return s && song_has_genre(s, to->name);
}

static int rank_part(const app *a, rank_by by, const part *only, ranked **out) {
    span plays = plays_now(a);
    if (by == BY_GENRE) return rank_genres(&a->songs, plays, out);
    if (!only) return rank_plays(plays, by, out);
    entry *entries = malloc((size_t)(plays.count + 1) * sizeof(entry));
    int count = 0;
    *out = NULL;
    if (!entries) return 0;
    for (const play *p = plays.all; p < plays.all + plays.count; p++)
        if (belongs(a, p, only)) entries[count++] = (entry){p->title, p->artist, p};
    count = rank_entries(entries, count, out);
    free(entries);
    return count;
}

/* Artists and genres have no covers. */
static bool has_cover(rank_by by) { return by == BY_SONG || by == BY_ALBUM; }

static void draw_ranking(const app *a, const char *title, rank_by by, const ranked *all, int count, int at, int first) {
    draw_page(a, title, true);
    if (!count) draw_empty(a, "Nothing in this period yet.");
    for (int i = first; i < count && i < first + SHOWN; i++) {
        const ranked *r = &all[i];
        char value[24], time[24];
        line l = {.name = r->name, .value = value, .share = r->plays * 1000 / all[0].plays,
                  .cover = has_cover(by) ? r->last : NULL};
        snprintf(value, sizeof(value), "%d %s", r->plays, r->plays == 1 ? "play" : "plays");
        time_text(r->seconds, time, sizeof(time));
        snprintf(l.note, sizeof(l.note), "%d.  %s%s%s", i + 1, time, *r->artist ? "  ·  " : "", r->artist);
        draw_line(a, TOP + (i - first) * ROW, &l, i == at);
    }
    draw_rail(a, first, SHOWN, count);
    y2_present(a->p);
}

static bool part_page(app *a, const char *title, rank_by by, const part *only) {
    ranked *all;
    int count = rank_part(a, by, only, &all);
    bool stays = true;
    for (int at = 0, first = 0;;) {
        first = first_shown(at, first);
        draw_ranking(a, title, by, all, count, at, first);
        const play *shown[SHOWN] = {0};
        for (int i = 0; has_cover(by) && i < SHOWN && first + i < count; i++) shown[i] = all[first + i].last;
        did what;
        while ((what = next_or_cover(a, &at, count, true, shown)) == DID_NOTHING || (what == DID_SELECT && !count)) {}
        if (what == DID_BACK || what == DID_END) { stays = what == DID_BACK; break; }
        if (what == DID_SELECT) {
            const part chosen = {by, all[at].name, all[at].artist};
            int before = a->period;
            stays = by == BY_SONG ? song_page(a, all[at].last) : part_page(a, all[at].name, BY_SONG, &chosen);
            if (!stays) break;
            if (a->period == before) continue;
        }
        if (what != DID_PERIOD && what != DID_SELECT) continue;
        free(all);
        count = rank_part(a, by, only, &all);
        at = first = 0;
    }
    free(all);
    return stays;
}

bool ranking_page(app *a, const char *title, rank_by by) {
    bool there = true;
    if (by == BY_GENRE && !need_songs(a, &there)) return false;
    return there ? part_page(a, title, by, NULL) : true;
}

bool recent_page(app *a) {
    int count = a->plays.count;
    for (int at = 0, first = 0;;) {
        first = first_shown(at, first);
        draw_page(a, "Recently Played", false);
        const play *shown[SHOWN] = {0};
        for (int i = first; i < count && i < first + SHOWN; i++) {
            const play *p = &a->plays.all[count - 1 - i];
            char value[24];
            line l = {.name = p->title, .value = value, .share = -1, .cover = p};
            shown[i - first] = p;
            ago_text(a->now - p->at, value, sizeof(value));
            snprintf(l.note, sizeof(l.note), "%s", p->artist);
            draw_line(a, TOP + (i - first) * ROW, &l, i == at);
        }
        draw_rail(a, first, SHOWN, count);
        y2_present(a->p);
        did what;
        while ((what = next_or_cover(a, &at, count, false, shown)) == DID_NOTHING) {}
        if (what == DID_END) return false;
        if (what == DID_BACK) return true;
        if (what == DID_SELECT && !song_page(a, &a->plays.all[count - 1 - at])) return false;
    }
}
