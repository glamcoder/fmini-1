/* SPDX-License-Identifier: GPL-3.0-only */
#define FELUCCA_FMINI_ONLY 1
#define UI_TEST_NO_MAIN 1
#include "ui_test.c"

#define C4_KEY 7u
#define C4 60u
static const uint8_t MNOTES[] = {60, 64, 67, 70};       /* the CM_7 chord a MIDI C4 plays in the tests below */

static void fa_seq_note(track_t *t, uint32_t note) { (void)t; (void)note; }

static const struct { const char *quality; uint8_t n, iv[6]; } SHAPE[64] = {
    [1]  = {"",          3, {0, 4, 7}},
    [2]  = {"m",         3, {0, 3, 7}},
    [3]  = {"dim",       3, {0, 3, 6}},
    [4]  = {"7",         4, {0, 4, 7, 10}},
    [5]  = {"9",         5, {0, 4, 7, 10, 14}},
    [6]  = {"m6",        4, {0, 3, 7, 9}},
    [7]  = {"m7b5",      4, {0, 3, 6, 10}},
    [8]  = {"maj7",      4, {0, 4, 7, 11}},
    [9]  = {"maj9",      5, {0, 4, 7, 11, 14}},
    [10] = {"mM7",       4, {0, 3, 7, 11}},
    [12] = {"6",         4, {0, 4, 7, 9}},
    [16] = {"m7",        4, {0, 3, 7, 10}},
    [18] = {"m9",        5, {0, 3, 7, 10, 14}},
    [19] = {"dim7",      4, {0, 3, 6, 9}},
    [24] = {"add9",      4, {0, 4, 7, 14}},
    [32] = {"sus4",      3, {0, 5, 7}},
    [33] = {"aug",       3, {0, 4, 8}},
    [34] = {"sus2",      3, {0, 2, 7}},
    [36] = {"7sus4",     4, {0, 5, 7, 10}},
    [40] = {"maj7sus4",  4, {0, 5, 7, 11}},
};

static int table_chords(track_t *t)
{
    static const char *const ROOTS[] = {"C", "F#", "B"};
    static const uint32_t NOTES[] = {60, 66, 71};
    int ok = 1;
    cm_scale = 1;                                  /* explicit chords are chromatic even in key mode */
    for (uint32_t m = 1; m < 64; m++) {
        uint8_t iv[6];
        uint32_t n = SHAPE[m].n;
        const char *quality = SHAPE[m].quality;
        if (n) {
            memcpy(iv, SHAPE[m].iv, n);
        } else {
            uint8_t have[15] = {0};
            uint32_t count = 0;
            for (uint32_t bit = 1; bit < 64; bit *= 2)
                if (m & bit)
                    for (uint32_t i = 0; i < SHAPE[bit].n; i++)
                        have[SHAPE[bit].iv[i]] = 1;
            for (uint32_t i = 0; i < sizeof have; i++)
                count += have[i];
            if (count > 6)
                have[7] = 0;
            for (uint32_t i = 0; i < sizeof have && n < 6; i++)
                if (have[i])
                    iv[n++] = (uint8_t)i;
            quality = "JAZZ";
            for (uint32_t i = 1; i < 64; i++)
                if (n == SHAPE[i].n && !memcmp(iv, SHAPE[i].iv, n)) {
                    quality = SHAPE[i].quality;
                    break;
                }
        }
        cm_mods = (uint8_t)m;
        for (uint32_t i = 0; i < 3; i++) {
            uint8_t out[CHORD_MAX], want[CHORD_MAX];
            uint16_t mask;
            int32_t root;
            char name[12], expected[12];
            uint32_t got = chord_make(t, NOTES[i], out, &root, &mask);
            chord_name(name, (uint32_t)root, mask);
            snprintf(expected, sizeof expected, "%s%s", ROOTS[i], quality);
            for (uint32_t j = 0; j < n; j++)
                want[j] = (uint8_t)(NOTES[i] + iv[j]);
            if (root != (int32_t)NOTES[i] || got != n || memcmp(out, want, n) || strcmp(name, expected)) {
                printf("  mask %u on %s: got %u notes and %s, expected %u and %s\n",
                       m, ROOTS[i], got, name, n, expected);
                ok = 0;
            }
        }
    }
    return check("all 63 held masks on C, F# and B: notes and names", ok);
}

static int key_mode(track_t *t)
{
    static const uint8_t ROOT[] = {0, 9, 2};        /* C MAJ, A MIN, D DOR */
    static const uint8_t WHITE[] = {0, 2, 4, 5, 7, 9, 11};
    uint8_t out[CHORD_MAX];
    uint16_t mask;
    int32_t root;
    int ok = 1, bad;
    cm_mods = 0;
    for (uint32_t s = 0; s < sizeof ROOT; s++) {
        cm_root = ROOT[s];
        cm_scale = (uint8_t)(s + 1);
        for (uint32_t k = 0; k < 27; k++) {
            uint32_t note = kb_map(t, k), oct = note / 12 * 12, i = 6;
            uint32_t n = chord_make(t, note, out, &root, &mask);
            while (WHITE[i] > note % 12)
                i--;
            ok &= root == (int32_t)(oct + WHITE[i]) && n == 3;
            for (uint32_t j = 0; n == 3 && j < 3; j++) {
                uint32_t d = i + 2 * j;
                ok &= out[j] == oct + WHITE[d % 7] + 12 * (d / 7);
            }
        }
    }
    bad = check("C MAJ, A MIN and D DOR: every key, chromatic keys snap down", ok);
    cm_scale = 0;
    ok = 1;
    for (uint32_t note = 0; note < 128; note++)
        ok &= chord_make(t, note, out, &root, &mask) == 1 && out[0] == note && root == (int32_t)note;
    key_down(C4_KEY);
    char name[12];
    chord_name(name, chord_last[0].root, chord_last[0].mask);
    ok &= chord_last[0].n == 1 && chord_last[0].note[0] == C4 && !strcmp(name, "C");
    key_up(C4_KEY);
    return bad + check("CHR: one note and a root name for the last local key", ok);
}

static int voicings(track_t *t)
{
    static const uint8_t MODS[] = {1, 63, 5};       /* triad, six tones, and a ninth spanning more than an octave */
    int ok = 1;
    for (uint32_t s = 0; s < sizeof MODS; s++) {
        uint8_t close[CHORD_MAX], out[CHORD_MAX];
        int32_t root;
        uint16_t mask;
        cm_mods = MODS[s];
        cm_voicing = 0;
        uint32_t n = chord_make(t, C4, close, &root, &mask);
        for (int32_t sign = -1; sign <= 1; sign += 2) {
            uint8_t expected[CHORD_MAX];
            memcpy(expected, close, n);
            for (int32_t step = 1; step <= 6; step++) {
                uint32_t edge = sign < 0 ? n - 1 : 0;
                uint8_t moved = (uint8_t)(expected[edge] + sign * 12);
                uint32_t i = edge;
                if (sign < 0)
                    for (; i > 0 && expected[i - 1] > moved; i--)
                        expected[i] = expected[i - 1];
                else
                    for (; i + 1 < n && expected[i + 1] < moved; i++)
                        expected[i] = expected[i + 1];
                expected[i] = moved;
                cm_voicing = (int8_t)(sign * step);
                ok &= chord_make(t, C4, out, &root, &mask) == n && !memcmp(out, expected, n);
            }
        }
    }
    cm_voicing = 0;
    return check("voicings -6..+6 on a triad, six-note chord and ninth", ok);
}

static int limits(track_t *t)
{
    uint8_t out[CHORD_MAX];
    uint16_t mask;
    int32_t root;
    int bad, ok_single = 1;
    cm_mods = 1;
    cm_voicing = -1;
    bad = check("out-of-range tones are omitted at both MIDI limits",
                chord_make(t, 0, out, &root, &mask) == 2 && out[0] == 0 && out[1] == 4 &&
                chord_make(t, 125, out, &root, &mask) == 2 && out[0] == 120 && out[1] == 125);
    cm_voicing = 1;
    bad += check("a voicing with no notes in range plays nothing", !chord_make(t, 127, out, &root, &mask));
    cm_voicing = 0;
    cm_scale = 0;
    cm_mods = 0;                                    /* CHR and no button: one note, and VOICING leaves it alone */
    for (int32_t v = -6; v <= 6; v++) {
        cm_voicing = (int8_t)v;
        ok_single &= chord_make(t, C4, out, &root, &mask) == 1 && out[0] == C4;
    }
    bad += check("a single note ignores VOICING", ok_single);
    cm_mods = 1;
    cm_voicing = 0;
    t->p[P_VOICE] = V_MONO;
    bad += check("chord mode plays a chord over a MONO preset", chord_make(t, C4, out, &root, &mask) == 3 && out[0] == C4);
    t->p[P_VOICE] = V_POLY;
    t->eng_req = ENGI_DRUM;
    bad += check("kits still play the key alone", chord_make(t, C4, out, &root, &mask) == 1 && out[0] == C4);
    t->eng_req = ENGI_FMINI;
    return bad;
}

static int lifecycle(track_t *t)
{
    static const uint8_t NOTES[] = {60, 63, 64, 65, 70, 71};
    int ok, bad;
    cm_mods = 63;
    mo_w = mo_r = 0;
    key_down(C4_KEY);
    ok = gates() == 6 && mo_w == 6 && kb_chn[C4_KEY] == 6 && !memcmp(kb_chord[C4_KEY], NOTES, 6);
    cm_mods = 4;
    cm_voicing = 2;
    key_up(C4_KEY);
    ok &= !gates() && !kb_chn[C4_KEY] && mo_w == 12;
    for (uint32_t i = 0; i < 6; i++)
        ok &= (midi_out_q[i] >> 8 & 0xF0u) == 0x90 && (midi_out_q[i] >> 16 & 127u) == NOTES[i] &&
              (midi_out_q[i + 6] >> 8 & 0xF0u) == 0x80 && (midi_out_q[i + 6] >> 16 & 127u) == NOTES[i];
    bad = check("button and voicing changes leave held notes and MIDI OUT releases intact", ok);
    t->p[P_CHRD] = CH_MIN;
    cm_voicing = 0;
    mo_w = mo_r = 0;
    midi_note_event(0, C4, 100);
    ok = gates() == 4 && mo_w == 3 && chord_last[0].n == 4 && chord_last[0].root == C4;
    for (uint32_t i = 0; i < 3; i++)
        ok &= (midi_out_q[i] >> 8 & 0xF0u) == 0x90 && (midi_out_q[i] >> 16 & 127u) == MNOTES[i + 1u] &&
              (midi_out_q[i] >> 24) == 100u;
    midi_note_event(0, C4, 0);
    ok &= !gates() && mo_w == 6;
    for (uint32_t i = 0; i < 3; i++)
        ok &= (midi_out_q[i + 3] >> 8 & 0xF0u) == 0x80 && (midi_out_q[i + 3] >> 16 & 127u) == MNOTES[i + 1u];
    bad += check("MIDI IN plays the chord mode chord; its other tones reach MIDI OUT, the played note does not echo", ok);
    {   /* the echoed E4 of the C4 chord becomes the next chord's input note, and outlives the C4 chord:
         * its note-off still goes, with the last owner's release */
        static const uint8_t ECHO[] = {64, 67, 70, 68, 71, 74, 67, 70, 64, 68, 71, 74};
        mo_w = mo_r = 0;
        midi_note_event(0, C4, 100);              /* C7: echoes 64 67 70 */
        midi_note_event(0, 64u, 100);             /* the E4 chord: 64 is held, it echoes 68 71 74 alone */
        midi_note_event(0, C4, 0);                /* 64 stays (the E4 chord owns it): 67 70 go */
        midi_note_event(0, 64u, 0);               /* 64 68 71 74 go, 64 among them */
        ok = !gates() && mo_w == 12u;
        for (uint32_t i = 0; i < sizeof ECHO; i++)
            ok &= (midi_out_q[i] >> 8 & 0xF0u) == (i < 6u ? 0x90u : 0x80u) &&
                  (midi_out_q[i] >> 16 & 127u) == ECHO[i];
        bad += check("an echoed tone another MIDI chord's note plays is released when its last owner goes", ok);
    }
    {   /* the overflow recovery (a BLE link lost, a broken stream) clears mchord before the panic: the
         * echoed tones still get their offs */
        mo_w = mo_r = 0;
        midi_note_event(0, C4, 100);              /* echoes 64 67 70 (mo 0..2) */
        midi_in_overflow = 1;
        events_block(CTL);
        ok = !gates() && mo_w == 6u && !kb_chn[C4_KEY];
        for (uint32_t i = 0; i < 3; i++) {
            ok &= (midi_out_q[i] >> 8 & 0xF0u) == 0x90 && (midi_out_q[i] >> 16 & 127u) == MNOTES[i + 1u];
            ok &= (midi_out_q[i + 3] >> 8 & 0xF0u) == 0x80 && (midi_out_q[i + 3] >> 16 & 127u) == MNOTES[i + 1u];
        }
        midi_note_event(0, C4, 0);                /* nothing left to release, nothing echoed again */
        bad += check("the overflow recovery releases the echoed chord tones on MIDI OUT", ok && mo_w == 6u && !gates());
    }
    {   /* a panic owing more note-offs than the MIDI OUT ring holds: they go a few blocks at a time, none lost */
        uint8_t on[128] = {0}, off[128] = {0};
        uint32_t n_on = 0, n_off = 0, b;
        mo_w = mo_r = 0;
        for (uint32_t r = 0; r < 24u; r++) {
            midi_note_event(0, 20u + r * 4u, 100);
            for (; mo_r < mo_w; mo_r++) {                 /* the output drains between presses */
                uint32_t nt = midi_out_q[mo_r % 64u] >> 16 & 127u;
                if (!on[nt])
                    n_on++;
                on[nt] = 1;
            }
        }
        midi_in_overflow = 1;
        for (b = 0; b < 40u && n_off < n_on; b++) {
            events_block(CTL);
            for (; mo_r < mo_w; mo_r++) {
                uint32_t nt = midi_out_q[mo_r % 64u] >> 16 & 127u;
                ok = (midi_out_q[mo_r % 64u] >> 8 & 0xF0u) == 0x80 && on[nt] && !off[nt];
                n_off += ok;
                off[nt] = 1;
            }
        }
        bad += check("a panic with more echoed tones than the output ring holds still releases every one", n_on > 64u && n_off == n_on && b > 1u && !gates());
    }
    {   /* a panel key sharing the echoed tones: no second note-on, and its release leaves their note-offs to the MIDI chord */
        static const uint8_t SH[] = {64, 67, 70, 60, 60, 64, 67, 70};
        mo_w = mo_r = 0;
        midi_note_event(0, C4, 100);              /* echoes 64 67 70 */
        key_down(C4_KEY);                         /* the same chord: only 60 is new to MIDI OUT */
        key_up(C4_KEY);                           /* 60 off; 64 67 70 stay with the MIDI chord */
        ok = gates() == 4 && mo_w == 5u;
        midi_note_event(0, C4, 0);                /* 64 67 70 off */
        ok &= !gates() && mo_w == 8u;
        for (uint32_t i = 0; i < sizeof SH; i++)
            ok &= (midi_out_q[i] >> 16 & 127u) == SH[i] && (midi_out_q[i] >> 8 & 0xF0u) == (i < 4u ? 0x90u : 0x80u);
        ok &= (midi_out_q[4] >> 8 & 0xF0u) == 0x80;
        bad += check("a panel key and a MIDI chord sharing echoed tones: one note-on and one note-off each", ok);
    }
    t->p[P_CHRD] = CH_OFF;
    cm_voicing = 0;
    return bad;
}

static int arp_chords(track_t *t)
{
    int bad, ok;
    cm_mods = 63;
    t->p[P_AMODE] = AM_CHORD;
    t->p[P_APROB] = 127;
    key_down(C4_KEY);
    arp_fire(t, 128);
    ok = t->nheld == 6 && gates() == 6 && t->arp_note == C4 && t->arp_ch[4] == 71;
    cm_on = 0;                                    /* the sounding ARP step still owns its six notes */
    key_up(C4_KEY);
    arp_off(t);
    for (uint32_t i = 0; i < CHORD_MAX - 1; i++)
        ok &= t->arp_ch[i] == 0;
    bad = check("ARP CHORD plays six notes and releases them across mode exit", ok && !gates() && !t->nheld);
    const uint32_t notes[] = {0, 3, 4, 5, 10, 11};
    cm_on = 1;
    arp_chord(t, notes, 6);
    ok = gates() == 6 && t->arp_note && t->arp_ch[4] == 11;
    arp_off(t);
    bad += check("ARP CHORD tracks and releases MIDI note zero", ok && !gates());

    t->p[P_AHOLD] = 1;
    song.octave = -3;
    cm_mods = CM_MAJ;
    cm_voicing = -6;
    key_down(C4_KEY);
    key_up(C4_KEY);
    cm_on = 0;
    arp_fire(t, 128);
    ok = t->nheld == 3u && t->held[0] == 0u && t->arp_note == 128u && gates() == 3u;
    t->p[P_AMODE] = AM_OFF;
    arp_step(t, 0, 128);
    bad += check("a latched ARP note zero releases after leaving chord mode", ok && !gates());
    trk_all_off(t);
    t->p[P_AHOLD] = 0;
    t->nheld = 0;
    song.octave = cm_voicing = 0;
    const uint32_t legacy[] = {60, 63, 64, 65, 70, 71};
    arp_chord(t, legacy, 6);
    ok = gates() == 4 && !t->arp_ch[3];
    arp_off(t);
    bad += check("ARP CHORD keeps the legacy four-note limit with chord mode off", ok && !gates());
    t->p[P_AMODE] = AM_UP;
    cm_on = 1;
    cm_mods = 63;
    key_down(0);
    key_down(12);
    key_down(24);
    ok = t->nheld == 18;                          /* three six-note chords: more than the 16 notes of before chord mode */
    key_up(0);
    key_up(12);
    key_up(24);
    bad += check("the ARP holds three six-note chords", ok && !t->nheld);
    cm_on = 0;
    cm_mods = 0;
    t->p[P_AMODE] = AM_OFF;
    return bad;
}

/* FNV-1a fingerprints captured on 86acef8, by CHRD and VOIC, over all ROOT, SCALE and MIDI notes. */
static const uint32_t LEGACY[CH_POW + 1][VC_BASS + 1] = {
    {0x980f1705u, 0x980f1705u, 0x980f1705u, 0x980f1705u, 0x980f1705u},
    {0xe0f448e5u, 0x10d3e54bu, 0xe498a143u, 0x29c1eea7u, 0x56073a50u},
    {0xf7431188u, 0x45b742ceu, 0x31b9d06eu, 0x4f9a0ac4u, 0x71a6704bu},
    {0x6a418b45u, 0x3c5bcd45u, 0x1c5c00c5u, 0xec1538c5u, 0x586d48c5u},
    {0x108a5605u, 0xd00e0305u, 0xe9ed5fc5u, 0x1b3be5c5u, 0xda921705u},
    {0x514687c5u, 0xd54bd345u, 0xaf885845u, 0xf680bc05u, 0x87d3b9c5u},
    {0x8bb9e885u, 0x59c82905u, 0xa84b3085u, 0xb63ba9c5u, 0x33462145u},
    {0x0399ab45u, 0x693ec4c5u, 0x0b1a63c5u, 0xbf0d64c5u, 0x0fd580c5u},
    {0xb9256fc5u, 0x9d5db8c5u, 0xb3d482c5u, 0xb39922c5u, 0x89b15bc5u},
    {0x03f3d0c5u, 0xf2188d45u, 0x77fb6845u, 0x218a1d45u, 0x93ecc845u},
};

static int legacy(track_t *t)
{
    int ok = !cm_on;
    for (uint32_t mode = 0; mode <= CH_POW; mode++) {
        t->p[P_CHRD] = (int16_t)mode;
        for (uint32_t v = 0; v <= VC_BASS; v++) {
            uint32_t hash = 2166136261u;
            t->p[P_VOIC] = (int16_t)v;
            for (int32_t s = 0; s <= TP[P_SCALE].max; s++) {
                t->p[P_SCALE] = (int16_t)s;
                for (int32_t k = 0; k < 12; k++) {
                    t->p[P_ROOT] = (int16_t)k;
                    for (uint32_t note = 0; note < 128; note++) {
                        int32_t root;
                        uint16_t mask;
                        uint8_t out[CHORD_MAX];
                        char name[12];
                        uint32_t n = chord_make(t, note, out, &root, &mask);
                        hash = (hash ^ n) * 16777619u;
                        hash = (hash ^ (uint32_t)root) * 16777619u;
                        hash = (hash ^ mask) * 16777619u;
                        for (uint32_t i = 0; i < n; i++)
                            hash = (hash ^ out[i]) * 16777619u;
                        chord_name(name, (uint32_t)root, mask);
                        for (uint32_t i = 0; name[i]; i++)
                            hash = (hash ^ (uint8_t)name[i]) * 16777619u;
                    }
                }
            }
            if (hash != LEGACY[mode][v]) {
                printf("  CHRD %u VOIC %u: got %08x, expected %08x\n", mode, v, hash, LEGACY[mode][v]);
                ok = 0;
            }
        }
    }
    return check("mode off: legacy notes, roots, masks and names match every CHRD and VOIC", ok);
}

static int strum_check(track_t *t)
{
    static const uint8_t notes[] = {60, 64, 67, 70};
    uint32_t elapsed, i, direction, before;
    int bad = 0, ok;
    cm_on = 1;
    cm_mods = CM_7;
    cm_voicing = 0;
    cm_strum = 4;                                        /* 20 ms */
    for (direction = 0; direction < 2; direction++) {
        uint32_t when[4] = {0}, seen, velocity;
        cm_strum_down = (uint8_t)direction;
        cm_strum_clock = 65500u;                         /* cross the wrapping sample clock */
        mo_w = mo_r = 0;
        key_down(C4_KEY);
        cm_strum_down ^= 1u;                             /* turning ALGORITHM affects the next chord */
        ok = kb_chn[C4_KEY] == 1u && gates() == 1u && mo_w == 1u;
        velocity = midi_out_q[0] >> 24;
        seen = mo_w;
        for (elapsed = CTL; elapsed <= FS / 10u; elapsed += CTL) {
            events_block(CTL);
            while (seen < mo_w && seen < sizeof notes)
                when[seen++] = elapsed;
        }
        for (i = 0; i < sizeof notes; i++) {
            uint32_t due = i * (FS / 50u);
            ok &= when[i] >= due && when[i] - due < CTL &&
                  ((midi_out_q[i] >> 8) & 0xF0u) == 0x90u &&
                  (midi_out_q[i] >> 16 & 127u) == notes[direction ? sizeof notes - 1u - i : i] &&
                  (midi_out_q[i] >> 24) == velocity;
        }
        bad += check(direction ? "20 ms high-to-low strum keeps its order after turning ALGORITHM"
                                : "20 ms low-to-high strum keeps its order after turning ALGORITHM",
                     ok && mo_w == 4u && !cm_strum_keys && gates() == 4u);
        key_up(C4_KEY);
    }

    cm_strum_down = 1;
    mo_w = mo_r = 0;
    key_down(C4_KEY);
    for (elapsed = 0; elapsed < FS * 30u / 1000u; elapsed += CTL)
        events_block(CTL);
    ok = mo_w == 2u && gates() == 2u;
    key_up(C4_KEY);
    for (elapsed = 0; elapsed < FS / 10u; elapsed += CTL)
        events_block(CTL);
    for (i = 0; i < 2; i++)
        ok &= ((midi_out_q[i + 2] >> 8) & 0xF0u) == 0x80u && (midi_out_q[i + 2] >> 16 & 127u) == notes[3u - i];
    bad += check("release at 30 ms cancels unsounded notes and sends only the started notes off",
                 ok && mo_w == 4u && !gates() && !cm_strum_keys);

    cm_strum_down = 0;
    t->p[P_AMODE] = AM_UP;
    key_down(C4_KEY);
    ok = t->nheld == 1u;
    for (elapsed = 0; elapsed < FS / 10u; elapsed += CTL)
        events_block(CTL);
    ok &= t->nheld == 4u && !memcmp(t->held, notes, sizeof notes);
    key_up(C4_KEY);
    t->p[P_AMODE] = AM_OFF;
    events_block(CTL);
    bad += check("the ARP receives tones as they start and releases every held tone", ok && !t->nheld);

    t->p[P_AMODE] = AM_UP;
    mo_w = mo_r = 0;
    key_down(C4_KEY);
    ok = t->nheld == 1u && cm_strum_keys && mo_w == 1u;
    midi_enqueue(0x0Bu | (0xB0u | trk_midi_ch(0)) << 8 | 120u << 16, 1);
    for (elapsed = 0; elapsed < FS / 10u; elapsed += CTL)
        events_block(CTL);
    bad += check("MIDI All Sound Off cancels pending strums while the key stays held",
                 ok && !cm_strum_keys && !t->nheld && !gates() && mo_w == 1u);
    key_up(C4_KEY);
    t->p[P_AMODE] = AM_OFF;
    events_block(CTL);

    cm_strum = 0;
    cm_strum_down = 1;
    mo_w = mo_r = 0;
    key_down(C4_KEY);
    before = mo_w;
    ok = before == 4u && kb_chn[C4_KEY] == 4u && gates() == 4u &&
         !memcmp(kb_chord[C4_KEY], notes, sizeof notes);
    key_up(C4_KEY);
    bad += check("STRUM OFF still plays and releases the whole chord immediately", ok && mo_w == 8u && !gates());
    cm_on = cm_mods = cm_strum_down = 0;
    return bad;
}

int main(void)
{
    track_t *t = &trk[0];
    int bad;
    ui_power_on();
    t->eng_req = ENGI_FMINI;
    t->p[P_VOICE] = V_POLY;
    t->p[P_QUANT] = QN_OFF;
    usb.config = 1;
    events_block(CTL);
    bad = check("chord mode starts off", !cm_on && !cm_mods && !cm_voicing && !cm_strum && !cm_strum_down);
    cm_on = 1;
    bad += table_chords(t);
    bad += key_mode(t);
    bad += voicings(t);
    bad += limits(t);
    bad += lifecycle(t);
    bad += arp_chords(t);
    bad += strum_check(t);
    bad += legacy(t);
    return bad != 0;
}
