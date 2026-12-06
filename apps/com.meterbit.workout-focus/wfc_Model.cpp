// Workout & Focus Coach: workouts, phases, cues, the log. No Arduino (tested on a PC).
#include "wfc_Model.h"
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// Exercises of the built-in workouts, in English, French, Spanish, German and Portuguese.
static const char* const EX[][WFC_LANGUAGES] = {
    {"Jumping jacks", "Jumping jacks", "Saltos de tijera", "Hampelmann", "Polichinelos"},                                   // 0
    {"Wall sit", "Chaise contre le mur", "Sentadilla en pared", "Wandsitzen", "Cadeira na parede"},                           // 1
    {"Push-ups", "Pompes", "Flexiones", "Liegestütze", "Flexões"},                                                             // 2
    {"Crunches", "Crunchs", "Abdominales", "Crunches", "Abdominais"},                                                          // 3
    {"Step-ups", "Montées sur chaise", "Subidas al banco", "Step-ups", "Subidas no banco"},                                      // 4
    {"Squats", "Squats", "Sentadillas", "Kniebeugen", "Agachamentos"},                                                         // 5
    {"Triceps dips", "Dips triceps", "Fondos de tríceps", "Trizeps-Dips", "Mergulhos de tríceps"},                              // 6
    {"Plank", "Gainage", "Plancha", "Unterarmstütz", "Prancha"},                                                               // 7
    {"High knees", "Montées de genoux", "Rodillas arriba", "Kniehebelauf", "Joelhos altos"},                                    // 8
    {"Lunges", "Fentes", "Zancadas", "Ausfallschritte", "Avanços"},                                                            // 9
    {"Push-up and rotation", "Pompes avec rotation", "Flexión con rotación", "Liegestütz mit Drehung", "Flexão com rotação"},   // 10
    {"Side plank", "Gainage latéral", "Plancha lateral", "Seitstütz", "Prancha lateral"},                                       // 11
    {"Mountain climbers", "Mountain climbers", "Escaladores", "Bergsteiger", "Escaladores"},                                    // 12
    {"Burpees", "Burpees", "Burpees", "Burpees", "Burpees"},                                                                   // 13
    {"Skater jumps", "Sauts du patineur", "Saltos de patinador", "Eisschnellläufer", "Saltos de patinador"},                    // 14
    {"Neck stretch", "Étirement du cou", "Estiramiento de cuello", "Nackendehnung", "Alongamento do pescoço"},                  // 15
    {"Shoulder stretch", "Étirement des épaules", "Estiramiento de hombros", "Schulterdehnung", "Alongamento dos ombros"},       // 16
    {"Chest opener", "Ouverture de la poitrine", "Apertura de pecho", "Brustöffner", "Abertura do peito"},                      // 17
    {"Side bend", "Inclinaison latérale", "Flexión lateral", "Seitbeuge", "Inclinação lateral"},                                // 18
    {"Forward fold", "Flexion avant", "Flexión hacia delante", "Vorbeuge", "Flexão à frente"},                                  // 19
    {"Quad stretch", "Étirement des quadriceps", "Estiramiento de cuádriceps", "Oberschenkeldehnung", "Alongamento do quadríceps"}, // 20
    {"Hamstring stretch", "Étirement des ischio-jambiers", "Estiramiento de isquiotibiales", "Dehnung der Beinrückseite",
     "Alongamento dos isquiotibiais"},                                                                                          // 21
    {"Hip flexor stretch", "Étirement des hanches", "Estiramiento de cadera", "Hüftbeugerdehnung", "Alongamento do quadril"},    // 22
    {"Butterfly stretch", "Papillon", "Mariposa", "Schmetterling", "Borboleta"},                                                // 23
    {"Cat-cow", "Chat-vache", "Gato-vaca", "Katze-Kuh", "Gato-vaca"},                                                           // 24
    {"Child's pose", "Posture de l'enfant", "Postura del niño", "Kindhaltung", "Postura da criança"},                          // 25
};

struct Preset_t {
    const char* name;
    uint16_t warmup, work, rest, setRest, cooldown;
    uint8_t rounds, sets, style, exCount;
    uint8_t ex[WFC_EX_MAX];
};
static const Preset_t PRESETS[WFC_PRESETS] = {
    {"Tabata", 60, 20, 10, 60, 60, 8, 2, WFC_INTERVALS, 2, {5, 12}},
    {"HIIT 40/20", 120, 40, 20, 60, 120, 8, 3, WFC_INTERVALS, 8, {0, 5, 2, 12, 9, 7, 8, 13}},
    {"7-Minute", 0, 30, 10, 0, 0, 12, 1, WFC_INTERVALS, 12, {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11}},
    {"EMOM 12", 60, 60, 0, 0, 60, 12, 1, WFC_INTERVALS, 4, {5, 2, 9, 13}},
    {"Stretching", 0, 30, 5, 0, 0, 11, 1, WFC_STRETCH, 11, {15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25}},
};

static void copy_Text(char* dest, size_t size, const char* text){
    snprintf(dest, size, "%s", text ? text : "");
}

static void strip_Controls(char* text){
    char* w = text;
    for (const char* r = text; *r; r++) if ((unsigned char)*r >= ' ') *w++ = *r;
    *w = '\0';
}

static uint16_t clamp16(uint16_t v, uint16_t lo, uint16_t hi){ return v < lo ? lo : v > hi ? hi : v; }
static uint8_t clamp8(uint8_t v, uint8_t lo, uint8_t hi){ return v < lo ? lo : v > hi ? hi : v; }

void wfc_Plan_Clamp(Wfc_Plan_t& p){
    p.name[sizeof(p.name) - 1] = '\0';
    strip_Controls(p.name);
    p.warmup = clamp16(p.warmup, 0, 600);
    p.work = clamp16(p.work, 5, 600);
    p.rest = clamp16(p.rest, 0, 600);
    p.setRest = clamp16(p.setRest, 0, 600);
    p.cooldown = clamp16(p.cooldown, 0, 600);
    p.rounds = clamp8(p.rounds, 1, 30);
    p.sets = clamp8(p.sets, 1, 10);
    if (p.rounds * p.sets > 120) p.sets = (uint8_t)(120 / p.rounds);
    if (p.style > WFC_STRETCH) p.style = WFC_INTERVALS;
    if (p.exCount > WFC_EX_MAX) p.exCount = WFC_EX_MAX;
    for (int i = 0; i < WFC_EX_MAX; i++){ p.ex[i][WFC_EX_LEN - 1] = '\0'; strip_Controls(p.ex[i]); }
}

static void custom_Default(Wfc_Plan_t& p, int slot){
    memset(&p, 0, sizeof(p));
    snprintf(p.name, sizeof(p.name), "My workout %d", slot + 1);
    p.warmup = 60;
    p.work = 30;
    p.rest = 15;
    p.setRest = 60;
    p.cooldown = 60;
    p.rounds = 6;
    p.sets = 2;
    p.style = WFC_INTERVALS;
    p.exCount = 0;                      // not in use until the user names its exercises
}

void wfc_Settings_Default(Wfc_Settings_t& s){
    memset(&s, 0, sizeof(s));
    s.magic = WFC_SETTINGS_MAGIC;
    for (int i = 0; i < WFC_CUSTOM; i++) custom_Default(s.custom[i], i);
    s.activity = 1;
    s.voice = 1;
    s.language = WFC_EN;
    s.beeps = 1;
    s.tenSeconds = 1;
    s.volume = 6;
    s.focusMin = 25;
    s.shortMin = 5;
    s.longMin = 15;
    s.longEvery = 4;
    s.goal = 8;
    s.autoStart = 0;
    s.ambient = WFC_AMB_RAIN;
    s.ambientLevel = 4;
    s.ambientInBreaks = 0;
    s.endVoice = 1;
}

void wfc_Settings_Clamp(Wfc_Settings_t& s){
    s.magic = WFC_SETTINGS_MAGIC;
    for (Wfc_Plan_t& p : s.custom) wfc_Plan_Clamp(p);
    if (s.activity >= WFC_ACTIVITIES) s.activity = 1;
    if (s.activity >= WFC_PRESETS && s.activity < WFC_PLANS && !wfc_Custom_Used(s.custom[s.activity - WFC_PRESETS])) s.activity = 1;
    if (s.editSlot >= WFC_CUSTOM) s.editSlot = 0;
    s.voice = s.voice ? 1 : 0;
    if (s.language >= WFC_LANGUAGES) s.language = WFC_EN;
    s.beeps = s.beeps ? 1 : 0;
    s.tenSeconds = s.tenSeconds ? 1 : 0;
    s.volume = clamp8(s.volume, 1, 10);
    s.focusMin = clamp8(s.focusMin, 5, 120);
    s.shortMin = clamp8(s.shortMin, 1, 30);
    s.longMin = clamp8(s.longMin, 5, 60);
    s.longEvery = clamp8(s.longEvery, 2, 8);
    s.goal = clamp8(s.goal, 1, 16);
    s.autoStart = s.autoStart ? 1 : 0;
    if (s.ambient >= WFC_AMBIENTS) s.ambient = WFC_AMB_OFF;
    s.ambientLevel = clamp8(s.ambientLevel, 1, 10);
    s.ambientInBreaks = s.ambientInBreaks ? 1 : 0;
    s.endVoice = s.endVoice ? 1 : 0;
    s.task[sizeof(s.task) - 1] = '\0';
    strip_Controls(s.task);
}

bool wfc_Custom_Used(const Wfc_Plan_t& p){ return p.exCount > 0; }

bool wfc_Plan(const Wfc_Settings_t& s, uint8_t index, Wfc_Plan_t& plan){
    memset(&plan, 0, sizeof(plan));
    if (index < WFC_PRESETS){
        const Preset_t& r = PRESETS[index];
        const uint8_t lang = s.language < WFC_LANGUAGES ? s.language : WFC_EN;
        copy_Text(plan.name, sizeof(plan.name), r.name);
        plan.warmup = r.warmup; plan.work = r.work; plan.rest = r.rest; plan.setRest = r.setRest; plan.cooldown = r.cooldown;
        plan.rounds = r.rounds; plan.sets = r.sets; plan.style = r.style; plan.exCount = r.exCount;
        for (int i = 0; i < r.exCount; i++) copy_Text(plan.ex[i], WFC_EX_LEN, EX[r.ex[i]][lang]);
        return true;
    }
    if (index < WFC_PLANS){
        plan = s.custom[index - WFC_PRESETS];
        wfc_Plan_Clamp(plan);
        return true;
    }
    return false;
}

const char* wfc_Activity_Name(const Wfc_Settings_t& s, uint8_t index){
    if (index < WFC_PRESETS) return PRESETS[index].name;
    if (index < WFC_PLANS) return s.custom[index - WFC_PRESETS].name;
    return "Focus";
}

bool wfc_Parse_Exercises(const char* text, Wfc_Plan_t& p){
    char names[WFC_EX_MAX][WFC_EX_LEN] = {};
    int n = 0;
    const char* t = text ? text : "";
    while (*t && n < WFC_EX_MAX){
        while (*t == ' ' || *t == ',' || *t == ';' || *t == '\n') t++;
        if (!*t) break;
        size_t len = strcspn(t, ",;\n");
        size_t end = len;
        while (end && t[end - 1] == ' ') end--;
        if (end){
            if (end >= WFC_EX_LEN) end = WFC_EX_LEN - 1;
            memcpy(names[n], t, end);
            names[n][end] = '\0';
            strip_Controls(names[n]);
            if (names[n][0]) n++;
        }
        t += len;
    }
    if (!n) return false;
    memcpy(p.ex, names, sizeof(names));
    p.exCount = (uint8_t)n;
    return true;
}

void wfc_Join_Exercises(const Wfc_Plan_t& p, char* dest, size_t size){
    size_t k = 0;
    if (size) dest[0] = '\0';
    for (int i = 0; i < p.exCount && k + 1 < size; i++){
        const int w = snprintf(dest + k, size - k, "%s%s", i ? ", " : "", p.ex[i]);
        if (w < 0) break;
        k += (size_t)w;
    }
}

int wfc_Phases(const Wfc_Plan_t& p, Wfc_Phase_t* out, int max){
    int n = 0;
    auto add = [&](uint8_t type, uint16_t seconds, uint8_t round, uint8_t set, uint8_t ex){
        if (seconds == 0 || n >= max) return;
        out[n++] = {type, seconds, round, set, ex};
    };
    const uint8_t exCount = p.exCount ? p.exCount : 1;
    add(WFC_WARMUP, p.warmup, 0, 0, 0);
    int k = 0;                                           // the exercise turn, across sets
    for (uint8_t set = 1; set <= p.sets; set++){
        for (uint8_t round = 1; round <= p.rounds; round++, k++){
            const uint8_t ex = (uint8_t)(k % exCount);
            add(WFC_WORK, p.work, round, set, ex);
            const bool lastRound = round == p.rounds;
            if (!lastRound) add(WFC_REST, p.rest, round, set, (uint8_t)((k + 1) % exCount));
            else if (set < p.sets) add(WFC_SET_REST, p.setRest, round, set, (uint8_t)((k + 1) % exCount));
        }
    }
    add(WFC_COOLDOWN, p.cooldown, 0, 0, 0);
    return n;
}

uint32_t wfc_Total_Seconds(const Wfc_Phase_t* phases, int count){
    uint32_t t = 0;
    for (int i = 0; i < count; i++) t += phases[i].seconds;
    return t;
}

// Cues ---------------------------------------------------------------------------------------------------------------
static const char* const CUES[WFC_LANGUAGES][WFC_CUES] = {
    {"Warm up.", "%s! Go!", "Last round! %s!", "Rest. Next: %s.", "Set %d done. Rest.", "Cool down.", "10 seconds.", "10 seconds. Last round!",
     "Halfway.", "Workout complete. Great job!", "%s. Hold.", "Switch. Next: %s.", "Focus time. %s", "Time for a short break.",
     "Time for a long break.", "Back to focus.", "Today's goal reached!"},
    {"Échauffement.", "%s ! C'est parti !", "Dernier tour ! %s !", "Repos. Ensuite : %s.", "Série %d terminée. Repos.", "Retour au calme.",
     "10 secondes.", "10 secondes. Dernier tour !", "À mi-chemin.", "Séance terminée. Bravo !", "%s. Tenez la position.",
     "Changez. Ensuite : %s.", "C'est l'heure de se concentrer. %s", "Petite pause.", "Longue pause.", "On se reconcentre.",
     "Objectif du jour atteint !"},
    {"Calentamiento.", "¡%s! ¡Vamos!", "¡Última ronda! ¡%s!", "Descanso. Siguiente: %s.", "Serie %d terminada. Descanso.", "Vuelta a la calma.",
     "10 segundos.", "10 segundos. ¡Última ronda!", "A la mitad.", "Entrenamiento terminado. ¡Buen trabajo!", "%s. Mantén.",
     "Cambia. Siguiente: %s.", "Hora de concentrarse. %s", "Hora de un descanso corto.", "Hora de un descanso largo.",
     "De vuelta a la concentración.", "¡Meta del día cumplida!"},
    {"Aufwärmen.", "%s! Los!", "Letzte Runde! %s!", "Pause. Als Nächstes: %s.", "Satz %d geschafft. Pause.", "Abkühlen.", "10 Sekunden.",
     "10 Sekunden. Letzte Runde!", "Halbzeit.", "Training geschafft. Gut gemacht!", "%s. Halten.", "Wechseln. Als Nächstes: %s.",
     "Zeit zum Konzentrieren. %s", "Zeit für eine kurze Pause.", "Zeit für eine lange Pause.", "Zurück an die Arbeit.", "Tagesziel erreicht!"},
    {"Aquecimento.", "%s! Vai!", "Última rodada! %s!", "Descanso. A seguir: %s.", "Série %d concluída. Descanso.", "Desaceleração.",
     "10 segundos.", "10 segundos. Última rodada!", "Metade.", "Treino concluído. Bom trabalho!", "%s. Segure.", "Troque. A seguir: %s.",
     "Hora de focar. %s", "Hora de uma pausa curta.", "Hora de uma pausa longa.", "De volta ao foco.", "Meta do dia alcançada!"},
};

void wfc_Cue(char* dest, size_t size, uint8_t language, uint8_t cue, const char* text, int number){
    if (!size) return;
    dest[0] = '\0';
    if (cue >= WFC_CUES) return;
    const char* f = CUES[language < WFC_LANGUAGES ? language : WFC_EN][cue];
    // Each cue has at most one %s or one %d.
    const char* p = strchr(f, '%');
    if (!p){ snprintf(dest, size, "%s", f); return; }
    char head[96];
    const size_t h = (size_t)(p - f) < sizeof(head) - 1 ? (size_t)(p - f) : sizeof(head) - 1;
    memcpy(head, f, h);
    head[h] = '\0';
    if (p[1] == 'd'){ snprintf(dest, size, "%s%d%s", head, number, p + 2); return; }
    const bool empty = !text || !text[0];
    // An empty exercise or task: its punctuation goes too ("%s! Go!" is "Go!", "Focus time. %s" is "Focus time.").
    const char* tail = p + 2;
    if (empty && (*tail == '!' || *tail == '.')) tail++;
    snprintf(dest, size, "%s%s%s", head, empty ? "" : text, tail);
    if (!empty) return;
    char* d = dest;
    while (*d == ' ' || *d == '!' || *d == '.') d++;
    if (!strncmp(d, "\xC2\xA1 ", 3)) d += 3;              // Spanish: "¡ ¡Vamos!"
    if (d != dest) memmove(dest, d, strlen(d) + 1);
    size_t n = strlen(dest);
    while (n && dest[n - 1] == ' ') dest[--n] = '\0';
}

const char* wfc_Language_Code(uint8_t language){
    static const char* const C[WFC_LANGUAGES] = {"en", "fr", "es", "de", "pt"};
    return C[language < WFC_LANGUAGES ? language : WFC_EN];
}

const char* wfc_Phase_Name(uint8_t type, uint8_t style){
    switch (type){
        case WFC_WARMUP: return "Warm-up";
        case WFC_WORK: return style == WFC_STRETCH ? "Hold" : "Work";
        case WFC_REST: return style == WFC_STRETCH ? "Switch" : "Rest";
        case WFC_SET_REST: return "Set break";
        case WFC_COOLDOWN: return "Cool-down";
        default: return "";
    }
}

const char* wfc_Ambient_Name(uint8_t ambient){
    static const char* const N[WFC_AMBIENTS] = {"Off", "Rain", "Cafe", "Brown noise", "Pink noise", "White noise", "Ocean", "Fireplace"};
    return N[ambient < WFC_AMBIENTS ? ambient : 0];
}

// The week -----------------------------------------------------------------------------------------------------------
void wfc_Log_Clear(Wfc_Log_t& log){
    memset(&log, 0, sizeof(log));
    log.magic = WFC_SETTINGS_MAGIC;
}

Wfc_Day_t& wfc_Log_Day(Wfc_Log_t& log, uint32_t day){
    int oldest = 0;
    for (int i = 0; i < 7; i++){
        if (log.days[i].day == day) return log.days[i];
        if (log.days[i].day < log.days[oldest].day) oldest = i;
    }
    memset(&log.days[oldest], 0, sizeof(Wfc_Day_t));
    log.days[oldest].day = day;
    return log.days[oldest];
}

const Wfc_Day_t* wfc_Log_Find(const Wfc_Log_t& log, uint32_t day){
    for (const Wfc_Day_t& d : log.days) if (d.day == day && day) return &d;
    return nullptr;
}

static void streak_Step(uint32_t& last, uint16_t& streak, uint16_t& best, uint32_t day){
    if (last == day) return;
    streak = (last && last + 1 == day) ? (uint16_t)(streak + 1) : 1;
    last = day;
    if (streak > best) best = streak;
}

void wfc_Log_Workout(Wfc_Log_t& log, uint32_t day, uint32_t seconds, bool counts){
    Wfc_Day_t& d = wfc_Log_Day(log, day);
    const uint32_t m = d.workoutMin + (seconds + 30) / 60;
    d.workoutMin = (uint16_t)(m > 65535 ? 65535 : m);
    if (counts){
        if (d.workouts < 255) d.workouts++;
        log.totalWorkouts++;
        streak_Step(log.lastWorkoutDay, log.workoutStreak, log.bestWorkoutStreak, day);
    }
}

void wfc_Log_Focus(Wfc_Log_t& log, uint32_t day, uint32_t minutes, bool session){
    Wfc_Day_t& d = wfc_Log_Day(log, day);
    const uint32_t m = d.focusMin + minutes;
    d.focusMin = (uint16_t)(m > 65535 ? 65535 : m);
    log.totalFocusMin += minutes;
    if (session){
        if (d.sessions < 255) d.sessions++;
        streak_Step(log.lastFocusDay, log.focusStreak, log.bestFocusStreak, day);
    }
}

uint16_t wfc_Streak(uint32_t lastDay, uint16_t streak, uint32_t today){
    return (lastDay && (lastDay == today || lastDay + 1 == today)) ? streak : 0;
}

void wfc_Clock(char* dest, size_t size, uint32_t s){
    if (s >= 3600) snprintf(dest, size, "%lu:%02lu:%02lu", (unsigned long)(s / 3600), (unsigned long)(s / 60 % 60), (unsigned long)(s % 60));
    else snprintf(dest, size, "%lu:%02lu", (unsigned long)(s / 60), (unsigned long)(s % 60));
}
