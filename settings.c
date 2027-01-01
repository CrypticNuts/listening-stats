/* The time, and the songs on the player. SPDX-License-Identifier: MIT */
#include "app.h"
#include <stdio.h>
#include <stdlib.h>

/* Distances from UTC in use, in quarters of an hour. */
static const signed char zones[] = {-48, -44, -40, -38, -36, -32, -28, -24, -20, -16, -14, -12, -8, -4, 0, 4, 8, 12, 14,
                                    16, 18, 20, 22, 23, 24, 26, 28, 32, 35, 36, 38, 40, 42, 44, 48, 51, 52, 56};
enum { ZONES = sizeof(zones) };

static void clock_text(const app *a, int zone, char *text, size_t size) {
    int64_t at = a->now + zone;
    snprintf(text, size, "%02d:%02d", (int)(at / 3600 % 24), (int)(at / 60 % 60));
}
static void zone_text(const app *a, int zone, char *text, size_t size) {
    char day[16];
    int minutes = abs(zone) / 60;
    day_text(day_of(a->now, zone), "%A", day, sizeof(day));
    if (minutes % 60) snprintf(text, size, "%s, UTC%c%d:%02d", day, zone < 0 ? '-' : '+', minutes / 60, minutes % 60);
    else snprintf(text, size, "%s, UTC%c%d", day, zone < 0 ? '-' : '+', minutes / 60);
}

bool time_page(app *a) {
    static char times[ZONES][8], notes[ZONES][40];
    y2_item items[ZONES];
    int start = 14;                                               /* UTC */
    for (int i = 0; i < ZONES; i++) {
        int zone = zones[i] * 900;
        clock_text(a, zone, times[i], sizeof(times[i]));
        zone_text(a, zone, notes[i], sizeof(notes[i]));
        items[i] = (y2_item){times[i], notes[i]};
        if (a->zone_known && zone == a->zone) start = i;
    }
    int chosen = menu_page(a, "What time is it now?", items, ZONES, start);
    if (chosen == Y2_MUST_END) return false;
    if (chosen == Y2_WENT_BACK) return a->zone_known;             /* the first time, there's nothing to go back to */
    a->zone = zones[chosen] * 900;
    a->zone_known = true;
    settings_save(a);
    return true;
}

bool need_songs(app *a, bool *there) {
    int stopped = a->songs.read ? 0 : library_read(a->p, &a->songs, &a->plays, false);
    *there = !stopped;
    return stopped != Y2_MUST_END;
}

bool settings_page(app *a) {
    for (int at = 0;;) {
        char time[8];
        clock_text(a, a->zone, time, sizeof(time));
        const y2_item items[] = {{"Time", time}, {"Theme", look->name}, {"Read All Songs Again", NULL}, {"About", NULL}};
        at = menu_page(a, "Settings", items, 4, at);
        if (at == Y2_MUST_END) return false;
        if (at == Y2_WENT_BACK) return true;
        if (at == 0 && !time_page(a)) return false;
        if (at == 1) {                                            /* the next one, to see at once */
            a->theme = (a->theme + 1) % theme_count();
            theme_use(a->theme);
            settings_save(a);
        }
        if (at == 2) {
            int stopped = library_read(a->p, &a->songs, &a->plays, true);
            if (stopped == Y2_MUST_END) return false;
            if (!stopped) covers_forget(a);
        }
        if (at == 3 && y2_message(a->p, "About",
                                  "A song counts once you heard half of it, or 4 minutes. Songs you skip before that don't.\n \n"
                                  "Times are those of whole songs, so they are a little too long where you skipped the end.\n \n"
                                  "Corrected the tags of your songs? Choose Read All Songs Again in Settings.\n \n"
                                  "If the clocks change where you live, set the time again in Settings.\n \n"
                                  "Nothing leaves the player.") == Y2_MUST_END) return false;
    }
}
