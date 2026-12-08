/* SPDX-License-Identifier: GPL-3.0-only */
/* firmware/src/midi_ble.c (Bluetooth LE MIDI as central) against a scriptable stand-in for the stack and the radio:
 * the radio's start (no calibration, the second core, a synthetic stock VM), the record in flash (OBJ_BLE), MIDI in
 * (the filter, the ring, the TIMER5 poll, a full ring) and out, the released notes, a pick (READY: LAST with its keys,
 * saved), the search for LAST (its schedule, a link lost, behind a private address), the endings (NOT FOUND, NO MIDI,
 * pairing, KEY three times, NEED_MITM made again with MITM), FORGET, OFF. The stack itself has its own tests
 * (tests/ble_*_test.c).
 *   cc -O1 -Wall -Wno-unused-function -o midi_ble_test tests/midi_ble_test.c */
#include <stdint.h>
#include <stdio.h>
#include <string.h>

static int fails;
#define CHECK(c) do { if (!(c)) { printf("midi_ble_test.c:%d: FAIL: %s\n", __LINE__, #c); fails++; } } while (0)

/* ---- the firmware around midi_ble.c */
#define FELUCCA_BLE 1
#define FELUCCA_FLASH 1
#define FELUCCA_CPU2 1
#define BLE_BIG                          /* (no .pool on the host) */
#define RING_PUBLISH() __asm__ volatile("" ::: "memory")
static volatile uint32_t fm1_ms;
static struct { uint8_t playing; } song;
static volatile uint8_t midi_in_overflow;
static uint8_t fm1_c1_on;
static int quiet = 1;                    /* project.c's autosave_quiet: nothing sounding */
static int autosave_quiet(void) { return quiet && !song.playing; }
static uint32_t enq[256], enq_src[256], n_enq, enq_room = 1000;
static int midi_enqueue(uint32_t pkt, uint32_t source)
{
    if (!enq_room)
        return 0;
    enq_room--;
    enq[n_enq % 256] = pkt;
    enq_src[n_enq % 256] = source;
    n_enq++;
    return 1;
}
/* flash: OBJ_BLE's record, and the stock VM at 0xE8000 (a synthetic one when vm_on) */
enum { OBJ_BLE = 23 };
static uint8_t rec[256];
static int rec_len, n_saves, save_fail;
static int st_load(uint32_t obj, void *dst, uint32_t max)
{
    if (obj != OBJ_BLE || !rec_len || (uint32_t)rec_len > max)
        return -1;
    memcpy(dst, rec, (size_t)rec_len);
    return rec_len;
}
static int st_save(uint32_t obj, const void *src, uint32_t len)
{
    if (obj != OBJ_BLE || len > sizeof rec || save_fail)
        return -1;
    memcpy(rec, src, len);
    rec_len = (int)len;
    n_saves++;
    return 0;
}
static uint8_t vm[0x1000];
static int vm_on;
static int st_read(uint32_t off, void *dst, uint32_t n)
{
    if (vm_on && off >= 0xE8000u && off + n <= 0xE9000u)
        memcpy(dst, vm + (off - 0xE8000u), n);
    else
        memset(dst, 0xFF, n);
    return 0;
}

/* ---- the stand-in for the stack and the radio (midi_ble.c's MIDI_BLE_FAKE_STACK) */
#define MIDI_BLE_FAKE_STACK "midi_ble_test_stack.h"
#include "../firmware/src/midi_ble.c"

static void tick(uint32_t ms)            /* the main loop and TIMER5 for ms milliseconds */
{
    while (ms--) {
        fm1_ms++;
        ble_task();
        ble_midi_poll();
    }
}

static void vm_build(void)               /* a stock VM: 106, 107, 108, 187 (with its inner CRC) */
{
    static const uint16_t ids[4] = {106, 107, 108, 187};
    static const uint8_t lens[4] = {2, 7, 20, 68};
    uint32_t off = 4, i, k;
    memset(vm, 0xFF, sizeof vm);
    vm[0] = 0x55, vm[1] = 0xAA, vm[2] = 0xAA, vm[3] = 0x55;
    for (i = 0; i < 4u; i++) {
        uint8_t d[68];
        for (k = 0; k < lens[i]; k++)
            d[k] = (uint8_t)(i * 17u + k);
        if (ids[i] == 187) {
            uint32_t c = ble_crc16_xmodem(0, d, 64);
            d[64] = (uint8_t)c, d[65] = (uint8_t)(c >> 8);
        }
        vm[off] = (uint8_t)ble_crc16_xmodem(0, d, lens[i]);
        vm[off + 1] = (uint8_t)ids[i];
        vm[off + 2] = (uint8_t)((ids[i] >> 8) & 15u) | (uint8_t)((lens[i] & 15u) << 4);
        vm[off + 3] = (uint8_t)(lens[i] >> 4);
        memcpy(vm + off + 4, d, lens[i]);
        off += 4u + lens[i];
    }
}

static void scan_report(const uint8_t a[6], uint8_t rnd, const char *name)   /* an ADV_IND with the BLE-MIDI UUID */
{
    static const uint8_t uuid[16] = {0x00, 0xC7, 0xC4, 0x4E, 0xE3, 0x6C, 0x51, 0xA7,
                                     0x33, 0x4B, 0xE8, 0xED, 0x5A, 0x0E, 0xB8, 0x03};
    uint8_t p[2 + 37];
    uint32_t n = 0, l = (uint32_t)strlen(name);
    p[0] = (uint8_t)(rnd ? 0x40u : 0u);
    memcpy(p + 2, a, 6);
    n = 8;
    p[n++] = 2, p[n++] = 0x01, p[n++] = 0x06;
    p[n++] = 17, p[n++] = 0x07;
    memcpy(p + n, uuid, 16);
    n += 16;
    if (l > 37u - n - 2u)
        l = 37u - n - 2u;
    p[n++] = (uint8_t)(l + 1u), p[n++] = 0x09;
    memcpy(p + n, name, l);
    n += l;
    p[1] = (uint8_t)(n - 2u);
    fk_report(p, (uint8_t)n, 0x30);
}

static int found_index(const uint8_t a[6])
{
    uint8_t idx[BLE_SCAN_N];
    uint32_t n = ble_list_n(idx), i;
    for (i = 0; i < n; i++)
        if (!memcmp(ble_found.e[idx[i]].addr, a, 6))
            return idx[i];
    return -1;
}

static void reset_all(void)
{
    memset(&bc, 0, sizeof bc);
    memset(&fk, 0, sizeof fk);
    fk.passkey = BLE_NO_PASSKEY;
    ble_on = ble_up = ble_nocal = ble_cpu2 = 0;
    ble_list = 0;
    bmi_w = bmi_r = bmo_w = bmo_r = 0;
    ble_out_on = ble_release = ble_was_ready = 0;
    ble_own_kept = 0;
    ble_save_due = 0;
    bc_was = BLE_CS_IDLE;
    ble_scan_clear(&ble_found);
    rec_len = 0;
    n_saves = 0;
    vm_on = 0;
    fm1_c1_on = 0;
    n_enq = 0;
    enq_room = 1000;
    midi_in_overflow = 0;
    ble_boot();
}

static const uint8_t PEER[6] = {0x11, 0x22, 0x33, 0x44, 0x55, 0xC6};   /* random static (top bits 11) */

static void test_radio_start(void)
{
    char t[28];
    reset_all();
    ble_set(1);                          /* no VM: no radio, nothing sent */
    CHECK(!ble_on && !ble_up && ble_nocal && fk.inits == 0);
    CHECK(ble_status(t, sizeof t) == BLS_NOCAL);
    reset_all();
    vm_build();
    vm_on = 1;
    fm1_c1_on = 1;                       /* the second core runs: refused */
    ble_set(1);
    CHECK(!ble_on && !ble_up && ble_cpu2 && ble_status(t, sizeof t) == BLS_CPU2);
    fm1_c1_on = 0;
    ble_cpu2 = 0;
    ble_set(1);                          /* the VM's trims: up, never advertising (scan off, list closed) */
    CHECK(ble_on && ble_up && fk.inits == 1 && fk.starts == 1 && fk.enabled && !fk.scan);
    CHECK(!memcmp(fk.trims.x108, vm + 4 + 4 + 2 + 4 + 7 + 4, 20));
    CHECK(ble_own_kept && ble_save_due);  /* a new address, kept */
    tick(5);
    CHECK(n_saves == 1 && rec_len == (int)sizeof(ble_rec_t));
    CHECK(ble_status(t, sizeof t) == BLS_IDLE);
    ble_set(0);
    CHECK(!ble_on && !fk.enabled && ble_status(t, sizeof t) == BLS_OFF);
    ble_set(1);                          /* the radio is started once a boot */
    CHECK(fk.inits == 1 && fk.starts == 1 && fk.enabled);
    puts("midi_ble: the radio (no calibration, the second core, the VM's trims, once a boot, never advertising): OK");
}

static void up(void)
{
    reset_all();
    vm_build();
    vm_on = 1;
    ble_set(1);
    tick(2);
}

static void test_midi(void)
{
    uint32_t i;
    up();
    ble_app_midi_in(0x403C9009u, 0, 0);  /* note on */
    ble_app_midi_in(0x00F0F004u, 0, 0);  /* SysEx: dropped */
    ble_app_midi_in(0x0000F80Fu, 0, 0);  /* clock */
    ble_app_midi_in(0x0000F70Fu, 0, 0);  /* (a stray F7 as CIN F: dropped) */
    ble_app_midi_in(0x403CB009u, 0, 0);  /* CIN 9 with B0: dropped */
    ble_app_midi_in(0x303C8009u, 0, 0);  /* (CIN 9 with 80: dropped) */
    ble_app_midi_in(0x4000E00Eu, 0, 0);  /* pitch bend */
    ble_midi_poll();
    CHECK(n_enq == 3 && enq[0] == 0x403C9009u && enq_src[0] == 1u && enq[1] == 0x0000F80Fu && enq[2] == 0x4000E00Eu);
    for (i = 0; i < n_enq; i++)
        CHECK((enq[i] & 15u) != 4u);
    n_enq = 0;
    for (i = 0; i < 100u; i++)          /* a full ring: the rest dropped, never past it */
        ble_app_midi_in(0x403C9009u, 0, 0);
    CHECK(bmi_w - bmi_r == BMQ && ble_release);   /* (a message lost there: every held note goes) */
    enq_room = 10;                       /* the MIDI ring takes 10: the rest goes (USB's behaviour) */
    midi_in_overflow = 0;
    ble_midi_poll();
    CHECK(n_enq == 10 && bmi_r == bmi_w && midi_in_overflow && !ble_release);
    midi_in_overflow = 0;
    enq_room = 1000;
    ble_midi_out(0x00403C09u);           /* nobody listens: nothing queued */
    CHECK(bmo_w == bmo_r);
    fk.ready = 1;
    ble_app_state();
    ble_midi_out(0x00403C09u);
    {
        uint32_t p, t;
        CHECK(ble_app_midi_peek(&p, &t) && p == 0x00403C09u);
        ble_app_midi_pop();
        CHECK(!ble_app_midi_peek(&p, &t));
    }
    fk.ready = 0;                        /* the link ends: its notes released, the queue emptied */
    ble_midi_out(0x00403C09u);
    ble_app_state();
    CHECK(bmo_r == bmo_w && ble_release);
    ble_midi_poll();
    CHECK(midi_in_overflow && !ble_release);
    puts("midi_ble: MIDI in (the filter, the ring, a full one), out (only while it listens), the notes released: OK");
}

static void test_pick(void)
{
    char t[28];
    int i;
    up();
    ble_list_open(1);
    CHECK(fk.scan);
    scan_report(PEER, 1, "PIANO");
    tick(2);
    i = found_index(PEER);
    CHECK(i >= 0);
    ble_pick((uint32_t)i);
    CHECK(fk.connects == 1 && !memcmp(fk.peer.addr, PEER, 6) && fk.peer.addr_rand == 1 && !fk.peer.bonded);
    CHECK(ble_status(t, sizeof t) == BLS_CONNECTING && !strcmp(t, "PIANO"));
    fk.passkey = 42;                     /* a passkey pairing: the six digits */
    CHECK(ble_status(t, sizeof t) == BLS_PIN && !strcmp(t, "000042"));
    fk.passkey = BLE_NO_PASSKEY;
    fk.keys.has = BLE_KEYS_LTK | BLE_KEYS_AUTH;
    memset(fk.keys.ltk, 0xA5, 16);
    fk.keys.ediv = 0x1234;
    ble_app_central_keys(&fk.keys);
    fk.state = BLE_CS_READY;
    tick(2);
    CHECK(ble_status(t, sizeof t) == BLS_READY && !strcmp(t, "PIANO"));
    CHECK(ble_store_has_last(&ble_store) && !memcmp(ble_store.dev.addr, PEER, 6));
    CHECK((ble_store.dev.info & BLE_DEV_BONDED) && (ble_store.dev.sec & BLE_DEV_SEC_AUTH) && ble_store.dev.ltk[0] == 0xA5);
    CHECK(n_saves >= 2);                 /* (the address, then LAST) */
    fk.passkey = 4321;                   /* a passkey pairing the device asks for once MIDI is up: the PIN shows */
    CHECK(ble_status(t, sizeof t) == BLS_PIN && !strcmp(t, "004321"));
    fk.passkey = BLE_NO_PASSKEY;
    {                                    /* a pairing the device asks for once MIDI is up: its keys kept too */
        int saves = n_saves;
        memset(&fk.keys, 0, sizeof fk.keys);
        fk.keys.has = BLE_KEYS_ID;
        memset(fk.keys.irk, 0x77, 16);
        memcpy(fk.keys.id, PEER, 6);
        fk.keys.id_rand = 1;
        ble_app_central_keys(&fk.keys);
        tick(3);
        CHECK((ble_store.dev.info & BLE_DEV_IRK) && ble_store.dev.irk[0] == 0x77 && n_saves == saves + 1);
        CHECK(ble_status(t, sizeof t) == BLS_READY);
    }
    {                                    /* the record reads back */
        struct ble_dev_store keep = ble_store;
        ble_rec_load();
        CHECK(!memcmp(&keep, &ble_store, sizeof keep));
    }
    {                                    /* another device picked while this one is up: its link closes first */
        static const uint8_t P2[6] = {0x21, 0x22, 0x23, 0x24, 0x25, 0xC7};
        uint32_t c0 = fk.connects;
        int j;
        scan_report(P2, 1, "EP-40");
        tick(2);
        j = found_index(P2);
        CHECK(j >= 0);
        fk.ready = 1;
        ble_pick((uint32_t)j);
        CHECK(fk.cancels >= 1 && fk.connects == c0 && bc.phase == BC_PEND);
        fk.state = BLE_CS_READY;         /* (still closing) */
        tick(3);
        CHECK(fk.connects == c0 && ble_status(t, sizeof t) == BLS_CONNECTING && !strcmp(t, "EP-40"));
        CHECK(!memcmp(ble_store.dev.addr, PEER, 6));   /* (not taken for the old link) */
        fk.state = BLE_CS_IDLE;
        fk.ready = 0;
        tick(2);
        CHECK(fk.connects == c0 + 1 && !memcmp(fk.peer.addr, P2, 6) && !fk.peer.bonded);
        fk.state = BLE_CS_READY;
        tick(2);
        CHECK(ble_status(t, sizeof t) == BLS_READY && !strcmp(t, "EP-40") && !memcmp(ble_store.dev.addr, P2, 6));
    }
    {                                    /* a voice sounding (not the transport): a save waits too */
        int saves = n_saves;
        quiet = 0;
        ble_save_due = 1;
        tick(5);
        CHECK(n_saves == saves);
        quiet = 1;
        tick(2);
        CHECK(n_saves == saves + 1);
    }
    {                                    /* a save that fails is kept and tried again (5 s later) */
        int saves = n_saves;
        save_fail = 1;
        ble_save_due = 1;
        tick(10);
        CHECK(n_saves == saves && ble_save_due);
        save_fail = 0;
        tick(1000);
        CHECK(n_saves == saves);         /* (not before the retry delay) */
        tick(4100);
        CHECK(n_saves == saves + 1 && !ble_save_due);
    }
    song.playing = 1;                    /* playing: a save waits */
    ble_forget();
    tick(2);
    {
        int saves = n_saves;
        CHECK(!ble_store_has_last(&ble_store) && fk.cancels >= 1);
        song.playing = 0;
        tick(2);
        CHECK(n_saves == saves + 1);
    }
    puts("midi_ble: a pick (connecting, the passkey, READY: LAST with its bond, saved and read back), FORGET: OK");
}

static void make_last(void)             /* up, with LAST = PEER (bonded) */
{
    up();
    ble_store_set_last(&ble_store, PEER, 1, "PIANO M", BLE_KIND_MIDI);
    {
        uint8_t ltk[16], rnd[8];
        memset(ltk, 0x5A, 16);
        memset(rnd, 0x01, 8);
        ble_store_set_bond(&ble_store, ltk, rnd, 7, 0);
    }
    ble_set(0);
    ble_set(1);                          /* ON with LAST: the search starts */
}

static void test_search(void)
{
    char t[28];
    uint32_t c0, i;
    make_last();
    tick(1);
    CHECK(fk.connects == 1 && fk.peer.bonded && fk.peer.ltk[0] == 0x5A && !memcmp(fk.peer.addr, PEER, 6));
    CHECK(ble_status(t, sizeof t) == BLS_SEARCH && !strcmp(t, "PIANO M"));
    tick(2100);                          /* 2 s, no answer: cancelled, 1 s, again */
    CHECK(fk.cancels >= 1 && fk.connects == 1);
    tick(1000);
    CHECK(fk.connects == 2);
    tick(40000);                          /* past 30 s: 1 s every 10 s */
    c0 = fk.connects;
    tick(20000);
    CHECK(fk.connects - c0 == 2);
    for (i = 0; i < 20000u && !fk.initiating; i++)
        tick(1);                         /* (the next try) */
    fk.state = BLE_CS_SETUP;             /* found: the link up, being set up, then READY */
    fk.initiating = 0;
    tick(1);
    CHECK(ble_status(t, sizeof t) == BLS_CONNECTING);
    fk.state = BLE_CS_READY;
    fk.ready = 1;
    tick(1);
    CHECK(ble_status(t, sizeof t) == BLS_READY);
    c0 = fk.connects;
    fk.state = BLE_CS_IDLE;              /* lost: looked for again at once */
    fk.ready = 0;
    fk.fail = BLE_CF_LOST;
    tick(3);
    CHECK(fk.connects == c0 + 1 && ble_status(t, sizeof t) == BLS_SEARCH);
    {                                    /* the list opened while looking: the search pauses (initiating would hold the scan
                                          * off), the list scans; closed with no pick: the search again */
        uint32_t c1;
        for (i = 0; i < 5000u && !fk.initiating; i++)
            tick(1);
        ble_list_open(1);
        CHECK(fk.scan && !fk.initiating && bc.phase == BC_IDLE && bc.paused);
        c1 = fk.connects;
        tick(20000);
        CHECK(fk.connects == c1);
        ble_list_open(0);
        tick(2);
        CHECK(!fk.scan && fk.connects == c1 + 1 && ble_status(t, sizeof t) == BLS_SEARCH);
    }
    {                                    /* connected, the list's DISCONNECT: the link goes, the list scans, LAST kept */
        fk.state = BLE_CS_READY;
        fk.ready = 1;
        tick(2);
        CHECK(ble_status(t, sizeof t) == BLS_READY);
        ble_list_open(1);
        ble_disconnect();
        CHECK(fk.cancels >= 1 && ble_store_has_last(&ble_store));
        fk.state = BLE_CS_IDLE;
        fk.ready = 0;
        ble_app_state();
        c0 = fk.connects;
        tick(5000);
        CHECK(fk.scan && fk.connects == c0 && ble_status(t, sizeof t) == BLS_IDLE);
        ble_list_open(0);
        tick(2);
        CHECK(fk.connects == c0 + 1);    /* (closed without a pick: LAST looked for again) */
    }
    {                                    /* the link drops while the list is open: no search until the list closes */
        fk.state = BLE_CS_READY;
        fk.ready = 1;
        bc.phase = BC_LINK;
        bc.ready = 1;
        bc_was = BLE_CS_READY;
        ble_list_open(1);
        c0 = fk.connects;
        fk.state = BLE_CS_IDLE;
        fk.ready = 0;
        fk.fail = BLE_CF_LOST;
        ble_app_state();
        tick(5000);
        CHECK(fk.connects == c0 && fk.scan && bc.paused);
        ble_list_open(0);
        tick(2);
        CHECK(fk.connects == c0 + 1);
    }
    {                                    /* DISCONNECT, then the list left while the link is still closing: the search
                                          * starts once it has closed */
        fk.state = BLE_CS_READY;
        fk.ready = 1;
        bc.phase = BC_LINK;
        bc.ready = 1;
        tick(2);
        ble_list_open(1);
        ble_disconnect();
        ble_list_open(0);                /* (still READY: closing) */
        c0 = fk.connects;
        tick(1000);
        CHECK(fk.connects == c0 && bc.resume);
        fk.state = BLE_CS_IDLE;
        fk.ready = 0;
        ble_app_state();
        tick(5);
        CHECK(fk.connects == c0 + 1 && !bc.resume && ble_status(t, sizeof t) == BLS_SEARCH);
    }
    {                                    /* READY, then the device wants a passkey and the repair fails (NEED_MITM):
                                          * the next tries pair with MITM, not with the unauthenticated bond */
        for (i = 0; i < 20000u && !fk.initiating; i++)
            tick(1);
        fk.state = BLE_CS_READY;
        fk.ready = 1;
        fk.initiating = 0;
        tick(2);
        CHECK(ble_status(t, sizeof t) == BLS_READY);
        c0 = fk.connects;
        fk.state = BLE_CS_IDLE;
        fk.ready = 0;
        fk.fail = BLE_CF_NEED_MITM;
        ble_app_state();
        tick(5);
        CHECK((ble_store.dev.sec & BLE_DEV_SEC_MITM) && fk.connects == c0 + 1);
        CHECK((fk.peer.sec & BLE_PEER_MITM) && !fk.peer.bonded);
        fk.fail = BLE_CF_LOST;
        ble_store.dev.sec = 0;           /* (the rest of this test: an ordinary bond again) */
    }
    for (i = 0; i < 3u; i++) {           /* it forgot our bond (KEY) on three links: the bond goes, FAILED: KEY */
        fk.state = BLE_CS_CONNECTING;
        tick(1);
        fk.state = BLE_CS_IDLE;
        fk.fail = BLE_CF_KEY;
        tick(3100);
    }
    CHECK(ble_status(t, sizeof t) == BLS_FAILED && !strcmp(t, "FAILED: KEY"));
    CHECK(!(ble_store.dev.info & BLE_DEV_BONDED));
    c0 = fk.connects;
    tick(60000);                         /* held: nothing more until the user acts */
    CHECK(fk.connects == c0);
    ble_set(0);
    CHECK(!fk.enabled && ble_status(t, sizeof t) == BLS_OFF);
    puts("midi_ble: LAST looked for (2 s every 3 s, then 1 s every 10 s, its bond), READY, lost and found again, KEY three times: OK");
}

static void test_endings(void)
{
    char t[28];
    int i;
    up();
    ble_list_open(1);
    scan_report(PEER, 1, "SYNTH");
    tick(2);
    i = found_index(PEER);
    ble_pick((uint32_t)i);
    tick(10100);                         /* never answered: NOT FOUND */
    CHECK(ble_status(t, sizeof t) == BLS_FAILED && !strcmp(t, "NOT FOUND"));
    ble_pick((uint32_t)i);
    fk.state = BLE_CS_CONNECTING;
    tick(1);
    fk.state = BLE_CS_IDLE;
    fk.fail = BLE_CF_NO_MIDI;
    tick(1);
    CHECK(ble_status(t, sizeof t) == BLS_FAILED && !strcmp(t, "FAILED: NO MIDI"));
    {                                    /* it needs a passkey: made again once, with MITM from the start */
        uint32_t c0;
        ble_pick((uint32_t)i);
        c0 = fk.connects;
        fk.state = BLE_CS_SETUP;
        tick(1);
        fk.state = BLE_CS_IDLE;
        fk.fail = BLE_CF_NEED_MITM;
        tick(1);
        CHECK(fk.connects == c0 + 1 && (fk.peer.sec & BLE_PEER_MITM));
        fk.state = BLE_CS_SETUP;
        tick(1);
        fk.state = BLE_CS_IDLE;
        fk.fail = BLE_CF_PAIRING;
        fk.code = 0x05;
        tick(1);
        CHECK(ble_status(t, sizeof t) == BLS_FAILED && !strcmp(t, "FAILED: PAIRING 05"));
    }
    {                                    /* a link not made (0x3E): made again, BC_TRIES in all, then FAILED */
        uint32_t c0, k;
        ble_pick((uint32_t)i);
        c0 = fk.connects;
        for (k = 0; k < 10u; k++) {
            fk.state = BLE_CS_CONNECTING;
            tick(1);
            fk.state = BLE_CS_IDLE;
            fk.fail = BLE_CF_LOST;
            fk.code = 0x3E;
            tick(1);
        }
        CHECK(fk.connects - c0 == BC_TRIES - 1u);
        CHECK(ble_status(t, sizeof t) == BLS_FAILED && !strcmp(t, "FAILED: LOST 3E"));
    }
    puts("midi_ble: endings (NOT FOUND, NO MIDI, NEED_MITM made again with MITM, PAIRING, six link tries): OK");
}

static void test_rpa(void)
{
    char t[28];
    uint8_t rpa[6] = {1, 2, 3, 4, 5, 0x46};   /* resolvable private (top bits 01) */
    make_last();
    {
        uint8_t irk[16];
        memset(irk, 9, 16);
        ble_store_set_id(&ble_store, irk, PEER, 1);
    }
    fk.connects = 0;
    ble_set(0);
    ble_set(1);
    tick(1);
    CHECK(fk.scan && fk.connects == 0);  /* behind private addresses: scanning, not initiating */
    fk.resolves = 1;
    scan_report(rpa, 1, "PIANO");
    tick(1);
    CHECK(fk.connects == 1 && !memcmp(fk.peer.addr, rpa, 6));
    CHECK(ble_status(t, sizeof t) == BLS_SEARCH || ble_status(t, sizeof t) == BLS_CONNECTING);
    puts("midi_ble: LAST behind a private address: scanned for, resolved with its IRK, initiated to: OK");
}

int main(void)
{
    test_radio_start();
    test_midi();
    test_pick();
    test_search();
    test_endings();
    test_rpa();
    if (fails) {
        printf("midi_ble_test: %d failed\n", fails);
        return 1;
    }
    puts("midi_ble_test: all OK");
    return 0;
}
