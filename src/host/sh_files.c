/* SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (c) 2026 cyberpunkgothic.  Part of Shimai Engine; see LICENSE. */
/* Shimai Engine: a game folder on a desktop system.  See sh_files.h. */
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#include <direct.h>
#else
#include <dirent.h>
#include <strings.h>
#include <sys/stat.h>
#endif
#include "sh_files.h"

static void upper(char *d, const char *s, int max)
{
    int i;
    for (i = 0; s[i] && i < max - 1; i++) d[i] = (char)(s[i] >= 'a' && s[i] <= 'z' ? s[i] - 32 : s[i]);
    d[i] = 0;
}

static void lower(char *d, const char *s, int max)
{
    int i;
    for (i = 0; s[i] && i < max - 1; i++) d[i] = (char)(s[i] >= 'A' && s[i] <= 'Z' ? s[i] + 32 : s[i]);
    d[i] = 0;
}

#ifndef _WIN32
/* dir/name, whatever the case of name's letters on the disk: the path into out */
static int find_ci(const char *dir, const char *name, char *out, size_t size)
{
    DIR *d = opendir(dir);
    struct dirent *e;
    int found = 0;
    if (!d) return 0;
    while (!found && (e = readdir(d)) != NULL)
        if (!strcasecmp(e->d_name, name)) { snprintf(out, size, "%s/%s", dir, e->d_name); found = 1; }
    closedir(d);
    return found;
}
#endif

static FILE *try_open(const char *dir, const char *sub, const char *name, const char *ext)
{
    char path[1400], n[128], s[16], e[16];
    FILE *fp;
    /* as the games ship (upper case), then all lower case (case-sensitive file systems) */
    upper(n, name, sizeof n); upper(s, sub, sizeof s); upper(e, ext, sizeof e);
    sprintf(path, "%s/%s%s%s", dir, s, n, e);
    if ((fp = fopen(path, "rb")) != NULL) return fp;
    lower(n, name, sizeof n); lower(s, sub, sizeof s); lower(e, ext, sizeof e);
    sprintf(path, "%s/%s%s%s", dir, s, n, e);
    if ((fp = fopen(path, "rb")) != NULL) return fp;
#ifndef _WIN32
    /* in any mix of cases (the CD's recordings are Sos01.mp3 and so on) */
    {
        char want[160], folder[1400];
        size_t k = strlen(sub);
        snprintf(folder, sizeof folder, "%s", dir);
        if (k) {
            snprintf(want, sizeof want, "%.*s", (int)(k - (sub[k - 1] == '/')), sub);
            if (!find_ci(dir, want, folder, sizeof folder)) return NULL;
        }
        snprintf(want, sizeof want, "%s%s", name, ext);
        if (find_ci(folder, want, path, sizeof path)) return fopen(path, "rb");
    }
#endif
    return NULL;
}

FILE *sh_files_open(const sh_files *f, const char *sub, const char *name, const char *ext)
{
    FILE *fp = try_open(f->dir, sub, name, ext);
    if (!fp && *sub) fp = try_open(f->dir, "", name, ext);
    return fp;
}

sh_u8 *sh_files_load(FILE *fp, sh_u32 *len)
{
    long n;
    sh_u8 *d;
    fseek(fp, 0, SEEK_END); n = ftell(fp); fseek(fp, 0, SEEK_SET);
    if (n < 0) n = 0;
    d = (sh_u8 *)malloc((size_t)n + 1);
    if (d && fread(d, 1, (size_t)n, fp) != (size_t)n) n = 0;
    fclose(fp);
    *len = (sh_u32)n;
    return d;
}

/* ---- which game ---- */

/* the key icon's frame sequences (T_ADV1 data 0x11BE, J_ADV1 0xCA6, MEI 0xD00) */
static const sh_u8 seq_sak[17] = { 0,0,0,0,0,0,0,0,0,0, 1,2,3,4,5,6,7 };
static const sh_u8 seq_sis[18] = { 2,2,3,3,4,4,5,5,0,0,1,1,2,2,6,6,7,7 };

static void load_exe_anims(sh_files *f)
{
    FILE *fp = sh_files_open(f, "", f->program, "");
    sh_u32 len, ofs = 0;
    sh_u8 *d;
    if (!fp) return;
    d = sh_files_load(fp, &len);
    while (d && f->n_anims < SH_MAX_EXE_ANIMS && sh_anim_scan(d, len, &ofs, &f->anims[f->n_anims]) == SH_OK) {
        f->n_anims++;
        ofs += SH_ANIM_REC_SIZE;
    }
    free(d);
}

/* Where the program's data segment starts in its file: the start-up code's first
 * instruction loads it (Borland C, mov dx,DGROUP); 0 if that isn't there. */
static sh_u32 data_start(const sh_u8 *d, sh_u32 len)
{
    sh_u32 hdr, p;
    if (len < 0x20) return 0;
    hdr = (sh_u32)(d[8] | (d[9] << 8)) * 16;
    p = hdr + (sh_u32)(d[0x16] | (d[0x17] << 8)) * 16 + (sh_u32)(d[0x14] | (d[0x15] << 8));
    if (p + 3 > len || d[p] != 0xBA) return 0;
    return hdr + (sh_u32)(d[p + 1] | (d[p + 2] << 8)) * 16;
}

/* From the program's data: the hero's name (%001: the name table's second 16-byte entry)
 * and the save files' name, the part of its pattern ("%s\SSSDATA%1d.%03d") before the
 * slot. */
static void read_program_data(sh_files *f, const sh_u8 *d, sh_u32 len, sh_u32 names, sh_u32 save_fmt)
{
    sh_u32 i, p;
    p = f->data + names + 16;
    for (i = 0; i < sizeof f->hero - 1 && p + i < len && d[p + i]; i++) f->hero[i] = (char)d[p + i];
    f->hero[i] = 0;
    if (save_fmt) {
        p = f->data + save_fmt;
        while (p < len && d[p] && d[p] != '\\') p++;          /* past "%s\" */
        if (p < len && d[p] == '\\') p++;
        for (i = 0; i < sizeof f->save_prefix - 1 && p + i < len; i++) {
            sh_u8 ch = d[p + i];
            if (!((ch >= 'A' && ch <= 'Z') || (ch >= 'a' && ch <= 'z') || (ch >= '0' && ch <= '9') || ch == '_')) break;
            f->save_prefix[i] = (char)ch;
        }
        f->save_prefix[i] = 0;
    }
}

static void make_dir(const char *path)
{
#ifdef _WIN32
    _mkdir(path);
#else
    mkdir(path, 0755);
#endif
}

/* A file the program keeps where its saves go (T_ADV1 0x115C1: every .000 file, in TMP,
 * TEMP, or C:\), here Saves/<game>/ beside Shimai Engine. */
FILE *sh_files_save_named(const sh_files *f, const char *base, const char *name, const char *mode)
{
    char path[1200];
    if (mode[0] == 'w') {
        snprintf(path, sizeof path, "%sSaves", base);
        make_dir(path);
        snprintf(path, sizeof path, "%sSaves/%s", base, f->id);
        make_dir(path);
    }
    snprintf(path, sizeof path, "%sSaves/%s/%s", base, f->id, name);
    return fopen(path, mode);
}

FILE *sh_files_save(const sh_files *f, const char *base, int slot, const char *mode)
{
    char name[32];
    if (!f->save_prefix[0] || slot < 1 || slot > 9) return NULL;
    snprintf(name, sizeof name, "%s%d.000", f->save_prefix, slot);
    return sh_files_save_named(f, base, name, mode);
}

static int has(sh_files *f, const char *name)
{
    FILE *fp = sh_files_open(f, "", name, "");
    if (!fp) return 0;
    fclose(fp);
    return 1;
}

int sh_files_open_game(sh_files *f, const char *dir)
{
    memset(f, 0, sizeof *f);
    strncpy(f->dir, dir, sizeof f->dir - 1);
    if (has(f, "T_ADV1.EXE")) {
        f->ver = 3; f->id = "Sakura"; f->title = "Season of the Sakura"; f->program = "T_ADV1.EXE";
        f->first = "CS101"; f->frame = "FREFRE"; f->hz = SH_TIMER_HZ;
        f->icon_seq = seq_sak; f->icon_n = 17;
    } else if (has(f, "J_ADV1.EXE")) {
        f->ver = 2; f->id = "3SIS"; f->title = "The Three Sisters' Story 1.1"; f->program = "J_ADV1.EXE";
        f->first = "SK_101"; f->frame = "FLERIN"; f->hz = SH_TIMER_HZ;
        f->icon_seq = seq_sis; f->icon_n = 18;
    } else if (has(f, "MEI.EXE")) {
        f->ver = 2; f->id = "Runaway"; f->title = "Runaway City"; f->program = "MEI.EXE";
        f->first = "OP_01"; f->frame = "MEIF"; f->hz = SH_TIMER_HZ;
        f->icon_seq = seq_sak; f->icon_n = 17;
    } else
        return SH_ERR_DATA;
    {
        /* data segments (T_ADV1 0x18760, J_ADV1 0x17710, 1.0's 0x176A0, MEI 0x178F0); name
         * tables (DS:0x536 / 0x49A / 0x45C); the save names (DS:0x511 / 0x475 / 0x437).
         * The Three Sisters' Story 1.0 (the floppy release) has its data 290 bytes on from
         * 1.1's (the CD's), "Presented by" at 0x2A9 rather than 0x17E; its own save folder,
         * as its scripts differ (a save holds a place in one). */
        FILE *fp = sh_files_open(f, "", f->program, "");
        sh_u32 len = 0, sh = 0;
        sh_u8 *d = fp ? sh_files_load(fp, &len) : NULL;
        f->data = d ? data_start(d, len) : 0;
        if (!f->data) f->data = f->ver == 3 ? 0x18760 : f->id[0] == '3' ? 0x17710 : 0x178F0;
        if (f->id[0] == '3' && d && f->data + 0x2A9 + 12 <= len && !memcmp(d + f->data + 0x2A9, "Presented by", 12)) {
            sh = 290;
            f->id = "3SIS-1.0";
            f->title = "The Three Sisters' Story 1.0";
        }
        if (d) {
            if (f->ver == 3) read_program_data(f, d, len, 0x536, 0x511);
            else if (f->id[0] == '3') read_program_data(f, d, len, 0x49A + sh, 0x475 + sh);
            else read_program_data(f, d, len, 0x45C, 0x437);
        }
        free(d);
    }
    if (f->ver == 2) load_exe_anims(f);
    return SH_OK;
}

/* ---- the compositor's host side ---- */

static int h_load_pic(void *ctx, const char *name, sh_image *img)
{
    sh_files *f = (sh_files *)ctx;
    FILE *fp = sh_files_open(f, "GRA/", name, ".GRA");
    sh_u32 len, wl;
    sh_u8 *d, *work;
    sh_gra_info info;
    int i, k;
    if (!fp) return SH_ERR_DATA;
    d = sh_files_load(fp, &len);
    if (!d || sh_gra_info_read(d, len, &info) != SH_OK) { free(d); return SH_ERR_DATA; }
    wl = sh_gra_work_size(&info);
    work = (sh_u8 *)malloc(wl);
    if (!work) { free(d); return SH_ERR_DATA; }
    i = sh_gra_decode(d, len, &info, work, wl);        /* SH_ERR_SHORT: shown as far as it goes */
    if (i == SH_ERR_SHORT) fprintf(stderr, "%s.GRA: damaged, its data end before the picture does\n", name);
    else if (i != SH_OK) { free(work); free(d); return SH_ERR_DATA; }
    img->w = info.width; img->h = info.height;
    img->pix = (sh_u8 *)malloc((size_t)info.width * info.height);
    if (img->pix) memcpy(img->pix, work + 2 * info.width, (size_t)info.width * info.height);
    for (i = 0; i < 16; i++) for (k = 0; k < 3; k++) img->pal[i][k] = (sh_u8)(info.palette[i][k] >> 4);
    free(work); free(d);
    return img->pix ? SH_OK : SH_ERR_SPACE;
}

static void h_free_pic(void *ctx, sh_image *img) { (void)ctx; free(img->pix); img->pix = NULL; }

static int ci_equal(const char *a, const char *b)
{
    char x[64], y[64];
    upper(x, a, sizeof x); upper(y, b, sizeof y);
    return !strcmp(x, y);
}

static int h_anim_rec(void *ctx, const char *name, sh_anim *out)
{
    sh_files *f = (sh_files *)ctx;
    int i;
    if (f->ver == 3) {
        FILE *fp = sh_files_open(f, "GRA/", name, ".GRA");
        sh_u32 len;
        sh_u8 *d;
        sh_gra_info info;
        int r = SH_ERR_DATA;
        if (!fp) return SH_ERR_DATA;
        d = sh_files_load(fp, &len);
        if (d && sh_gra_info_read(d, len, &info) == SH_OK && sh_gra_anim_count(d, &info) > 0)
            r = sh_gra_anim_get(d, &info, 0, out);
        free(d);
        return r;
    }
    for (i = 0; i < f->n_anims; i++)
        if (ci_equal(f->anims[i].name, name)) {
            FILE *fp = sh_files_open(f, "GRA/", name, ".GRA");   /* the program stops at a missing picture */
            if (!fp) return SH_ERR_DATA;
            fclose(fp);
            *out = f->anims[i];
            return SH_OK;
        }
    return SH_ERR_DATA;
}

void sh_files_gfx_host(sh_files *f, sh_gfx_host *host)
{
    host->ctx = f;
    host->load_pic = h_load_pic;
    host->free_pic = h_free_pic;
    host->anim_rec = h_anim_rec;
}
