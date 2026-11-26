/* Shimai Engine: a game folder on a desktop system.  See sh_files.h. */
#include <stdlib.h>
#include <string.h>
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
    return fopen(path, "rb");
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
        f->first = "CS101"; f->frame = "FREFRE"; f->hz = 105.1;
        f->icon_seq = seq_sak; f->icon_n = 17;
    } else if (has(f, "J_ADV1.EXE")) {
        f->ver = 2; f->id = "3SIS"; f->title = "The Three Sisters' Story"; f->program = "J_ADV1.EXE";
        f->first = "SK_101"; f->frame = "FLERIN"; f->hz = 102.0;
        f->icon_seq = seq_sis; f->icon_n = 18;
    } else if (has(f, "MEI.EXE")) {
        f->ver = 2; f->id = "Runaway"; f->title = "Runaway City"; f->program = "MEI.EXE";
        f->first = "OP_01"; f->frame = "MEIF"; f->hz = 108.4;
        f->icon_seq = seq_sak; f->icon_n = 17;
    } else
        return SH_ERR_DATA;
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
    if (!work || sh_gra_decode(d, len, &info, work, wl) != SH_OK) { free(work); free(d); return SH_ERR_DATA; }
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
