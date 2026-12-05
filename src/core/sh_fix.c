/* SPDX-License-Identifier: GPL-2.0-or-later
 * Copyright (c) 2026 cyberpunkgothic.  Part of Shimai Engine; see LICENSE. */
/* Shimai Engine: typing slips in the games' text put right (sh_fix.h, doc/quirks.md Q27). */
#include "sh_fix.h"

/* ---- patches made as a script loads: the same length, so nothing in it moves --------- */

typedef struct {
    const char *script;      /* the script's name, any case */
    const char *from, *to;   /* the same length; from must occur exactly once */
    sh_u32 n;                /* their length (they may hold a 00) */
} patch;

/* FROM and TO must be the same length: the compiler counts it (they may hold a 00) */
#define PATCH(script, from, to) \
    { script, from, to, sizeof from - 1 + 0 * sizeof(char[sizeof from == sizeof to ? 1 : -1]) }

static const patch patches[] = {
    /* The Three Sisters' Story 1.0 breaks a line a word early, leaving "ask?'" on a line of
     * its own; 1.1 joins it.  A space takes the break's place at the end (53 columns). */
    PATCH("SK_529.OVL", "Why do you \nask?'\x01", "Why do you ask?' \x01"),
    /* 1.0: "Emi" twice, either side of a line break; 1.1 drops the first.  Spaces at the
     * line's end take its place. */
    PATCH("SK_735.OVL", "find me. Emi\nEmi must", "find me.    \nEmi must"),
    /* 1.0: the menu's THEIGHS (1.1: THIGHS); a menu word ends at its 00 */
    PATCH("SK_407.OVL", "\x04THEIGHS\x00W", "\x04THIGHS\x00\x00W"),
};

static int up(int c) { return c >= 'a' && c <= 'z' ? c - 32 : c; }

static int same_name(const char *a, const char *b)
{
    while (*a && *b && up(*a) == up(*b)) { a++; b++; }
    return !*a && !*b;
}

static int at(const sh_u8 *d, const char *s, sh_u32 n)
{
    sh_u32 i;
    for (i = 0; i < n; i++) if (d[i] != (sh_u8)s[i]) return 0;
    return 1;
}

int sh_script_fix(const char *name, sh_u8 *d, sh_u32 len)
{
    sh_u32 k, i, n, where = 0, found;
    int made = 0;
    for (k = 0; k < sizeof patches / sizeof patches[0]; k++) {
        const patch *f = &patches[k];
        if (!same_name(f->script, name)) continue;
        n = f->n;
        if (n > len) continue;
        found = 0;
        for (i = 0; i + n <= len; i++)
            if (at(d + i, f->from, n)) { found++; where = i; }
        if (found != 1) continue;                        /* not this release, or not sure */
        for (i = 0; i < n; i++) d[where + i] = (sh_u8)f->to[i];
        made++;
    }
    return made;
}

/* ---- words put right as the text is read: any length ----------------------------------
 * Each is matched in a run of text between two commands (the VM's chunk, before the names
 * go in), as a whole word (a letter at either end of FROM must not touch another letter),
 * or, with WHOLE, as the whole run.  Every line they touch was checked to stay within the
 * box's 64 columns with the hero's name in it (the one line already past them, SK_517's,
 * is padded so that it breaks between words). */

typedef struct {
    const char *script, *from, *to;
    int whole;
} word;

static const word words[] = {
    /* The Three Sisters' Story, both releases */
    { "SK_737.OVL", "audiable", "audible", 0 },
    { "SK_212.OVL", "choosed", "chose", 0 },
    { "SK_211.OVL", "choosen", "chosen", 0 },
    { "SK_927.OVL", "comitting", "committing", 0 },
    { "SK_932.OVL", "embarassing", "embarrassing", 0 },
    { "SK_407.OVL", "entranace", "entrance", 0 },
    { "SK_614.OVL", "fludily", "fluidly", 0 },
    { "SK_223.OVL", "homehow", "somehow", 0 },
    { "SK_517.OVL", "ofperforming", "of    performing", 0 },
    { "SK_716.OVL", "plastc", "plastic", 0 },
    { "SK_223.OVL", "reposses", "repossess", 0 },
    { "SK_603.OVL", "rhythematic", "rhythmic", 0 },
    { "SK_119.OVL", "rhythemic", "rhythmic", 0 },
    { "SK_119.OVL", "There are no  in the", "There are no boys in the", 0 },
    { "SK_119.OVL", "They gymnastics team", "The gymnastics team", 0 },
    { "SK_918.OVL", "Chie-chan sily folds", "Chie-chan's silky folds", 0 },
    { "SK_540.OVL", "surrunder", "surrender", 0 },
    { "SK_612.OVL", "thiing", "thing", 0 },
    { "SK_719.OVL", "wihout", "without", 0 },
    { "SK_209.OVL", "yuo", "you", 0 },
    { "SK_719.OVL", "a ecurity", "a security", 0 },
    { "SK_510.OVL", "at  least", "at least", 0 },
    { "SK_710.OVL", "your hand off my theigh?", "taking your hand off my thigh?", 1 },
    { "SK_710.OVL", "your hand off my thigh?", "taking your hand off my thigh?", 1 },
    /* The Three Sisters' Story 1.0 only: slips the CD release (1.1) put right (not its changes of wording) */
    { "SK_322.OVL", "Masterbating", "Masturbating", 0 },
    { "SK_911.OVL", "masterbating", "masturbating", 0 },
    { "SK_912.OVL", "masterbation", "masturbation", 0 },
    { "SK_519.OVL", "fasion", "fashion", 0 },
    { "SK_523.OVL", "theighs", "thighs", 0 },
    { "SK_735.OVL", "stil", "still", 0 },
    { "SK_735.OVL", "eve now", "even now", 0 },
    { "SK_737.OVL", "over last Thursday", "love last Thursday", 0 },
    { "SK_532.OVL", "bad.", "not bad.", 1 },
    { "SK_109.OVL", "graduated come here", "graduated, so I don't come here", 0 },
    /* The Three Sisters' Story 1.1 only: its own slip in putting right 1.0's "eve now" */
    { "SK_735.OVL", "eveN now", "even now", 0 },
    /* Season of the Sakura */
    { "CS209_1.OVL", "aginst", "against", 0 },
    { "CS104.OVL", "alchohol", "alcohol", 0 },
    { "CS104.OVL", "alredy", "already", 0 },
    { "CS210.OVL", "alrigt", "alright", 0 },
    { "CS503_A.OVL", "armfull", "armful", 0 },
    { "CSA06.OVL", "asphault", "asphalt", 0 },
    { "CSE_D_3.OVL", "assulted", "assaulted", 0 },
    { "CS507_G.OVL", "baracuda", "barracuda", 0 },
    { "CSB05_F.OVL", "beautful", "beautiful", 0 },
    { "CS209_2.OVL", "boundry", "boundary", 0 },
    { "CS802.OVL", "boys's", "boys'", 0 },
    { "CS103.OVL", "cermony", "ceremony", 0 },
    { "CS201.OVL", "commrade", "comrade", 0 },
    { "CS205.OVL", "converation", "conversation", 0 },
    { "CS402.OVL", "dissapated", "dissipated", 0 },
    { "CSA03.OVL", "drunkeness", "drunkenness", 0 },
    { "CS209_2.OVL", "effortly", "effortlessly", 0 },
    { "CSE_C_3.OVL", "errect", "erect", 0 },
    { "CSE_A_4.OVL", "gentely", "gently", 0 },
    { "CS412.OVL", "immitation", "imitation", 0 },
    { "CS412.OVL", "immitations", "imitations", 0 },
    { "CS102.OVL", "impresive", "impressive", 0 },
    { "CS201.OVL", "infdel", "infidel", 0 },
    { "CS507_H.OVL", "mackeral", "mackerel", 0 },
    { "CS810_1.OVL", "mens's", "men's", 0 },
    { "CSA10.OVL", "nowone", "no one", 0 },
    { "CS824.OVL", "particpate", "participate", 0 },
    { "CS803_1.OVL", "partipate", "participate", 0 },
    { "CS504_B.OVL", "peole", "people", 0 },
    { "CS201.OVL", "persistant", "persistent", 0 },
    { "CS104.OVL", "pricipal", "principal", 0 },
    { "CSA11.OVL", "raquet", "racquet", 0 },
    { "CS303.OVL", "realy", "really", 0 },
    { "CS207.OVL", "reqirement", "requirement", 0 },
    { "CSA01.OVL", "sacrafice", "sacrifice", 0 },
    { "CS104.OVL", "shool", "school", 0 },
    { "CS804.OVL", "sometims", "sometimes", 0 },
    { "CSA08.OVL", "snuk", "snuck", 0 },
    { "CS615_G.OVL", "spirtuality", "spirituality", 0 },
    { "CS803_4.OVL", "splended", "splendid", 0 },
    { "CS205.OVL", "succcombed", "succumbed", 0 },
    { "CSA10.OVL", "swolen", "swollen", 0 },
    { "CSA08.OVL", "synchonize", "synchronize", 0 },
    { "CSA10.OVL", "tequilla", "tequila", 0 },
    { "CS813.OVL", "teriffic", "terrific", 0 },
    { "CS205.OVL", "tounament", "tournament", 0 },
    { "CSE_E_4.OVL", "triathalon", "triathlon", 0 },
    { "CS302.OVL", "uncerimoniously", "unceremoniously", 0 },
    { "CS104.OVL", "violaton", "violation", 0 },
    { "CSE_A_3.OVL", "virgintity", "virginity", 0 },
    { "CSE_E_7.OVL", "theighs", "thighs", 0 },
    /* Runaway City */
    { "MT_0811.OVL", "beacuse", "because", 0 },
    { "MT_1002.OVL", "catagory", "category", 0 },
    { "MT_0411.OVL", "diappointed", "disappointed", 0 },
    { "MT_0601.OVL", "excercises", "exercises", 0 },
    { "MT_1003.OVL", "foward", "forward", 0 },
    { "MT_0213.OVL", "machins", "machines", 0 },
    { "MT_0703.OVL", "perogative", "prerogative", 0 },
    { "MT_0317.OVL", "pretzle", "pretzel", 0 },
    { "MT_0203.OVL", "religeous", "religious", 0 },
    { "MT_0312.OVL", "resposibility", "responsibility", 0 },
    { "MT_0314.OVL", "saftey", "safety", 0 },
    { "MT_0301.OVL", "satisifed", "satisfied", 0 },
    { "MT_0818.OVL", "sensative", "sensitive", 0 },
    { "MT_0821.OVL", "sombody", "somebody", 0 },
    { "MT_0113.OVL", "tightl", "tightly", 0 },
    { "MT_1002.OVL", "untill", "until", 0 },
    { "MT_1115.OVL", "vigoriously", "vigorously", 0 },
    { "MT_1104.OVL", "villians", "villains", 0 },
    { "MT_0410.OVL", "womans", "women", 0 },
    { "MT_0116.OVL", "womens'", "women's", 0 },
    { "MT_0317.OVL", "womens'", "women's", 0 },
    { "MT_0417.OVL", "womens'", "women's", 0 },
    { "MT_0101.OVL", "youre", "your", 0 },
};

static sh_u32 slen(const char *s) { sh_u32 n = 0; while (s[n]) n++; return n; }

static int letter(sh_u8 c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'); }

int sh_text_fix(const char *name, const sh_u8 *src, sh_u32 len, sh_u8 *out)
{
    sh_u32 k, i, j, n = len, fl, tl;
    int made = 0;
    for (k = 0; k < sizeof words / sizeof words[0]; k++) {
        const word *w = &words[k];
        if (!same_name(w->script, name)) continue;
        if (!made) { for (i = 0; i < len; i++) out[i] = src[i]; }
        fl = slen(w->from); tl = slen(w->to);
        if (w->whole) {
            if (n != fl || !at(out, w->from, fl) || tl > SH_FIX_MAX) continue;
            for (i = 0; i < tl; i++) out[i] = (sh_u8)w->to[i];
            n = tl; made = 1;
            continue;
        }
        for (i = 0; i + fl <= n; i++) {
            if (!at(out + i, w->from, fl)) continue;
            if (letter((sh_u8)w->from[0]) && i > 0 && letter(out[i - 1])) continue;
            if (letter((sh_u8)w->from[fl - 1]) && i + fl < n && letter(out[i + fl])) continue;
            if (n - fl + tl > SH_FIX_MAX) break;
            if (tl > fl) for (j = n; j-- > i + fl; ) out[j + tl - fl] = out[j];
            else if (tl < fl) for (j = i + fl; j < n; j++) out[j - (fl - tl)] = out[j];
            for (j = 0; j < tl; j++) out[i + j] = (sh_u8)w->to[j];
            n = n - fl + tl;
            i += tl - 1;
            made = 1;
        }
    }
    return made ? (int)n : -1;
}
