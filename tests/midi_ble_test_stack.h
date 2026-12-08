/* SPDX-License-Identifier: GPL-3.0-only */
/* tests/midi_ble_test.c: what firmware/src/midi_ble.c takes from the BLE stack and the radio, scriptable (MIDI_BLE_FAKE_STACK).
 * The pure parts are the real ones: the scan table (ble_scan.c), the device store (ble_store.c), the VM reader (ble_vm.c). */
#include "../firmware/src/ble/ble_cfg.h"
#include "../firmware/src/ble/ble.h"
#include "../firmware/src/ble/ble_util.h"
#include "../firmware/src/ble/ble_scan.c"
#include "../firmware/src/ble/ble_store.c"
#include "../firmware/src/ble/ble_vm.c"

static struct {
    uint32_t inits, starts, connects, cancels;
    int enabled, scan, initiating, ready, resolves;
    uint8_t state, fail, code;
    uint32_t passkey;
    struct ble_peer peer;
    struct ble_keys keys;
    struct ble_rf_trims trims;
    uint8_t rq[16][2 + 37], rn[16];
    uint16_t rrssi[16];
    uint32_t rw, rr;
} fk;

static void fk_report(const uint8_t *pdu, uint8_t n, uint16_t rssi)
{
    memcpy(fk.rq[fk.rw % 16u], pdu, n);
    fk.rn[fk.rw % 16u] = n;
    fk.rrssi[fk.rw % 16u] = rssi;
    fk.rw++;
}
static void ble_init(const uint8_t addr[6], uint8_t addr_random) { (void)addr, (void)addr_random; fk.inits++; }
static void ble_enable(int on)
{
    fk.enabled = on;
    if (!on) {
        fk.state = BLE_CS_IDLE;
        fk.initiating = 0;
        fk.ready = 0;
    }
}
static int ble_midi_ready(void) { return fk.ready; }
static int ble_connected(void) { return fk.state != BLE_CS_IDLE; }
static int ble_central_connect(const struct ble_peer *p)
{
    if (!fk.enabled)
        return 0;
    fk.peer = *p;
    fk.connects++;
    fk.initiating = 1;
    fk.state = BLE_CS_CONNECTING;       /* (the stack: CONNECTING from the first initiating on) */
    return 1;
}
static int ble_ll_initiating(void);
static void ble_central_cancel(void)     /* initiating stops at once (IDLE); a link up only starts to close (the test ends it) */
{
    fk.cancels++;
    if (ble_ll_initiating()) {
        fk.initiating = 0;
        fk.state = BLE_CS_IDLE;
    }
}
static uint8_t ble_central_state(void) { return fk.state; }
static uint8_t ble_central_fail(void) { return fk.fail; }
static uint8_t ble_central_code(void) { return fk.code; }
static int ble_central_pairing(void) { return 0; }
static int ble_central_prompted(void) { return 0; }
static uint32_t ble_central_passkey(void) { return fk.passkey; }
static int ble_rpa_resolve(const uint8_t irk[16], const uint8_t addr[6]) { (void)irk, (void)addr; return fk.resolves; }
static void ble_ll_scan(int on) { fk.scan = on; }
static uint8_t ble_ll_scan_take(uint8_t *pdu, uint16_t *rssi)
{
    uint8_t n;
    if (fk.rr == fk.rw)
        return 0;
    n = fk.rn[fk.rr % 16u];
    memcpy(pdu, fk.rq[fk.rr % 16u], n);
    *rssi = fk.rrssi[fk.rr % 16u];
    fk.rr++;
    return n;
}
static int ble_ll_initiating(void) { return fk.initiating && fk.state == BLE_CS_CONNECTING; }   /* (a link up: no more) */
static int ble_ll_connected(void) { return fk.state == BLE_CS_SETUP || fk.state == BLE_CS_READY; }   /* (a link up) */
static uint8_t ble_hw_addr(uint8_t addr[6]) { memset(addr, 0xC1, 6); return 1; }
static void ble_hw_wl82_attach(void) {}
static void ble_hw_wl82_start(const struct ble_rf_trims *t) { fk.starts++; fk.trims = *t; }
static void fm1_ble_irqs_hold(int hold) { (void)hold; }
