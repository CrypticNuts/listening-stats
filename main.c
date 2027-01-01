/* Listening Stats: what was played on this player, from the log Reborn writes. SPDX-License-Identifier: MIT */
#include "app.h"
#include "cutout.h"
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define LOG "internal/.scrobbler.log"

/* 0, or why there are no plays to show, as errno. */
static int load_plays(app *a) {
    int fd = y2_open_file(a->p, LOG);
    char *text = fd < 0 ? NULL : y2_read(fd, NULL);
    if (!text) return errno;
    if (!history_read(&a->plays, text)) return ENOMEM;
    /* A player that lost the time would show everything as still to come. */
    if (a->plays.count && a->plays.all[a->plays.count - 1].at > a->now) a->now = a->plays.all[a->plays.count - 1].at;
    return a->plays.count ? 0 : ENOENT;
}

static void explain(app *a, int error) {
    if (error != ENOENT) {
        char text[200];
        snprintf(text, sizeof(text), "The play log is there, but it couldn't be read: %s.\n \nClose the app and open it again.", strerror(error));
        y2_message(a->p, "Can't Read the Plays", text);
        return;
    }
    y2_message(a->p, "No Plays Yet",
               "Play a song for half its length, or for 4 minutes, then open this app again.\n \n"
               "Reborn has to write your plays down. Switch that on once:\n \n"
               "Settings > Music & Storage > Last.fm > Also Write .scrobbler.log\n \n"
               "You need no account.");
}

int main(void) {
    static app a;                                                 /* with a cover in it, large for the stack */
    a = (app){.p = y2_open(), .now = time(NULL)};
    if (!a.p) return 1;
    cutout_open();
    bool known = settings_load(&a);
    int error = load_plays(&a);
    if (error) explain(&a, error);
    else if (known || time_page(&a)) {
        bool there;                                               /* without the songs the rest still works */
        covers_load(&a);
        if (need_songs(&a, &there)) home_page(&a);
        covers_save(&a);
    }
    history_free(&a.plays);
    library_free(&a.songs);
    free(a.covers.all);
    cutout_close();
    y2_close(a.p);
    return 0;
}
