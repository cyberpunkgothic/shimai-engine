/* SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (c) 2026 cyberpunkgothic.  Part of Shimai Engine; see LICENSE. */
/* Shimai Engine for the Palm: the 68k app (doc/ports.md).  The game runs in the ARM block
 * (src/palm/arm); this app checks the handheld, loads the block, turns the screen to landscape,
 * hands over the memory and the display bitmaps, and runs the game with one native call
 * (SA_RUN).  During it the block calls back here (hostCall) for what needs the OS: the card's
 * files, input events, the clock, and copying changed lines to the screen.
 *
 * The games are folders in /SHIMAI/ on a card (/SHIMAI/3SIS/, /SHIMAI/Sakura/, any names: a
 * folder holding J_ADV1.EXE, T_ADV1.EXE or MEI.EXE is a game); with more than one the app asks
 * which (chooseGame).  Saves go in /SHIMAI/Saves/<the game's id>/, in the DOS programs' format;
 * a log in /SHIMAI/log.txt.
 *
 * Built with Dmitry Grinberg's GCC 9.1 for Palm OS, -mshort: no global variables (the state is
 * one block found through the Feature Manager); the helpers below as the SID player's. */
#include <PalmOS.h>
#include <VFSMgr.h>
#include <PceNativeCall.h>
#include <PenInputMgr.h>
#include "resource.h"
#include "sharm_api.h"

#define appCreator  'ShmE'
#define ftrGlobals  0
#define ROOT        "/SHIMAI/"
#define LOG_PATH    "/SHIMAI/log.txt"
#define MAX_GAMES   16
/* MemChunkNew flags: non-movable, and allow more than 64 KB (as MemGluePtrNew does) */
#define chunkFlagsLarge (memNewChunkFlagNonMovable | 0x1000)
#define ARENA_MIN   (1900UL * 1024)    /* what the player needs (shplay.c: 1.2 MB of buffers, the
                                          program, pictures as they load) */
#define ARENA_MAX   (2560UL * 1024)

/* The buttons (doc/ports.md): of the four application buttons, vchrHard1 and vchrHard2 turned
   out on the TX to be Calendar and Home (the first build took those two for the game and left
   the two meant for it to the system, so pressing "cancel" left the game), so the game has the
   other two: cancel vchrHard3, skip vchrHard4 (held).  The 5-way in landscape: up 0x0B, down
   0x0C, left 0x134, right 0x135, centre 0x13D (then 0x136, which other handhelds may send
   alone). */
#define KEY_CANCEL  vchrHard3
#define KEY_SKIP    vchrHard4
#define KEY_SKIP_BIT keyBitHard4
#define CH_UP       0x000B
#define CH_DOWN     0x000C
#define CH_LEFT     0x0134
#define CH_RIGHT    0x0135
#define CH_CENTRE   0x013D
#define CH_CENTRE2  0x0136
#define CH_ROCK_UP  0x0132
#define CH_ROCK_DOWN 0x0133

typedef struct {
    Boolean simulator;
    UInt8  *coreChunk, *coreBase;
    UInt32  coreEntry;
    UInt16  volRef;
    Boolean haveVolume;
    UInt8  *arena;
    UInt32  arenaSize;
    BitmapType   *bmp[SHARM_STRIPS];
    BitmapTypeV3 *v3[SHARM_STRIPS];
    WinHandle     win[SHARM_STRIPS];
    UInt8  *bits[SHARM_STRIPS];
    UInt16  rowBytes;
    Boolean formOpen;
    UInt16  oldOrientation;
    /* input since the block last asked */
    UInt32  inFlags;
    Int16   inX, inY;
    Boolean penDown;
    UInt32  centreTicks;        /* when the 5-way's centre last sent CH_CENTRE */
    /* the one open file */
    FileRef file;
    Boolean fileOpen;
    /* the music's (HO_MREAD) */
    FileRef mfile;
    Boolean mfileOpen;
    UInt32  msize;
    char    mpath[SH_HOST_STR + 8];
    /* the folder HO_LIST reads */
    FileRef dir;
    Boolean dirOpen;
    UInt32  dirIt;
    UInt32  autoplayMs;         /* test builds: /SHIMAI/autorun.txt on the card */
    /* the games in /SHIMAI/ (scanGames): rows "title\tfolder", in order */
    UInt16  nGames;
    char    gameRow[MAX_GAMES][48];
    char   *gameRows[MAX_GAMES];
    char    game[16];           /* the one chosen: its folder */
    /* the music's stream (HO_SOUND_START) */
    SndStreamRef stream;
    Boolean streamOpen;
    UInt8  *ring;               /* the simulator's: the block fills it, simStream plays it */
    UInt32  ringBytes;
    /* the bar under the picture (drawBar) and the menu it opens */
    UInt8   musicMode;          /* SHARM_MUSIC_*, as the block last said (HO_BAR) */
    Boolean menuOpen;           /* the menu (or an alert) is over the form: the game waits */
    Boolean barPen;             /* the pen went down on the bar */
    Boolean needPresent;        /* the screen to be drawn again (a menu closed) */
    Boolean appStopped;         /* the system closed the app (Home, another app): out, not back
                                   to the list of games */
#ifdef SHIMAI_TEST
    Boolean testSwitch;         /* /SHIMAI/autorun.txt says "switch": the menu and the music's
                                   mode worked by the clock (testTick) */
    UInt32  testT0;
    UInt16  testStep;
    char    testGame[16];       /* autorun.txt's "game NAME": that one, without asking */
    Int16   testChoose;         /* its "choose N": the list shown, row N played after 8 s (N+1) */
#endif
} Globals;

/* The bar: the 20 native lines under the 480x300 picture (standard coordinates from 150) */
#define BAR_Y       SHARM_OUT_H
#define BAR_H       20
#define BAR_STD_Y   (SHARM_OUT_H / 2)

/* --------------------------------------------------------------- 32-bit arithmetic
   The 68000 has no 32-bit multiply or divide, so GCC calls these.  libgcc's own versions call
   each other at absolute addresses, which are wrong once Palm OS loads the code, so these are
   our own (shifts and adds only).  The Makefile checks that no absolute jumps remain. */
UInt32 __udivsi3(UInt32 n, UInt32 d)
{
    UInt32 q = 0, r = 0;
    Int16 i;
    for (i = 31; i >= 0; i--) {
        r = (r << 1) | ((n >> i) & 1);
        if (r >= d) { r -= d; q |= 1UL << i; }
    }
    return q;
}

UInt32 __umodsi3(UInt32 n, UInt32 d)
{
    UInt32 r = 0;
    Int16 i;
    for (i = 31; i >= 0; i--) {
        r = (r << 1) | ((n >> i) & 1);
        if (r >= d) r -= d;
    }
    return r;
}

UInt32 __mulsi3(UInt32 a, UInt32 b)
{
    UInt32 r = 0;
    while (b) {
        if (b & 1) r += a;
        a <<= 1;
        b >>= 1;
    }
    return r;
}

/* GCC calls memset/memcpy itself; the toolchain's were built with 32-bit int, this app with
   16-bit (-mshort), so ours are built with the same settings. */
__attribute__((optimize("no-tree-loop-distribute-patterns")))
void *memset(void *dst, int c, unsigned long n)
{
    UInt8 *d = (UInt8 *)dst;
    while (n--) *d++ = (UInt8)c;
    return dst;
}

__attribute__((optimize("no-tree-loop-distribute-patterns")))
void *memcpy(void *dst, const void *src, unsigned long n)
{
    UInt8 *d = (UInt8 *)dst;
    const UInt8 *s = (const UInt8 *)src;
    while (n--) *d++ = *s++;
    return dst;
}

/* --------------------------------------------------------------- helpers */
static Globals *G(void)
{
    UInt32 v = 0;
    FtrGet(appCreator, ftrGlobals, &v);
    return (Globals *)v;
}

static UInt32 swap32(UInt32 v)
{
    return (v >> 24) | ((v >> 8) & 0xFF00UL) | ((v << 8) & 0xFF0000UL) | (v << 24);
}

static UInt32 readLE32(const UInt8 *p)
{
    return (UInt32)p[0] | ((UInt32)p[1] << 8) | ((UInt32)p[2] << 16) | ((UInt32)p[3] << 24);
}

static void writeLE32(UInt8 *p, UInt32 v)
{
    p[0] = (UInt8)v; p[1] = (UInt8)(v >> 8); p[2] = (UInt8)(v >> 16); p[3] = (UInt8)(v >> 24);
}

static void alert(const char *a, const char *b)
{
    FrmCustomAlert(ErrorAlert, a, b ? b : "", "");
}

/* A line for /SHIMAI/log.txt (opened and closed each time, so it survives a crash) */
static void logLine(Globals *g, const char *s)
{
    FileRef f;
    UInt32 n;
    if (!g->haveVolume || VFSFileOpen(g->volRef, LOG_PATH, vfsModeReadWrite | vfsModeCreate, &f) != errNone)
        return;
    VFSFileSeek(f, vfsOriginEnd, 0);
    VFSFileWrite(f, StrLen(s), s, &n);
    VFSFileWrite(f, 2, "\r\n", &n);
    VFSFileClose(f);
}

/* the card with /SHIMAI/ on it (some handhelds have a built-in volume first) */
static void findVolume(Globals *g)
{
    UInt32 it = vfsIteratorStart, attr;
    UInt16 vol;
    FileRef f;
    while (it != vfsIteratorStop && VFSVolumeEnumerate(&vol, &it) == errNone)
        if (VFSFileOpen(vol, "/SHIMAI", vfsModeRead, &f) == errNone) {
            Boolean dir = VFSFileGetAttributes(f, &attr) == errNone && (attr & vfsFileAttrDirectory);
            VFSFileClose(f);
            if (dir) { g->volRef = vol; g->haveVolume = true; return; }
        }
}

/* --------------------------------------------------------------- the ARM block */
static UInt32 armCall(Globals *g, UInt32 cmd, UInt32 *a)
{
    /* 4-byte aligned: the ARM side reads it with word loads (the 68k stack is 2-byte aligned) */
    UInt32 raw[sizeof(ShArmCall) / 4 + 1];
    ShArmCall *c = (ShArmCall *)(((UInt32)raw + 3) & ~3UL);
    UInt16 i;
    MemSet(c, sizeof *c, 0);
    c->cmd = swap32(cmd);
    for (i = 0; i < 8; i++) c->a[i] = swap32(a[i]);
    if (g->simulator)
        PceNativeCall((NativeFuncType *)"sharm.dll\0sharmEntry", c);
    else
        PceNativeCall((NativeFuncType *)g->coreEntry, c);
    for (i = 0; i < 8; i++) a[i] = swap32(c->a[i]);
    return swap32(c->result);
}

/* The packed block (build/palm/sharm.bin) from 'armc' resources 1, 2, ... as one stream. */
typedef struct { UInt16 id; MemHandle h; const UInt8 *p; UInt32 left; } ResReader;

static Boolean resRead(ResReader *r, UInt8 *dst, UInt32 n)
{
    while (n) {
        UInt32 k;
        if (!r->left) {
            if (r->h) { MemHandleUnlock(r->h); DmReleaseResource(r->h); }
            r->h = DmGetResource('armc', ++r->id);
            if (!r->h) return false;
            r->p = (const UInt8 *)MemHandleLock(r->h);
            r->left = MemHandleSize(r->h);
        }
        k = n < r->left ? n : r->left;
        if (dst) { MemMove(dst, r->p, k); dst += k; }
        r->p += k; r->left -= k; n -= k;
    }
    return true;
}

static void resDone(ResReader *r)
{
    if (r->h) { MemHandleUnlock(r->h); DmReleaseResource(r->h); r->h = 0; }
}

/* Copy the block into memory and add its address to every listed word. */
static Err loadArm(Globals *g)
{
    ResReader r;
    UInt8 hdr[24], w[4];
    UInt32 image, bss, entry, relocs, i;
    MemSet(&r, sizeof r, 0);
    if (!resRead(&r, hdr, 24) || readLE32(hdr) != SHARM_MAGIC || readLE32(hdr + 4) != SHARM_VERSION) {
        resDone(&r);
        return 1;
    }
    image = readLE32(hdr + 8);
    bss = readLE32(hdr + 12);
    entry = readLE32(hdr + 16);
    relocs = readLE32(hdr + 20);
    /* linked for an 8-byte aligned address; MemChunkNew promises 4: 8 more, rounded up */
    g->coreChunk = (UInt8 *)MemChunkNew(0, image + bss + 8, chunkFlagsLarge);
    if (!g->coreChunk) { resDone(&r); return memErrNotEnoughSpace; }
    g->coreBase = (UInt8 *)(((UInt32)g->coreChunk + 7) & ~7UL);
    if (!resRead(&r, g->coreBase, image)) { resDone(&r); return 1; }
    MemSet(g->coreBase + image, bss, 0);
    for (i = 0; i < relocs; i++) {
        UInt8 *p;
        if (!resRead(&r, w, 4)) { resDone(&r); return 1; }
        p = g->coreBase + readLE32(w);
        writeLE32(p, readLE32(p) + (UInt32)g->coreBase);
    }
    resDone(&r);
    g->coreEntry = (UInt32)g->coreBase + entry;
    return errNone;
}

/* After copying the code: push what the XScale's write-back data cache (32 KB) still holds out
   to memory by reading through 64 KB of other memory, so the processor fetches the finished
   instructions (as the SID player; Palm OS has no public call for it). */
static void cleanDataCache(const UInt8 *other)
{
    volatile const UInt8 *p = other;
    UInt32 i;
    UInt8 x = 0;
    for (i = 0; i < 65536UL; i += 32) x ^= p[i];
    (void)x;
}

/* --------------------------------------------------------------- the block's requests */
static void present(Globals *g, UInt32 y0, UInt32 n)
{
    WinHandle disp = WinGetDisplayWindow();
    UInt16 old = WinSetCoordinateSystem(kCoordinatesNative);
    UInt32 y = y0, end = y0 + n;
    if (end > SHARM_OUT_H) end = SHARM_OUT_H;
    while (y < end) {
        UInt16 s = (UInt16)(y / SHARM_STRIP_H);
        UInt32 top = (UInt32)s * SHARM_STRIP_H, last = top + SHARM_STRIP_H;
        RectangleType r;
        if (last > end) last = end;
        RctSetRectangle(&r, 0, (Coord)(y - top), SHARM_OUT_W, (Coord)(last - y));
        WinCopyRectangle(g->win[s], disp, &r, 0, (Coord)y, winPaint);
        y = last;
    }
    WinSetCoordinateSystem(old);
}

/* the whole screen black (the 20 lines under the game's 300 stay so, as the DOS display's bands) */
static void blackScreen(void)
{
    RectangleType r;
    RGBColorType black = { 0, 0, 0, 0 }, old;
    WinGetBounds(WinGetDisplayWindow(), &r);
    WinSetForeColorRGB(&black, &old);
    WinDrawRectangle(&r, 0);
    WinSetForeColorRGB(&old, 0);
}

/* The bar under the picture: a Menu button (any tap on the bar opens the form's menu), and the
   music's mode.  The system's fonts in native pixels, clipped to the bar (their cells are taller
   than its 20 lines; the letters fit). */
static void drawBar(Globals *g)
{
    UInt16 oldCoord = WinSetCoordinateSystem(kCoordinatesNative);
    RectangleType r, oldClip;
    RGBColorType black = { 0, 0, 0, 0 }, face = { 0, 0x38, 0x38, 0x48 }, edge = { 0, 0x90, 0x90, 0xA8 },
                 white = { 0, 0xFF, 0xFF, 0xFF }, dim = { 0, 0xB0, 0xB0, 0xB0 };
    const char *mode = g->musicMode == SHARM_MUSIC_CD ? "Music: CD"
                     : g->musicMode == SHARM_MUSIC_FM ? "Music: FM" : "No music";
    Coord h;
    WinPushDrawState();
    WinGetClip(&oldClip);
    RctSetRectangle(&r, 0, BAR_Y, SHARM_OUT_W, BAR_H);
    WinSetClip(&r);
    WinSetForeColorRGB(&black, 0);
    WinDrawRectangle(&r, 0);
    RctSetRectangle(&r, 4, BAR_Y + 2, 72, BAR_H - 4);  /* the button */
    WinSetForeColorRGB(&face, 0);
    WinDrawRectangle(&r, 4);
    WinSetForeColorRGB(&edge, 0);
    WinDrawRectangleFrame(roundFrame, &r);
    WinSetDrawMode(winOverlay);
    FntSetFont(boldFont);
    h = FntLineHeight();
    WinSetTextColorRGB(&white, 0);
    WinPaintChars("Menu", 4, 4 + ((72 - FntCharsWidth("Menu", 4)) >> 1), BAR_Y + ((BAR_H - h) >> 1));
    FntSetFont(stdFont);
    h = FntLineHeight();
    WinSetTextColorRGB(&dim, 0);
    WinPaintChars(mode, StrLen(mode), 92, BAR_Y + ((BAR_H - h) >> 1));
    WinSetClip(&oldClip);
    WinPopDrawState();
    WinSetCoordinateSystem(oldCoord);
}

static void presentAll(Globals *g)
{
    blackScreen();
    present(g, 0, SHARM_OUT_H);
    drawBar(g);
}

/* the pen, from standard coordinates to the 640x400 game screen (3/4: 2 native pixels a
   standard one, 4/3 of a game pixel each) */
static void penAt(Globals *g, const EventType *e)
{
    /* (unsigned: libgcc's signed division would call its helpers at absolute addresses) */
    UInt32 x = e->screenX > 0 ? (UInt32)e->screenX * 8 / 3 : 0;
    UInt32 y = e->screenY > 0 ? (UInt32)e->screenY * 8 / 3 : 0;
    if (x > 639) x = 639;
    if (y > 399) y = 399;
    g->inX = (Int16)x;
    g->inY = (Int16)y;
}

static Boolean hasPins(UInt32 need)
{
    UInt32 v;
    return FtrGet(pinCreator, pinFtrAPIVersion, &v) == errNone && v >= need;
}

static void fitForm(void)
{
    RectangleType r;
    FormType *frm = FrmGetActiveForm();
    WinGetBounds(WinGetDisplayWindow(), &r);
    if (frm) WinSetBounds(FrmGetWindowHandle(frm), &r);
}

/* One event, for the game: what it means, or handed to the system. */
static void gameEvent(Globals *g, EventType *e)
{
    Err err;
    FormType *frm = FrmGetActiveForm();
    if (e->eType == appStopEvent) { logLine(g, "appStopEvent"); g->inFlags |= HI_QUIT; g->appStopped = true; return; }
    /* the menu (or an alert) over the form: the game waits (pump) until the form is back */
    if (e->eType == winExitEvent && frm && e->data.winExit.exitWindow == (WinHandle)FrmGetWindowHandle(frm))
        g->menuOpen = true;
    if (e->eType == winEnterEvent && g->menuOpen && frm
        && e->data.winEnter.enterWindow == (WinHandle)FrmGetWindowHandle(frm)) {
        g->menuOpen = false;
        g->needPresent = true;
    }
    if (e->eType == menuEvent) {
        switch (e->data.menu.itemID) {
        case MenuMusicFM: g->inFlags |= HI_MUSIC_FM; break;
        case MenuMusicCD: g->inFlags |= HI_MUSIC_CD; break;
        case MenuAbout: FrmCustomAlert(AboutAlert, g->game, "", ""); g->needPresent = true; break;
        }
        return;
    }
    if (g->menuOpen) {                                  /* the system's and the menu's events only */
        if (SysHandleEvent(e)) return;
        if (MenuHandleEvent(0, e, &err)) return;
        if (frm) FrmDispatchEvent(e);
        return;
    }
    /* the bar: a tap opens the menu (as the status bar's Menu button would) */
    if (e->eType == penDownEvent && e->screenY >= BAR_STD_Y) { g->barPen = true; return; }
    if (g->barPen && e->eType == penMoveEvent) return;
    if (g->barPen && e->eType == penUpEvent) {
        g->barPen = false;
        if (e->screenY >= BAR_STD_Y) EvtEnqueueKey(vchrMenu, 0, commandKeyMask);
        return;
    }
    if (e->eType == keyDownEvent) {
        UInt16 c = e->data.keyDown.chr;
        Boolean cmd = (e->data.keyDown.modifiers & commandKeyMask) != 0;
        if (cmd && c == KEY_CANCEL) {                    /* (held: its repeats ignored, or it
                                                            opens and closes the menu over and over) */
            if (!(e->data.keyDown.modifiers & autoRepeatKeyMask)) g->inFlags |= HI_CANCEL;
            return;
        }
        if (cmd && c == KEY_SKIP) return;               /* (held: read in the pump) */
        if (c == CH_UP || c == CH_ROCK_UP) { g->inFlags |= HI_UP; return; }
        if (c == CH_DOWN || c == CH_ROCK_DOWN) { g->inFlags |= HI_DOWN; return; }
        if (c == CH_LEFT) { g->inFlags |= HI_FIRST; return; }
        if (c == CH_RIGHT) { g->inFlags |= HI_LAST; return; }
        if (c == CH_CENTRE) { g->inFlags |= HI_GO; g->centreTicks = TimGetTicks(); return; }
        if (c == CH_CENTRE2) {                           /* alone (not right after CH_CENTRE) */
            if (TimGetTicks() - g->centreTicks > SysTicksPerSecond() / 2) g->inFlags |= HI_GO;
            return;
        }
        if (!cmd && (c == chrLineFeed || c == chrCarriageReturn || c == chrSpace)) { g->inFlags |= HI_GO; return; }
        if (!cmd && c == chrEscape) { g->inFlags |= HI_CANCEL; return; }
    }
    if (e->eType == penDownEvent || e->eType == penMoveEvent) {
        penAt(g, e);
        g->penDown = true;
        g->inFlags |= HI_MOVED;
        return;
    }
    if (e->eType == penUpEvent) {                      /* the pen chooses as it lifts */
        penAt(g, e);
        if (g->penDown) g->inFlags |= HI_MOVED | HI_GO;
        g->penDown = false;
        return;
    }
    if (SysHandleEvent(e)) return;
    if (MenuHandleEvent(0, e, &err)) return;
    if (e->eType == frmLoadEvent) { FrmSetActiveForm(FrmInitForm(e->data.frmLoad.formID)); return; }
    if (e->eType == winDisplayChangedEvent) { fitForm(); presentAll(g); return; }
    if (e->eType == frmUpdateEvent) { presentAll(g); return; }
    if (FrmGetActiveForm()) FrmDispatchEvent(e);
}

#ifdef SHIMAI_TEST
/* Test builds with "switch" in /SHIMAI/autorun.txt (tests/palm/test_game.py --switch): seconds
   after the game starts, the music's mode as the menu would set it (at 6 s CD, during the
   start-up's song, which has no recording and must go on in FM untouched; at 35 s FM; at 50 s
   CD), the menu opened at 20 s (for a screenshot) and closed at 27 s by the Menu key again (a
   tap would need the menu's own coordinates: one at 200,100 chose About, whose alert then waited
   for OK), and About shown at 62 s. */
static void testTick(Globals *g)
{
    UInt32 t;
    if (!g->testSwitch) return;
    if (!g->testT0) g->testT0 = TimGetTicks();
    t = (TimGetTicks() - g->testT0) / SysTicksPerSecond();
    switch (g->testStep) {
    case 0: if (t >= 6) { g->inFlags |= HI_MUSIC_CD; g->testStep++; } break;
    case 1: if (t >= 20) { EvtEnqueueKey(vchrMenu, 0, commandKeyMask); g->testStep++; } break;
    case 2: if (t >= 27) { EvtEnqueueKey(vchrMenu, 0, commandKeyMask); g->testStep++; } break;
    case 3: if (t >= 35) { g->inFlags |= HI_MUSIC_FM; g->testStep++; } break;
    case 4: if (t >= 50) { g->inFlags |= HI_MUSIC_CD; g->testStep++; } break;
    case 5: if (t >= 62) { g->testStep++; FrmCustomAlert(AboutAlert, g->game, "", ""); } break;   /* (for a
                                   screenshot: it waits for OK, so the test's last step) */
    }
}
#endif

static UInt32 pump(Globals *g, UInt32 waitMs, ShHostReq *r)
{
    EventType e;
    Int32 wait = waitMs ? (Int32)((waitMs * SysTicksPerSecond() + 999) / 1000) : 0;
    UInt32 f;
#ifdef SHIMAI_TEST
    testTick(g);
#endif
    do {
        EvtGetEvent(&e, wait);
        wait = 0;
        if (e.eType != nilEvent) gameEvent(g, &e);
    } while (e.eType != nilEvent && !(g->inFlags & HI_QUIT));
    while (g->menuOpen && !(g->inFlags & HI_QUIT)) {   /* the game waits (the music plays on) */
#ifdef SHIMAI_TEST
        testTick(g);
#endif
        EvtGetEvent(&e, SysTicksPerSecond() / 10);
        if (e.eType != nilEvent) gameEvent(g, &e);
    }
    if (g->needPresent) { g->needPresent = false; presentAll(g); }
    if (KeyCurrentState() & KEY_SKIP_BIT) g->inFlags |= HI_SKIP;
    f = g->inFlags;
    g->inFlags = 0;
    r->a[0] = swap32(f);
    r->a[1] = swap32((UInt32)(Int32)g->inX);
    r->a[2] = swap32((UInt32)(Int32)g->inY);
    return 0;
}

static void makeDirs(Globals *g, const char *path)  /* each folder on the way to a file */
{
    char d[SH_HOST_STR + 8];
    UInt16 i;
    for (i = 0; path[i] && i < sizeof d - 1; i++) {
        d[i] = path[i];
        if (path[i] == '/' && i > 0) { d[i] = 0; VFSDirCreate(g->volRef, d); d[i] = '/'; }
    }
}

/* The music's output in the simulator, which refuses native stream callbacks: the block fills
   the ring (sharm_api.h) as the game runs, and this plays it (silence when it runs dry).
   Called on the Sound Manager's thread; userData is the globals.  Positions wrap by comparison
   (no division here). */
static Err simStream(void *userData, SndStreamRef channel, void *buffer, UInt32 frames)
{
    Globals *g = (Globals *)userData;
    UInt8 *out = (UInt8 *)buffer, *data;
    UInt32 want = frames * 2, i, r, w;
    if (!g || !g->ring || !out) return errNone;
    data = g->ring + SHARM_RING_DATA;
    r = swap32(((UInt32 *)g->ring)[0]);
    w = swap32(((UInt32 *)g->ring)[1]);
    for (i = 0; i < want; i++) {
        if (r == w) { out[i] = 0; continue; }
        out[i] = data[r];
        if (++r == g->ringBytes) r = 0;
    }
    ((UInt32 *)g->ring)[0] = swap32(r);
    return errNone;
}

static UInt32 soundStart(Globals *g, UInt32 callback, UInt32 user, UInt32 ring, UInt32 ringBytes)
{
    Err err;
    if (g->streamOpen) return 0;
    if (callback)                                       /* the handheld: the block's own */
        err = SndStreamCreate(&g->stream, sndOutput, SHARM_SOUND_RATE, sndInt16Little, sndMono,
                              (SndStreamBufferCallback)callback, (void *)user, SHARM_SOUND_FRAMES, true);
    else {
        g->ring = (UInt8 *)ring;
        g->ringBytes = ringBytes;
        err = SndStreamCreate(&g->stream, sndOutput, SHARM_SOUND_RATE, sndInt16Little, sndMono,
                              simStream, g, SHARM_SOUND_FRAMES, false);
    }
    if (err) return err;
    g->streamOpen = true;
    SndStreamSetVolume(g->stream, sndGameVolume);    /* the Sound preferences' Game Sound,
                                                        followed as it changes */
    err = SndStreamStart(g->stream);
    if (err) { SndStreamDelete(g->stream); g->streamOpen = false; }
    return err;
}

static void soundStop(Globals *g)
{
    if (g->streamOpen) { SndStreamStop(g->stream); SndStreamDelete(g->stream); }
    g->streamOpen = false;
    g->ring = 0;
}

/* HO_LIST: entries of the open folder into buf, while one more surely fits */
static UInt32 listDir(Globals *g, UInt8 *buf, UInt32 size, Boolean *more)
{
    FileInfoType info;
    char name[256];
    UInt32 used = 0;
    *more = false;
    info.nameP = name;
    info.nameBufLen = sizeof name;
    while (g->dirOpen && g->dirIt != vfsIteratorStop && used + 1 + sizeof name <= size) {
        UInt16 n;
        if (VFSDirEntryEnumerate(g->dir, &g->dirIt, &info) != errNone) break;
        n = StrLen(name);
        buf[used++] = (info.attributes & vfsFileAttrDirectory) ? 1 : 0;
        MemMove(buf + used, name, n + 1);
        used += n + 1;
    }
    if (g->dirOpen && g->dirIt != vfsIteratorStop && used + 1 + sizeof name > size) *more = true;
    else if (g->dirOpen) { VFSFileClose(g->dir); g->dirOpen = false; }
    return used;
}

/* HO_DELETE: the floppy releases' files may be read-only (copied so to the card) */
static Err deleteFile(Globals *g, const char *path)
{
    FileRef f;
    UInt32 attr;
    Err err = VFSFileDelete(g->volRef, path);
    if (err == errNone) return err;
    /* A read-only file (the floppy release's): its flag cleared first.  The simulator lets a file
       opened for reading have its attributes set; the TX refuses that (0x2A05, permission
       denied), so the other open modes are tried in turn. */
    static const UInt16 modes[3] = { vfsModeRead, vfsModeReadWrite, vfsModeWrite };
    Err e1 = 0, e2 = 0, e3 = 0, e4;
    UInt16 m;
    char s[SH_HOST_STR + 80];
    attr = 0;
    for (m = 0; m < 3; m++) {
        if ((e1 = VFSFileOpen(g->volRef, path, modes[m], &f)) != errNone) continue;
        e2 = VFSFileGetAttributes(f, &attr);
        e3 = 0;
        if (e2 == errNone && (attr & vfsFileAttrReadOnly))
            e3 = VFSFileSetAttributes(f, attr & (vfsFileAttrHidden | vfsFileAttrSystem | vfsFileAttrArchive));
                                                        /* (only those may be set: the simulator
                                                           also reports 0x40, and refuses it back) */
        VFSFileClose(f);
        if (e2 == errNone && e3 == errNone) break;
    }
    e4 = VFSFileDelete(g->volRef, path);
    if (e4 != errNone) {
        StrPrintF(s, "can't delete %s: 0x%x (last open mode %d: open 0x%x, attributes 0x%lx, 0x%x, 0x%x)", path, e4, m < 3 ? m : 2, e1, attr, e2, e3);
        logLine(g, s);
    } else if (m > 0 && m < 3) {
        StrPrintF(s, "deleted %s (read-only; flag cleared in open mode %d)", path, m);
        logLine(g, s);
    }
    return e4;
}

/* The block's call (call68KFuncP): r is the block's ShHostReq, little-endian. */
UInt32 hostCall(ShHostReq *r)
{
    Globals *g = G();
    UInt32 op = swap32(r->op), a0 = swap32(r->a[0]), a1 = swap32(r->a[1]);
    char path[SH_HOST_STR + 8];
    UInt32 n = 0;
    r->s[SH_HOST_STR - 1] = 0;
    switch (op) {
    case HO_PUMP:
        return pump(g, a0, r);
    case HO_CLOCK:
        r->a[0] = swap32(TimGetTicks());
        r->a[1] = swap32((UInt32)SysTicksPerSecond());
        break;
    case HO_PRESENT:
        present(g, a0, a1);
        break;
    case HO_OPEN:
        if (g->fileOpen) { VFSFileClose(g->file); g->fileOpen = false; }
        r->a[0] = 0xFFFFFFFFUL;
        if (!g->haveVolume) break;
        StrCopy(path, ROOT);
        StrCat(path, r->s);
        if (a0) {
            Err err;
            makeDirs(g, path);
            VFSFileDelete(g->volRef, path);
            /* made first, then opened: an open that also creates and truncates leaves an empty
               file and fails in the Palm OS Simulator */
            err = VFSFileCreate(g->volRef, path);
            if (err == errNone || err == vfsErrFileAlreadyExists)
                err = VFSFileOpen(g->volRef, path, vfsModeReadWrite, &g->file);
            if (err != errNone) {
                char s[SH_HOST_STR + 40];
                StrPrintF(s, "can't write %s: error 0x%x", path, err);
                logLine(g, s);
                break;
            }
            g->fileOpen = true;
            r->a[0] = 0;
        } else {
            if (VFSFileOpen(g->volRef, path, vfsModeRead, &g->file) != errNone) break;
            g->fileOpen = true;
            VFSFileSize(g->file, &n);
            r->a[0] = swap32(n);
        }
        break;
    case HO_READ:
        if (g->fileOpen) VFSFileRead(g->file, a1, (void *)a0, &n);
        r->a[0] = swap32(n);
        break;
    case HO_WRITE:
        if (g->fileOpen) VFSFileWrite(g->file, a1, (const void *)a0, &n);
        r->a[0] = swap32(n);
        break;
    case HO_CLOSE:
        if (g->fileOpen) VFSFileClose(g->file);
        g->fileOpen = false;
        break;
    case HO_ALERT:
        logLine(g, r->s);
        alert(r->s, 0);
        presentAll(g);
        break;
    case HO_LOG:
        logLine(g, r->s);
        break;
    case HO_SOUND_START:
        r->a[0] = swap32(soundStart(g, a0, a1, swap32(r->a[2]), swap32(r->a[3])));
        break;
    case HO_SOUND_STOP:
        soundStop(g);
        break;
    case HO_BAR:
        g->musicMode = (UInt8)a0;
        drawBar(g);
        break;
    case HO_MREAD:
        StrCopy(path, ROOT);
        StrCat(path, r->s);
        if (g->mfileOpen && (!r->s[0] || StrCompare(path, g->mpath) != 0)) {
            VFSFileClose(g->mfile);
            g->mfileOpen = false;
        }
        r->a[0] = 0;
        r->a[1] = 0xFFFFFFFFUL;
        if (!r->s[0] || !g->haveVolume) break;
        if (!g->mfileOpen) {
            if (VFSFileOpen(g->volRef, path, vfsModeRead, &g->mfile) != errNone) break;
            g->mfileOpen = true;
            StrCopy(g->mpath, path);
            g->msize = 0;
            VFSFileSize(g->mfile, &g->msize);
        }
        if (a1 && VFSFileSeek(g->mfile, vfsOriginBeginning, swap32(r->a[2])) == errNone)
            VFSFileRead(g->mfile, a1, (void *)a0, &n);
        r->a[0] = swap32(n);
        r->a[1] = swap32(g->msize);
        break;
    case HO_LIST: {
        Boolean more = false;
        if (swap32(r->a[2])) {                          /* (again from the start) */
            if (g->dirOpen) VFSFileClose(g->dir);
            g->dirOpen = false;
            StrCopy(path, ROOT);
            StrCat(path, r->s);
            if (g->haveVolume && VFSFileOpen(g->volRef, path, vfsModeRead, &g->dir) == errNone) {
                g->dirOpen = true;
                g->dirIt = vfsIteratorStart;
            }
        }
        n = listDir(g, (UInt8 *)a0, a1, &more);
        r->a[0] = swap32(n);
        r->a[1] = swap32(more ? 1UL : 0UL);
        break;
    }
    case HO_DELETE:
        StrCopy(path, ROOT);
        StrCat(path, r->s);
        r->a[0] = swap32(g->haveVolume ? (UInt32)deleteFile(g, path) : 1UL);
        break;
    }
    return 0;
}

/* --------------------------------------------------------------- the handheld */
/* The handhelds Shimai Engine runs on: the Palm TX, Tungsten T3 and T5, and LifeDrive (480x320 in
   landscape, Palm's own calls to turn the screen and hide the status bar).  All have XScale
   processors, and the ARM block is built for them (ARMv5TE); anything else is refused before
   the block is called, saying what is missing (so a report from another handheld tells us
   something).  (The simulator runs the block as a DLL.) */
#define NEED_DEVICE "Shimai Engine needs a Palm TX, Tungsten T3 or T5, or LifeDrive. "
static const char *missing(void)
{
    UInt32 cpu = 0, rom = 0, pins = 0;
    FtrGet(sysFtrCreator, sysFtrNumROMVersion, &rom);
    if (rom < sysMakeROMVersion(5, 0, 0, sysROMStageRelease, 0)) return "This one has Palm OS 4 or older.";
    FtrGet(sysFtrCreator, sysFtrNumProcessorID, &cpu);
    cpu &= sysFtrNumProcessorMask;
    if (cpu != sysFtrNumProcessorXscale && cpu != sysFtrNumProcessorx86)
        return "This one has no XScale processor.";
    if (FtrGet(pinCreator, pinFtrAPIVersion, &pins) != errNone)
        return "This one has no Pen Input Manager (no landscape screen).";
    if (pins < pinAPIVersion1_1)
        return "This one has Pen Input Manager 1.0; 1.1 is needed to turn the screen.";
    return 0;
}

static void formOpen(Globals *g)
{
    FormType *frm = FrmGetActiveForm();
    FrmSetDIAPolicyAttr(frm, frmDIAPolicyCustom);
    WinSetConstraintsSize(FrmGetWindowHandle(frm), 160, 240, 240, 160, 240, 240);
    PINSetInputAreaState(pinInputAreaClosed);
    PINSetInputTriggerState(pinInputTriggerDisabled);
    SysSetOrientation(sysOrientationLandscape);
    SysSetOrientationTriggerState(sysOrientationTriggerDisabled);
    /* the status bar takes the right edge in landscape (over the frame's last ~20 pixels):
       hidden while the app runs, for the whole 480x320 */
    StatHide();
    fitForm();
    FrmDrawForm(frm);
    blackScreen();
    g->formOpen = true;
}

static Boolean screenOk(void)
{
    RectangleType r;
    WinGetBounds(WinGetDisplayWindow(), &r);
    return r.extent.x == 240 && r.extent.y == 160;
}

/* the display bitmaps: 480 x 64 lines each (61,440 bytes, under 64 KB), 16-bit, double
   density, each with an off-screen window to copy lines from */
static Boolean makeStrips(Globals *g)
{
    UInt16 i;
    Err err;
    for (i = 0; i < SHARM_STRIPS; i++) {
        Coord w, h;
        UInt16 rb;
        g->bmp[i] = BmpCreate(SHARM_OUT_W, SHARM_STRIP_H, 16, 0, &err);
        if (!g->bmp[i]) return false;
        g->bits[i] = (UInt8 *)BmpGetBits(g->bmp[i]);
        MemSet(g->bits[i], (UInt32)SHARM_OUT_W * 2 * SHARM_STRIP_H, 0);
        BmpGetDimensions(g->bmp[i], &w, &h, &rb);
        g->rowBytes = rb;
        g->v3[i] = BmpCreateBitmapV3(g->bmp[i], kDensityDouble, g->bits[i], 0);
        if (!g->v3[i]) return false;
        g->win[i] = WinCreateBitmapWindow((BitmapType *)g->v3[i], &err);
        if (!g->win[i]) return false;
    }
    return true;
}


/* ------------------------------------------------------------- the games on the card */
static Boolean hasFile(Globals *g, const char *dir, const char *file)
{
    char p[64];
    FileRef f;
    StrCopy(p, ROOT); StrCat(p, dir); StrCat(p, "/"); StrCat(p, file);
    if (VFSFileOpen(g->volRef, p, vfsModeRead, &f) != errNone) return false;
    VFSFileClose(f);
    return true;
}

/* a folder's game, by its program (as the block's open_game), or 0.  The Three Sisters' Story's
   two releases by their program's size: 1.0 (the floppy release) 138256 bytes, 1.1 (the CD's)
   138080 (the block tells them apart by the program's data: the same answer). */
static const char *gameTitle(Globals *g, const char *dir)
{
    if (hasFile(g, dir, "T_ADV1.EXE")) return "Season of the Sakura";
    if (hasFile(g, dir, "J_ADV1.EXE")) {
        char p[64];
        FileRef f;
        UInt32 size = 0;
        StrCopy(p, ROOT); StrCat(p, dir); StrCat(p, "/J_ADV1.EXE");
        if (VFSFileOpen(g->volRef, p, vfsModeRead, &f) == errNone) { VFSFileSize(f, &size); VFSFileClose(f); }
        return size == 138256UL ? "The Three Sisters' Story 1.0" : "The Three Sisters' Story 1.1";
    }
    if (hasFile(g, dir, "MEI.EXE")) return "Runaway City";
    return 0;
}

/* the folders in /SHIMAI/ that hold a game (not Saves; names under 16 characters, as
   ShArmRun's game), in order of title, then folder */
static void scanGames(Globals *g)
{
    FileRef d;
    FileInfoType info;
    char name[48];
    UInt32 it = vfsIteratorStart;
    UInt16 i;
    if (VFSFileOpen(g->volRef, "/SHIMAI", vfsModeRead, &d) != errNone) return;
    info.nameP = name;
    info.nameBufLen = sizeof name;
    while (it != vfsIteratorStop && g->nGames < MAX_GAMES && VFSDirEntryEnumerate(d, &it, &info) == errNone) {
        const char *t;
        char row[48];
        if (!(info.attributes & vfsFileAttrDirectory) || StrLen(name) >= sizeof g->game
            || StrCaselessCompare(name, "Saves") == 0 || (t = gameTitle(g, name)) == 0) continue;
        StrCopy(row, t); StrCat(row, "\t"); StrCat(row, name);
        for (i = g->nGames; i > 0 && StrCaselessCompare(g->gameRow[i - 1], row) > 0; i--)
            StrCopy(g->gameRow[i], g->gameRow[i - 1]);
        StrCopy(g->gameRow[i], row);
        g->nGames++;
    }
    VFSFileClose(d);
    for (i = 0; i < g->nGames; i++) g->gameRows[i] = g->gameRow[i];
}

static const char *rowFolder(const char *row)
{
    const char *t = StrChr(row, '\t');
    return t ? t + 1 : row;
}

/* the list's rows: the title only (the row keeps its folder after a tab, for choosing) */
static void chooseRow(Int16 i, RectangleType *b, Char **rows)
{
    const char *r = rows[i], *f = rowFolder(r);
    Int16 n = (Int16)(f - r - 1);
    WinDrawTruncChars(r, n, b->topLeft.x + 2, b->topLeft.y, b->extent.x - 4);
}

/* Which game: the only one, or the player's choice (the last one played chosen first, kept in
   the app's preferences).  false: none (Quit, or the app was left). */
static Boolean chooseGame(Globals *g)
{
    Int16 pick = -2, sel = 0, i;
    UInt16 size = sizeof g->game;
    char last[16];
    MemSet(last, sizeof last, 0);
    if (PrefGetAppPreferences(appCreator, 1, last, &size, true) != noPreferenceFound)
        for (i = 0; i < (Int16)g->nGames; i++)
            if (StrCaselessCompare(rowFolder(g->gameRow[i]), last) == 0) sel = i;
    if (g->nGames == 1) pick = 0;
#ifdef SHIMAI_TEST
    for (i = 0; g->testGame[0] && i < (Int16)g->nGames; i++)
        if (StrCaselessCompare(rowFolder(g->gameRow[i]), g->testGame) == 0) pick = i;
#endif
    if (pick == -2) {
        FormType *frm = FrmInitForm(ChooseForm);
        ListType *lst = (ListType *)FrmGetObjectPtr(frm, FrmGetObjectIndex(frm, ChooseList));
        EventType e;
        Err err;
#ifdef SHIMAI_TEST
        UInt32 t0 = TimGetTicks();
#endif
        LstSetListChoices(lst, g->gameRows, (Int16)g->nGames);
        LstSetDrawFunction(lst, chooseRow);
        LstSetSelection(lst, sel);
        LstMakeItemVisible(lst, sel);
        FrmSetActiveForm(frm);
        FrmDrawForm(frm);
        while (pick == -2) {
            EvtGetEvent(&e, SysTicksPerSecond() / 2);
            sel = LstGetSelection(lst);
            if (sel < 0) sel = 0;
#ifdef SHIMAI_TEST
            if (g->testChoose && TimGetTicks() - t0 > 8 * SysTicksPerSecond()) {
                LstSetSelection(lst, g->testChoose - 1);
                pick = g->testChoose - 1;
                break;
            }
#endif
            if (e.eType == appStopEvent) { pick = -1; break; }
            if (e.eType == keyDownEvent) {
                UInt16 c = e.data.keyDown.chr;
                if (c == CH_UP || c == CH_ROCK_UP) {
                    if (sel > 0) { LstSetSelection(lst, sel - 1); LstMakeItemVisible(lst, sel - 1); }
                    continue;
                }
                if (c == CH_DOWN || c == CH_ROCK_DOWN) {
                    if (sel + 1 < (Int16)g->nGames) { LstSetSelection(lst, sel + 1); LstMakeItemVisible(lst, sel + 1); }
                    continue;
                }
                if (c == CH_CENTRE2 && TimGetTicks() - g->centreTicks <= SysTicksPerSecond() / 2)
                    continue;                           /* (the second half of a centre press: the
                                                           one that left the game, or the one below) */
                if (c == CH_CENTRE) g->centreTicks = TimGetTicks();
                if (c == CH_CENTRE || c == CH_CENTRE2 || c == chrLineFeed || c == chrCarriageReturn) { pick = sel; break; }
            }
            if (e.eType == ctlSelectEvent) {
                pick = e.data.ctlSelect.controlID == ChoosePlay ? sel : -1;
                break;
            }
            if (SysHandleEvent(&e)) continue;
            if (MenuHandleEvent(0, &e, &err)) continue;
            FrmDispatchEvent(&e);
        }
        FrmEraseForm(frm);
        FrmDeleteForm(frm);
    }
    if (pick < 0 || pick >= (Int16)g->nGames) return false;
    StrCopy(g->game, rowFolder(g->gameRow[pick]));
    PrefSetAppPreferences(appCreator, 1, 1, g->game, sizeof g->game, true);
    {
        char s[80];
        StrCopy(s, "---- Shimai Engine: "); StrCat(s, g->game);
        logLine(g, s);
    }
    return true;
}

static void runGame(Globals *g)
{
    UInt32 raw[sizeof(ShArmRun) / 4 + 1], a[8];
    ShArmRun *run = (ShArmRun *)(((UInt32)raw + 3) & ~3UL);
    UInt16 i;
    char s[80];
    MemSet(run, sizeof *run, 0);
    run->arena = swap32((UInt32)g->arena);
    run->arena_size = swap32(g->arenaSize);
    for (i = 0; i < SHARM_STRIPS; i++) run->strip[i] = swap32((UInt32)g->bits[i]);
    run->stride = swap32(g->rowBytes);
    run->host = swap32((UInt32)hostCall);
    run->autoplay_ms = swap32(g->autoplayMs);
    StrCopy(run->game, g->game);
    MemSet(a, sizeof a, 0);
    a[0] = (UInt32)run;
    i = (UInt16)armCall(g, SA_RUN, a);
    StrPrintF(s, "run ended: %d, arena peak %ld of %ld bytes", i, (Int32)a[0], (Int32)a[1]);
    logLine(g, s);
}

static Boolean start(Globals *g)
{
    UInt32 a[8], cpu = 0, freeB = 0, maxB = 0;
    char s[80];
    FtrGet(sysFtrCreator, sysFtrNumProcessorID, &cpu);
    g->simulator = (cpu & sysFtrNumProcessorMask) == sysFtrNumProcessorx86;
    findVolume(g);
    if (!g->haveVolume) { alert("No /SHIMAI folder on a card: put a game's folder in it (as /SHIMAI/3SIS/).", 0); return false; }
    scanGames(g);
    if (!g->nGames) { alert("No game in /SHIMAI/ on the card: put a game's folder in it (as /SHIMAI/3SIS/).", 0); return false; }
    if (!g->simulator) {
        Err err = loadArm(g);
        if (err) { alert(err == memErrNotEnoughSpace ? "Not enough memory to start." : "The program is damaged (its ARM part).", 0); return false; }
    }
    MemSet(a, sizeof a, 0);
    if (armCall(g, SA_INFO, a) != SA_OK || a[0] != SHARM_API) { alert("The program's ARM part is the wrong version.", 0); return false; }
    /* the arena first, while the largest free block is largest */
    MemHeapFreeBytes(0, &freeB, &maxB);
    g->arenaSize = maxB > ARENA_MAX + 65536UL ? ARENA_MAX : maxB - 65536UL;
    if (maxB < ARENA_MIN + 65536UL || !(g->arena = (UInt8 *)MemChunkNew(0, g->arenaSize, chunkFlagsLarge))) {
        StrPrintF(s, "Not enough memory: %ld KB free in one piece, %ld KB needed.", (Int32)(maxB / 1024), (Int32)((ARENA_MIN + 65536UL) / 1024));
        alert(s, 0);
        return false;
    }
    StrPrintF(s, "heap free %ld, largest %ld; arena %ld", (Int32)freeB, (Int32)maxB, (Int32)g->arenaSize);
    logLine(g, s);
    if (!makeStrips(g)) { alert("Not enough memory for the display.", 0); return false; }
    if (!g->simulator) cleanDataCache(g->arena);       /* after loading the ARM code */
#ifdef SHIMAI_TEST
    {
        FileRef f;
        if (VFSFileOpen(g->volRef, "/SHIMAI/autorun.txt", vfsModeRead, &f) == errNone) {
            char t[40];
            UInt32 n = 0;
            UInt16 i;
            MemSet(t, sizeof t, 0);
            VFSFileRead(f, sizeof t - 1, t, &n);
            VFSFileClose(f);
            g->autoplayMs = 3000;
            for (i = 0; i + 6 <= n; i++)
                if (StrNCompare(t + i, "switch", 6) == 0) g->testSwitch = true;
            for (i = 0; i + 5 <= n; i++)
                if (StrNCompare(t + i, "game ", 5) == 0) {
                    UInt16 k = 0;
                    i += 5;
                    while (i < n && t[i] > ' ' && k < sizeof g->testGame - 1) g->testGame[k++] = t[i++];
                }
            for (i = 0; i + 9 <= n; i++)
                if (StrNCompare(t + i, "titlequit", 9) == 0) g->autoplayMs |= 0x80000000UL;
            for (i = 0; i + 7 <= n; i++)
                if (StrNCompare(t + i, "choose ", 7) == 0) g->testChoose = (Int16)(t[i + 7] - '0') + 1;
        }
    }
#endif
    return true;
}

/* The game left from its own title (or menus): the screen as the list wants it (portrait, the
   status bar and input area back), the game's leftovers closed */
static void backToList(Globals *g)
{
    soundStop(g);
    if (g->fileOpen) VFSFileClose(g->file);
    if (g->mfileOpen) VFSFileClose(g->mfile);
    if (g->dirOpen) VFSFileClose(g->dir);
    g->fileOpen = g->mfileOpen = g->dirOpen = false;
    g->formOpen = g->menuOpen = g->barPen = g->needPresent = g->penDown = false;
    g->inFlags = 0;
    g->musicMode = 0;
    EvtFlushKeyQueue();                                 /* (keys pressed as the game ended: not
                                                           for the list; a centre press's second
                                                           half may still come, see chooseGame) */
#ifdef SHIMAI_TEST
    g->testGame[0] = 0;                                 /* (the test's game once; then the list) */
#endif
    StatShow();
    SysSetOrientationTriggerState(sysOrientationTriggerEnabled);
    SysSetOrientation(g->oldOrientation);
    PINSetInputTriggerState(pinInputTriggerEnabled);
    PINSetInputAreaState(pinInputAreaOpen);
    logLine(g, "back to the list of games");
}

static void freeAll(Globals *g)
{
    UInt16 i;
    soundStop(g);                                       /* (before the block's memory goes) */
    if (g->fileOpen) VFSFileClose(g->file);
    if (g->mfileOpen) VFSFileClose(g->mfile);
    if (g->dirOpen) VFSFileClose(g->dir);
    for (i = 0; i < SHARM_STRIPS; i++) {
        if (g->win[i]) WinDeleteWindow(g->win[i], false);
        if (g->v3[i]) BmpDelete((BitmapType *)g->v3[i]);
        if (g->bmp[i]) BmpDelete(g->bmp[i]);
    }
    if (g->arena) MemPtrFree(g->arena);
    if (g->coreChunk) MemPtrFree(g->coreChunk);
}

#ifdef SHIMAI_TEST
/* Test builds only (make EXTRA=-DSHIMAI_TEST): started by the simulator tests.  The card isn't
   mounted at a reset, so the reset only sets an alarm; when it goes off, if the trigger file is
   on a card, the app starts itself (as Interstellar Salvage's tests do).  No globals here. */
#define TEST_TRIGGER "/SHIMAI/autorun.txt"
static Boolean triggered(void)
{
    UInt32 it = vfsIteratorStart;
    UInt16 vol;
    FileRef ref;
    while (it != vfsIteratorStop && VFSVolumeEnumerate(&vol, &it) == errNone)
        if (VFSFileOpen(vol, TEST_TRIGGER, vfsModeRead, &ref) == errNone) {
            VFSFileClose(ref);
            return true;
        }
    return false;
}
#endif

UInt32 PilotMain(UInt16 cmd, void *cmdPBP, UInt16 launchFlags)
{
    Globals *g;
    UInt32 depth = 16;
    const char *why;
    EventType e;
    (void)launchFlags;
#ifdef SHIMAI_TEST
    {
        LocalID id;
        if (cmd == sysAppLaunchCmdSystemReset) {
            if ((id = DmFindDatabase(0, "Shimai")) != 0)
                AlmSetAlarm(0, id, 0, TimGetSeconds() + 8, true);
            return 0;
        }
        if (cmd == sysAppLaunchCmdAlarmTriggered) {
            ((SysAlarmTriggeredParamType *)cmdPBP)->purgeAlarm = false;   /* (then DisplayAlarm) */
            return 0;
        }
        if (cmd == sysAppLaunchCmdDisplayAlarm) {
            if (triggered() && (id = DmFindDatabase(0, "Shimai")) != 0)
                SysUIAppSwitch(0, id, sysAppLaunchCmdNormalLaunch, NULL);
            return 0;
        }
    }
#else
    (void)cmdPBP;
#endif
    if (cmd != sysAppLaunchCmdNormalLaunch) return 0;
    if ((why = missing()) != 0) {
        FrmCustomAlert(ErrorAlert, NEED_DEVICE, why, "");
        return 0;
    }
    g = (Globals *)MemPtrNew(sizeof(Globals));
    if (!g) return 0;
    MemSet(g, sizeof(Globals), 0);
    FtrSet(appCreator, ftrGlobals, (UInt32)g);
    g->oldOrientation = SysGetOrientation();
    WinScreenMode(winScreenModeSet, 0, 0, &depth, 0);
    /* A game, then (with more than one on the card) the list again, until the player quits the
       list or the system closes the app */
    if (start(g)) while (chooseGame(g)) {
        Boolean again;
        FrmGotoForm(MainForm);
        do {                                            /* until the form is open and turned */
            EvtGetEvent(&e, SysTicksPerSecond() / 10);
            if (e.eType == appStopEvent) { g->appStopped = true; break; }
            gameEvent(g, &e);
            if (e.eType == frmOpenEvent && !g->formOpen) formOpen(g);
        } while (!g->formOpen || (e.eType != nilEvent));
        if (g->formOpen && !g->appStopped) {
            if (!screenOk()) { FrmCustomAlert(ErrorAlert, NEED_DEVICE, "The screen didn't turn to 480x320.", ""); g->appStopped = true; }
            else { g->inFlags = 0; runGame(g); }
        }
        FrmCloseAllForms();
        again = !g->appStopped && g->nGames > 1;
        if (!again) break;
        backToList(g);
    }
    freeAll(g);
    StatShow();
    SysSetOrientationTriggerState(sysOrientationTriggerEnabled);
    SysSetOrientation(g->oldOrientation);
    PINSetInputTriggerState(pinInputTriggerEnabled);
    WinScreenMode(winScreenModeSetToDefaults, 0, 0, 0, 0);
    FtrUnregister(appCreator, ftrGlobals);
    MemPtrFree(g);
    return 0;
}

UInt32 __attribute__((section(".vectors"))) __Startup__(void)
{
    SysAppInfoPtr appInfoP;
    void *prevGlobalsP;
    void *globalsP;
    UInt32 ret;
    SysAppStartup(&appInfoP, &prevGlobalsP, &globalsP);
    ret = PilotMain(appInfoP->cmd, appInfoP->cmdPBP, appInfoP->launchFlags);
    SysAppExit(appInfoP, prevGlobalsP, globalsP);
    return ret;
}
