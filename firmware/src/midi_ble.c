/* SPDX-License-Identifier: GPL-3.0-only */
/* Bluetooth LE MIDI as central (FELUCCA_BLE, FM-1 only): the FM-1 connects out to a BLE-MIDI device (a ROLI Piano M,
 * a phone app, another synth) and plays it as it plays a USB MIDI one. GLO > MIDI SETTINGS > BLUETOOTH (fmini_app.c).
 *
 * The stack, the radio driver and the radio's start-up values are Optimist's (firmware/src/ble/, hal/fm1_ble*.h,
 * w0ts/optimist 517d1de; docs in BLUETOOTH.md). This file is the firmware's side, after Optimist's io/midi/midi_ble.c,
 * ble_devices.c and ble_connect.c (GPL-3.0-only), cut down to the central role and one remembered device:
 *   - the radio: off at every power-on; started the first time BLUETOOTH is switched ON (from the stock firmware's
 *     stored radio calibration, read in place, never written; none: NO RADIO CAL and nothing is transmitted); the
 *     stack configured central only (BLE_ADVERTISE 0): it never advertises, so nothing can connect to the FM-1;
 *   - MIDI in: the stack's decoded USB-MIDI event packets (BLE interrupts) -> a ring -> the TIMER5 tick (the UART's
 *     slot) -> midi_enqueue as source 1, USB: MIDI IN USB / ALL, MIDI CHANNEL and MIDI CLOCK USB apply, as for a
 *     USB MIDI device. Channel messages, clock / transport and Song Position only (SysEx dropped, as the USB host).
 *     A link that ends releases every held note (midi_in_overflow, as the USB host);
 *   - MIDI out: what the FM-1 plays (midi_out_event) to the device, while it listens;
 *   - the devices: the list (scanning while it is open) shows nearby BLE-MIDI devices; a pick connects (pairing when
 *     the device asks: Just Works, or a passkey shown on the FM-1 for a device that can type). Connected, it becomes
 *     the remembered device (LAST) with its bond, kept in its own flash object (OBJ_BLE, storage.c) with the FM-1's
 *     own address. While BLUETOOTH is ON, LAST is looked for whenever no link is up: 2 s initiating every 3 s for
 *     30 s, then 1 s every 10 s (Optimist's schedule); one behind a private address (an IRK) by scanning and
 *     resolving. FORGET drops it.
 * Threads: the stack runs in the BLE interrupts (priority 2, below the audio and TIMER5); the main loop calls into it
 * with those held (fm1_ble_irqs_hold). Rings are single-producer, single-consumer. */
#if FELUCCA_BLE

#define BLE_API static
#define BLE_CENTRAL 1                   /* level 1: connecting out with pairing (ble/ble_cfg.h) */
#define BLE_ADVERTISE 0                 /* central only (ble/ble_cfg.h, an FMini-1 switch) */
#define BLE_LL_MAX_OCTETS 27u           /* no data length extension: the stock firmware's 27 octets, plenty for MIDI
                                         * (and the driver's 8-bit total length wraps on 250..251 encrypted octets) */
#ifndef BLE_BIG
#define BLE_BIG __attribute__((section(".pool")))   /* its big blocks in the pool (zeroed at boot, as .bss) */
#endif
#define FM1_BLE_BIG BLE_BIG             /* (hal/fm1_ble.h: the PLL table) */
#ifndef MIDI_BLE_FAKE_STACK
#include "ble/ble_stack.c"
#include "ble/ble_vm.c"                 /* the radio's stored calibration (the VM read) */
#else
#include MIDI_BLE_FAKE_STACK            /* tests/midi_ble_test.c: a scriptable stand-in for the stack and the radio */
#endif

/* ---- MIDI rings */
#define BMQ 64u
static uint32_t ble_in_q[BMQ] BLE_BIG, ble_out_q[BMQ] BLE_BIG, ble_out_ms[BMQ] BLE_BIG;
static volatile uint32_t bmi_w, bmi_r, bmo_w, bmo_r;
static volatile uint8_t ble_out_on;     /* the device listens (its notifications are on): MIDI out */
static volatile uint8_t ble_release;    /* a link ended: its held notes go (ble_midi_poll) */
static volatile uint8_t ble_was_ready;
static volatile uint32_t ble_in_pkts;   /* MIDI messages received (the MIDI monitor's USB count) */

BLE_API void ble_app_state(void)        /* BLE interrupts (or the main loop with them held) */
{
    uint8_t r = (uint8_t)ble_midi_ready();
    ble_out_on = r;
    if (!r)
        bmo_r = bmo_w;                  /* nothing waits for a device that does not listen */
    if (ble_was_ready && !r)
        ble_release = 1;                /* its note-offs will never come */
    ble_was_ready = r;
}

BLE_API int ble_app_midi_peek(uint32_t *pkt, uint32_t *t_ms)
{
    if (bmo_r == bmo_w)
        return 0;
    RING_PUBLISH();
    *pkt = ble_out_q[bmo_r % BMQ];
    *t_ms = ble_out_ms[bmo_r % BMQ];
    return 1;
}

BLE_API void ble_app_midi_pop(void)
{
    RING_PUBLISH();
    bmo_r++;
}

/* a received message: the same filter as the USB host's (usb_host_desc.h uh_midi_ok): channel messages with their
 * status in the CIN, clock / Start / Continue / Stop, Song Position; SysEx and the rest dropped */
static uint32_t ble_midi_ok(uint32_t pkt)
{
    uint32_t cin = pkt & 15u, st = (pkt >> 8) & 0xFFu;
    pkt &= ~0xF0u;
    if (cin == 0xFu)
        return st == 0xF8u || st == 0xFAu || st == 0xFBu || st == 0xFCu ? pkt : 0u;
    if (cin == 3u)
        return st == 0xF2u && !(pkt & 0x80800000u) ? pkt : 0u;
    if (cin >= 8u && cin <= 0xEu && (st >> 4) == cin && !((pkt >> 16) & 0x80u) &&
        ((cin == 0xCu || cin == 0xDu) || !(pkt & 0x80000000u)))
        return pkt;
    return 0u;
}

BLE_API void ble_app_midi_in(uint32_t pkt, uint16_t ts, uint16_t last_ts)
{
    (void)ts, (void)last_ts;            /* (played on arrival, as USB MIDI is) */
    pkt = ble_midi_ok(pkt);
    if (!pkt)
        return;
    if (bmi_w - bmi_r >= BMQ) {
        ble_release = 1;                /* a message lost (a note-off, perhaps): every held note goes, as USB's overflow */
        return;
    }
    ble_in_q[bmi_w % BMQ] = pkt;
    RING_PUBLISH();
    bmi_w++;
}

/* the FM-1's own MIDI out (usb.c midi_out_event: the audio ISR, the main loop's mod wheel) */
static void ble_midi_out(uint32_t pkt)
{
    if (!ble_out_on || bmo_w - bmo_r >= BMQ)
        return;
    ble_out_q[bmo_w % BMQ] = pkt;
    ble_out_ms[bmo_w % BMQ] = fm1_ms;
    RING_PUBLISH();
    bmo_w++;
}

/* the TIMER5 tick (main.c, the UART's 2 kHz slot): BLE in -> the MIDI ring; a link that ended -> every held note
 * released (the audio ISR's midi_in_overflow path, as the USB host) */
static __attribute__((noinline)) void ble_midi_poll(void)
{
    while (bmi_r != bmi_w) {
        RING_PUBLISH();
        if (!midi_enqueue(ble_in_q[bmi_r % BMQ], 1u))
            break;                      /* (full: dropped, as USB's; the overflow releases the notes) */
        ble_in_pkts++;
        RING_PUBLISH();
        bmi_r++;
    }
    if (bmi_r != bmi_w)
        bmi_r = bmi_w;
    if (ble_release) {
        ble_release = 0;
        midi_in_overflow = 1;
    }
}

/* ---- the remembered device, the FM-1's own address: flash object OBJ_BLE (storage.c) */
#define BLE_REC_MAGIC 0x31454C42u        /* "BLE1" */
typedef struct {
    uint32_t magic;
    uint8_t addr[6], addr_rand, rsv;     /* the FM-1's own address (rsv 0) */
    uint8_t store[BLE_DEV_STORE_SIZE];   /* ble_store.c's record: LAST and its bond */
    uint8_t pad[2];
} ble_rec_t;
_Static_assert(sizeof(ble_rec_t) == 84u, "OBJ_BLE layout");
static struct ble_dev_store ble_store;
static uint8_t ble_own[6], ble_own_rand, ble_own_kept;
static uint8_t ble_save_due;             /* the record changed: saved by the main loop (ble_task) */
static uint32_t ble_save_retry;          /* a failed save: tried again from this fm1_ms on */

static void ble_rec_load(void)
{
    ble_rec_t r;
    ble_store_reset(&ble_store);
#if FELUCCA_FLASH
    if (st_load(OBJ_BLE, &r, sizeof r) != (int)sizeof r || r.magic != BLE_REC_MAGIC)
        return;
    ble_store_load(&ble_store, r.store);
    ble_cpy(ble_own, r.addr, 6);
    ble_own_rand = r.addr_rand & 1u;
    ble_own_kept = 1;
#else
    (void)r;
#endif
}

static int ble_rec_save(void)            /* -> 0 saved (st_save's result) */
{
#if FELUCCA_FLASH
    ble_rec_t r;
    ble_zero((uint8_t *)&r, sizeof r);
    r.magic = BLE_REC_MAGIC;
    ble_cpy(r.addr, ble_own, 6);
    r.addr_rand = ble_own_rand;
    ble_store_save(&ble_store, r.store);
    return st_save(OBJ_BLE, &r, sizeof r);
#else
    return 0;
#endif
}

/* ---- the radio */
static uint8_t ble_on;                   /* BLUETOOTH ON (the menu; never saved: every power-on is OFF) */
static uint8_t ble_up;                   /* the radio and the stack started (once per boot) */
static uint8_t ble_nocal;                /* no stored radio calibration: the radio is never started */
static uint8_t ble_cpu2;                 /* ON refused: the second core runs (hal/fm1_cpu1.h) */
static struct ble_rf_trims ble_trims;
#if FELUCCA_FLASH
static int ble_vm_rd(void *ctx, uint32_t off, uint8_t *dst, uint32_t n)   /* SPI reads (storage_hw.c) */
{
    (void)ctx;
    return st_read(off, dst, n);
}
#endif

static void ble_boot(void)               /* at boot (main.c), before the interrupts are on: no radio register written */
{
    ble_rec_load();
    ble_hw_wl82_attach();                /* the two vectors, masked (before fm1_guard_lock_top) */
}

/* the first ON: the trims, the address, the stack, the radio (the BLE interrupts stay held) -> 1 up */
static int ble_radio_start(void)
{
    struct ble_vm_info vi;
    struct ble_rf_trims vm;
    uint8_t copy[BLE_RF_COPY_SIZE];
    int complete, save;
    if (ble_up)
        return 1;
#if FELUCCA_CPU2
    if (fm1_c1_on) {                     /* (Optimist holds core 1 while the radio's program runs; FMini-1 cannot start
                                          * it again after boot, and its own UI never turns it on: refused) */
        ble_cpu2 = 1;
        return 0;
    }
#endif
#if FELUCCA_FLASH
    ble_zero((uint8_t *)&vm, sizeof vm);
    ble_zero(copy, sizeof copy);
    complete = ble_vm_scan(ble_vm_rd, 0, &vi, &vm, 0, 0);   /* (read in place; the copy is not kept: VM only) */
    if (ble_rf_choose(complete, &vm, vi.area, copy, &ble_trims, &save) == BLE_RF_NONE) {
#else
    (void)vi, (void)complete, (void)save, (void)copy, (void)vm;
    {
#endif
        ble_nocal = 1;
        return 0;
    }
    if (!ble_own_kept) {
        ble_own_rand = ble_hw_addr(ble_own);   /* the VM's public address, else a new random static one, kept */
        ble_own_kept = 1;
        ble_save_due = 1;
    }
    fm1_ble_irqs_hold(1);
    ble_init(ble_own, ble_own_rand);
    ble_hw_wl82_start(&ble_trims);
    ble_up = 1;
    return 1;
}

/* ---- the devices: the list, a pick, LAST and its search (after Optimist's ble_connect.c) */
enum { BC_IDLE, BC_WAIT, BC_TRY, BC_SCAN, BC_PICK, BC_LINK, BC_HELD, BC_PEND };   /* PEND: a pick waits for the link up to close */
#define BC_FAST_MS 30000u                /* the search's fast part: 2 s initiating, 1 s gap */
#define BC_TRY_FAST_MS 2000u
#define BC_GAP_FAST_MS 1000u
#define BC_TRY_SLOW_MS 1000u             /* then 1 s every 10 s */
#define BC_GAP_SLOW_MS 9000u
#define BC_PICK_MS 10000u                /* a pick not heard in this long: NOT FOUND */
#define BC_TRIES 6u                      /* link attempts per user action (a link not made, or lost early) */
#define BC_RETRY_MS 2000u
#define BC_KEY_TRIES 3u                  /* links on which LAST refused its bond before the bond is dropped */
static struct {
    uint8_t phase, to_last, ready, mitm, escalated, tries, key_tries, failed;
    uint8_t paused;                      /* the search for LAST waits while the list is open (it scans instead) */
    uint8_t resume;                      /* the list closed while a link was still closing: search once it has */
    uint8_t addr[6], addr_rand;          /* the attempt's address */
    char name[BLE_NAME_MAX + 1u];        /* the attempt's device, as shown */
    uint32_t t_end, next_try, search_t0;
    char msg[28];                        /* a failure, shown until the user acts */
} bc;
static struct ble_scan_tab ble_found BLE_BIG;   /* nearby BLE-MIDI devices (the list open) */
static uint8_t ble_list;                 /* the list is open: scanning */
static uint32_t ble_age_ms;
static volatile uint8_t ble_keys_new;
static struct ble_keys ble_keys_got;     /* the keys the last pairing gave (BLE interrupts) */

BLE_API void ble_app_central_keys(const struct ble_keys *k)
{
    ble_cpy((uint8_t *)&ble_keys_got, (const uint8_t *)k, sizeof ble_keys_got);   /* (no struct copy: no memcpy) */
    ble_keys_new = 1;
}
/* (the stack's responder side, unused: nothing connects to the FM-1) */
BLE_API void ble_app_bond(const uint8_t rand[8], uint16_t ediv, const uint8_t ltk[16]) { (void)rand, (void)ediv, (void)ltk; }
BLE_API void ble_app_peer_id(const uint8_t irk[16], const uint8_t addr[6], uint8_t addr_rand)
{
    (void)irk, (void)addr, (void)addr_rand;
}

static void bc_text(char *out, uint32_t room, const char *a, const char *b)
{
    uint32_t n = 0;
    while (*a && n < room - 1u)
        out[n++] = *a++;
    while (b && *b && n < room - 1u)
        out[n++] = *b++;
    out[n] = 0;
}

static void bc_fail(const char *a, const char *b)
{
    bc_text(bc.msg, sizeof bc.msg, a, b);
    bc.failed = 1;
    bc.phase = BC_HELD;
}

static int bc_is_last(const uint8_t a[6], uint8_t rnd)   /* this address is LAST's, or resolves with its IRK */
{
    const struct ble_dev *d = &ble_store.dev;
    if (!ble_store_has_last(&ble_store))
        return 0;
    if ((d->info & BLE_DEV_IRK) && rnd && (a[5] >> 6) == 1u)
        return ble_rpa_resolve(d->irk, a);
    return ble_eq(d->addr, a, 6) && (uint8_t)((d->info & BLE_DEV_RANDOM) ? 1u : 0u) == (rnd & 1u);
}

static int bc_connect(const uint8_t a[6], uint8_t rnd)   /* -> 1 initiating */
{
    struct ble_peer p;
    const struct ble_dev *d = &ble_store.dev;
    int ok;
    ble_zero((uint8_t *)&p, sizeof p);
    ble_cpy(p.addr, a, 6);
    p.addr_rand = rnd;
    ble_cpy(bc.addr, a, 6);
    bc.addr_rand = rnd;
    if (bc.to_last && (d->sec & BLE_DEV_SEC_MITM))
        bc.mitm = 1;
    if (bc.mitm)
        p.sec |= BLE_PEER_MITM;
    if (bc.to_last && (d->info & BLE_DEV_BONDED) && !bc.escalated && (!bc.mitm || (d->sec & BLE_DEV_SEC_AUTH))) {
        p.bonded = 1;
        p.sec |= (uint8_t)(d->sec & BLE_DEV_SEC_AUTH ? BLE_PEER_AUTH : 0u);
        ble_cpy(p.ltk, d->ltk, 16);
        ble_cpy(p.rand, d->rand, 8);
        p.ediv = ble_rd16(d->ediv);
    }
    ble_keys_new = 0;
    bc.ready = 0;
    fm1_ble_irqs_hold(1);
    ok = ble_central_connect(&p);
    fm1_ble_irqs_hold(0);
    bc.tries++;
    return ok;
}

static void bc_stop(void)                /* initiating or the search's scan: stop (the list's scan goes on) */
{
    fm1_ble_irqs_hold(1);
    if (ble_ll_initiating())
        ble_central_cancel();
    ble_ll_scan(ble_list);
    fm1_ble_irqs_hold(0);
}

static void bc_wait(void)
{
    int fast = fm1_ms - bc.search_t0 < BC_FAST_MS;
    bc.next_try = fm1_ms + (fast ? BC_GAP_FAST_MS : BC_GAP_SLOW_MS);
    bc.phase = BC_WAIT;
}

static void bc_try(void)                 /* the search for LAST: one try */
{
    const struct ble_dev *d = &ble_store.dev;
    bc.to_last = 1;
    bc.mitm = bc.escalated = bc.tries = 0;
    ble_store_name(&ble_store, bc.name);
    bc.t_end = fm1_ms + (fm1_ms - bc.search_t0 < BC_FAST_MS ? BC_TRY_FAST_MS : BC_TRY_SLOW_MS);
    if (d->info & BLE_DEV_IRK) {         /* private addresses: scan and resolve (bc_report) */
        fm1_ble_irqs_hold(1);
        ble_ll_scan(1);
        fm1_ble_irqs_hold(0);
        bc.phase = BC_SCAN;
        return;
    }
    if (bc_connect(d->addr, (uint8_t)(d->info & BLE_DEV_RANDOM ? 1u : 0u)))
        bc.phase = BC_TRY;
    else
        bc_wait();
}

static void bc_report(const uint8_t *pdu, uint8_t n)   /* a scan report while looking for LAST behind an RPA */
{
    uint8_t rnd = (uint8_t)(pdu[0] >> 6 & 1u);
    if (bc.phase != BC_SCAN || n < 8u || (pdu[0] & 0x0Fu) != 0x0u || !bc_is_last(pdu + 2, rnd))
        return;
    fm1_ble_irqs_hold(1);
    ble_ll_scan(ble_list);
    fm1_ble_irqs_hold(0);
    if (bc_connect(pdu + 2, rnd))
        bc.phase = BC_TRY;
    else
        bc_wait();
}

static int bc_retry(void)                /* a link not made or lost before any pairing: again, BC_TRIES in all */
{
    if (bc.tries >= BC_TRIES || !bc_connect(bc.addr, bc.addr_rand))
        return 0;
    bc.t_end = fm1_ms + BC_RETRY_MS;
    bc.phase = bc.search_t0 ? BC_TRY : BC_PICK;
    return 1;
}

static void bc_search(void)              /* LAST is looked for from now (with the list open: once it closes) */
{
    if (ble_list) {
        bc.phase = BC_IDLE;              /* (initiating would hold the list's scan off; and the user is choosing) */
        bc.paused = 1;
        return;
    }
    bc.search_t0 = fm1_ms;
    bc.next_try = fm1_ms;
    bc.phase = BC_WAIT;
}

static int bc_keys(void)                 /* a pairing's keys into LAST's entry -> 1 changed */
{
    int changed = 0;
    if (!ble_keys_new)
        return 0;
    ble_keys_new = 0;
    if (ble_keys_got.has & BLE_KEYS_LTK) {
        ble_store_set_bond(&ble_store, ble_keys_got.ltk, ble_keys_got.rand, ble_keys_got.ediv,
                           (ble_keys_got.has & BLE_KEYS_AUTH) != 0u);
        changed = 1;
    }
    if (ble_keys_got.has & BLE_KEYS_ID) {
        ble_store_set_id(&ble_store, ble_keys_got.irk, ble_keys_got.id, ble_keys_got.id_rand);
        changed = 1;
    }
    return changed;
}

static void bc_ready(void)               /* READY: the device becomes LAST (a pick), its keys kept */
{
    const struct ble_dev *d = &ble_store.dev;
    int changed = 0;
    if (!bc.to_last) {
        uint8_t kind = BLE_KIND_MIDI;
        ble_store_set_last(&ble_store, bc.addr, bc.addr_rand, bc.name, kind);
        changed = 1;
    }
    if (bc_keys())
        changed = 1;
    if (bc.mitm && !(d->sec & BLE_DEV_SEC_MITM)) {
        ble_store_set_mitm(&ble_store);
        changed = 1;
    }
    ble_store_select(&ble_store, BLE_SEL_LAST);
    if (changed)
        ble_save_due = 1;
    bc.to_last = 1;
    bc.ready = 1;
    bc.key_tries = 0;
    bc.search_t0 = 0;
    bc.phase = BC_LINK;
}

static void bc_ended(void)               /* the attempt's link ended (or never came) */
{
    uint8_t f = ble_central_fail(), code = ble_central_code();
    static const char HEX[] = "0123456789ABCDEF";
    char c[4] = {HEX[code >> 4], HEX[code & 15u], 0, 0};
    if (bc.ready) {                      /* a working link lost: look for LAST again (security first: the device
                                          * may have asked for a passkey once MIDI was up) */
        bc.ready = 0;
        if (f == BLE_CF_NEED_MITM) {     /* it needs an authenticated link: from now on with a passkey, not this bond */
            if (!(ble_store.dev.sec & BLE_DEV_SEC_MITM)) {
                ble_store_set_mitm(&ble_store);
                ble_save_due = 1;
            }
            bc_search();
            return;
        }
        if (f == BLE_CF_PAIRING || f == BLE_CF_AUTH) {
            bc_fail("FAILED: PAIRING ", c);
            return;
        }
        if (f != BLE_CF_KEY) {
            bc_search();
            return;
        }
    }
#if BLE_CEN_PAIR
    if (f == BLE_CF_NEED_MITM && !bc.escalated) {   /* it needs a passkey: once more, with MITM from the start */
        bc.escalated = 1;
        bc.mitm = 1;
        if (bc_connect(bc.addr, bc.addr_rand)) {
            bc.t_end = fm1_ms + BC_PICK_MS;
            bc.phase = BC_PICK;
            return;
        }
    }
    if (f == BLE_CF_KEY && bc.to_last) {            /* it forgot our bond */
        if (++bc.key_tries >= BC_KEY_TRIES) {
            ble_store_drop_bond(&ble_store);
            ble_save_due = 1;
            bc_fail("FAILED: KEY", 0);
            return;
        }
        bc_search();
        return;
    }
    if (f == BLE_CF_LOST && !ble_central_prompted() && bc_retry())
        return;
#endif
    if (f == BLE_CF_NO_MIDI)
        bc_fail("FAILED: NO MIDI", 0);
    else if (f == BLE_CF_PAIRING || f == BLE_CF_AUTH || f == BLE_CF_NEED_MITM || f == BLE_CF_NEED_PAIR)
        bc_fail("FAILED: PAIRING ", c);
    else if (f == BLE_CF_GATT)
        bc_fail("FAILED: GATT ", c);
    else if (bc.to_last && bc.search_t0)
        bc_wait();                       /* (the search goes on) */
    else
        bc_fail("FAILED: LOST ", c);
}

static uint8_t bc_was;                   /* the stack's central state at the last poll */
static void bc_poll(void)
{
    uint8_t st = ble_central_state();
    if (bc.resume && (bc.phase != BC_IDLE || ble_list))
        bc.resume = 0;                   /* (the user acted meanwhile) */
    else if (bc.resume && st == BLE_CS_IDLE && !ble_ll_connected()) {
        bc.resume = 0;
        bc_was = st;
        if (ble_store_has_last(&ble_store))
            bc_search();
        return;
    }
    if (bc.phase == BC_PEND) {           /* a pick while a link was up: once it has closed, connect */
        bc_was = st;
        if (ble_ll_connected()) {
            if ((int32_t)(fm1_ms - bc.t_end) >= 0)
                bc_fail("FAILED: BUSY", 0);
            return;
        }
        if (bc_connect(bc.addr, bc.addr_rand)) {
            bc.t_end = fm1_ms + BC_PICK_MS;
            bc.phase = BC_PICK;
        } else
            bc_fail("FAILED: BUSY", 0);
        return;
    }
    if (st == BLE_CS_READY && bc_was != BLE_CS_READY)
        bc_ready();
    else if (st == BLE_CS_READY && bc.phase == BC_LINK && bc_keys())
        ble_save_due = 1;                /* (a pairing the device asked for after the MIDI port was up) */
    if (st == BLE_CS_IDLE && bc_was != BLE_CS_IDLE && (bc.phase == BC_TRY || bc.phase == BC_PICK || bc.phase == BC_LINK))
        bc_ended();
    bc_was = st;
    switch (bc.phase) {
    case BC_WAIT:
        if ((int32_t)(fm1_ms - bc.next_try) >= 0)
            bc_try();
        break;
    case BC_TRY:
    case BC_SCAN:                        /* (initiating shows CONNECTING in the stack: no link yet is what counts) */
        if ((int32_t)(fm1_ms - bc.t_end) >= 0 && !ble_ll_connected()) {
            bc_stop();
            bc_wait();
        }
        break;
    case BC_PICK:
        if ((int32_t)(fm1_ms - bc.t_end) >= 0 && !ble_ll_connected()) {
            bc_stop();
            bc_fail("NOT FOUND", 0);
        }
        break;
    default:
        break;
    }
}

/* ---- what the menu calls (fmini_app.c) */
static void ble_set(int on)              /* BLUETOOTH ON / OFF */
{
    on = on ? 1 : 0;
    if (on == ble_on)
        return;
    ble_on = (uint8_t)on;
    bc.failed = 0;
    bc.msg[0] = 0;
    if (on && !ble_radio_start()) {
        ble_on = 0;                      /* (NO RADIO CAL / 2ND CORE: shown by ble_status) */
        return;
    }
    if (!ble_up)
        return;
    fm1_ble_irqs_hold(1);
    ble_ll_scan(on && ble_list);
    ble_enable(on);
    fm1_ble_irqs_hold(0);
    ble_app_state();
    bc.phase = BC_IDLE;
    bc.ready = 0;
    bc_was = BLE_CS_IDLE;
    if (on && ble_store_has_last(&ble_store))
        bc_search();
}

static void ble_list_open(int open)      /* the device list: scanning while it is open; the search for LAST pauses */
{
    open = open ? 1 : 0;
    if (open == ble_list)
        return;
    ble_list = (uint8_t)open;
    if (open)
        ble_scan_clear(&ble_found);
    if (!ble_up || !ble_on)
        return;
    if (open && (bc.phase == BC_WAIT || bc.phase == BC_TRY || bc.phase == BC_SCAN)) {
        bc_stop();                       /* (an initiating attempt would hold the scan off) */
        bc.phase = BC_IDLE;
        bc.paused = 1;
    }
    fm1_ble_irqs_hold(1);
    ble_ll_scan(open);
    fm1_ble_irqs_hold(0);
    if (!open && bc.paused) {
        bc.paused = 0;
        if (bc.phase == BC_IDLE && ble_store_has_last(&ble_store)) {
            if (!ble_ll_connected())
                bc_search();             /* (nothing picked: LAST is looked for again) */
            else
                bc.resume = 1;           /* (a DISCONNECT still closing: bc_poll searches once it has) */
        }
    }
}

static void ble_disconnect(void)         /* the list's CONNECTED line: leave the link to scan (LAST stays remembered) */
{
    if (!ble_up || !ble_on || !ble_ll_connected())
        return;
    fm1_ble_irqs_hold(1);
    ble_central_cancel();
    fm1_ble_irqs_hold(0);
    bc.ready = 0;
    bc.phase = BC_IDLE;
    bc.paused = 1;                       /* (the list closed without a pick: the search for LAST again) */
}

static uint32_t ble_list_n(uint8_t idx[BLE_SCAN_N])   /* the nearby devices, in order -> how many */
{
    return ble_list && ble_on ? ble_scan_list(&ble_found, idx) : 0u;
}

static void ble_pick(uint32_t i)         /* a nearby device (ble_found.e[i]): connect to it */
{
    const struct ble_found *e;
    if (!ble_on || i >= BLE_SCAN_N || !ble_found.e[i].used)
        return;
    e = &ble_found.e[i];
    bc_stop();
    if (ble_ll_connected()) {
        fm1_ble_irqs_hold(1);
        ble_central_cancel();            /* (the link up goes: one at a time) */
        fm1_ble_irqs_hold(0);
    }
    bc.to_last = bc_is_last(e->addr, e->addr_rand);
    bc.paused = 0;
    bc.mitm = bc.escalated = bc.tries = bc.key_tries = 0;
    bc.failed = 0;
    bc.search_t0 = 0;
    if (e->name[0])
        bc_text(bc.name, sizeof bc.name, e->name, 0);
    else
        ble_addr_text(e->addr, bc.name);
    bc.ready = 0;
    if (ble_ll_connected()) {
        ble_cpy(bc.addr, e->addr, 6);    /* (the link up closes first: bc_poll connects then) */
        bc.addr_rand = e->addr_rand;
        bc.t_end = fm1_ms + 5000u;       /* (a link that does not close in 5 s: BUSY) */
        bc.phase = BC_PEND;
        return;
    }
    if (bc_connect(e->addr, e->addr_rand)) {
        bc.t_end = fm1_ms + BC_PICK_MS;
        bc.phase = BC_PICK;
    } else
        bc_fail("FAILED: BUSY", 0);
}

static void ble_forget(void)             /* FORGET: LAST and its keys go; a link to it is left */
{
    if (ble_up && ble_on) {
        bc_stop();
        if (ble_ll_connected()) {
            fm1_ble_irqs_hold(1);
            ble_central_cancel();
            fm1_ble_irqs_hold(0);
        }
    }
    ble_store_forget(&ble_store);
    bc.phase = BC_IDLE;
    bc.ready = 0;
    bc.failed = 0;
    ble_save_due = 1;
}

enum { BLS_OFF, BLS_NOCAL, BLS_CPU2, BLS_IDLE, BLS_SEARCH, BLS_CONNECTING, BLS_PAIRING, BLS_PIN, BLS_READY,
       BLS_FAILED };
/* the state for the menu, and its text (a name or a failure; the passkey's six digits for BLS_PIN) */
static uint32_t ble_status(char *out, uint32_t room)
{
    out[0] = 0;
    if (!ble_on)
        return ble_nocal ? BLS_NOCAL : ble_cpu2 ? BLS_CPU2 : BLS_OFF;
    if (bc.failed) {
        bc_text(out, room, bc.msg, 0);
        return BLS_FAILED;
    }
#if BLE_CEN_PAIR
    if (ble_central_passkey() != BLE_NO_PASSKEY) {
        uint32_t k = ble_central_passkey(), i;
        if (room >= 7u) {
            for (i = 0; i < 6u; i++, k /= 10u)
                out[5u - i] = (char)('0' + k % 10u);
            out[6] = 0;
        }
        return BLS_PIN;
    }
    if (ble_central_pairing()) {
        bc_text(out, room, bc.name, 0);
        return BLS_PAIRING;
    }
#endif
    if (bc.phase == BC_LINK && ble_central_state() == BLE_CS_READY) {   /* (after the passkey and the pairing: a
                                                                          * device may ask for them once MIDI is up) */
        bc_text(out, room, bc.name, 0);
        return BLS_READY;
    }
    if (bc.phase == BC_PICK || bc.phase == BC_PEND || ((bc.phase == BC_TRY || bc.phase == BC_SCAN) && ble_ll_connected())) {
        bc_text(out, room, bc.name, 0);
        return BLS_CONNECTING;
    }
    if (bc.phase == BC_WAIT || bc.phase == BC_TRY || bc.phase == BC_SCAN) {
        ble_store_name(&ble_store, out);
        return BLS_SEARCH;
    }
    return BLS_IDLE;
}

/* the main loop (main.c): the scan reports, the attempts, a save due */
static void ble_task(void)
{
    uint8_t pdu[2 + 37], n;
    uint16_t rssi;
    uint32_t k;
    if (ble_save_due && (int32_t)(fm1_ms - ble_save_retry) >= 0 && autosave_quiet()) {   /* (a flash erase silences
                                               * the audio: only with nothing sounding, no key held, the transport
                                               * stopped; project.c) */
        if (ble_rec_save() == 0)
            ble_save_due = 0;
        else
            ble_save_retry = fm1_ms + 5000u;  /* (kept: tried again in 5 s, as settings_poll does) */
    }
    if (!ble_up || !ble_on)
        return;
    for (k = 0; k < 16u && (n = ble_ll_scan_take(pdu, &rssi)) != 0; k++) {
        if (ble_list)
            ble_scan_add(&ble_found, pdu, n, rssi, fm1_ms);
        bc_report(pdu, n);
    }
    if (fm1_ms - ble_age_ms >= 1000u) {
        ble_age_ms = fm1_ms;
        ble_scan_age(&ble_found, fm1_ms);
    }
    bc_poll();
}

#endif /* FELUCCA_BLE */
