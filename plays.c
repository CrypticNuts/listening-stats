/* SPDX-License-Identifier: MIT */
#define _GNU_SOURCE
#include "plays.h"
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#define DAY 86400
#define YEAR_2000 946684800                      /* a player that doesn't know the time writes 0 or a day in 1970 */

const period periods[PERIODS] = {{"7 days", 7}, {"30 days", 30}, {"12 months", 365}, {"All time", 0}};

static int by_time(const void *a, const void *b) {
    const play *x = a, *y = b;
    return (x->at > y->at) - (x->at < y->at);
}

/* artist, album, title, number, length, L (listened) or S (skipped), time */
static bool read_line(char *line, play *to) {
    char *field[7];
    for (int i = 0; i < 7; i++) if (!(field[i] = strsep(&line, "\t"))) return false;
    *to = (play){.at = strtoll(field[6], NULL, 10), .seconds = atoi(field[4]),
                 .artist = field[0], .logged = field[0], .album = field[1], .title = field[2]};
    field[0][strcspn(field[0], ";")] = 0;        /* "One;Two": a song of both counts for the first */
    return *field[5] == 'L' && *to->title && to->at >= YEAR_2000 && to->seconds >= 0 && to->seconds < DAY;
}

bool history_read(history *h, char *text) {
    int lines = 1;
    for (const char *at = text; *at; at++) lines += *at == '\n';
    *h = (history){.text = text, .all = malloc((size_t)lines * sizeof(play))};
    if (!h->all) { history_free(h); return false; }
    for (char *line; (line = strsep(&text, "\r\n"));)
        if (*line != '#' && read_line(line, &h->all[h->count])) h->count++;
    qsort(h->all, (size_t)h->count, sizeof(play), by_time);
    return true;
}
void history_free(history *h) {
    free(h->all);
    free(h->text);
    *h = (history){0};
}

int day_of(int64_t at, int zone) { return (int)((at + zone) / DAY); }
int weekday_of(int day) { return (day + 3) % 7; }                 /* 1 January 1970 was a Thursday */
int hour_of(int64_t at, int zone) { return (int)((at + zone) % DAY / 3600); }

int month_of(int day) {
    /* Years that begin in March have their leap day at the end (Howard Hinnant's civil_from_days). */
    int z = day + 719468, era = z / 146097, in_era = z % 146097;
    int year = (in_era - in_era / 1460 + in_era / 36524 - in_era / 146096) / 365;
    int in_year = in_era - (365 * year + year / 4 - year / 100), month = (5 * in_year + 2) / 153;
    return (era * 400 + year) * 12 + month + 2;
}

/* The first play on `day` or later. */
static int find_day(const history *h, int day, int zone) {
    int low = 0, high = h->count;
    while (low < high) {
        int middle = (low + high) / 2;
        if (day_of(h->all[middle].at, zone) < day) low = middle + 1; else high = middle;
    }
    return low;
}
span history_days(const history *h, int first, int last, int zone) {
    int from = find_day(h, first, zone), to = find_day(h, last + 1, zone);
    return (span){h->all + from, to > from ? to - from : 0};
}

static int by_name(const void *a, const void *b) {
    const entry *x = a, *y = b;
    int order = strcasecmp(x->name, y->name);
    if (!order) order = strcasecmp(x->artist, y->artist);
    return order ? order : by_time(x->play, y->play);
}
static int by_plays(const void *a, const void *b) {
    const ranked *x = a, *y = b;
    if (x->plays != y->plays) return y->plays - x->plays;
    if (x->seconds != y->seconds) return x->seconds < y->seconds ? 1 : -1;
    int order = strcasecmp(x->name, y->name);
    return order ? order : strcasecmp(x->artist, y->artist);
}

int rank_entries(entry *entries, int count, ranked **out) {
    int found = 0;
    ranked *all = *out = malloc((size_t)(count + 1) * sizeof(ranked));
    if (!all) return 0;
    qsort(entries, (size_t)count, sizeof(entry), by_name);
    for (int i = 0; i < count; i++) {
        const entry *e = &entries[i];
        if (!i || strcasecmp(e->name, e[-1].name) || strcasecmp(e->artist, e[-1].artist))
            all[found++] = (ranked){.name = e->name, .artist = e->artist, .first = e->play};
        ranked *r = &all[found - 1];
        r->last = e->play;
        r->plays++;
        r->seconds += e->play->seconds;
    }
    qsort(all, (size_t)found, sizeof(ranked), by_plays);
    return found;
}

int rank_plays(span plays, rank_by by, ranked **out) {
    entry *entries = malloc((size_t)(plays.count + 1) * sizeof(entry));
    int count = 0;
    *out = NULL;
    if (!entries) return 0;
    for (const play *p = plays.all; p < plays.all + plays.count; p++) {
        entry e = by == BY_SONG ? (entry){p->title, p->artist, p} : by == BY_ALBUM ? (entry){p->album, p->artist, p}
                                                                                   : (entry){p->artist, "", p};
        if (*e.name) entries[count++] = e;
    }
    count = rank_entries(entries, count, out);
    free(entries);
    return count;
}

int64_t seconds_of(span plays) {
    int64_t all = 0;
    for (int i = 0; i < plays.count; i++) all += plays.all[i].seconds;
    return all;
}

void streaks_of(span plays, int today, int zone, int *longest, int *now) {
    int run = 0, before = -2;
    *longest = 0;
    for (int i = 0; i < plays.count; i++) {
        int day = day_of(plays.all[i].at, zone);
        if (day == before) continue;
        run = day == before + 1 ? run + 1 : 1;
        before = day;
        if (run > *longest) *longest = run;
    }
    *now = before >= today - 1 ? run : 0;        /* today may still bring music */
}
