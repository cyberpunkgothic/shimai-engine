/* SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (c) 2026 cyberpunkgothic.  Part of Shimai Engine; see LICENSE. */
/* Shimai Engine on the desktop: a game folder tidied (sh_tidy.h). */
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#ifdef _WIN32
#include <direct.h>
#include <io.h>
#define S_IRUSR _S_IREAD
#define S_IWUSR _S_IWRITE
#define chmod _chmod
#define make_dir(p) _mkdir(p)
#else
#include <dirent.h>
#include <unistd.h>
#define make_dir(p) mkdir(p, 0777)
#endif
#include "../core/sh_clean.h"
#include "sh_tidy.h"

typedef struct {
    char folder[256], name[256];
} entry;

typedef struct {
    entry *e;
    size_t n, cap;
} list;

static void add(list *l, const char *folder, const char *name)
{
    if (l->n == l->cap) {
        size_t cap = l->cap ? l->cap * 2 : 256;
        entry *e = (entry *)realloc(l->e, cap * sizeof *e);
        if (!e) return;
        l->e = e;
        l->cap = cap;
    }
    snprintf(l->e[l->n].folder, sizeof l->e[l->n].folder, "%s", folder);
    snprintf(l->e[l->n].name, sizeof l->e[l->n].name, "%s", name);
    l->n++;
}

/* every file under dir/folder, before anything is changed */
static void walk(list *l, const char *dir, const char *folder)
{
    char path[1024], sub[512];
#ifdef _WIN32
    struct _finddata_t fd;
    intptr_t h;
    snprintf(path, sizeof path, "%s/%s%s*", dir, folder, *folder ? "/" : "");
    if ((h = _findfirst(path, &fd)) == -1) return;
    do {
        const char *name = fd.name;
        int is_dir = (fd.attrib & _A_SUBDIR) != 0;
#else
    DIR *d;
    struct dirent *e;
    struct stat st;
    snprintf(path, sizeof path, "%s/%s", dir, folder);
    if ((d = opendir(path)) == NULL) return;
    while ((e = readdir(d)) != NULL) {
        const char *name = e->d_name;
        int is_dir;
        snprintf(path, sizeof path, "%s/%s%s%s", dir, folder, *folder ? "/" : "", name);
        is_dir = !stat(path, &st) && S_ISDIR(st.st_mode);
#endif
        if (!strcmp(name, ".") || !strcmp(name, "..")) continue;
        if (is_dir) {
            snprintf(sub, sizeof sub, "%s%s%s", folder, *folder ? "/" : "", name);
            walk(l, dir, sub);
        } else
            add(l, folder, name);
#ifdef _WIN32
    } while (_findnext(h, &fd) == 0);
    _findclose(h);
#else
    }
    closedir(d);
#endif
}

static int delete_file(const char *path)
{
    if (!remove(path)) return 0;
    chmod(path, S_IRUSR | S_IWUSR);                 /* (the floppy releases' files are read-only) */
    return remove(path) ? errno : 0;
}

static int same_ci(const char *a, const char *b)
{
    for (; *a && *b; a++, b++) {
        int x = *a >= 'a' && *a <= 'z' ? *a - 32 : *a, y = *b >= 'a' && *b <= 'z' ? *b - 32 : *b;
        if (x != y) return 0;
    }
    return *a == *b;
}

int sh_tidy(const char *dir, int target, int act, const char *const *spare, sh_tidy_note note,
            void *ctx, sh_tidy_result *r)
{
    static const char *const progs[] = { "T_ADV1.EXE", "J_ADV1.EXE", "MEI.EXE" };
    list l = { 0, 0, 0 };
    char path[1024], to[1024], rel[600], why2[160];
    struct stat st, st2;
    size_t i;
    memset(r, 0, sizeof *r);
    for (i = 0; i < 3 && !r->game; i++) {
        snprintf(path, sizeof path, "%s/%s", dir, progs[i]);
        if (!stat(path, &st)) r->game = sh_clean_game(progs[i]);
    }
    if (!r->game) return 0;
    walk(&l, dir, "");
    for (i = 0; i < l.n; i++) {
        const entry *e = &l.e[i];
        const char *why, *home;
        int v = sh_clean_action(r->game, target, e->folder, e->name, &why, &home), err = 0, k;
        double size = 0;
        for (k = 0; spare && spare[k] && !*e->folder; k++)
            if (same_ci(spare[k], e->name)) { v = SH_CLEAN_KEEP; break; }
        snprintf(path, sizeof path, "%s/%s%s%s", dir, e->folder, *e->folder ? "/" : "", e->name);
        snprintf(rel, sizeof rel, "%s%s%s", e->folder, *e->folder ? "/" : "", e->name);
        if (!stat(path, &st)) size = (double)st.st_size;
        if (v == SH_CLEAN_MOVE) {
            snprintf(to, sizeof to, "%s/%s/%s", dir, home, e->name);
            if (!stat(to, &st2) && st2.st_size == 0 && act)   /* an empty one: a failed copy */
                delete_file(to);
            if (!stat(to, &st2)) {                      /* already there */
                if (st2.st_size == st.st_size) {
                    v = SH_CLEAN_REMOVE;
                    snprintf(why2, sizeof why2, "a second copy of %s/%s", home, e->name);
                } else {
                    v = SH_CLEAN_LEAVE;
                    snprintf(why2, sizeof why2, "%s/%s is another file of that name", home, e->name);
                }
                why = why2;
            }
        }
        if (act && v == SH_CLEAN_REMOVE) err = delete_file(path);
        if (act && v == SH_CLEAN_MOVE) {
            snprintf(to, sizeof to, "%s/%s", dir, home);
            make_dir(to);
            snprintf(to, sizeof to, "%s/%s/%s", dir, home, e->name);
            if (rename(path, to)) err = errno;
        }
        if (err) {
            snprintf(why2, sizeof why2, "%s (%s)", why, strerror(err));
            why = why2;
            r->failed++;
        }
        r->n[v]++;
        r->bytes[v] += size;
        if (v != SH_CLEAN_KEEP && note) note(ctx, v, rel, why, err != 0);
    }
    free(l.e);
    return r->game;
}
