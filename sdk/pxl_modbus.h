/**
 * @file pxl_modbus.h
 * @brief Reading Modbus registers for Pixlpal apps, on the App API's TCP connections (0.8):
 *   - Modbus TCP (port 502), as inverters, meters and gateways speak it (SunSpec devices among them);
 *   - Modbus through a Solarman data logger stick (port 8899, its "V5" frames), as Deye, Sunsynk, Sofar and many other
 *     inverters with a Solarman Wi-Fi stick answer on the owner's network, without the cloud.
 * A read waits for its answer, so it takes a wait function: pxl_yield or pxl_task_wait in an app of its own, or one
 * of yours that waits (in a compat app's worker, vTaskDelay). It returns 0 when the app is closing: the read stops.
 * Header only.
 *
 *     int h = pxl_tcp_open("192.168.1.30", 502);
 *     if (pxl_tcp_wait_open(h, 8000, pxl_task_wait) == PXL_TCP_OPEN){
 *         uint16_t r[2];
 *         if (pxl_modbus_read(h, 1, PXL_MODBUS_HOLDING, 40000, 2, r, 3000, pxl_task_wait) == 0) ...   // "SunS"?
 *     }
 */
#ifndef PXL_MODBUS_H
#define PXL_MODBUS_H

#include "pixlpal.h"

#define PXL_MODBUS_HOLDING      3       /* function 3: read holding registers */
#define PXL_MODBUS_INPUT        4       /* function 4: read input registers */
#define PXL_MODBUS_MAX          120     /* registers one read may ask for */

enum {
    PXL_MODBUS_OK = 0,
    PXL_MODBUS_TIMEOUT = -1,            /* no answer in time */
    PXL_MODBUS_CLOSED = -2,             /* the connection closed or broke */
    PXL_MODBUS_BAD_ANSWER = -3,         /* an answer that doesn't fit the question */
    PXL_MODBUS_STOPPED = -4,            /* the app is closing */
    PXL_MODBUS_ARGS = -5,
    PXL_MODBUS_EXCEPTION = -100         /* the device said no: -100 - its exception code (2: no such register) */
};

typedef int (*pxl_wait_fn)(int ms);

/** Waits until a connection is open: PXL_TCP_OPEN, or why not (PXL_TCP_*, PXL_TCP_TIMEOUT if timeoutMs passed). */
static inline int pxl_tcp_wait_open(int h, int timeoutMs, pxl_wait_fn wait){
    const uint32_t start = pxl_millis();
    for (;;){
        const int st = pxl_tcp_state(h);
        if (st != PXL_TCP_CONNECTING) return st;
        if ((int)(pxl_millis() - start) > timeoutMs) return PXL_TCP_TIMEOUT;
        if (!wait(20)) return PXL_TCP_CLOSED;
    }
}

/* Sends all of it (a few tries if the network is busy). */
static inline int pxl_modbus__send(int h, const uint8_t* p, int n, pxl_wait_fn wait){
    int sent = 0, tries = 0;
    while (sent < n){
        const int r = pxl_tcp_send(h, p + sent, n - sent);
        if (r < 0) return PXL_MODBUS_CLOSED;
        if (r == 0){ if (++tries > 50) return PXL_MODBUS_TIMEOUT; if (!wait(10)) return PXL_MODBUS_STOPPED; }
        sent += r;
    }
    return PXL_MODBUS_OK;
}
/* Drops anything left over from before (a late answer). */
static inline int pxl_modbus__drain(int h){
    uint8_t junk[128];
    for (int i = 0; i < 16; i++){
        const int r = pxl_tcp_recv(h, junk, sizeof(junk));
        if (r < 0) return PXL_MODBUS_CLOSED;
        if (r == 0) return PXL_MODBUS_OK;
    }
    return PXL_MODBUS_OK;
}

static inline uint16_t pxl_modbus_crc(const uint8_t* p, int n){
    uint16_t crc = 0xFFFF;
    for (int i = 0; i < n; i++){
        crc ^= p[i];
        for (int b = 0; b < 8; b++) crc = (crc & 1) ? (uint16_t)((crc >> 1) ^ 0xA001) : (uint16_t)(crc >> 1);
    }
    return crc;
}

/** Reads @p count registers from @p addr (as the device numbers them, from 0) with function 3 or 4, Modbus TCP. */
static inline int pxl_modbus_read(int h, uint8_t unit, uint8_t function, uint16_t addr, uint16_t count, uint16_t* out,
                                  int timeoutMs, pxl_wait_fn wait){
    static uint16_t transaction = 0;
    if (!count || count > PXL_MODBUS_MAX || (function != 3 && function != 4)) return PXL_MODBUS_ARGS;
    if (pxl_modbus__drain(h) < 0) return PXL_MODBUS_CLOSED;
    const uint16_t id = ++transaction;
    const uint8_t q[12] = {(uint8_t)(id >> 8), (uint8_t)id, 0, 0, 0, 6, unit, function, (uint8_t)(addr >> 8), (uint8_t)addr,
                           (uint8_t)(count >> 8), (uint8_t)count};
    int r = pxl_modbus__send(h, q, 12, wait);
    if (r) return r;
    uint8_t a[9 + 2 * PXL_MODBUS_MAX];
    int got = 0;
    const uint32_t start = pxl_millis();
    for (;;){
        const int n = pxl_tcp_recv(h, a + got, (int)sizeof(a) - got);
        if (n < 0) return PXL_MODBUS_CLOSED;
        got += n;
        if (got >= 9){
            const int len = a[4] << 8 | a[5];                   /* bytes after the length field */
            if (got >= 6 + len){
                if ((a[0] << 8 | a[1]) != id || a[6] != unit){ got = 0; continue; }     /* someone else's: wait on */
                if (a[7] == (function | 0x80)) return PXL_MODBUS_EXCEPTION - a[8];
                if (a[7] != function || a[8] != 2 * count || len < 3 + 2 * count) return PXL_MODBUS_BAD_ANSWER;
                for (int i = 0; i < count; i++) out[i] = (uint16_t)(a[9 + 2 * i] << 8 | a[10 + 2 * i]);
                return PXL_MODBUS_OK;
            }
        }
        if ((int)(pxl_millis() - start) > timeoutMs) return PXL_MODBUS_TIMEOUT;
        if (n == 0 && !wait(15)) return PXL_MODBUS_STOPPED;
    }
}

/* Solarman V5 ------------------------------------------------------------------------------------------------------ */
/* A frame: A5, length (LE, of the payload), 10 and a control code (45 a request, 15 its answer), a sequence number,
 * the logger's serial number (LE); the payload (a request: frame type 02, sensor type, three times: 15 bytes; an
 * answer: 14 bytes), then the Modbus RTU frame; a checksum (the sum of all bytes but the first and the last two), 15.
 * The logger also sends its own frames (heartbeats, 47 and others), which want an answer with the time. */
static inline uint8_t pxl_solarman__sum(const uint8_t* p, int from, int to){
    uint32_t s = 0;
    for (int i = from; i < to; i++) s += p[i];
    return (uint8_t)s;
}
static inline void pxl_solarman__header(uint8_t* f, int length, uint8_t control, uint8_t seq0, uint8_t seq1, uint32_t serial){
    f[0] = 0xA5; f[1] = (uint8_t)length; f[2] = (uint8_t)(length >> 8); f[3] = 0x10; f[4] = control;
    f[5] = seq0; f[6] = seq1;
    f[7] = (uint8_t)serial; f[8] = (uint8_t)(serial >> 8); f[9] = (uint8_t)(serial >> 16); f[10] = (uint8_t)(serial >> 24);
}
static inline int pxl_solarman__reply_time(int h, const uint8_t* frame, uint32_t serial, pxl_wait_fn wait){
    uint8_t f[23];
    pxl_solarman__header(f, 10, (uint8_t)(frame[4] - 0x30), (uint8_t)(frame[5] + 1), frame[6], serial);
    pxl_time_t t;
    pxl_time(&t);
    const uint32_t now = (uint32_t)t.unix;
    f[11] = 0x00; f[12] = 0x01;
    f[13] = (uint8_t)now; f[14] = (uint8_t)(now >> 8); f[15] = (uint8_t)(now >> 16); f[16] = (uint8_t)(now >> 24);
    f[17] = f[18] = f[19] = f[20] = 0;
    f[21] = pxl_solarman__sum(f, 1, 21);
    f[22] = 0x15;
    return pxl_modbus__send(h, f, 23, wait);
}

/** As pxl_modbus_read, through a Solarman logger stick: @p serial is the stick's serial number (on its label, or in
 *  the Solarman app: "Logger SN"), not the inverter's. */
static inline int pxl_solarman_read(int h, uint32_t serial, uint8_t unit, uint8_t function, uint16_t addr, uint16_t count,
                                    uint16_t* out, int timeoutMs, pxl_wait_fn wait){
    static uint8_t sequence = 0;
    if (!count || count > PXL_MODBUS_MAX || (function != 3 && function != 4)) return PXL_MODBUS_ARGS;
    if (pxl_modbus__drain(h) < 0) return PXL_MODBUS_CLOSED;
    if (!sequence) sequence = (uint8_t)(1 + pxl_random() % 254);
    sequence = (uint8_t)(sequence + 1);
    if (!sequence) sequence = 1;
    const uint8_t seq = sequence;
    uint8_t f[11 + 15 + 8 + 2];
    pxl_solarman__header(f, 15 + 8, 0x45, seq, 0, serial);
    f[11] = 0x02;
    for (int i = 12; i < 26; i++) f[i] = 0;
    uint8_t* rtu = f + 26;
    rtu[0] = unit; rtu[1] = function; rtu[2] = (uint8_t)(addr >> 8); rtu[3] = (uint8_t)addr; rtu[4] = (uint8_t)(count >> 8); rtu[5] = (uint8_t)count;
    const uint16_t crc = pxl_modbus_crc(rtu, 6);
    rtu[6] = (uint8_t)crc; rtu[7] = (uint8_t)(crc >> 8);
    f[34] = pxl_solarman__sum(f, 1, 34);
    f[35] = 0x15;
    int r = pxl_modbus__send(h, f, 36, wait);
    if (r) return r;
    uint8_t a[11 + 14 + 5 + 2 * PXL_MODBUS_MAX + 8];
    int got = 0;
    const uint32_t start = pxl_millis();
    for (;;){
        const int n = pxl_tcp_recv(h, a + got, (int)sizeof(a) - got);
        if (n < 0) return PXL_MODBUS_CLOSED;
        got += n;
        // Frames, one after another.
        while (got > 0){
            if (a[0] != 0xA5){                                  /* not a frame start: drop a byte */
                for (int i = 1; i < got; i++) a[i - 1] = a[i];
                got--;
                continue;
            }
            if (got < 11) break;
            const int total = 11 + (a[1] | a[2] << 8) + 2;
            if (total > (int)sizeof(a)){ got = 0; break; }
            if (got < total) break;
            const int ok = a[total - 1] == 0x15 && a[total - 2] == pxl_solarman__sum(a, 1, total - 2);
            const uint8_t control = a[4];
            if (ok && control == 0x15 && a[5] == seq && total >= 25 + 5){
                const uint8_t* m = a + 25;
                const int mn = total - 2 - 25;
                if (m[1] == (function | 0x80)) return PXL_MODBUS_EXCEPTION - m[2];
                if (m[0] != unit || m[1] != function || m[2] != 2 * count || mn < 3 + 2 * count + 2) return PXL_MODBUS_BAD_ANSWER;
                const uint16_t c = (uint16_t)(m[3 + 2 * count] | m[4 + 2 * count] << 8);
                if (c != pxl_modbus_crc(m, 3 + 2 * count)) return PXL_MODBUS_BAD_ANSWER;
                for (int i = 0; i < count; i++) out[i] = (uint16_t)(m[3 + 2 * i] << 8 | m[4 + 2 * i]);
                return PXL_MODBUS_OK;
            }
            if (ok && (control == 0x41 || control == 0x42 || control == 0x43 || control == 0x47 || control == 0x48))
                pxl_solarman__reply_time(h, a, serial, wait);
            for (int i = total; i < got; i++) a[i - total] = a[i];
            got -= total;
        }
        if ((int)(pxl_millis() - start) > timeoutMs) return PXL_MODBUS_TIMEOUT;
        if (n == 0 && !wait(15)) return PXL_MODBUS_STOPPED;
    }
}

/* Registers as numbers. */
static inline int16_t pxl_modbus_s16(uint16_t r){ return (int16_t)r; }
static inline uint32_t pxl_modbus_u32(const uint16_t* r){ return (uint32_t)r[0] << 16 | r[1]; }      /* high word first */
static inline int32_t pxl_modbus_s32(const uint16_t* r){ return (int32_t)pxl_modbus_u32(r); }

#endif
