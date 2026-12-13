/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* Chord keys (SCL > CHORD: P_CHRD, P_VOIC): one key, MIDI note or arp input plays a chord. Included by seq.c
 * after kb_map; runs in the audio ISR with the rest of the note input.
 *   CHRD OFF; DIA3 / DIA7: the triad / seventh of the track's scale (ROOT, SCALE) built on the key, every tone
 *        in key (a key outside the scale takes the scale note below it, as QNT SNAP does; CHR builds on the
 *        major scale of ROOT); MAJ MIN DOM7 MAJ7 MIN7 SUS4 POW: that shape on the key, whatever the scale.
 *   VOIC CLOSE (root position); OPEN (the second tone an octave up: 1-5-3); INV1 / INV2 (the lowest tone, then
 *        the next, an octave up); +OCT (the root an octave down added; a seventh drops its fifth). At most
 *        CHORD_MAX notes, notes outside 0..127 left out.
 * The key is mapped first (kb_map: QNT SNAP / WHITE, TRN, the octave), the chord is built on the note it gives.
 * MONO / LEGATO / UNISON parts play the chord's root only; a kit (the DRUM engine, slices: an
 * engine that maps the keys itself) ignores CHRD. Every source keeps the notes it started (kb_chord for a
 * key, mchord for a MIDI note) and its release ends exactly those, so CHRD / VOIC changed while it is held
 * leave nothing hanging. A note several sources hold sounds once and ends with the last of them.
 * FM-1 chord mode (cm_on, FELUCCA_FMINI_ONLY && !BOARD_SMK37; the plan is in GitHub issue #3): the chord comes from
 * the buttons held when the key goes down (chord_make reads fm1_in.buttons through cm_button, minus cm_blocked, the
 * presses a pop-up owns; cm_mods is the panel's copy for the LEDs and the screen; bits CM_*; CM_TABLE gives the tones,
 * a union of the single buttons' where it has none), or with none held the key's in-key triad (cm_scale not CHR,
 * built on cm_root's scale) or its own note (CHR). KEY and SCALE are cm_root / cm_scale, not the track's ROOT / SCALE,
 * and the keys are chromatic while the mode is on (kb_pitch). The mode plays POLY (trk_vmode). It replaces CHRD / VOIC:
 * cm_voicing moves the lowest (+) or highest (-) tone an octave per step, chords only. Up to
 * CHORD_MAX (6) notes; chord_last.mask then keeps the exact intervals (up to 14) with CM_NAME (bit 15) set. */
enum { CH_OFF, CH_DIA3, CH_DIA7, CH_MAJ, CH_MIN, CH_DOM7, CH_MAJ7, CH_MIN7, CH_SUS4, CH_POW };
enum { VC_CLOSE, VC_OPEN, VC_INV1, VC_INV2, VC_BASS };
#define MCHORD_N 24u                     /* MIDI notes held as chords at once (more: their root alone) */

static const int8_t CHORD_SHAPE[CH_POW - CH_MAJ + 1][CHORD_LEGACY_MAX] = {
    {0, 4, 7, -1}, {0, 3, 7, -1}, {0, 4, 7, 10}, {0, 4, 7, 11}, {0, 3, 7, 10}, {0, 5, 7, -1}, {0, 7, 12, -1},
};

#if FELUCCA_FMINI_ONLY && !BOARD_SMK37
enum { CM_MAJ = 1, CM_MIN = 2, CM_7 = 4, CM_MAJ7 = 8, CM_MIN7 = 16, CM_SUS = 32 };
static uint8_t cm_mods;                                  /* the panel's held-button indication */
static uint16_t cm_button[6];                            /* calibrated matrix bits, published before cm_on */
static volatile uint16_t cm_blocked;                     /* presses owned by a pop-up, until released */
enum { CM_PANEL_OFF, CM_PANEL_KEYS, CM_PANEL_POPUP };
static volatile uint8_t cm_panel;
static volatile uint8_t cm_root, cm_scale;              /* the chord settings are separate from stored track parameters */
static volatile uint8_t cm_release_keys;

static uint32_t chord_button_mask(uint32_t down)
{
    uint32_t i, mask = 0;
    for (i = 0; i < 6u; i++)
        if (down & cm_button[i])
            mask |= 1u << i;
    return mask;
}
static volatile int8_t cm_voicing;                       /* -6..+6 */
static volatile uint8_t cm_strum;
static volatile uint8_t cm_strum_down;
static const uint8_t CM_STRUM_MS[] = {0, 5, 10, 15, 20, 30, 40, 60, 80};

static void cm_load_settings(uint8_t root, uint8_t scale, int8_t voicing, uint8_t strum, uint8_t strum_down)
{
    cm_root = root < 12u ? root : 0u;
    cm_scale = scale < sizeof SCALE_MASK / sizeof SCALE_MASK[0] ? scale : 0u;
    cm_voicing = voicing >= -6 && voicing <= 6 ? voicing : 0;
    cm_strum = strum < sizeof CM_STRUM_MS ? strum : 0u;
    cm_strum_down = strum_down == 1u;
}

#define CM_NAME 0x8000u                                  /* chord_last.mask keeps exact intervals in chord mode */
#define CM_IV(i) (1u << (i))
/* Bit i of tones is the interval i. A zero entry takes the union of the single buttons. */
static const struct { uint16_t tones; const char *quality; } CM_TABLE[64] = {
    [CM_MAJ]               = {1 | CM_IV(4) | CM_IV(7), ""},
    [CM_MIN]               = {1 | CM_IV(3) | CM_IV(7), "m"},
    [CM_7]                 = {1 | CM_IV(4) | CM_IV(7) | CM_IV(10), "7"},
    [CM_MAJ7]              = {1 | CM_IV(4) | CM_IV(7) | CM_IV(11), "maj7"},
    [CM_MIN7]              = {1 | CM_IV(3) | CM_IV(7) | CM_IV(10), "m7"},
    [CM_SUS]               = {1 | CM_IV(5) | CM_IV(7), "sus4"},
    [CM_MAJ|CM_MIN]        = {1 | CM_IV(3) | CM_IV(6), "dim"},
    [CM_MAJ|CM_SUS]        = {1 | CM_IV(4) | CM_IV(8), "aug"},
    [CM_MIN|CM_SUS]        = {1 | CM_IV(2) | CM_IV(7), "sus2"},
    [CM_MAJ|CM_7]          = {1 | CM_IV(4) | CM_IV(7) | CM_IV(10) | CM_IV(14), "9"},
    [CM_MAJ|CM_MAJ7]       = {1 | CM_IV(4) | CM_IV(7) | CM_IV(11) | CM_IV(14), "maj9"},
    [CM_MIN|CM_MIN7]       = {1 | CM_IV(3) | CM_IV(7) | CM_IV(10) | CM_IV(14), "m9"},
    [CM_MIN|CM_MAJ7]       = {1 | CM_IV(3) | CM_IV(7) | CM_IV(11), "mM7"},
    [CM_MIN|CM_7]          = {1 | CM_IV(3) | CM_IV(7) | CM_IV(9), "m6"},
    [CM_7|CM_MAJ7]         = {1 | CM_IV(4) | CM_IV(7) | CM_IV(9), "6"},
    [CM_MIN7|CM_MAJ7]      = {1 | CM_IV(4) | CM_IV(7) | CM_IV(14), "add9"},
    [CM_SUS|CM_7]          = {1 | CM_IV(5) | CM_IV(7) | CM_IV(10), "7sus4"},
    [CM_SUS|CM_MAJ7]       = {1 | CM_IV(5) | CM_IV(7) | CM_IV(11), "maj7sus4"},
    [CM_MAJ|CM_MIN|CM_7]   = {1 | CM_IV(3) | CM_IV(6) | CM_IV(10), "m7b5"},
    [CM_MAJ|CM_MIN|CM_MIN7]= {1 | CM_IV(3) | CM_IV(6) | CM_IV(9), "dim7"},
};
#endif

static uint8_t kb_chord[27][CHORD_MAX], kb_chn[27];   /* the notes key k started (kb_chn 0: none) */
typedef struct { uint8_t id, ch, src, n, note[CHORD_MAX]; } mchord_t;   /* id: track + 1, 0 = free */
static mchord_t mchord[MCHORD_N];
/* the last chord played per track (the CHORD page shows it): its root, notes, and the shape's tones above the
 * root before voicing (bit i = i semitones; Felucca wraps at 12, chord mode keeps extensions) */
static struct { uint8_t root, n, note[CHORD_MAX]; uint16_t mask; uint8_t gen; } chord_last[NTRK];

/* 1 = the track's keys are a kit: no chords */
static int chord_kit(const track_t *t)
{
    const engine_t *e = ENGINES[eng_idx(t->eng_req)];
    return e->oneshot || (e->keys && e->keys(t, 0) >= 0);
}

static uint32_t chord_scale_tones(uint32_t mask, int32_t r, uint32_t n, int32_t *root, int32_t *iv)
{
    uint32_t deg[12], c = 0, at = 0, guard = 12, i;
    if (mask == 0xFFFu)
        mask = SCALE_MASK[1];                       /* CHR: no key of its own, the major scale of ROOT */
    while (guard-- && !((mask >> (uint32_t)((*root - r + 120) % 12)) & 1u))
        (*root)--;                                  /* outside the scale: the scale note below */
    for (i = 0; i < 12u; i++)
        if ((mask >> i) & 1u) {
            if (i == (uint32_t)((*root - r + 120) % 12))
                at = c;
            deg[c++] = i;
        }
    for (i = 0; i < n; i++) {   /* every other note of the scale */
        uint32_t k = at + 2u * i;
        iv[i] = (int32_t)deg[k % c] + 12 * (int32_t)(k / c) - (int32_t)deg[at];
    }
    return n;
}

/* the tones of the chord (semitones above *root, ascending, iv[0] = 0) -> their number; DIA may move *root
 * down onto the scale */
static uint32_t chord_tones(const track_t *t, uint32_t mode, int32_t *root, int32_t *iv)
{
    uint32_t n = 0, i;
    if (mode >= CH_MAJ) {
        for (i = 0; i < CHORD_LEGACY_MAX && CHORD_SHAPE[mode - CH_MAJ][i] >= 0; i++)
            iv[n++] = CHORD_SHAPE[mode - CH_MAJ][i];
        return n;
    }
    return chord_scale_tones(scale_mask(t), t->p[P_ROOT], mode == CH_DIA7 ? 4u : 3u, root, iv);
}

#if FELUCCA_FMINI_ONLY && !BOARD_SMK37
static uint32_t chord_cm_tones(uint32_t mods, int32_t *root, int32_t *iv)
{
    uint32_t tones = CM_TABLE[mods].tones, i, n = 0;
    if (!mods) {
        if (cm_scale)
            return chord_scale_tones(SCALE_MASK[cm_scale], cm_root, 3u, root, iv);
        iv[0] = 0;
        return 1;
    }
    if (!tones)
        for (i = 1; i <= CM_SUS; i <<= 1)
            if (mods & i)
                tones |= CM_TABLE[i].tones;
    if (__builtin_popcount(tones) > CHORD_MAX)
        tones &= ~CM_IV(7);                             /* leave room for the extensions */
    while (__builtin_popcount(tones) > CHORD_MAX)
        tones ^= CM_IV(31u - (uint32_t)__builtin_clz(tones));
    for (i = 0; tones >> i; i++)
        if (tones & CM_IV(i))
            iv[n++] = (int32_t)i;
    return n;
}

/* Move an outer note by one octave at each step, even when the shape spans more than an octave. */
static void chord_cm_voice(int32_t *iv, uint32_t n, int32_t voicing)
{
    int32_t octave = voicing < 0 ? -12 : 12;
    uint32_t i, k, steps = (uint32_t)(voicing < 0 ? -voicing : voicing);
    while (steps--) {
        k = 0;
        for (i = 1; i < n; i++)
            if (voicing < 0 ? iv[i] > iv[k] : iv[i] < iv[k])
                k = i;
        iv[k] += octave;
    }
}
#endif

/* the chord on note `root` as track t plays it now -> out (ascending), up to CHORD_MAX notes;
 * *rp its root, *maskp its tones before voicing. The root alone with CHRD OFF, on a kit, or for
 * MONO / LEGATO / UNISON (their chord's root). */
static uint32_t chord_make(const track_t *t, uint32_t root, uint8_t *out, int32_t *rp, uint16_t *maskp)
{
    int32_t iv[CHORD_MAX + 1u], r = (int32_t)root, x;
    uint32_t mode = (uint32_t)t->p[P_CHRD], n, i, j, m = 0;
    uint16_t mask = 0;
#if FELUCCA_FMINI_ONLY && !BOARD_SMK37
    uint32_t cm = cm_on;
#else
    const uint32_t cm = 0;
#endif
    *rp = r;
    *maskp = 0;
    if ((!cm && (!mode || mode > CH_POW)) || chord_kit(t)) {
        out[0] = (uint8_t)root;
        return 1;
    }
#if FELUCCA_FMINI_ONLY && !BOARD_SMK37
    if (cm) {
        uint32_t panel_mode = cm_panel;
        uint32_t mods = panel_mode == CM_PANEL_KEYS ? chord_button_mask(fm1_in.buttons & ~cm_blocked)
                      : panel_mode == CM_PANEL_POPUP ? 0u : cm_mods;
        n = chord_cm_tones(mods & 63u, &r, iv);
        mask = CM_NAME;
        for (i = 0; i < n; i++)
            mask |= (uint16_t)CM_IV(iv[i]);
    } else
#endif
    {
        n = chord_tones(t, mode, &r, iv);
        for (i = 0; i < n; i++)
            mask |= (uint16_t)(1u << (iv[i] % 12));
    }
    *rp = r;
    *maskp = mask;
    if (trk_vmode(t) != V_POLY) {                       /* one voice: the root */
        out[0] = (uint8_t)clamp(r, 0, 127);
        return 1;
    }
#if FELUCCA_FMINI_ONLY && !BOARD_SMK37
    if (cm) {
        if (n > 1u)                                     /* a single note stays where the key is (OCT-/OCT+ move it) */
            chord_cm_voice(iv, n, clamp(cm_voicing, -6, 6));
    } else
#endif
    switch (t->p[P_VOIC]) {
    case VC_OPEN:                                       /* 1-5-3(-7): the second tone an octave up */
        if (n >= 3u)
            iv[1] += 12;
        break;
    case VC_INV2:
    case VC_INV1:
        for (j = 0; j < (t->p[P_VOIC] == VC_INV2 ? 2u : 1u); j++) {   /* the lowest tone an octave up */
            x = iv[0] + 12;
            for (i = 1; i < n; i++)
                iv[i - 1u] = iv[i];
            iv[n - 1u] = x;
        }
        break;
    case VC_BASS:                                       /* the root an octave down; a seventh drops its fifth */
        if (n == CHORD_LEGACY_MAX) {
            iv[2] = iv[3];
            n--;
        }
        for (i = n; i > 0; i--)
            iv[i] = iv[i - 1u];
        iv[0] = -12;
        n++;
        break;
    default:
        break;
    }
    for (i = 1; i < n; i++)                             /* ascending */
        for (j = i; j > 0 && iv[j - 1u] > iv[j]; j--) {
            x = iv[j];
            iv[j] = iv[j - 1u];
            iv[j - 1u] = x;
        }
    for (i = 0; i < n && m < CHORD_MAX; i++) {          /* inside 0..127, each note once */
        x = r + iv[i];
        if (x < 0 || x > 127 || (m && out[m - 1u] == (uint8_t)x))
            continue;
        out[m++] = (uint8_t)x;
    }
    if (!m && !cm) {
        out[0] = (uint8_t)clamp(r, 0, 127);
        return 1;
    }
    return m;
}

/* chord_make for a note played now: a chord is kept in chord_last (the CHORD page shows it) */
static uint32_t chord_build(track_t *t, uint32_t root, uint8_t *out)
{
    int32_t r;
    uint16_t mask;
    uint32_t m = chord_make(t, root, out, &r, &mask), i, k = trk_index(t);
    if (m > 1u
#if FELUCCA_FMINI_ONLY && !BOARD_SMK37
        || (m && (mask & CM_NAME))
#endif
       ) {
        chord_last[k].root = (uint8_t)clamp(r, 0, 127);
        chord_last[k].mask = mask;
        chord_last[k].n = (uint8_t)m;
        for (i = 0; i < CHORD_MAX; i++)
            chord_last[k].note[i] = i < m ? out[i] : 0u;
        chord_last[k].gen++;
    }
    return m;
}

/* a chord's name from its root and tones (bit i: i semitones above the root): "C", "Cm7", "F#m7b5", "Gsus4",
 * "A5" -> b (12 bytes) */
static void chord_name(char *b, uint32_t root, uint32_t mask)
{
    uint32_t mi = (mask >> 3) & 1u, ma = (mask >> 4) & 1u, b5 = (mask >> 6) & 1u, p5 = (mask >> 7) & 1u;
    uint32_t s5 = (mask >> 8) & 1u, d7 = (mask >> 9) & 1u, m7 = (mask >> 10) & 1u, M7 = (mask >> 11) & 1u;
    const char *q, *x = "";
    str_cpy(b, N_NOTE[root % 12u], 12);
#if FELUCCA_FMINI_ONLY && !BOARD_SMK37
    if (mask & CM_NAME) {
        uint32_t i, tones = mask & ~CM_NAME;
        if (tones == 1u)
            return;                                     /* a single note in CHR */
        q = "JAZZ";
        for (i = 1; i < sizeof CM_TABLE / sizeof CM_TABLE[0]; i++)
            if (CM_TABLE[i].tones == tones) {
                q = CM_TABLE[i].quality;
                break;
            }
        str_cpy(b + str_len(b), q, 12 - str_len(b));
        return;
    }
#endif
    if (mi && !ma && b5 && !p5)
        q = d7 ? "dim7" : m7 ? "m7b5" : "dim";
    else if (ma && !mi && s5 && !p5)
        q = m7 ? "+7" : M7 ? "+M7" : "aug";
    else if (ma && !mi)
        q = m7 ? "7" : M7 ? "maj7" : d7 ? "6" : "";
    else if (mi)
        q = m7 ? "m7" : M7 ? "mM7" : d7 ? "m6" : "m";
    else if ((mask >> 5) & 1u) {                        /* no third: suspended */
        q = m7 ? "7" : "";
        x = "sus4";
    } else if ((mask >> 2) & 1u) {
        q = m7 ? "7" : "";
        x = "sus2";
    } else
        q = "5";
    str_cpy(b + str_len(b), q, 12 - str_len(b));
    str_cpy(b + str_len(b), x, 12 - str_len(b));
}

/* the MIDI note (ch, src) of track id - 1 that plays a chord, 0 = none */
static mchord_t *mchord_of(uint32_t ch, uint32_t src, uint32_t id)
{
    uint32_t i;
    for (i = 0; i < MCHORD_N; i++)
        if (mchord[i].id == id && mchord[i].ch == ch && mchord[i].src == src)
            return &mchord[i];
    return 0;
}

/* a MIDI-held chord of track id - 1 sounds note */
static int mchord_held(uint32_t id, uint32_t note)
{
    uint32_t i, j;
    for (i = 0; i < MCHORD_N; i++)
        if (mchord[i].id == id)
            for (j = 0; j < mchord[i].n; j++)
                if (mchord[i].note[j] == note)
                    return 1;
    return 0;
}

static void mchord_forget(uint32_t track)               /* panic: the track's MIDI chords are gone */
{
    uint32_t i;
    for (i = 0; i < MCHORD_N; i++)
        if (mchord[i].id == track + 1u)
            mchord[i].id = 0;
}
