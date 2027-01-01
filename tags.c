/* SPDX-License-Identifier: MIT */
#define _GNU_SOURCE
#include "tags.h"
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <unistd.h>

#define TAG_MAX (1 << 20)            /* tags may hold whole lyrics, but nothing larger is of use here */

static uint32_t big(const uint8_t *b) { return (uint32_t)b[0] << 24 | b[1] << 16 | b[2] << 8 | b[3]; }
static uint32_t little(const uint8_t *b) { return (uint32_t)b[3] << 24 | b[2] << 16 | b[1] << 8 | b[0]; }
/* ID3 writes its sizes with seven bits a byte. */
static uint32_t sevens(const uint8_t *b) { return (uint32_t)(b[0] & 127) << 21 | (b[1] & 127) << 14 | (b[2] & 127) << 7 | (b[3] & 127); }

/* Some shops write their genres in Russian; they count with the English ones. */
static const char *const english[][2] = {
    {"Альтернативная музыка", "Alternative"}, {"Джаз", "Jazz"}, {"Инди-поп", "Indie Pop"}, {"Инди-поп/Фолк", "Indie Pop/Folk"},
    {"Инди-рок", "Indie Rock"}, {"Инди-рок/Поп-рок", "Indie Rock/Rock pop"}, {"Металл", "Metal"}, {"Поп", "Pop"},
    {"Рок", "Rock"}, {"Саундтреки к фильмам", "Film Scores"}, {"Танцевальная музыка", "Dance"}, {"Техно/Хаус", "Techno/House"},
    {"Фильмы/Игры", "Films/Games"}, {"Хард-рок", "Hard Rock"}, {"Электронная музыка", "Electro"},
};

static bool has_genre(const char *genres, const char *name) {
    size_t length = strlen(name);
    for (const char *at = genres; *at; at += strcspn(at, ";"), at += *at == ';')
        if (strcspn(at, ";") == length && !strncasecmp(at, name, length)) return true;
    return false;
}

/* Add what stands in `text`, which may be several with ; between them. */
static void add_genres(tags *t, char *text) {
    for (char *name; (name = strsep(&text, ";"));) {
        if (*name == '(' && strchr(name, ')')) name = strchr(name, ')') + 1;      /* "(17)Rock" */
        name += strspn(name, " \t");
        for (size_t end = strlen(name); end && (name[end - 1] == ' ' || name[end - 1] == '\t');) name[--end] = 0;
        if (!*name || strspn(name, "0123456789") == strlen(name)) continue;
        const char *known = name;
        for (size_t i = 0; i < sizeof(english) / sizeof(*english); i++) if (!strcmp(name, english[i][0])) known = english[i][1];
        size_t used = strlen(t->genres);
        if (!has_genre(t->genres, known) && used + strlen(known) + 2 < sizeof(t->genres))
            snprintf(t->genres + used, sizeof(t->genres) - used, "%s%s", used ? ";" : "", known);
    }
}

static void set(tags *t, const char *key, char *value) {
    if (!strcasecmp(key, "ARTIST") && !*t->artist) snprintf(t->artist, sizeof(t->artist), "%.*s", (int)strcspn(value, ";"), value);
    if (!strcasecmp(key, "TITLE") && !*t->title) snprintf(t->title, sizeof(t->title), "%s", value);
    if (!strcasecmp(key, "GENRE")) add_genres(t, value);
}

/* ---- FLAC ---- */

/* `block` has one byte more than `size`, to end the last text. */
static void flac_comments(tags *t, uint8_t *block, uint32_t size) {
    if (size < 8 || little(block) > size - 8) return;
    uint32_t at = 4 + little(block), count = little(block + at);
    for (at += 4; count && at + 4 <= size; count--) {
        uint32_t length = little(block + at);
        at += 4;
        if (length > size - at) return;
        char *text = (char *)block + at, kept = text[length];
        text[length] = 0;
        char *value = strchr(text, '=');
        if (value) { *value = 0; set(t, text, value + 1); }
        text[length] = kept;
        at += length;
    }
}

static void read_flac(FILE *file, tags *t) {
    for (uint8_t head[4]; fread(head, 1, 4, file) == 4;) {
        uint32_t size = big(head) & 0xFFFFFF;
        int kind = head[0] & 127;
        uint8_t *block = (kind == 0 || kind == 4) && size <= TAG_MAX ? malloc(size + 1) : NULL;
        if (!block) {
            if (fseek(file, size, SEEK_CUR)) return;
        } else {
            bool whole = fread(block, 1, size, file) == size;
            if (whole && kind == 0 && size >= 18) {
                uint32_t rate = big(block + 10) >> 12;
                uint64_t samples = (uint64_t)(block[13] & 15) << 32 | big(block + 14);
                if (rate) t->seconds = (int)(samples / rate);
            }
            if (whole && kind == 4) flac_comments(t, block, size);
            free(block);
            if (!whole) return;
        }
        if (head[0] & 128) return;
    }
}

/* ---- MP3 (ID3 2.3 and 2.4) ---- */

static size_t put(char *to, uint32_t code) {
    if (code < 0x80) { to[0] = (char)code; return 1; }
    if (code < 0x800) { to[0] = (char)(0xC0 | code >> 6); to[1] = (char)(0x80 | (code & 63)); return 2; }
    if (code < 0x10000) {
        to[0] = (char)(0xE0 | code >> 12); to[1] = (char)(0x80 | (code >> 6 & 63)); to[2] = (char)(0x80 | (code & 63));
        return 3;
    }
    to[0] = (char)(0xF0 | code >> 18); to[1] = (char)(0x80 | (code >> 12 & 63));
    to[2] = (char)(0x80 | (code >> 6 & 63)); to[3] = (char)(0x80 | (code & 63));
    return 4;
}

/* A text frame as UTF-8; its first byte says how it is written. Several values are divided by a 0 and get a ; here. */
static void id3_text(const uint8_t *from, uint32_t size, char *to, size_t room) {
    int kind = size ? from[0] : 0;
    bool wide = kind == 1 || kind == 2, swapped = kind == 1;
    size_t used = 0;
    for (uint32_t at = 1; at + (wide ? 2 : 1) <= size && used + 5 < room;) {
        uint32_t code = from[at++];
        if (wide) {
            code = swapped ? code | (uint32_t)from[at] << 8 : code << 8 | from[at];
            at++;
            if (code == 0xFFFE) { swapped = !swapped; continue; }
            if (code == 0xFEFF) continue;
            if (code >> 10 == 0x36 && at + 2 <= size) {           /* the first half of a rare character */
                uint32_t low = swapped ? from[at] | (uint32_t)from[at + 1] << 8 : (uint32_t)from[at] << 8 | from[at + 1];
                code = 0x10000 + ((code & 0x3FF) << 10) + (low & 0x3FF);
                at += 2;
            }
        }
        if (kind == 3 && code) to[used++] = (char)code;           /* is UTF-8 already */
        else used += put(to + used, code ? code : ';');
    }
    while (used && to[used - 1] == ';') used--;
    to[used] = 0;
}

static void read_id3(FILE *file, tags *t, const uint8_t head[10]) {
    uint32_t size = sevens(head + 6), at = 0;
    uint8_t *all = head[3] >= 3 && size <= 32 * TAG_MAX ? malloc(size) : NULL;    /* the cover is in it too */
    if (all) size = (uint32_t)fread(all, 1, size, file);
    if (all && head[5] & 64 && size >= 4) {
        uint32_t extended = head[3] == 4 ? sevens(all) : big(all);
        if (extended > size - 4) at = size;                       /* damaged: more than there is */
        else at = extended + (head[3] == 4 ? 0 : 4);
    }
    while (all && at + 10 < size && all[at]) {
        const uint8_t *frame = all + at;
        uint32_t length = head[3] == 4 ? sevens(frame + 4) : big(frame + 4);
        char text[512];
        at += 10;
        if (length > size - at) break;
        id3_text(frame + 10, length < 1024 ? length : 1024, text, sizeof(text));
        if (!memcmp(frame, "TPE1", 4)) set(t, "ARTIST", text);
        if (!memcmp(frame, "TIT2", 4)) set(t, "TITLE", text);
        if (!memcmp(frame, "TCON", 4)) set(t, "GENRE", text);
        if (!memcmp(frame, "TLEN", 4)) t->seconds = atoi(text) / 1000;
        at += length;
    }
    free(all);
}

/* ---- Covers ---- */

/* The picture at the end of `block`, moved to its beginning: the block becomes the picture's file. */
static char *only_picture(uint8_t *block, uint32_t at, uint32_t length, size_t *size) {
    memmove(block, block + at, length);
    *size = length;
    return (char *)block;
}

/* kind, length and name of its type, length and text of a description, four numbers, length, picture */
static char *flac_picture(uint8_t *block, uint32_t size, size_t *picture) {
    uint32_t at = 4;
    for (int i = 0; i < 2; i++) {
        if (at + 4 > size || big(block + at) > size - at - 4) return NULL;
        at += 4 + big(block + at);
    }
    if (size - at < 20 || big(block + at + 16) > size - at - 20) return NULL;
    return only_picture(block, at + 20, big(block + at + 16), picture);
}
static char *flac_cover(FILE *file, size_t *size) {
    for (uint8_t head[4]; fread(head, 1, 4, file) == 4;) {
        uint32_t length = big(head) & 0xFFFFFF;
        if ((head[0] & 127) != 6) {
            if (head[0] & 128 || fseek(file, length, SEEK_CUR)) return NULL;
            continue;
        }
        uint8_t *block = malloc(length + 1);
        char *picture = block && fread(block, 1, length, file) == length ? flac_picture(block, length, size) : NULL;
        if (!picture) free(block);
        return picture;
    }
    return NULL;
}

/* how the text is written, name of its type, 0, kind, description, 0 (two of them in wide text), picture */
static char *id3_picture(uint8_t *frame, uint32_t size, size_t *picture) {
    bool wide = size && (frame[0] == 1 || frame[0] == 2);
    uint32_t at = 1;
    while (at < size && frame[at]) at++;
    for (at += 2; at + 1 < size && (frame[at] || (wide && frame[at + 1]));) at += wide ? 2 : 1;
    at += wide ? 2 : 1;
    return at < size ? only_picture(frame, at, size - at, picture) : NULL;
}
static char *id3_cover(FILE *file, const uint8_t head[10], size_t *size) {
    uint8_t frame[10];
    long end = 10 + (long)sevens(head + 6);
    if (head[3] < 3 || head[5] & 64) return NULL;
    while (ftell(file) + 10 < end && fread(frame, 1, 10, file) == 10 && *frame) {
        uint32_t length = head[3] == 4 ? sevens(frame + 4) : big(frame + 4);
        if (length > INT32_MAX || (long)length > end - ftell(file)) return NULL;
        if (memcmp(frame, "APIC", 4)) {
            if (fseek(file, length, SEEK_CUR)) return NULL;
            continue;
        }
        uint8_t *all = malloc(length + 1);
        char *picture = all && fread(all, 1, length, file) == length ? id3_picture(all, length, size) : NULL;
        if (!picture) free(all);
        return picture;
    }
    return NULL;
}

char *tags_cover(int fd, size_t *size) {
    uint8_t head[10];
    FILE *file = fdopen(fd, "rb");
    char *picture = NULL;
    if (!file) { close(fd); return NULL; }
    if (fread(head, 1, 4, file) == 4) {
        if (!memcmp(head, "fLaC", 4)) picture = flac_cover(file, size);
        else if (!memcmp(head, "ID3", 3) && fread(head + 4, 1, 6, file) == 6) picture = id3_cover(file, head, size);
    }
    fclose(file);
    return picture;
}

void tags_read(int fd, tags *t) {
    uint8_t head[10];
    FILE *file = fdopen(fd, "rb");
    *t = (tags){0};
    if (!file) { close(fd); return; }
    if (fread(head, 1, 4, file) == 4) {
        if (!memcmp(head, "fLaC", 4)) read_flac(file, t);
        else if (!memcmp(head, "ID3", 3) && fread(head + 4, 1, 6, file) == 6) read_id3(file, t, head);
    }
    fclose(file);
}
