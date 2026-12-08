/* SPDX-License-Identifier: GPL-3.0-only */
/* FMini-1's central-only build of Optimist's stack (BLE_ADVERTISE 0, firmware/src/ble/ble_cfg.h): the real stack
 * against a driver that counts what it is asked to do. Enabled, after a scan stops, after an attempt is cancelled and
 * after BLE OFF / ON, nothing ever advertises (a phone or computer can never connect to the FM-1); and a malformed
 * service response from a peripheral ends discovery instead of hanging the interrupt.
 *   cc -O1 -Wall -Wno-unused-function -o ble_central_only_test tests/ble_central_only_test.c */
#include <stdio.h>
#include <string.h>
#define BLE_CENTRAL 1
#define BLE_ADVERTISE 0
#define FELUCCA_BLE_HW 1                 /* (this file is the driver) */
#include "../firmware/src/ble/ble_stack.c"

static int adv_starts, scan_starts, scan_stops, init_starts, init_stops, fails;
#define CHECK(c) do { if (!(c)) { printf("ble_central_only_test.c:%d: FAIL: %s\n", __LINE__, #c); fails++; } } while (0)

BLE_API void ble_hw_adv_start(const struct ble_hw_adv *a) { (void)a; adv_starts++; }
BLE_API void ble_hw_adv_stop(void) {}
BLE_API void ble_hw_conn_start(const struct ble_hw_conn *c) { (void)c; }
BLE_API void ble_hw_conn_stop(void) {}
BLE_API void ble_hw_conn_update(const struct ble_hw_conn_upd *u) { (void)u; }
BLE_API void ble_hw_chmap_update(const uint8_t chm[5], uint16_t instant) { (void)chm, (void)instant; }
BLE_API void ble_hw_set_lengths(uint8_t max_tx, uint8_t max_rx) { (void)max_tx, (void)max_rx; }
BLE_API void ble_hw_tx_kick(void) {}
BLE_API uint8_t ble_hw_addr(uint8_t addr[6]) { memset(addr, 0xC1, 6); return 1; }
BLE_API uint32_t ble_hw_time_us(void) { return 0; }
BLE_API void ble_hw_rand(uint8_t *out, uint8_t n) { while (n--) *out++ = (uint8_t)n; }
BLE_API void ble_hw_scan_start(const struct ble_hw_scan *s) { (void)s; scan_starts++; }
BLE_API void ble_hw_scan_stop(void) { scan_stops++; }
BLE_API void ble_hw_init_start(const struct ble_hw_init *i) { (void)i; init_starts++; }
BLE_API void ble_hw_init_stop(void) { init_stops++; }

BLE_API int ble_app_midi_peek(uint32_t *pkt, uint32_t *t_ms) { (void)pkt, (void)t_ms; return 0; }
BLE_API void ble_app_midi_pop(void) {}
BLE_API void ble_app_midi_in(uint32_t pkt, uint16_t ts, uint16_t last_ts) { (void)pkt, (void)ts, (void)last_ts; }
BLE_API void ble_app_state(void) {}
BLE_API void ble_app_bond(const uint8_t rand[8], uint16_t ediv, const uint8_t ltk[16]) { (void)rand, (void)ediv, (void)ltk; }
BLE_API void ble_app_peer_id(const uint8_t irk[16], const uint8_t addr[6], uint8_t r) { (void)irk, (void)addr, (void)r; }
BLE_API void ble_app_central_keys(const struct ble_keys *k) { (void)k; }

int main(void)
{
    static const uint8_t me[6] = {1, 2, 3, 4, 5, 0xC6}, peer[6] = {9, 8, 7, 6, 5, 0xC4};
    struct ble_peer p;
    ble_init(me, 1);
    ble_enable(1);
    CHECK(adv_starts == 0);                                   /* enabled: quiet */
    ble_ll_scan(1);
    CHECK(scan_starts == 1 && adv_starts == 0);               /* the device list: scanning */
    ble_ll_scan(0);
    CHECK(scan_stops == 1 && adv_starts == 0);                /* the list closed: quiet again, not advertising */
    memset(&p, 0, sizeof p);
    memcpy(p.addr, peer, 6);
    p.addr_rand = 1;
    CHECK(ble_central_connect(&p) && init_starts == 1);
    ble_central_cancel();
    CHECK(init_stops == 1 && adv_starts == 0);                /* an attempt given up: quiet */
    ble_ll_scan(1);
    CHECK(ble_central_connect(&p));                           /* initiating from a scan */
    ble_central_cancel();
    ble_ll_scan(0);
    CHECK(adv_starts == 0);
    ble_enable(0);
    ble_enable(1);
    CHECK(adv_starts == 0);                                   /* OFF / ON */
    {                                         /* a malformed Read By Group Type Response (element length 0):
                                               * discovery fails (GATT) instead of looping in the interrupt */
        static const uint8_t bad[6] = {0x11, 0, 1, 0, 2, 0};
        bgc.st = G_SVC_GRP;
        gc_groups_rsp(bad, sizeof bad);
        CHECK(bgc.st == G_FAIL);
    }
    {                                         /* a malformed characteristics response ({0x09, 0x00}): fails too, rather
                                               * than waiting with no timer */
        static const uint8_t bad[2] = {0x09, 0x00};
        bgc.st = G_CHR;
        gc_chars_rsp(bad, sizeof bad);
        CHECK(bgc.st == G_FAIL);
    }
    {                                         /* bonded without MITM, the peer asks for MITM (Security Request), then refuses
                                               * with Insufficient Authentication: the passkey repair still runs */
        bcen.encrypted = 1;
        bcen.auth = 0;
        bcen.repair = 0;
        bcen.pairing = 0;
        bcen.mitm = 1;                        /* (what ble_central_sec_req sets for AuthReq MITM) */
        CHECK(bcen_secure(0x05) == 1 && bcen.repair && bcen.pairing);
        bcen.pairing = 0;
        CHECK(bcen_secure(0x05) == 0);        /* (once) */
    }
    {                                         /* the same, after READY: only a Security Request asking for MITM comes
                                               * (no ATT error, MIDI out is Write Without Response): the repair runs */
        bcen.encrypted = 1;
        bcen.auth = 0;
        bcen.repair = 0;
        bcen.pairing = 0;
        bcen.mitm = 0;
        ble_central_sec_req(0x05);            /* AuthReq: bonding + MITM */
        CHECK(bcen.repair && bcen.pairing);
    }
    {                                         /* a Security Request for MITM while the unauthenticated bond is still being
                                               * used to encrypt: once encrypted, the repair runs (not GATT) */
        bcen.encrypted = 0;
        bcen.auth = 0;
        bcen.repair = 0;
        bcen.pairing = 0;
        bcen.mitm = 1;
        bcen.peer.sec = 0;
        ble_central_encrypted();
        CHECK(bcen.encrypted && bcen.repair && bcen.pairing);
    }
    if (fails) {
        printf("ble_central_only_test: %d failed\n", fails);
        return 1;
    }
    puts("ble_central_only_test: central only, never advertising (enabled, a scan stopped, an attempt cancelled, OFF / ON): OK");
    return 0;
}
