/**
 * @file pxl_mqtt.h
 * @brief An MQTT 3.1.1 client for Pixlpal apps, on the App API's TCP connections (0.8): connect (with a user name and
 *        password if the broker wants them), subscribe, receive and publish (QoS 0; QoS 1 messages it receives are
 *        acknowledged), and keep the connection alive. Nothing waits: call pxl_mqtt_poll often (every frame, or every
 *        50-200 ms), and it moves on and hands each message it receives to your function. Plain TCP only (port 1883):
 *        for a broker on the owner's network, or one listed in app.json's "net". Header only: include it in one or
 *        more files.
 *
 *     static pxl_mqtt_t m;
 *     static void got(void* ctx, const char* topic, int topicLen, const uint8_t* payload, int len){ ... }
 *     pxl_mqtt_start(&m, "192.168.1.40", 1883, "pixlpal-solar", "", "", 30, got, 0);
 *     // in the loop:
 *     if (pxl_mqtt_poll(&m, pxl_millis()) == PXL_MQTT_UP && !subscribed) subscribed = pxl_mqtt_subscribe(&m, "solar/#");
 */
#ifndef PXL_MQTT_H
#define PXL_MQTT_H

#include "pixlpal.h"

#define PXL_MQTT_RX     4096        /* the largest message it takes (bigger ones are skipped) */
#define PXL_MQTT_TX     768         /* what it can have waiting to go out */

enum {
    PXL_MQTT_IDLE = 0, PXL_MQTT_CONNECTING = 1, PXL_MQTT_HELLO = 2, PXL_MQTT_UP = 3,
    PXL_MQTT_ERR_TCP = -1,          /* the connection failed or closed: tcpError says why (PXL_TCP_*) */
    PXL_MQTT_ERR_REFUSED = -2,      /* the broker refused: refusal is its code (4: wrong user or password, 5: not allowed) */
    PXL_MQTT_ERR_SILENT = -3,       /* no answer to the hello, or to pings */
    PXL_MQTT_ERR_PROTOCOL = -4      /* it sent something that isn't MQTT */
};

typedef void (*pxl_mqtt_message_fn)(void* ctx, const char* topic, int topicLen, const uint8_t* payload, int length);

typedef struct {
    int state, tcp, tcpError, refusal;
    char host[64], client[32], user[64], pass[96];
    int port, keepalive;
    pxl_mqtt_message_fn onMessage;
    void* ctx;
    uint8_t rx[PXL_MQTT_RX];
    int rxLen, skip;                /* skip: bytes of a too-big message still to drop */
    uint8_t tx[PXL_MQTT_TX];
    int txLen;
    uint32_t startedMs, lastOutMs, lastInMs, pingAtMs;
    uint16_t nextId;
    uint32_t received, dropped;
} pxl_mqtt_t;

/* Writing a packet --------------------------------------------------------------------------------------------------- */
static inline int pxl_mqtt__varlen(uint8_t* p, int n){
    int k = 0;
    do { uint8_t b = (uint8_t)(n % 128); n /= 128; if (n) b |= 0x80; p[k++] = b; } while (n && k < 4);
    return k;
}
static inline int pxl_mqtt__str(uint8_t* p, const char* s){
    int n = 0;
    while (s[n]) n++;
    p[0] = (uint8_t)(n >> 8); p[1] = (uint8_t)n;
    for (int i = 0; i < n; i++) p[2 + i] = (uint8_t)s[i];
    return n + 2;
}
static inline int pxl_mqtt__len(const char* s){ int n = 0; while (s[n]) n++; return n; }

/* Queues a packet (type byte, then body). 0 if it doesn't fit. */
static inline int pxl_mqtt__queue(pxl_mqtt_t* m, uint8_t type, const uint8_t* body, int n){
    uint8_t head[5];
    head[0] = type;
    const int h = 1 + pxl_mqtt__varlen(head + 1, n);
    if (m->txLen + h + n > PXL_MQTT_TX) return 0;
    for (int i = 0; i < h; i++) m->tx[m->txLen++] = head[i];
    for (int i = 0; i < n; i++) m->tx[m->txLen++] = body[i];
    return 1;
}
static inline void pxl_mqtt__flush(pxl_mqtt_t* m, uint32_t now){
    while (m->txLen > 0){
        const int r = pxl_tcp_send(m->tcp, m->tx, m->txLen);
        if (r <= 0) return;                     /* no room now (or closed: the poll sees it) */
        for (int i = r; i < m->txLen; i++) m->tx[i - r] = m->tx[i];
        m->txLen -= r;
        m->lastOutMs = now;
    }
}

/* Starts connecting. The strings are copied. keepalive: seconds (10-600). */
static inline void pxl_mqtt_start(pxl_mqtt_t* m, const char* host, int port, const char* client, const char* user,
                                  const char* pass, int keepalive, pxl_mqtt_message_fn fn, void* ctx){
    if (m->tcp > 0) pxl_tcp_close(m->tcp);
    __builtin_memset(m, 0, sizeof(*m));
    for (int i = 0; host && host[i] && i < (int)sizeof(m->host) - 1; i++) m->host[i] = host[i];
    for (int i = 0; client && client[i] && i < (int)sizeof(m->client) - 1; i++) m->client[i] = client[i];
    for (int i = 0; user && user[i] && i < (int)sizeof(m->user) - 1; i++) m->user[i] = user[i];
    for (int i = 0; pass && pass[i] && i < (int)sizeof(m->pass) - 1; i++) m->pass[i] = pass[i];
    m->port = port > 0 ? port : 1883;
    m->keepalive = keepalive < 10 ? 10 : keepalive > 600 ? 600 : keepalive;
    m->onMessage = fn;
    m->ctx = ctx;
    m->nextId = 1;
    m->startedMs = pxl_millis();
    m->tcp = pxl_tcp_open(m->host, m->port);
    if (m->tcp > 0) m->state = PXL_MQTT_CONNECTING;
    else { m->state = PXL_MQTT_ERR_TCP; m->tcpError = m->tcp; m->tcp = 0; }
}

static inline void pxl_mqtt_stop(pxl_mqtt_t* m){
    if (m->tcp > 0){
        if (m->state == PXL_MQTT_UP){ m->txLen = 0; const uint8_t bye[2] = {0xE0, 0}; pxl_tcp_send(m->tcp, bye, 2); }
        pxl_tcp_close(m->tcp);
    }
    m->tcp = 0;
    m->state = PXL_MQTT_IDLE;
}

static inline void pxl_mqtt__fail(pxl_mqtt_t* m, int why){
    if (m->tcp > 0) pxl_tcp_close(m->tcp);
    m->tcp = 0;
    m->state = why;
}

/* Subscribes to a topic (wildcards + and # work), QoS 0. 1 if it was sent. */
static inline int pxl_mqtt_subscribe(pxl_mqtt_t* m, const char* topic){
    if (m->state != PXL_MQTT_UP) return 0;
    uint8_t b[300];
    const int n = pxl_mqtt__len(topic);
    if (n > 290) return 0;
    const uint16_t id = m->nextId ? m->nextId : 1;
    m->nextId = (uint16_t)(id + 1) ? (uint16_t)(id + 1) : 1;
    int k = 0;
    b[k++] = (uint8_t)(id >> 8); b[k++] = (uint8_t)id;
    k += pxl_mqtt__str(b + k, topic);
    b[k++] = 0;                                         /* QoS 0 */
    if (!pxl_mqtt__queue(m, 0x82, b, k)) return 0;
    pxl_mqtt__flush(m, pxl_millis());
    return 1;
}

/* Publishes, QoS 0. 1 if it was queued. */
static inline int pxl_mqtt_publish(pxl_mqtt_t* m, const char* topic, const void* payload, int length, int retain){
    if (m->state != PXL_MQTT_UP) return 0;
    uint8_t b[PXL_MQTT_TX];
    const int tn = pxl_mqtt__len(topic);
    if (2 + tn + length > (int)sizeof(b) - 8) return 0;
    int k = pxl_mqtt__str(b, topic);
    for (int i = 0; i < length; i++) b[k++] = ((const uint8_t*)payload)[i];
    if (!pxl_mqtt__queue(m, (uint8_t)(0x30 | (retain ? 1 : 0)), b, k)) return 0;
    pxl_mqtt__flush(m, pxl_millis());
    return 1;
}

/* Reading packets ---------------------------------------------------------------------------------------------------- */
/* A whole packet at the start of rx: its length (head and body), 0 if not all here yet, -1 if it isn't MQTT. *body:
 * where its body starts, *bodyLen its length. */
static inline int pxl_mqtt__packet(const uint8_t* p, int n, int* body, int* bodyLen){
    if (n < 2) return 0;
    int len = 0, mul = 1, k = 1;
    for (;;){
        if (k >= n) return 0;
        const uint8_t b = p[k++];
        len += (b & 127) * mul;
        if (!(b & 128)) break;
        mul *= 128;
        if (k > 4) return -1;
    }
    *body = k; *bodyLen = len;
    return n - k >= len ? k + len : (k + len > PXL_MQTT_RX ? -(k + len) - 1 : 0);
}

static inline void pxl_mqtt__handle(pxl_mqtt_t* m, const uint8_t* p, int body, int len, uint32_t now){
    const uint8_t type = p[0] >> 4;
    const uint8_t* b = p + body;
    if (type == 2){                                     /* CONNACK */
        if (len < 2){ pxl_mqtt__fail(m, PXL_MQTT_ERR_PROTOCOL); return; }
        if (b[1] != 0){ m->refusal = b[1]; pxl_mqtt__fail(m, PXL_MQTT_ERR_REFUSED); return; }
        m->state = PXL_MQTT_UP;
    } else if (type == 3){                              /* PUBLISH */
        const int qos = (p[0] >> 1) & 3;
        if (len < 2) return;
        const int tl = b[0] << 8 | b[1];
        int at = 2 + tl;
        if (at > len) return;
        uint16_t id = 0;
        if (qos){ if (at + 2 > len) return; id = (uint16_t)(b[at] << 8 | b[at + 1]); at += 2; }
        m->received++;
        if (m->onMessage) m->onMessage(m->ctx, (const char*)(b + 2), tl, b + at, len - at);
        if (qos == 1){ const uint8_t ack[2] = {(uint8_t)(id >> 8), (uint8_t)id}; pxl_mqtt__queue(m, 0x40, ack, 2); }
    }
    /* SUBACK, PUBACK, PINGRESP: the time it was heard is enough. */
    (void)now;
}

/* Moves the client on: connects, reads what has arrived, keeps the connection alive. Returns its state. */
static inline int pxl_mqtt_poll(pxl_mqtt_t* m, uint32_t now){
    if (m->state <= PXL_MQTT_IDLE) return m->state;
    const int st = pxl_tcp_state(m->tcp);
    if (st < 0){ m->tcpError = st; pxl_mqtt__fail(m, PXL_MQTT_ERR_TCP); return m->state; }
    if (st == PXL_TCP_CONNECTING) return m->state;
    if (m->state == PXL_MQTT_CONNECTING){
        /* CONNECT: protocol "MQTT" level 4, a clean session, the keepalive, the client id, then user and password. */
        uint8_t b[256];
        int k = pxl_mqtt__str(b, "MQTT");
        b[k++] = 4;
        uint8_t flags = 0x02;
        if (m->user[0]) flags |= 0x80;
        if (m->user[0] && m->pass[0]) flags |= 0x40;
        b[k++] = flags;
        b[k++] = (uint8_t)(m->keepalive >> 8); b[k++] = (uint8_t)m->keepalive;
        k += pxl_mqtt__str(b + k, m->client[0] ? m->client : "pixlpal");
        if (flags & 0x80) k += pxl_mqtt__str(b + k, m->user);
        if (flags & 0x40) k += pxl_mqtt__str(b + k, m->pass);
        m->txLen = 0;
        pxl_mqtt__queue(m, 0x10, b, k);
        m->state = PXL_MQTT_HELLO;
        m->lastInMs = now;
    }
    pxl_mqtt__flush(m, now);
    /* What has arrived. A message too big for rx is read into a sink and dropped. */
    for (int rounds = 0; rounds < 8 && m->tcp > 0; rounds++){
        uint8_t sink[256];
        uint8_t* to = m->rx + m->rxLen;
        int room = PXL_MQTT_RX - m->rxLen;
        if (m->skip){ to = sink; room = m->skip < (int)sizeof(sink) ? m->skip : (int)sizeof(sink); }
        if (room <= 0) break;
        const int r = pxl_tcp_recv(m->tcp, to, room);
        if (r < 0){ m->tcpError = r; pxl_mqtt__fail(m, PXL_MQTT_ERR_TCP); return m->state; }
        if (r == 0) break;
        m->lastInMs = now;
        if (m->skip){ m->skip -= r; continue; }
        m->rxLen += r;
        for (;;){
            int body = 0, len = 0;
            const int whole = pxl_mqtt__packet(m->rx, m->rxLen, &body, &len);
            if (whole == 0) break;
            if (whole < -1){                            /* too big for rx: drop it */
                const int total = -whole - 1;
                m->skip = total - m->rxLen;
                m->rxLen = 0;
                m->dropped++;
                break;
            }
            if (whole < 0){ pxl_mqtt__fail(m, PXL_MQTT_ERR_PROTOCOL); return m->state; }
            pxl_mqtt__handle(m, m->rx, body, len, now);
            if (m->state < 0) return m->state;
            for (int i = whole; i < m->rxLen; i++) m->rx[i - whole] = m->rx[i];
            m->rxLen -= whole;
        }
    }
    // Alive: no answer to the hello in 10 s fails; a ping when quiet; no answer to it in a keepalive fails.
    if (m->state == PXL_MQTT_HELLO && now - m->lastInMs > 10000){ pxl_mqtt__fail(m, PXL_MQTT_ERR_SILENT); return m->state; }
    if (m->state == PXL_MQTT_UP){
        const uint32_t ka = (uint32_t)m->keepalive * 1000;
        if (now - m->lastOutMs > ka / 2 && (!m->pingAtMs || now - m->pingAtMs > ka / 2)){
            const uint8_t none[1] = {0};
            if (pxl_mqtt__queue(m, 0xC0, none, 0)) m->pingAtMs = now;
        }
        if (now - m->lastInMs > ka + ka / 2){ pxl_mqtt__fail(m, PXL_MQTT_ERR_SILENT); return m->state; }
    }
    pxl_mqtt__flush(m, now);
    return m->state;
}

/* A message's payload as a number: "1234.5", or JSON with a "value" field ({"value": 1234.5}, as Victron's GX
 * devices send). NaN-free: returns 0 with *ok 0 if it isn't one. */
static inline float pxl_mqtt_number(const uint8_t* p, int n, int* ok){
    char t[64];
    int k = 0;
    const char* v = 0;
    /* {"value": ...}: start after "value": */
    for (int i = 0; i + 7 <= n; i++){
        if (p[i] == '"' && i + 7 <= n && p[i + 1] == 'v' && p[i + 2] == 'a' && p[i + 3] == 'l' && p[i + 4] == 'u' && p[i + 5] == 'e' && p[i + 6] == '"'){
            int j = i + 7;
            while (j < n && (p[j] == ' ' || p[j] == ':')) j++;
            v = (const char*)p + j;
            n -= j;
            break;
        }
    }
    const uint8_t* s = v ? (const uint8_t*)v : p;
    while (n > 0 && (*s == ' ' || *s == '"')){ s++; n--; }
    while (k < n && k < (int)sizeof(t) - 1 && ((s[k] >= '0' && s[k] <= '9') || s[k] == '-' || s[k] == '+' || s[k] == '.' || s[k] == 'e' || s[k] == 'E')){ t[k] = (char)s[k]; k++; }
    t[k] = 0;
    if (!k || (k == 1 && (t[0] == '-' || t[0] == '.'))){ if (ok) *ok = 0; return 0; }
    /* A small decimal reader (no C library needed). */
    int i = 0, neg = 0;
    if (t[i] == '-' || t[i] == '+'){ neg = t[i] == '-'; i++; }
    double whole = 0, frac = 0, scale = 1;
    while (t[i] >= '0' && t[i] <= '9'){ whole = whole * 10 + (t[i] - '0'); i++; }
    if (t[i] == '.'){ i++; while (t[i] >= '0' && t[i] <= '9'){ frac = frac * 10 + (t[i] - '0'); scale *= 10; i++; } }
    double r = whole + frac / scale;
    if (t[i] == 'e' || t[i] == 'E'){
        i++;
        int en = 0, eneg = 0;
        if (t[i] == '-' || t[i] == '+'){ eneg = t[i] == '-'; i++; }
        while (t[i] >= '0' && t[i] <= '9'){ en = en * 10 + (t[i] - '0'); i++; }
        while (en-- > 0) r = eneg ? r / 10 : r * 10;
    }
    if (ok) *ok = 1;
    return (float)(neg ? -r : r);
}

#endif
