/**
 * QR Codes: big, scannable QR codes on Pixlpal. Up to eight saved codes, each a web link, text, Wi-Fi (join without
 * typing), a contact card (vCard), an email, a phone call, a text message, a WhatsApp chat or a place on a map, with
 * an optional caption. The knob turns between them (or they take turns); a click shows the code alone, centred. A
 * link sent from the phone's "Show a Code Now" shows for five minutes without being saved.
 *
 * Codes are made on Pixlpal (Project Nayuki's encoder, MIT), up to version 10 so every module is at least 2 x 2 LEDs:
 * a phone's camera reads that from across a desk. No internet. Saved in "qrcSave"; Wi-Fi passwords never go back to
 * the phone.
 */
#include "mtb_engine.h"
#include "mtb_ble.h"
#include "mtb_kit_json.h"
#include "mtb_kit_ui.h"
#include "esp_heap_caps.h"
#include "qrcodegen.h"
#include "qrc_Mobile_Ui.h"
#include <ctype.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define W               256
#define H               128
#define NVS_KEY         "qrcSave"
#define SAVE_MAGIC      0x51524301u
#define SLOTS           8
#define QR_MAX_VER      10              // 57 modules: (57 + 4) x 2 = 122 px, the most that fits at 2 LEDs a module
#define PAYLOAD_MAX     480
#define QUICK_MS        (5u * 60u * 1000u)

enum : uint8_t { QRC_LINK = 0, QRC_TEXT, QRC_WIFI, QRC_CONTACT, QRC_EMAIL, QRC_CALL, QRC_SMS, QRC_WHATSAPP, QRC_PLACE, QRC_TYPE_COUNT };

struct Qrc_Code_t {
    uint8_t type, security, used, spare;
    char label[40];
    char a[160];                // link, text, network, name, address to, number, place
    char b[96];                 // password, phone, subject, message
    char c[96];                 // email, body
};

struct Qrc_Save_t {
    uint32_t magic;
    uint8_t editing, layout, rotate, theme, ecc, showPassword, spare[2];
    Qrc_Code_t codes[SLOTS];
};

EXT_RAM_BSS_ATTR TaskHandle_t qrCodes_Task_H = NULL;
static void qrCodes_App_Task(void* dApplication);
static void qrc_Values(JsonObject values);

EXT_RAM_BSS_ATTR Mtb_Applications_FullScreen* qrCodes_App;
Mtb_Applications* qrCodes_App_GetInstance(){
    if (!qrCodes_App){
        qrCodes_App = new Mtb_Applications_FullScreen(qrCodes_App_Task, &qrCodes_Task_H, "QR Codes", {0,0}, 8192);
        qrCodes_App->mtb_App_Set_Mobile_UI(QRC_UI_MANIFEST, QRC_UI_API, nullptr, qrc_Values);
    }
    return qrCodes_App;
}
MTB_REGISTER_APP(qrCodes_App, 0, 0)      // the catalogue gives the app its number

static EXT_RAM_BSS_ATTR Qrc_Save_t save;
static portMUX_TYPE lock = portMUX_INITIALIZER_UNLOCKED;
static volatile bool appOpen = false, changed = false, saveNeeded = false;
static volatile int8_t showing = 0;             // the code on the screen
static char quick[200];                         // "Show a Code Now"
static volatile uint32_t quickSince = 0;
static volatile bool quickOn = false;

// The code on the screen, made again when it changes.
static uint8_t qr[qrcodegen_BUFFER_LEN_FOR_VERSION(QR_MAX_VER)];
static uint8_t qrTemp[qrcodegen_BUFFER_LEN_FOR_VERSION(QR_MAX_VER)];
static bool qrOk = false;

static void clean(Qrc_Code_t& c){
    if (c.type >= QRC_TYPE_COUNT) c.type = QRC_LINK;
    if (c.security > 2) c.security = 0;
    c.label[sizeof(c.label) - 1] = c.a[sizeof(c.a) - 1] = c.b[sizeof(c.b) - 1] = c.c[sizeof(c.c) - 1] = '\0';
}

static void read_Save(Qrc_Save_t& s){
    memset(&s, 0, sizeof(s));
    mtb_Read_Nvs_Struct(NVS_KEY, &s, sizeof(s));
    if (s.magic != SAVE_MAGIC){ memset(&s, 0, sizeof(s)); s.magic = SAVE_MAGIC; s.ecc = 1; s.showPassword = 1; }
    if (s.editing >= SLOTS) s.editing = 0;
    if (s.layout > 1) s.layout = 0;
    if (s.rotate != 0 && s.rotate != 10 && s.rotate != 30 && s.rotate != 60) s.rotate = 0;
    if (s.theme > 4) s.theme = 0;
    if (s.ecc > 3) s.ecc = 1;
    for (auto& c : s.codes) clean(c);
}

// What a code says ------------------------------------------------------------------------------------------------------------
static void add(char* out, size_t n, const char* text){ strlcat(out, text, n); }

/** Adds @p in with \ ; , : " escaped (Wi-Fi codes) or \ ; , escaped and new lines as \n (vCard). */
static void add_Escaped(char* out, size_t n, const char* in, const char* special){
    size_t k = strlen(out);
    for (; *in && k + 3 < n; in++){
        if (*in == '\n'){ out[k++] = '\\'; out[k++] = 'n'; continue; }
        if (strchr(special, *in)) out[k++] = '\\';
        out[k++] = *in;
    }
    out[k] = '\0';
}

/** Adds @p in percent-encoded (for links), UTF-8 byte by byte. */
static void add_Url(char* out, size_t n, const char* in){
    static const char HEX[] = "0123456789ABCDEF";
    size_t k = strlen(out);
    for (const unsigned char* p = (const unsigned char*)in; *p && k + 4 < n; p++){
        if (isalnum(*p) || strchr("-._~", *p)) out[k++] = (char)*p;
        else { out[k++] = '%'; out[k++] = HEX[*p >> 4]; out[k++] = HEX[*p & 15]; }
    }
    out[k] = '\0';
}

/** A phone number as "+2348012345678": a leading + and the digits. Empty if it isn't one. */
static void phone_Digits(char* out, size_t n, const char* in, bool plus){
    size_t k = 0;
    const char* p = in;
    while (*p == ' ') p++;
    if (*p == '+' && plus && k + 1 < n) out[k++] = '+';
    for (; *p && k + 1 < n; p++) if (isdigit((unsigned char)*p)) out[k++] = *p;
    out[k] = '\0';
    if (strlen(out) < 3) out[0] = '\0';
}

static bool has_Scheme(const char* s){
    const char* colon = strchr(s, ':');
    if (!colon || colon == s) return false;
    for (const char* p = s; p < colon; p++) if (!isalpha((unsigned char)*p)) return false;
    return true;
}

/** The text the code holds, or "" when the code is empty (its first field). */
static void payload(const Qrc_Code_t& c, char* out, size_t n){
    out[0] = '\0';
    if (!c.a[0]) return;
    char num[24];
    switch (c.type){
        case QRC_LINK:
            if (!has_Scheme(c.a)) add(out, n, "https://");           // "meterbit.com/menu" opens as a link, not a search
            add(out, n, c.a);
            break;
        case QRC_TEXT: add(out, n, c.a); break;
        case QRC_WIFI:
            snprintf(out, n, "WIFI:T:%s;S:", c.security == 2 ? "nopass" : c.security == 1 ? "WEP" : "WPA");
            add_Escaped(out, n, c.a, "\\;,:\"");
            add(out, n, ";");
            if (c.security != 2){ add(out, n, "P:"); add_Escaped(out, n, c.b, "\\;,:\""); add(out, n, ";"); }
            add(out, n, ";");
            break;
        case QRC_CONTACT:
            add(out, n, "BEGIN:VCARD\nVERSION:3.0\nN:");
            add_Escaped(out, n, c.a, "\\;,");
            add(out, n, "\nFN:");
            add_Escaped(out, n, c.a, "\\;,");
            phone_Digits(num, sizeof(num), c.b, true);
            if (num[0]){ add(out, n, "\nTEL:"); add(out, n, num); }
            if (c.c[0]){ add(out, n, "\nEMAIL:"); add_Escaped(out, n, c.c, "\\;,"); }
            add(out, n, "\nEND:VCARD");
            break;
        case QRC_EMAIL:
            add(out, n, "mailto:");
            add(out, n, c.a);
            if (c.b[0] || c.c[0]){
                add(out, n, "?");
                if (c.b[0]){ add(out, n, "subject="); add_Url(out, n, c.b); }
                if (c.c[0]){ if (c.b[0]) add(out, n, "&"); add(out, n, "body="); add_Url(out, n, c.c); }
            }
            break;
        case QRC_CALL:
            phone_Digits(num, sizeof(num), c.a, true);
            if (num[0]){ add(out, n, "tel:"); add(out, n, num); }
            break;
        case QRC_SMS:
            phone_Digits(num, sizeof(num), c.a, true);
            if (num[0]){ add(out, n, "SMSTO:"); add(out, n, num); add(out, n, ":"); add(out, n, c.b); }
            break;
        case QRC_WHATSAPP:
            phone_Digits(num, sizeof(num), c.a, false);                 // wa.me takes the digits, country code first
            if (num[0]){ add(out, n, "https://wa.me/"); add(out, n, num); if (c.b[0]){ add(out, n, "?text="); add_Url(out, n, c.b); } }
            break;
        case QRC_PLACE:
            // A maps link opens on iPhones and Android phones alike (geo: does not on iPhones).
            add(out, n, "https://www.google.com/maps/search/?api=1&query=");
            add_Url(out, n, c.a);
            break;
    }
}

static bool encode(const char* text, uint8_t ecc, uint8_t* code, uint8_t* temp){
    if (!text[0]) return false;
    return qrcodegen_encodeText(text, temp, code, (qrcodegen_Ecc)ecc, 1, QR_MAX_VER, qrcodegen_Mask_AUTO, true);
}

/** Whether @p c can be shown (fits in a code of version 10 at this error correction). */
static bool fits(const Qrc_Code_t& c, uint8_t ecc){
    static uint8_t code[qrcodegen_BUFFER_LEN_FOR_VERSION(QR_MAX_VER)], temp[qrcodegen_BUFFER_LEN_FOR_VERSION(QR_MAX_VER)];
    char text[PAYLOAD_MAX];
    payload(c, text, sizeof(text));
    return !text[0] || encode(text, ecc, code, temp);
}

static bool is_Used(const Qrc_Code_t& c){ return c.a[0] != '\0'; }

static int used_Count(void){ int n = 0; for (const auto& c : save.codes) if (is_Used(c)) n++; return n; }

/** The next code with something in it, from @p from in @p step's direction (or @p from if none). */
static int next_Used(int from, int step){
    for (int i = 1; i <= SLOTS; i++){
        const int k = ((from + step * i) % SLOTS + SLOTS) % SLOTS;
        if (is_Used(save.codes[k])) return k;
    }
    return from;
}

// Phone commands (the BLE task) ---------------------------------------------------------------------------------------------
/** The first text in the command, whatever its name (the page names it per type). */
static const char* any_Text(JsonDocument& c){
    for (JsonPairConst p : c.as<JsonObjectConst>()) if (p.value().is<const char*>()) return p.value().as<const char*>();
    return nullptr;
}

static void trimmed(char* dest, size_t size, const char* v){
    while (*v == ' ') v++;
    snprintf(dest, size, "%s", v);
    size_t len = strlen(dest);
    while (len && (dest[len - 1] == ' ' || dest[len - 1] == '\n')) dest[--len] = '\0';
}

/** Puts @p text into one field of the code being edited, if the code still fits. */
static void set_Field(JsonDocument& cmd, size_t offset, size_t size){
    const char* v = any_Text(cmd);
    if (!v || strlen(v) >= size){ mtb_Ble_App_Cmd_Reject(); return; }
    Qrc_Code_t c = save.codes[save.editing];
    char* field = (char*)&c + offset;
    trimmed(field, size, v);
    if (!fits(c, save.ecc)){ mtb_Ble_App_Cmd_Reject(); return; }
    portENTER_CRITICAL(&lock);
    save.codes[save.editing] = c;
    portEXIT_CRITICAL(&lock);
    showing = save.editing;
    changed = saveNeeded = true;
}
static void cmd_A(JsonDocument& c){ set_Field(c, offsetof(Qrc_Code_t, a), sizeof(Qrc_Code_t::a)); }
static void cmd_B(JsonDocument& c){ set_Field(c, offsetof(Qrc_Code_t, b), sizeof(Qrc_Code_t::b)); }
static void cmd_C(JsonDocument& c){ set_Field(c, offsetof(Qrc_Code_t, c), sizeof(Qrc_Code_t::c)); }

static void cmd_Label(JsonDocument& c){
    const char* v = c["label"] | (const char*)nullptr;
    if (!v || strlen(v) > 80){ mtb_Ble_App_Cmd_Reject(); return; }
    char ascii[96];
    mtb_Kit_To_Ascii(ascii, sizeof(ascii), v);                 // the caption is drawn with the panel's letters
    portENTER_CRITICAL(&lock);
    trimmed(save.codes[save.editing].label, sizeof(save.codes[0].label), ascii);
    portEXIT_CRITICAL(&lock);
    showing = save.editing;
    changed = saveNeeded = true;
}

static bool range(JsonDocument& c, const char* key, long lo, long hi, long& v){
    if (!mtb_Kit_Json_Range(c[key], lo, hi, v)){ mtb_Ble_App_Cmd_Reject(); return false; }
    return true;
}

static void cmd_Slot(JsonDocument& c){
    long v;
    if (!range(c, "slot", 0, SLOTS - 1, v)) return;
    save.editing = (uint8_t)v;
    showing = (int8_t)v;
    quickOn = false;
    changed = saveNeeded = true;
}

static void cmd_Type(JsonDocument& c){
    long v;
    if (!range(c, "type", 0, QRC_TYPE_COUNT - 1, v)) return;
    Qrc_Code_t& code = save.codes[save.editing];
    if (code.type != (uint8_t)v){                               // the fields mean other things now
        portENTER_CRITICAL(&lock);
        code.type = (uint8_t)v;
        code.a[0] = code.b[0] = code.c[0] = '\0';
        code.security = 0;
        portEXIT_CRITICAL(&lock);
    }
    showing = save.editing;
    changed = saveNeeded = true;
}

static void cmd_Security(JsonDocument& c){
    long v;
    if (!range(c, "security", 0, 2, v)) return;
    save.codes[save.editing].security = (uint8_t)v;
    changed = saveNeeded = true;
}

static void cmd_Clear(JsonDocument&){
    portENTER_CRITICAL(&lock);
    memset(&save.codes[save.editing], 0, sizeof(Qrc_Code_t));
    portEXIT_CRITICAL(&lock);
    changed = saveNeeded = true;
}

static void cmd_Layout(JsonDocument& c){ long v; if (!range(c, "layout", 0, 1, v)) return; save.layout = (uint8_t)v; changed = saveNeeded = true; }
static void cmd_Rotate(JsonDocument& c){
    long v;
    if (!range(c, "rotate", 0, 60, v)) return;
    if (v != 0 && v != 10 && v != 30 && v != 60){ mtb_Ble_App_Cmd_Reject(); return; }
    save.rotate = (uint8_t)v;
    changed = saveNeeded = true;
}
static void cmd_Theme(JsonDocument& c){ long v; if (!range(c, "theme", 0, 4, v)) return; save.theme = (uint8_t)v; changed = saveNeeded = true; }
static void cmd_Ecc(JsonDocument& c){ long v; if (!range(c, "ecc", 0, 3, v)) return; save.ecc = (uint8_t)v; changed = saveNeeded = true; }
static void cmd_Show_Password(JsonDocument& c){ long v; if (!range(c, "showPassword", 0, 1, v)) return; save.showPassword = (uint8_t)v; changed = saveNeeded = true; }

static void cmd_Quick(JsonDocument& c){
    const char* v = c["quick"] | (const char*)nullptr;
    if (!v){ mtb_Ble_App_Cmd_Reject(); return; }
    char text[sizeof(quick)];
    trimmed(text, sizeof(text), v);
    if (!text[0] || strlen(v) >= sizeof(quick)){ mtb_Ble_App_Cmd_Reject(); return; }
    static uint8_t code[qrcodegen_BUFFER_LEN_FOR_VERSION(QR_MAX_VER)], temp[qrcodegen_BUFFER_LEN_FOR_VERSION(QR_MAX_VER)];
    if (!encode(text, qrcodegen_Ecc_MEDIUM, code, temp)){ mtb_Ble_App_Cmd_Reject(); return; }
    portENTER_CRITICAL(&lock);
    memcpy(quick, text, sizeof(quick));
    portEXIT_CRITICAL(&lock);
    quickSince = millis();
    quickOn = true;
    changed = true;
}
static void cmd_Quick_Stop(JsonDocument&){ quickOn = false; changed = true; }

// Knob -----------------------------------------------------------------------------------------------------------------------------
static volatile int turns = 0;
static volatile bool knobClick = false;
static void on_Button(button_event_t b){ if (b.type == BUTTON_CLICKED) knobClick = true; }
static void on_Turn(rotary_encoder_rotation_t d){ turns += d == ROT_CLOCKWISE ? 1 : -1; }

// Drawing ------------------------------------------------------------------------------------------------------------------------------
struct Qrc_Theme_t { uint16_t dark, light, accent; };
static const Qrc_Theme_t THEMES[] = {
    {BLACK, MTB_KIT_RGB(240, 240, 240), MTB_KIT_RGB(80, 200, 255)},             // black on white
    {BLACK, MTB_KIT_RGB(120, 120, 120), MTB_KIT_RGB(150, 150, 150)},            // soft: less glare in a dim room
    {MTB_KIT_RGB(0, 90, 90), MTB_KIT_RGB(240, 240, 240), MTB_KIT_RGB(0, 200, 190)},
    {MTB_KIT_RGB(10, 30, 110), MTB_KIT_RGB(240, 240, 240), MTB_KIT_RGB(90, 140, 255)},
    {MTB_KIT_RGB(120, 10, 40), MTB_KIT_RGB(240, 240, 240), MTB_KIT_RGB(240, 90, 120)},
};

static const char* const ACTION[QRC_TYPE_COUNT] = {
    "SCAN TO OPEN", "SCAN TO READ", "SCAN TO JOIN WI-FI", "SCAN TO SAVE CONTACT", "SCAN TO EMAIL",
    "SCAN TO CALL", "SCAN TO TEXT", "SCAN FOR WHATSAPP", "SCAN FOR DIRECTIONS"};

/** The code at (x, y), @p scale LEDs a module, with a quiet edge of two modules: its side. */
static int draw_Qr(int x, int y, int scale, const Qrc_Theme_t& t){
    const int n = qrcodegen_getSize(qr);
    const int side = (n + 4) * scale;
    mtb_Panel_Fill_Rect((int16_t)x, (int16_t)y, (int16_t)(x + side - 1), (int16_t)(y + side - 1), t.light);
    for (int r = 0; r < n; r++){
        const int py = y + (r + 2) * scale;
        for (int c = 0; c < n; ){
            if (!qrcodegen_getModule(qr, c, r)){ c++; continue; }
            int e = c;
            while (e + 1 < n && qrcodegen_getModule(qr, e + 1, r)) e++;     // a run of dark modules: one rectangle
            const int px = x + (c + 2) * scale;
            mtb_Panel_Fill_Rect((int16_t)px, (int16_t)py, (int16_t)(x + (e + 3) * scale - 1), (int16_t)(py + scale - 1), t.dark);
            c = e + 1;
        }
    }
    return side;
}

static int qr_Scale(int box){
    const int n = qrcodegen_getSize(qr);
    int s = box / (n + 4);
    return s > 6 ? 6 : s;
}

/** Up to @p lines lines of @p text in @p font, from y: the y below them. */
static int wrap(int x, int y, int width, const uint8_t* font, int lineH, uint16_t color, const char* text, int lines){
    char out[9][64];
    if (lines > 9) lines = 9;
    const int n = mtb_Kit_Wrap(text, font, (int16_t)width, &out[0][0], sizeof(out[0]), lines);
    for (int i = 0; i < n; i++) mtb_Kit_Text((int16_t)x, (int16_t)(y + i * lineH), font, color, out[i], BLACK);
    return y + n * lineH;
}

static void line(int x, int y, int width, const char* tag, const char* value, uint16_t color){
    char fit[96], ascii[160];
    mtb_Kit_Text((int16_t)x, (int16_t)(y + 1), Terminal4x6, KIT_LABEL, tag, BLACK);
    mtb_Kit_To_Ascii(ascii, sizeof(ascii), value);
    mtb_Kit_Fit(fit, sizeof(fit), Terminal6x8, ascii, (int16_t)(width - 34));
    mtb_Kit_Text((int16_t)(x + 34), (int16_t)y, Terminal6x8, color, fit, BLACK);
}

/** The caption: what the user wrote, or something from the code itself. */
static void caption(const Qrc_Code_t& c, char* out, size_t n){
    if (c.label[0]){ snprintf(out, n, "%s", c.label); return; }
    char t[160];
    switch (c.type){
        case QRC_LINK: {
            const char* p = strstr(c.a, "://");
            p = p ? p + 3 : c.a;
            if (!strncmp(p, "www.", 4)) p += 4;
            snprintf(t, sizeof(t), "%s", p);
            char* slash = strchr(t, '/');
            if (slash) *slash = '\0';                           // the site's name
            break;
        }
        case QRC_WIFI: snprintf(t, sizeof(t), "%s", c.a); break;
        case QRC_CONTACT: snprintf(t, sizeof(t), "%s", c.a); break;
        case QRC_PLACE: snprintf(t, sizeof(t), "Find us"); break;
        case QRC_WHATSAPP: snprintf(t, sizeof(t), "Chat with us"); break;
        case QRC_CALL: snprintf(t, sizeof(t), "Call us"); break;
        case QRC_SMS: snprintf(t, sizeof(t), "Text us"); break;
        case QRC_EMAIL: snprintf(t, sizeof(t), "Email us"); break;
        default: t[0] = '\0';
    }
    mtb_Kit_To_Ascii(out, n, t);
}

/** Dots for the saved codes, the one shown lit. */
static void dots(int cx, int y, int current, const Qrc_Theme_t& t){
    const int n = used_Count();
    if (n < 2) return;
    int x = cx - (n * 6 - 2) / 2;
    for (int i = 0; i < SLOTS; i++){
        if (!is_Used(save.codes[i])) continue;
        mtb_Panel_Fill_Rect((int16_t)x, (int16_t)y, (int16_t)(x + 3), (int16_t)(y + 3), i == current ? t.accent : KIT_DIM);
        x += 6;
    }
}

static void details(const Qrc_Code_t& c, int x, int y, int width){
    const int bottom = 112;
    switch (c.type){
        case QRC_LINK: {
            char ascii[160];
            mtb_Kit_To_Ascii(ascii, sizeof(ascii), c.a);
            wrap(x, y, width, Terminal6x8, 10, KIT_TEXT, ascii, 3);
            break;
        }
        case QRC_TEXT: {
            char ascii[160];
            mtb_Kit_To_Ascii(ascii, sizeof(ascii), c.a);
            wrap(x, y, width, Terminal6x8, 10, KIT_TEXT, ascii, (bottom - y) / 10);
            break;
        }
        case QRC_WIFI:
            line(x, y, width, "NETWORK", c.a, KIT_TEXT); y += 12;
            if (c.security == 2) line(x, y, width, "PASS", "None: open network", KIT_LABEL);
            else if (save.showPassword && c.b[0]) line(x, y, width, "PASS", c.b, KIT_TEXT);
            break;
        case QRC_CONTACT:
            if (c.b[0]){ line(x, y, width, "PHONE", c.b, KIT_TEXT); y += 12; }
            if (c.c[0]) line(x, y, width, "EMAIL", c.c, KIT_TEXT);
            break;
        case QRC_EMAIL:
            line(x, y, width, "TO", c.a, KIT_TEXT); y += 12;
            if (c.b[0]) line(x, y, width, "ABOUT", c.b, KIT_LABEL);
            break;
        case QRC_CALL: case QRC_SMS: case QRC_WHATSAPP:
            line(x, y, width, "NUMBER", c.a, KIT_TEXT); y += 12;
            if (c.type != QRC_CALL && c.b[0]){ char ascii[120]; mtb_Kit_To_Ascii(ascii, sizeof(ascii), c.b); wrap(x, y, width, Terminal4x6, 8, KIT_LABEL, ascii, 2); }
            break;
        case QRC_PLACE: {
            char ascii[160];
            mtb_Kit_To_Ascii(ascii, sizeof(ascii), c.a);
            wrap(x, y, width, Terminal6x8, 10, KIT_TEXT, ascii, 3);
            break;
        }
    }
}

/** The big caption, in the largest letters that fit (two lines at most). The y below it. */
static int big_Caption(int x, int y, int width, const char* text, uint16_t color){
    if (!text[0]) return y;
    if (mtb_Kit_Text_Width(PT_Sans_Narrow_Bold18x22, text) <= width){ mtb_Kit_Text((int16_t)x, (int16_t)y, PT_Sans_Narrow_Bold18x22, color, text, BLACK); return y + 24; }
    if (mtb_Kit_Text_Width(Terminal8x12, text) <= width * 2) return wrap(x, y + 1, width, Terminal8x12, 13, color, text, 2) + 2;
    return wrap(x, y + 1, width, Terminal6x8, 10, color, text, 2) + 2;
}

static void draw_Empty(void){
    mtb_Panel_Fill_Screen(BLACK);
    mtb_Kit_Text_Centre(W / 2, 30, PT_Sans_Narrow_Bold18x22, KIT_TEXT, "QR CODES", BLACK);
    mtb_Kit_Text_Centre(W / 2, 62, Terminal6x8, KIT_LABEL, "Make a code in the Pixlpal app:", BLACK);
    mtb_Kit_Text_Centre(W / 2, 74, Terminal6x8, KIT_LABEL, "a link, Wi-Fi, a contact, a place...", BLACK);
    mtb_Kit_Text_Centre(W / 2, 98, Terminal4x6, KIT_DIM, "OR SEND A LINK WITH \"SHOW A CODE NOW\"", BLACK);
}

static void draw_Too_Long(const char* cap){
    mtb_Panel_Fill_Screen(BLACK);
    mtb_Kit_Text_Centre(W / 2, 36, Terminal8x12, KIT_ORANGE, "TOO LONG FOR ONE CODE", BLACK);
    if (cap[0]) mtb_Kit_Text_Centre(W / 2, 58, Terminal6x8, KIT_LABEL, cap, BLACK);
    mtb_Kit_Text_Centre(W / 2, 80, Terminal6x8, KIT_LABEL, "Shorten it, or lower the error", BLACK);
    mtb_Kit_Text_Centre(W / 2, 90, Terminal6x8, KIT_LABEL, "correction in the Pixlpal app.", BLACK);
}

/** The saved code @p i, or the quick one (@p i < 0). */
static void draw(int i){
    const Qrc_Theme_t& t = THEMES[save.theme];
    mtb_Panel_Fill_Screen(BLACK);
    char cap[96];
    if (i < 0){
        if (!qrOk){ draw_Too_Long(""); return; }
        const int scale = qr_Scale(H);
        const int side = (qrcodegen_getSize(qr) + 4) * scale;
        const int x0 = 0, y0 = (H - side) / 2;
        draw_Qr(x0, y0, scale, t);
        const int x = side + 8, width = W - x - 4;
        mtb_Kit_Text((int16_t)x, 6, Terminal4x6, t.accent, "FROM THE PHONE", BLACK);
        const bool link = has_Scheme(quick) && !strncmp(quick, "http", 4);
        mtb_Kit_Text((int16_t)x, 18, Terminal8x12, KIT_TEXT, link ? "Scan to open" : "Scan to read", BLACK);
        char ascii[200];
        mtb_Kit_To_Ascii(ascii, sizeof(ascii), quick);
        wrap(x, 40, width, Terminal6x8, 10, KIT_LABEL, ascii, 6);
        return;
    }
    const Qrc_Code_t& c = save.codes[i];
    if (!is_Used(c)){
        char t[40];
        snprintf(t, sizeof(t), "CODE %d IS EMPTY", i + 1);
        mtb_Kit_Text_Centre(W / 2, 44, Terminal8x12, KIT_TEXT, t, BLACK);
        mtb_Kit_Text_Centre(W / 2, 66, Terminal6x8, KIT_LABEL, "Fill it in from the Pixlpal app.", BLACK);
        return;
    }
    caption(c, cap, sizeof(cap));
    if (!qrOk){ draw_Too_Long(cap); return; }
    const int scale = qr_Scale(H);
    const int side = (qrcodegen_getSize(qr) + 4) * scale;
    if (save.layout == 1){
        // The code alone, centred; the caption small on the left, the dots below on the right.
        const int x0 = (W - side) / 2, y0 = (H - side) / 2;
        draw_Qr(x0, y0, scale, t);
        const int sideW = x0 - 8;
        if (sideW >= 30){
            if (cap[0]) wrap(4, 8, sideW, Terminal6x8, 10, KIT_TEXT, cap, 6);
            char a[32];
            snprintf(a, sizeof(a), "%s", ACTION[c.type]);
            wrap(x0 + side + 6, 8, sideW, Terminal4x6, 8, t.accent, a, 5);
            dots(x0 + side + 4 + sideW / 2, 118, i, t);
        }
    } else {
        const int y0 = (H - side) / 2;
        draw_Qr(0, y0, scale, t);
        const int x = side + 8, width = W - x - 4;
        mtb_Kit_Text((int16_t)x, 6, Terminal4x6, t.accent, ACTION[c.type], BLACK);
        const int below = big_Caption(x, 16, width, cap, KIT_TEXT);
        details(c, x, below > 16 ? (below + 12 > 52 ? below + 6 : 52) : 20, width);
        dots(x + width / 2, 118, i, t);
    }
}

/** The thin line of how long the quick code has left, or how far through its turn a saved code is. */
static void progress_Bar(int i, float progress){
    const Qrc_Theme_t& t = THEMES[save.theme];
    const int side = (qrcodegen_getSize(qr) + 4) * qr_Scale(H);
    if (progress > 1) progress = 1;
    if (i < 0){ mtb_Kit_Bar((int16_t)(side + 8), 120, (int16_t)(W - side - 12), 2, 1.0f - progress, t.accent, KIT_LINE); return; }
    if (!save.rotate || used_Count() < 2) return;
    const int x = save.layout == 1 ? (W + side) / 2 + 4 : side + 8;
    if (W - x - 4 >= 16) mtb_Kit_Bar((int16_t)x, 125, (int16_t)(W - x - 4), 1, progress, t.accent, KIT_LINE);
}

static void make_Code(int i){
    char text[PAYLOAD_MAX];
    if (i < 0) snprintf(text, sizeof(text), "%s", quick);
    else payload(save.codes[i], text, sizeof(text));
    qrOk = encode(text, i < 0 ? (uint8_t)qrcodegen_Ecc_MEDIUM : save.ecc, qr, qrTemp);
}

// The app -------------------------------------------------------------------------------------------------------------------------------
static void qrCodes_App_Task(void* dApplication){
    Mtb_Applications* THIS_APP = (Mtb_Applications*)dApplication;
    THIS_APP->mtb_App_Set_EC11_Cb_Fns(on_Button, on_Turn);
    THIS_APP->mtb_App_Set_Ble_Comm_Fns(cmd_Slot, cmd_Type, cmd_Label, cmd_A, cmd_B, cmd_C, cmd_Security, cmd_Clear,
                                       cmd_Layout, cmd_Rotate, cmd_Theme, cmd_Ecc);
    THIS_APP->mtb_App_Set_Ble_Comm_Fn(12, cmd_Show_Password);
    THIS_APP->mtb_App_Set_Ble_Comm_Fn(13, cmd_Quick);
    THIS_APP->mtb_App_Set_Ble_Comm_Fn(14, cmd_Quick_Stop);
    THIS_APP->mtb_App_Init();
    read_Save(save);
    showing = is_Used(save.codes[save.editing]) ? save.editing : next_Used(save.editing, 1);
    knobClick = false;
    turns = 0;
    quickOn = false;
    appOpen = true;
    uint32_t pushedMs = 0, turnSince = millis(), lastTick = 0;
    int drawn = -2;                                             // which code qr[] holds (-1: the quick one)
    bool redraw = true, push = true;
    while (THIS_APP_IS_ACTIVE == pdTRUE){
        const uint32_t ms = millis();
        if (changed){ changed = false; push = redraw = true; drawn = -2; turnSince = ms; }
        if (quickOn && ms - quickSince >= QUICK_MS){ quickOn = false; push = redraw = true; drawn = -2; }

        // The knob: turn for the next code, click for the layout (or to put the quick code away).
        const int t = turns;
        if (t){
            turns -= t;
            if (quickOn) quickOn = false;
            else showing = (int8_t)next_Used(showing, t > 0 ? 1 : -1);
            turnSince = ms;
            redraw = push = true;
            drawn = -2;
        }
        if (knobClick){
            knobClick = false;
            if (quickOn) quickOn = false;
            else { save.layout ^= 1; saveNeeded = true; }
            redraw = push = true;
            drawn = -2;
        }

        // Taking turns.
        const bool rotating = !quickOn && save.rotate && used_Count() > 1;
        if (rotating && ms - turnSince >= save.rotate * 1000u){
            showing = (int8_t)next_Used(showing, 1);
            turnSince = ms;
            redraw = true;
            drawn = -2;
        }

        const int which = quickOn ? -1 : showing;
        if (redraw || ms - lastTick >= 1000){
            const bool any = quickOn || used_Count() > 0;
            if (!any){ if (redraw) draw_Empty(); }
            else {
                if (drawn != which){ make_Code(which); drawn = which; }
                const float progress = quickOn ? (float)(ms - quickSince) / QUICK_MS
                                     : rotating ? (float)(ms - turnSince) / (save.rotate * 1000.0f) : 0;
                if (redraw) draw(which);
                if (qrOk && (redraw || quickOn || rotating)) progress_Bar(which, progress);   // the code is drawn only on a change
            }
            redraw = false;
            lastTick = ms;
        }
        if (saveNeeded){ saveNeeded = false; mtb_Write_Nvs_Struct(NVS_KEY, &save, sizeof(save)); }
        if (push && ms - pushedMs >= 1000){ push = false; pushedMs = ms; THIS_APP->mtb_App_Push_Mobile_Values(); }
        delay(40);
    }
    appOpen = false;
    mtb_Write_Nvs_Struct(NVS_KEY, &save, sizeof(save));
    mtb_Delete_This_App(THIS_APP);
}

// What the phone shows (the BLE task) -------------------------------------------------------------------------------------------------
static const char* const TYPE_NAME[QRC_TYPE_COUNT] = {"Link", "Text", "Wi-Fi", "Contact", "Email", "Call", "Text message", "WhatsApp", "Place"};

/** What the code holds, for the phone: the payload's gist, with no password. */
static void summary(const Qrc_Code_t& c, char* out, size_t n){
    switch (c.type){
        case QRC_WIFI:
            snprintf(out, n, "%s, %s", c.a, c.security == 2 ? "open" : c.b[0] ? "password saved" : "no password yet");
            break;
        case QRC_CONTACT: snprintf(out, n, "%s%s%s%s%s", c.a, c.b[0] ? ", " : "", c.b, c.c[0] ? ", " : "", c.c); break;
        case QRC_EMAIL: snprintf(out, n, "%s%s%s", c.a, c.b[0] ? ": " : "", c.b); break;
        case QRC_SMS: case QRC_WHATSAPP: snprintf(out, n, "%s%s%s", c.a, c.b[0] ? ": " : "", c.b); break;
        default: snprintf(out, n, "%s", c.a);
    }
}

static void qrc_Values(JsonObject values){
    Qrc_Save_t* s = (Qrc_Save_t*)heap_caps_malloc(sizeof(Qrc_Save_t), MALLOC_CAP_SPIRAM);
    if (!s) return;
    if (appOpen){ portENTER_CRITICAL(&lock); *s = save; portEXIT_CRITICAL(&lock); } else read_Save(*s);
    const Qrc_Code_t& e = s->codes[s->editing];
    values["slot"] = s->editing;
    values["type"] = e.type;
    values["security"] = e.security;
    values["password_set"] = e.type == QRC_WIFI && e.b[0] ? 1 : 0;      // the password itself never goes back
    values["layout"] = s->layout;
    values["rotate"] = s->rotate;
    values["theme"] = s->theme;
    values["ecc"] = s->ecc;
    values["showPassword"] = s->showPassword;
    values["quickOn"] = appOpen && quickOn ? 1 : 0;

    char t[200], cap[96];
    JsonArray codes = values["codes"].to<JsonArray>();
    for (int i = 0; i < SLOTS; i++){
        const Qrc_Code_t& c = s->codes[i];
        if (!is_Used(c)) continue;
        JsonObject r = codes.add<JsonObject>();
        snprintf(t, sizeof(t), "%d  %s", i + 1, TYPE_NAME[c.type]);
        r["label"] = t;
        caption(c, cap, sizeof(cap));
        summary(c, t, sizeof(t));
        char v[300];
        if (c.label[0]) snprintf(v, sizeof(v), "%s: %s", cap, t); else snprintf(v, sizeof(v), "%s", t);
        r["value"] = v;
        r["state"] = appOpen && i == showing && !quickOn ? "ok" : "info";
    }

    JsonArray cur = values["current"].to<JsonArray>();
    JsonObject k = cur.add<JsonObject>();
    k["label"] = "Kind";
    k["value"] = TYPE_NAME[e.type];
    JsonObject h = cur.add<JsonObject>();
    h["label"] = "Holds";
    if (!is_Used(e)){ h["value"] = "Empty: fill it in below"; h["state"] = "off"; }
    else {
        summary(e, t, sizeof(t));
        h["value"] = t;
        const bool ok = fits(e, s->ecc);
        h["state"] = ok ? "ok" : "warn";
        if (!ok){ JsonObject w = cur.add<JsonObject>(); w["label"] = "Note"; w["value"] = "Too long to show: shorten it or lower the error correction"; w["state"] = "warn"; }
    }
    JsonObject cp = cur.add<JsonObject>();
    cp["label"] = "Caption";
    caption(e, cap, sizeof(cap));
    cp["value"] = e.label[0] ? e.label : cap[0] ? cap : "None";
    heap_caps_free(s);
}
