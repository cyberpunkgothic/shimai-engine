/* shimai: the Shimai Engine player for Windows, macOS and Linux (SDL2).
 *
 *   shimai [GAMEDIR] [--name NAME]
 *
 * GAMEDIR is a game's folder (an original install, or a trimmed copy: doc/files.md).  With
 * none, Shimai Engine looks in its own folder, then in the current one.
 *
 * The game screen is 640x400 and sits 40 lines down a 640x480 display, as the DOS programs
 * put it; the window scales that up.  Keys: Enter, Space or a mouse click go on;
 * Alt+Enter switches full screen.
 *
 * Still to come (see the project's next steps): the programs' own title menus, opening,
 * name entry, saves and verb/subject menus, read from the originals.  Until then a plain
 * stand-in menu offers the choices (arrow keys or the mouse, Enter, Backspace to go back),
 * the hero's name comes from --name, and there is no music.
 *
 * For tests: --autoplay SECONDS [--seed N] [--keysecs S] [--shot FILE.BMP] plays by itself
 * as shrender does (a key S seconds into each wait, random choices) and saves the game
 * screen when it stops. */
#include <SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../../core/sh_vm.h"
#include "../../core/sh_compose.h"
#include "../sh_files.h"

#define DISP_W 640
#define DISP_H 480
#define SCR_Y  40               /* the game screen's first line on the display */

#define K_NONE 0
#define K_GO   1                /* Enter, Space, a click */
#define K_UP   2
#define K_DOWN 3
#define K_LEFT 4
#define K_RIGHT 5
#define K_BACK 6

typedef struct {
    sh_files game;
    sh_vm    vm;
    sh_comp  comp;
    sh_u8    scr[SH_SCR_W * SH_SCR_H], bufa[SH_WIN_W * SH_WIN_H], bufb[SH_WIN_W * SH_WIN_H];
    sh_u8   *font, *script;
    sh_u32   rnd;
    char     name[16];

    SDL_Window   *win;
    SDL_Renderer *ren;
    SDL_Texture  *tex;
    Uint32   pix[DISP_W * DISP_H];

    double   t;                  /* game time, seconds */
    sh_u32   ticks;              /* game timer ticks */
    Uint64   t0;                 /* the real clock at game time 0 */
    double   freq;
    int      quit, key, clickx, clicky;

    int      autoplay;
    double   auto_end, keysecs;
    const char *shot;
} player;

static player P;

static void fail(const char *msg)
{
    fprintf(stderr, "%s\n", msg);
    SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Shimai Engine", msg, P.win);
}

/* ---- the display ---- */

static sh_u8 vga8(sh_u8 c4) { sh_u8 v = (sh_u8)(c4 * 4); return (sh_u8)((v << 2) | (v >> 4)); }

static void to_pixels(void)
{
    Uint32 pal[16];
    int i, y, x;
    for (i = 0; i < 16; i++) {
        sh_u8 r = vga8(P.comp.pal[i][0]), g = vga8(P.comp.pal[i][1]), b = vga8(P.comp.pal[i][2]);
        if (P.comp.white) r = g = b = vga8(15);
        pal[i] = 0xFF000000u | ((Uint32)r << 16) | ((Uint32)g << 8) | b;
    }
    memset(P.pix, 0, sizeof P.pix);
    for (y = 0; y < SH_SCR_H; y++) {
        int sy = y + P.comp.shake;          /* the display start moved down: the picture jumps up */
        Uint32 *d = P.pix + (size_t)(y + SCR_Y) * DISP_W;
        const sh_u8 *s;
        if (sy >= SH_SCR_H) { for (x = 0; x < SH_SCR_W; x++) d[x] = pal[0]; continue; }
        s = P.scr + (size_t)sy * SH_SCR_W;
        for (x = 0; x < SH_SCR_W; x++) d[x] = pal[s[x] & 15];
    }
}

static void present(void)
{
    to_pixels();
    SDL_UpdateTexture(P.tex, NULL, P.pix, DISP_W * 4);
    SDL_RenderClear(P.ren);
    SDL_RenderCopy(P.ren, P.tex, NULL, NULL);
    SDL_RenderPresent(P.ren);
}

static void save_shot(const char *path)
{
    SDL_Surface *s;
    to_pixels();
    s = SDL_CreateRGBSurfaceWithFormatFrom(P.pix + SCR_Y * DISP_W, SH_SCR_W, SH_SCR_H, 32, DISP_W * 4,
                                          SDL_PIXELFORMAT_ARGB8888);
    if (s) { SDL_SaveBMP(s, path); SDL_FreeSurface(s); }
}

/* ---- input ---- */

static void pump(void)
{
    SDL_Event e;
    while (SDL_PollEvent(&e)) {
        switch (e.type) {
        case SDL_QUIT: P.quit = 1; break;
        case SDL_KEYDOWN:
            if (e.key.repeat && e.key.keysym.sym != SDLK_UP && e.key.keysym.sym != SDLK_DOWN) break;
            switch (e.key.keysym.sym) {
            case SDLK_RETURN: case SDLK_KP_ENTER:
                if (e.key.keysym.mod & KMOD_ALT) {
                    Uint32 fs = SDL_GetWindowFlags(P.win) & SDL_WINDOW_FULLSCREEN_DESKTOP;
                    SDL_SetWindowFullscreen(P.win, fs ? 0 : SDL_WINDOW_FULLSCREEN_DESKTOP);
                } else P.key = K_GO;
                break;
            case SDLK_SPACE: P.key = K_GO; break;
            case SDLK_UP: P.key = K_UP; break;
            case SDLK_DOWN: P.key = K_DOWN; break;
            case SDLK_LEFT: P.key = K_LEFT; break;
            case SDLK_RIGHT: P.key = K_RIGHT; break;
            case SDLK_BACKSPACE: case SDLK_ESCAPE: P.key = K_BACK; break;
            }
            break;
        case SDL_MOUSEBUTTONDOWN:
            if (e.button.button == SDL_BUTTON_LEFT) { P.key = K_GO; P.clickx = e.button.x; P.clicky = e.button.y - SCR_Y; }
            else if (e.button.button == SDL_BUTTON_RIGHT) P.key = K_BACK;
            break;
        }
    }
}

/* ---- the clock ----
 * Game time follows the real clock.  If the game falls more than 0.1 s behind (a slow load,
 * the window being dragged), the lost time is dropped rather than raced through. */

static double real_now(void) { return (double)(SDL_GetPerformanceCounter() - P.t0) / P.freq; }

static int advance(double t1)
{
    for (;;) {
        double now, lim;
        pump();
        if (P.quit) return 0;
        now = real_now();
        if (now - P.t > 0.1) { P.t0 += (Uint64)((now - P.t) * P.freq); now = P.t; }
        lim = now < t1 ? now : t1;
        while ((P.ticks + 1) / P.game.hz <= lim) {
            P.ticks++;
            sh_comp_tick(&P.comp, P.ticks);
            sh_comp_icon_tick(&P.comp, P.ticks);
        }
        if (lim > P.t) P.t = lim;
        if (P.autoplay && P.t >= P.auto_end) return 0;
        if (P.t >= t1) return 1;
        present();                      /* waits for the display when vsync is on */
        SDL_Delay(1);
    }
}

static int run_transition(void)
{
    while (sh_comp_busy(&P.comp)) {
        sh_s32 v = sh_comp_step(&P.comp);
        if (v == SH_WAIT_TICK) { if (!advance((P.ticks + 1) / P.game.hz + 1e-9)) return 0; }
        else if (v > 0 && !advance(P.t + v / 1e6)) return 0;
    }
    return 1;
}

/* Wait for a key (or, playing by itself, keysecs). */
static int wait_key(void)
{
    double until = P.t + P.keysecs;
    P.key = K_NONE;
    for (;;) {
        if (!advance(P.t + 0.005)) return 0;
        if (P.autoplay ? P.t >= until : P.key == K_GO) return 1;
        if (!P.autoplay) P.key = K_NONE;
    }
}

/* ---- the stand-in choice menu ----
 * Drawn in the text box with the game's font: 4 columns of 16 characters by 4 lines, the
 * current entry marked with '>'.  To be replaced by each program's own menus. */

#define MENU_MAX 64

typedef struct { int verb, subj; } option;

static int list_options(option *o)
{
    int v, s, n = 0;
    for (v = 0; v < P.vm.sc.nverbs; v++) {
        if (!sh_vm_verb_on(&P.vm, v)) continue;
        if (!P.vm.sc.nsubj[v] && n < MENU_MAX) { o[n].verb = v; o[n].subj = -1; n++; }
        for (s = 0; s < P.vm.sc.nsubj[v]; s++)
            if (sh_vm_subj_on(&P.vm, v, s) && n < MENU_MAX) { o[n].verb = v; o[n].subj = s; n++; }
    }
    return n;
}

static void menu_draw(const sh_u8 *under, const char labels[][17], int n, int cur)
{
    int i, y, first = cur / 16 * 16;
    for (y = 0; y < SH_BOX_H; y++)
        memcpy(P.scr + (size_t)(SH_BOX_Y + y) * SH_SCR_W + SH_BOX_X, under + y * SH_BOX_W, SH_BOX_W);
    for (i = first; i < n && i < first + 16; i++) {
        char cell[17];
        int k = i - first, len;
        sprintf(cell, "%c%-15.15s", i == cur ? '>' : ' ', labels[i]);
        len = (int)strlen(cell);
        sh_comp_text(&P.comp, SH_T_PRINT, (k / 4) * 16, k % 4, cell, len);
    }
}

/* Offer labels[0..n-1]; the index picked, -1 to go back, -2 to quit. */
static int menu(const char labels[][17], int n)
{
    sh_u8 under[SH_BOX_W * SH_BOX_H];
    int y, cur = 0, r = -2;
    for (y = 0; y < SH_BOX_H; y++)
        memcpy(under + y * SH_BOX_W, P.scr + (size_t)(SH_BOX_Y + y) * SH_SCR_W + SH_BOX_X, SH_BOX_W);
    menu_draw(under, labels, n, cur);
    P.key = K_NONE;
    for (;;) {
        int k;
        if (!advance(P.t + 0.005)) break;
        k = P.key; P.key = K_NONE;
        if (k == K_NONE) continue;
        if (k == K_GO && P.clickx >= 0) {             /* a click: only on an entry */
            int c = (P.clickx - SH_BOX_X) / 128, row = (P.clicky - SH_BOX_Y) / 16;
            int in = P.clickx >= SH_BOX_X && P.clicky >= SH_BOX_Y && c <= 3 && row <= 3;
            int i = cur / 16 * 16 + c * 4 + row;
            P.clickx = -1;
            if (!in || i >= n) continue;
            r = i; break;
        }
        if (k == K_GO) { r = cur; break; }
        if (k == K_BACK) { r = -1; break; }
        if (k == K_UP && cur > 0) cur--;
        if (k == K_DOWN && cur < n - 1) cur++;
        if (k == K_LEFT) cur = cur >= 4 ? cur - 4 : 0;
        if (k == K_RIGHT) cur = cur + 4 < n ? cur + 4 : n - 1;
        menu_draw(under, labels, n, cur);
    }
    for (y = 0; y < SH_BOX_H; y++)
        memcpy(P.scr + (size_t)(SH_BOX_Y + y) * SH_SCR_W + SH_BOX_X, under + y * SH_BOX_W, SH_BOX_W);
    return r;
}

static int choose(void)
{
    option o[MENU_MAX], sub[MENU_MAX];
    static char labels[MENU_MAX][17];
    int verbs[MENU_MAX], nv = 0, n = list_options(o), i, j;
    if (!n) { fail("The script offers no choices."); return 0; }
    if (P.autoplay) {                                  /* as shrender picks */
        if (!advance(P.t + P.keysecs)) return 0;
        i = rand() % n;
        sh_vm_choose(&P.vm, o[i].verb, o[i].subj);
        return 1;
    }
    for (i = 0; i < n; i++) {                          /* the verbs, once each */
        for (j = 0; j < nv && verbs[j] != o[i].verb; j++) ;
        if (j == nv) verbs[nv++] = o[i].verb;
    }
    for (;;) {
        int v, ns = 0, pick;
        for (i = 0; i < nv; i++) {
            strncpy(labels[i], sh_script_str(&P.vm.sc, P.vm.sc.verb[verbs[i]]), 16);
            labels[i][16] = 0;
        }
        P.clickx = -1;
        pick = menu((const char (*)[17])labels, nv);
        if (pick == -2) return 0;
        if (pick < 0) continue;
        v = verbs[pick];
        for (i = 0; i < n; i++)
            if (o[i].verb == v) sub[ns++] = o[i];
        if (ns == 1 && sub[0].subj < 0) { sh_vm_choose(&P.vm, v, -1); return 1; }
        for (i = 0; i < ns; i++) {
            strncpy(labels[i], sub[i].subj < 0 ? sh_script_str(&P.vm.sc, P.vm.sc.verb[v])
                                               : sh_script_str(&P.vm.sc, P.vm.sc.subj[v][sub[i].subj]), 16);
            labels[i][16] = 0;
        }
        P.clickx = -1;
        pick = menu((const char (*)[17])labels, ns);
        if (pick == -2) return 0;
        if (pick < 0) continue;
        sh_vm_choose(&P.vm, v, sub[pick].subj);
        return 1;
    }
}

/* ---- the game ---- */

static int play(void)
{
    int ev, i;
    for (;;) {
        ev = sh_vm_run(&P.vm);
        switch (ev) {
        case SH_EV_SCRIPT: {
            sh_u32 len;
            FILE *f = sh_files_open(&P.game, "OVL/", P.vm.want, "");
            char msg[128];
            if (!f) { sprintf(msg, "The script %s is missing.", P.vm.want); fail(msg); return 0; }
            free(P.script);
            P.script = sh_files_load(f, &len);
            if (!P.script || sh_vm_enter(&P.vm, P.script, len, P.game.ver) != SH_OK) {
                sprintf(msg, "%s: %s", P.vm.want, P.vm.err ? P.vm.err : "can't be read"); fail(msg); return 0;
            }
            break;
        }
        case SH_EV_TEXT:
            sh_comp_text(&P.comp, P.vm.t_op, P.vm.t_col, P.vm.t_row, P.vm.t_str, P.vm.t_len);
            break;
        case SH_EV_WAITKEY:
            sh_comp_icon_start(&P.comp);
            if (!wait_key()) return 0;
            sh_comp_icon_end(&P.comp);
            sh_vm_key(&P.vm);
            break;
        case SH_EV_CHOICE:
            if (!choose()) return 0;
            break;
        case SH_EV_GFX: {
            const sh_gfxcmd *g = &P.vm.gfx;
            switch (g->kind) {
            case SH_G_SET: case SH_G_STASH_SAVE: case SH_G_STASH_LOAD:
                sh_comp_v3(&P.comp, g->raw, g->rawlen); break;
            case SH_G_BLACKOUT: sh_comp_blackout(&P.comp, g->style, 0x0A); break;
            case SH_G_ANIM_LOAD: sh_comp_anim(&P.comp, 1, g->slot, g->x, g->y, g->name); break;
            case SH_G_ANIM_SHOW: sh_comp_anim(&P.comp, 3, g->slot, 0, 0, ""); break;
            case SH_G_ANIM_STOP: sh_comp_anim(&P.comp, g->parts ? 5 : 4, 0, 0, 0, ""); break;
            case SH_G_SHOW: case SH_G_FIRST: sh_comp_v2_show(&P.comp, &P.vm.sc, g->index); break;
            case SH_G_ADD: sh_comp_v2_pending(&P.comp, g->index); break;
            }
            if (!run_transition()) return 0;
            break;
        }
        case SH_EV_PAUSE:
            if (!advance(P.t + P.vm.arg * 10 / P.game.hz)) return 0;
            break;
        case SH_EV_EFFECT:
            for (i = 0; i < P.vm.arg; i++) {
                if (P.vm.arg2 == SH_FX_FLASH) {
                    sh_comp_flash(&P.comp, 1); if (!advance(P.t + 0.010)) return 0;
                    sh_comp_flash(&P.comp, 0); if (!advance(P.t + 0.010)) return 0;
                } else {
                    P.comp.shake = 16; if (!advance(P.t + 10 / P.game.hz)) return 0;
                    P.comp.shake = 0;  if (!advance(P.t + 10 / P.game.hz)) return 0;
                }
            }
            break;
        case SH_EV_SONG:
            break;                                     /* music: to come */
        case SH_EV_ENDING: case SH_EV_DONE:
            wait_key();                                /* the title screen: to come */
            return 0;
        case SH_EV_ERROR:
            fail(P.vm.err ? P.vm.err : "The script machine stopped.");
            return 0;
        }
    }
}

static int find_game(const char *dir)
{
    char *base;
    if (dir) return sh_files_open_game(&P.game, dir) == SH_OK;
    base = SDL_GetBasePath();
    if (base) {
        int ok = sh_files_open_game(&P.game, base) == SH_OK;
        SDL_free(base);
        if (ok) return 1;
    }
    return sh_files_open_game(&P.game, ".") == SH_OK;
}

int main(int argc, char **argv)
{
    int i;
    char title[96];
    sh_gfx_host host;
    unsigned seed = 1;
    const char *dir = NULL;

    strcpy(P.name, "Hero");
    P.keysecs = 3;
    for (i = 1; i < argc; i++) {
        const char *a = argv[i], *v = i + 1 < argc ? argv[i + 1] : NULL;
        if (a[0] != '-' || a[1] != '-') { if (!dir) dir = a; continue; }
        if (!v) break;
        i++;
        if (!strcmp(a, "--name")) strncpy(P.name, v, sizeof P.name - 1);
        else if (!strcmp(a, "--autoplay")) { P.autoplay = 1; P.auto_end = atof(v); }
        else if (!strcmp(a, "--seed")) seed = (unsigned)strtoul(v, NULL, 0);
        else if (!strcmp(a, "--keysecs")) P.keysecs = atof(v);
        else if (!strcmp(a, "--shot")) P.shot = v;
    }

    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_TIMER) != 0) { fail(SDL_GetError()); return 1; }
    if (!find_game(dir)) {
        fail("No game found.\n\nPut Shimai Engine in the folder of Season of the Sakura, "
             "The Three Sisters' Story or Runaway City, or start it with that folder: shimai GAMEDIR");
        SDL_Quit();
        return 1;
    }

    sprintf(title, "%s - Shimai Engine", P.game.title);
    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "0");
    {
        SDL_DisplayMode dm;
        int scale = 2;
        if (SDL_GetDesktopDisplayMode(0, &dm) == 0)
            while (scale > 1 && (DISP_W * scale > dm.w - 64 || DISP_H * scale > dm.h - 96)) scale--;
        P.win = SDL_CreateWindow(title, SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
                                 DISP_W * scale, DISP_H * scale, SDL_WINDOW_RESIZABLE);
    }
    if (!P.win) { fail(SDL_GetError()); SDL_Quit(); return 1; }
    P.ren = SDL_CreateRenderer(P.win, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
    if (!P.ren) P.ren = SDL_CreateRenderer(P.win, -1, 0);
    if (!P.ren) { fail(SDL_GetError()); SDL_Quit(); return 1; }
    SDL_RenderSetLogicalSize(P.ren, DISP_W, DISP_H);
    SDL_SetRenderDrawColor(P.ren, 0, 0, 0, 255);
    P.tex = SDL_CreateTexture(P.ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING, DISP_W, DISP_H);
    if (!P.tex) { fail(SDL_GetError()); SDL_Quit(); return 1; }

    /* the engine */
    P.rnd = seed;
    srand(seed);
    sh_files_gfx_host(&P.game, &host);
    sh_comp_init(&P.comp, P.game.ver, &host, P.scr, P.bufa, P.bufb, &P.rnd);
    if (P.game.ver == 2) sh_comp_set_frame(&P.comp, P.game.frame);
    sh_comp_draw_frame(&P.comp);
    {
        sh_u32 len;
        FILE *f = sh_files_open(&P.game, "", "JAST.FNT", "");
        if (f) { P.font = sh_files_load(f, &len); if (P.font && len >= 4096) sh_comp_set_font(&P.comp, P.font); }
        sh_comp_set_icon(&P.comp, "PUSH", P.game.icon_seq, P.game.icon_n);
    }
    sh_vm_init(&P.vm, P.game.first, P.rnd);
    strcpy(P.vm.names[0], P.name);                     /* %001 */

    P.freq = (double)SDL_GetPerformanceFrequency();
    P.t0 = SDL_GetPerformanceCounter();
    P.clickx = -1;
    play();

    if (P.shot) save_shot(P.shot);
    sh_comp_free(&P.comp);
    free(P.script); free(P.font);
    SDL_DestroyTexture(P.tex); SDL_DestroyRenderer(P.ren); SDL_DestroyWindow(P.win);
    SDL_Quit();
    return 0;
}
