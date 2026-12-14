// Space Explorer: the bodies and their facts, levels and questions. No panel or sound here (tested on a PC).
#include "spx_Model.h"
#include <stdio.h>
#include <string.h>

// The facts. Sizes are widths (diameters) compared with Earth's; a day is sunrise to sunrise; a year is once round the
// Sun. Each value fits 20 characters of the panel's small font; each fun fact, a few lines.
const Spx_Info_t SPX_INFO[SPX_BODIES] = {
    {"THE SUN", "The Sun", "THE STAR IN THE MIDDLE",
     {{"SIZE", "109 EARTHS WIDE"}, {"WHAT", "A STAR"}, {"LIGHT", "8 MINUTES TO US"}, {"HEAT", "FAR TOO HOT TO VISIT"},
      {"AGE", "4.6 BILLION YEARS"}},
     {"The Sun is a star. It is so big that about a million Earths could fit inside it.",
      "Light from the Sun takes about 8 minutes to reach us on Earth."},
     "No spacecraft can land on the Sun: it is far too hot! Parker Solar Probe flies close to it to study it.",
     "TOO HOT TO LAND"},
    {"MERCURY", "Mercury", "1ST PLANET FROM THE SUN",
     {{"SIZE", "UNDER HALF EARTH"}, {"DAY", "176 EARTH DAYS"}, {"YEAR", "88 EARTH DAYS"}, {"MOONS", "NONE"},
      {"HEAT", "HOT DAYS, ICY NIGHTS"}},
     {"Mercury is the smallest planet, and the closest to the Sun.",
      "Mercury races round the Sun faster than any other planet."},
     "Real spacecraft took about 7 years to get into orbit round Mercury.",
     "ABOUT 7 YEARS"},
    {"VENUS", "Venus", "2ND PLANET FROM THE SUN",
     {{"SIZE", "NEARLY EARTH'S"}, {"DAY", "117 EARTH DAYS"}, {"YEAR", "225 EARTH DAYS"}, {"MOONS", "NONE"},
      {"HEAT", "THE HOTTEST PLANET"}},
     {"Venus is the hottest planet, hot enough to melt lead.",
      "Venus spins the other way from most planets, so there the Sun rises in the west."},
     "Real spacecraft took about 4 to 5 months to fly to Venus.",
     "4 TO 5 MONTHS"},
    {"EARTH", "Earth", "3RD PLANET: OUR HOME",
     {{"SIZE", "12,742 KM WIDE"}, {"DAY", "24 HOURS"}, {"YEAR", "365 DAYS"}, {"MOONS", "1: THE MOON"},
      {"HEAT", "JUST RIGHT FOR LIFE"}},
     {"Earth is the only planet we know of with life on it.",
      "Most of Earth is covered in water. That is why it looks blue from space."},
     "You are already here! Earth is where every rocket trip starts.",
     "YOU ARE HERE"},
    {"THE MOON", "The Moon", "EARTH'S MOON",
     {{"SIZE", "1/4 OF EARTH"}, {"DAY", "29.5 EARTH DAYS"}, {"ORBIT", "EARTH IN 27 DAYS"}, {"AWAY", "384,000 KM"},
      {"HEAT", "HOT DAYS, ICY NIGHTS"}},
     {"Twelve astronauts have walked on the Moon.",
      "The Moon always shows the same side to Earth."},
     "Astronauts took about 3 days to fly to the Moon.",
     "ABOUT 3 DAYS"},
    {"MARS", "Mars", "4TH PLANET FROM THE SUN",
     {{"SIZE", "HALF OF EARTH"}, {"DAY", "24 HOURS 40 MIN"}, {"YEAR", "687 EARTH DAYS"}, {"MOONS", "2 SMALL ONES"},
      {"HEAT", "VERY COLD"}},
     {"Mars looks red because its ground is covered in rusty dust.",
      "Mars has the biggest volcano we know of. It is called Olympus Mons."},
     "Spacecraft take about 7 months to fly to Mars.",
     "ABOUT 7 MONTHS"},
    {"JUPITER", "Jupiter", "5TH PLANET FROM THE SUN",
     {{"SIZE", "11 EARTHS WIDE"}, {"DAY", "ABOUT 10 HOURS"}, {"YEAR", "12 EARTH YEARS"}, {"MOONS", "MORE THAN 90"},
      {"HEAT", "FREEZING CLOUDS"}},
     {"Jupiter is the biggest planet. More than 1,000 Earths could fit inside it.",
      "Jupiter's Great Red Spot is a giant storm, bigger than Earth."},
     "The Juno spacecraft took about 5 years to reach Jupiter.",
     "ABOUT 5 YEARS"},
    {"SATURN", "Saturn", "6TH PLANET FROM THE SUN",
     {{"SIZE", "9 EARTHS WIDE"}, {"DAY", "ABOUT 10.5 HOURS"}, {"YEAR", "29 EARTH YEARS"}, {"MOONS", "MORE THAN 200"},
      {"HEAT", "FREEZING COLD"}},
     {"Saturn's bright rings are made of pieces of ice and rock.",
      "Saturn is so light for its size, it would float in a giant bath of water."},
     "The Cassini spacecraft took almost 7 years to reach Saturn.",
     "ALMOST 7 YEARS"},
    {"URANUS", "Uranus", "7TH PLANET FROM THE SUN",
     {{"SIZE", "4 EARTHS WIDE"}, {"DAY", "ABOUT 17 HOURS"}, {"YEAR", "84 EARTH YEARS"}, {"MOONS", "MORE THAN 25"},
      {"HEAT", "THE COLDEST AIR"}},
     {"Uranus spins on its side, as if it is rolling round the Sun.",
      "Uranus was the first planet found with a telescope."},
     "Voyager 2 took 8 and a half years to fly past Uranus.",
     "8 AND A HALF YEARS"},
    {"NEPTUNE", "Neptune", "8TH PLANET FROM THE SUN",
     {{"SIZE", "ABOUT 4 EARTHS"}, {"DAY", "ABOUT 16 HOURS"}, {"YEAR", "165 EARTH YEARS"}, {"MOONS", "MORE THAN 15"},
      {"HEAT", "ICY COLD"}},
     {"Neptune is the planet farthest from the Sun.",
      "Neptune has the fastest winds of any planet."},
     "Voyager 2 took 12 years to fly past Neptune.",
     "12 YEARS"},
    {"COMET", "Halley's Comet", "HALLEY'S COMET",
     {{"SIZE", "ABOUT 15 KM LONG"}, {"MADE OF", "ICE AND DUST"}, {"COMES", "EVERY 76 YEARS"}, {"NEXT", "IN 2061"},
      {"TAIL", "AWAY FROM THE SUN"}},
     {"A comet is a ball of ice and dust. Near the Sun it grows a long, glowing tail.",
      "Halley's Comet comes back about every 76 years. It will next be seen in 2061."},
     "The Giotto spacecraft took about 8 months to meet Halley's Comet.",
     "ABOUT 8 MONTHS"},
};

uint32_t spx_Colour(uint8_t b){
    static const uint32_t C[SPX_BODIES] = {0xFFC830, 0xB4AAA0, 0xF0D088, 0x3C8CFF, 0xD2D2D2, 0xE0603C, 0xE0B080, 0xF0D890,
                                           0x96DCE6, 0x4070F0, 0xC8E8FF};
    return b < SPX_BODIES ? C[b] : 0xFFFFFF;
}

bool spx_Is_Planet(uint8_t b){ return b >= SPX_MERCURY && b <= SPX_NEPTUNE && b != SPX_MOON; }

int spx_Trips(uint8_t* out, int max){
    int n = 0;
    for (uint8_t b = 0; b < SPX_BODIES && n < max; b++) if (b != SPX_EARTH) out[n++] = b;
    return n;
}

// Settings ----------------------------------------------------------------------------------------------------------------
void spx_Settings_Default(Spx_Settings_t& s){
    memset(&s, 0, sizeof(s));
    s.magic = SPX_SETTINGS_MAGIC;
    s.startLevel = SPX_BY_AGE;
    s.countdown = 5;
    memset(s.level, 0xFF, sizeof(s.level));
}

void spx_Settings_Clamp(Spx_Settings_t& s){
    s.magic = SPX_SETTINGS_MAGIC;
    if (s.startLevel >= SPX_LEVELS && s.startLevel != SPX_BY_AGE) s.startLevel = SPX_BY_AGE;
    if (s.countdown != 3 && s.countdown != 5 && s.countdown != 10) s.countdown = 5;
    for (int i = 0; i < SPX_CHILDREN; i++){
        if (s.level[i] != 0xFF && s.level[i] >= SPX_LEVELS) s.level[i] = 0xFF;
        if (s.right[i] > s.asked[i]) s.right[i] = s.asked[i];
        s.visited[i] &= (uint16_t)((1u << SPX_BODIES) - 1);
    }
}

// Levels and progress -------------------------------------------------------------------------------------------------
uint8_t spx_Level_For_Age(uint8_t age){
    if (age <= 7) return SPX_ROOKIE;
    if (age <= 9) return SPX_ASTRONAUT;
    return SPX_COMMANDER;
}

const char* spx_Level_Name(uint8_t level){
    static const char* const N[SPX_LEVELS] = {"ROOKIE", "ASTRONAUT", "COMMANDER"};
    return N[level < SPX_LEVELS ? level : 0];
}

uint8_t spx_Next_Level(uint8_t level, uint8_t right){
    if (level >= SPX_LEVELS) level = 0;
    if (right >= 7 && level + 1 < SPX_LEVELS) return (uint8_t)(level + 1);
    if (right <= 3 && level > 0) return (uint8_t)(level - 1);
    return level;
}

uint16_t spx_Stars(uint8_t right){ return (uint16_t)(right + (right >= 7 ? 3 : right >= 5 ? 2 : right >= 3 ? 1 : 0)); }

int spx_Visited(const Spx_Settings_t& s, uint8_t real){
    if (real >= SPX_CHILDREN) return 0;
    int n = 0;
    for (uint16_t b = s.visited[real]; b; b &= (uint16_t)(b - 1)) n++;
    return n;
}

// Questions -----------------------------------------------------------------------------------------------------------
uint32_t spx_Random(uint32_t& s){
    s ^= s << 13; s ^= s >> 17; s ^= s << 5;
    return s;
}

// Widths in km and moons (for the comparisons only; the cards say "more than" where the count still grows).
static const float WIDTH[SPX_BODIES] = {1392700, 4879, 12104, 12742, 3474, 6779, 139820, 116460, 50724, 49244, 15};
static const uint16_t MOONS[SPX_BODIES] = {0, 0, 0, 1, 0, 2, 95, 274, 28, 16, 0};
static const uint8_t FROM_SUN[SPX_BODIES] = {0, 1, 2, 3, 0, 4, 5, 6, 7, 8, 0};

struct Spx_Fact_t { const char* question; const char* answers[3]; };      // the first answer is right
static const Spx_Fact_t FACTS[] = {
    {"How many moons does Mars have?", {"2", "1", "None"}},
    {"How many moons does Earth have?", {"1", "2", "None"}},
    {"How many planets go round the Sun?", {"8", "5", "12"}},
    {"What is the Sun?", {"A star", "A planet", "A moon"}},
    {"What are Saturn's rings made of?", {"Ice and rock", "Gold", "Fire"}},
    {"Why does Mars look red?", {"Rusty dust", "Hot lava", "Red plants"}},
    {"What is a comet made of?", {"Ice and dust", "Fire", "Metal"}},
    {"How long is a year on Earth?", {"365 days", "100 days", "1,000 days"}},
    {"How long is a year on Mercury?", {"88 Earth days", "365 days", "12 years"}},
    {"How long does sunlight take to reach Earth?", {"About 8 minutes", "About 8 seconds", "About 8 days"}},
    {"What is Jupiter's Great Red Spot?", {"A giant storm", "A volcano", "A lake"}},
    {"When will Halley's Comet be seen next?", {"In 2061", "In 2030", "In 2100"}},
    {"How many people have walked on the Moon?", {"12", "2", "100"}},
    {"Which way does a comet's tail point?", {"Away from the Sun", "At the Sun", "Down"}},
    {"How long is a day on Jupiter?", {"About 10 hours", "About 10 days", "About 10 years"}},
};
static const int FACT_COUNT = (int)(sizeof(FACTS) / sizeof(FACTS[0]));

struct Spx_Pick_t { const char* shown; const char* said; };
static const Spx_Pick_t PICKS[SPX_ASKS] = {
    {"WHICH IS THE BIGGEST?", "Which one is the biggest?"},
    {"WHICH IS THE SMALLEST?", "Which one is the smallest?"},
    {"WHICH IS CLOSEST TO THE SUN?", "Which planet is closest to the Sun?"},
    {"WHICH IS FARTHEST FROM THE SUN?", "Which planet is farthest from the Sun?"},
    {"WHICH IS THE HOTTEST PLANET?", "Which planet is the hottest?"},
    {"WHICH HAS BIG, BRIGHT RINGS?", "Which planet has big, bright rings?"},
    {"WHICH IS THE RED PLANET?", "Which one is the red planet?"},
    {"WHICH PLANET DO WE LIVE ON?", "Which planet do we live on?"},
    {"WHICH ONE IS A STAR?", "Which one is a star?"},
    {"WHICH HAS THE MOST MOONS?", "Which planet has the most moons?"},
    {"WHICH SPINS ON ITS SIDE?", "Which planet spins on its side?"},
    {"WHICH HAS THE FASTEST WINDS?", "Which planet has the fastest winds?"},
    {"WHICH HAS THE GREAT RED SPOT?", "Which planet has the Great Red Spot?"},
};

static const uint8_t ROOKIE_BODIES[] = {SPX_SUN, SPX_EARTH, SPX_MOON, SPX_MARS, SPX_JUPITER, SPX_SATURN};
static const uint8_t PLANETS[] = {SPX_MERCURY, SPX_VENUS, SPX_EARTH, SPX_MARS, SPX_JUPITER, SPX_SATURN, SPX_URANUS, SPX_NEPTUNE};

#define USED_BODY(b)  (1ull << (b))
#define USED_ASK(a)   (1ull << (16 + (a)))
#define USED_FACT(f)  (1ull << (32 + (f)))

// Two others from @p pool, not @p answer, nor any @p ok() refuses.
template <typename F> static void others(uint8_t answer, const uint8_t* pool, int n, uint8_t* out, uint32_t& rng, F ok){
    uint8_t cand[SPX_BODIES];
    int m = 0;
    for (int i = 0; i < n; i++) if (pool[i] != answer && ok(pool[i])) cand[m++] = pool[i];
    for (int k = 0; k < 2; k++){
        const int j = m > 0 ? (int)(spx_Random(rng) % (uint32_t)m) : 0;
        out[k] = m > 0 ? cand[j] : (uint8_t)((answer + 1 + k) % SPX_BODIES);
        if (m > 0){ cand[j] = cand[--m]; }
    }
}

// The one of three a pick question wants (by width, order from the Sun or moons). 0xFF if two tie.
static uint8_t best_Of(uint8_t ask, const uint8_t* c){
    int best = -1;
    bool tie = false;
    float top = 0;
    for (int i = 0; i < 3; i++){
        float v;
        switch (ask){
            case SPX_BIGGEST: v = WIDTH[c[i]]; break;
            case SPX_SMALLEST: v = -WIDTH[c[i]]; break;
            case SPX_CLOSEST: v = -(float)FROM_SUN[c[i]]; break;
            case SPX_FARTHEST: v = FROM_SUN[c[i]]; break;
            default: v = MOONS[c[i]]; break;
        }
        if (best < 0 || v > top){ best = i; top = v; tie = false; }
        else if (v == top) tie = true;
    }
    return tie || best < 0 ? 0xFF : c[best];
}

static void shuffle_In(Spx_Question_t& q, uint8_t answer, const uint8_t* two, uint32_t& rng){
    q.answer = (uint8_t)(spx_Random(rng) % 3);
    int k = 0;
    for (int c = 0; c < 3; c++) q.choice[c] = c == q.answer ? answer : two[k++];
}

void spx_Make(Spx_Question_t& q, uint8_t level, uint64_t& used, uint32_t& rng){
    memset(&q, 0, sizeof(q));
    if (level >= SPX_LEVELS) level = 0;
    const uint32_t r = spx_Random(rng) % 100;
    q.kind = level == SPX_ROOKIE ? (r < 60 ? SPX_Q_WHICH : SPX_Q_PICK)
           : level == SPX_ASTRONAUT ? (r < 50 ? SPX_Q_WHICH : SPX_Q_PICK)
           : (r < 35 ? SPX_Q_WHICH : r < 70 ? SPX_Q_PICK : SPX_Q_FACT);

    if (q.kind == SPX_Q_FACT){
        int fresh = 0;
        for (int f = 0; f < FACT_COUNT; f++) if (!(used & USED_FACT(f))) fresh++;
        if (!fresh){ for (int f = 0; f < FACT_COUNT; f++) used &= ~USED_FACT(f); fresh = FACT_COUNT; }
        int pick = (int)(spx_Random(rng) % (uint32_t)fresh);
        for (int f = 0; f < FACT_COUNT; f++){
            if (used & USED_FACT(f)) continue;
            if (pick-- == 0){ q.fact = (uint8_t)f; break; }
        }
        used |= USED_FACT(q.fact);
        // The right answer (0) in a random place, the others after it.
        q.answer = (uint8_t)(spx_Random(rng) % 3);
        const uint8_t swap = (uint8_t)(spx_Random(rng) & 1);
        int k = 1;
        for (int c = 0; c < 3; c++) q.order[c] = c == q.answer ? 0 : (uint8_t)(swap ? 3 - k++ : k++);
        return;
    }

    if (q.kind == SPX_Q_WHICH){
        const uint8_t* pool = level == SPX_ROOKIE ? ROOKIE_BODIES : nullptr;
        uint8_t all[SPX_BODIES];
        int n = 0;
        if (pool){ for (unsigned i = 0; i < sizeof(ROOKIE_BODIES); i++) all[n++] = ROOKIE_BODIES[i]; }
        else for (uint8_t b = 0; b < SPX_BODIES; b++) if (level == SPX_COMMANDER || b != SPX_COMET) all[n++] = b;
        int fresh = 0;
        for (int i = 0; i < n; i++) if (!(used & USED_BODY(all[i]))) fresh++;
        if (!fresh){ for (int i = 0; i < n; i++) used &= ~USED_BODY(all[i]); fresh = n; }
        int pick = (int)(spx_Random(rng) % (uint32_t)fresh);
        for (int i = 0; i < n; i++){
            if (used & USED_BODY(all[i])) continue;
            if (pick-- == 0){ q.body = all[i]; break; }
        }
        used |= USED_BODY(q.body);
        uint8_t two[2];
        others(q.body, all, n, two, rng, [](uint8_t){ return true; });
        shuffle_In(q, q.body, two, rng);
        return;
    }

    // Pick: the asks for the level, one not asked this round.
    static const uint8_t ASKS_0[] = {SPX_RINGS, SPX_RED, SPX_HOME, SPX_STAR, SPX_BIGGEST};
    static const uint8_t ASKS_1[] = {SPX_RINGS, SPX_RED, SPX_HOME, SPX_BIGGEST, SPX_SMALLEST, SPX_CLOSEST, SPX_FARTHEST, SPX_HOTTEST};
    static const uint8_t ASKS_2[] = {SPX_BIGGEST, SPX_SMALLEST, SPX_CLOSEST, SPX_FARTHEST, SPX_HOTTEST, SPX_MOST_MOONS,
                                     SPX_SIDE, SPX_WINDIEST, SPX_STORM, SPX_RINGS};
    const uint8_t* asks = level == SPX_ROOKIE ? ASKS_0 : level == SPX_ASTRONAUT ? ASKS_1 : ASKS_2;
    const int na = level == SPX_ROOKIE ? (int)sizeof(ASKS_0) : level == SPX_ASTRONAUT ? (int)sizeof(ASKS_1) : (int)sizeof(ASKS_2);
    int fresh = 0;
    for (int i = 0; i < na; i++) if (!(used & USED_ASK(asks[i]))) fresh++;
    if (!fresh){ for (int i = 0; i < na; i++) used &= ~USED_ASK(asks[i]); fresh = na; }
    int pick = (int)(spx_Random(rng) % (uint32_t)fresh);
    for (int i = 0; i < na; i++){
        if (used & USED_ASK(asks[i])) continue;
        if (pick-- == 0){ q.ask = asks[i]; break; }
    }
    used |= USED_ASK(q.ask);

    const uint8_t* pool = level == SPX_ROOKIE ? ROOKIE_BODIES : PLANETS;
    const int np = level == SPX_ROOKIE ? (int)sizeof(ROOKIE_BODIES) : (int)sizeof(PLANETS);
    uint8_t two[2];
    switch (q.ask){
        case SPX_BIGGEST: case SPX_SMALLEST: case SPX_CLOSEST: case SPX_FARTHEST: case SPX_MOST_MOONS: {
            // Three from the pool (planets only for the order from the Sun and the moons), until one clearly wins.
            const bool planetsOnly = q.ask == SPX_CLOSEST || q.ask == SPX_FARTHEST || q.ask == SPX_MOST_MOONS;
            for (int tries = 0; tries < 20; tries++){
                uint8_t c[3];
                const uint8_t* p = planetsOnly ? PLANETS : pool;
                const int n = planetsOnly ? (int)sizeof(PLANETS) : np;
                c[0] = p[spx_Random(rng) % (uint32_t)n];
                others(c[0], p, n, &c[1], rng, [](uint8_t){ return true; });
                const uint8_t b = best_Of(q.ask, c);
                if (b == 0xFF) continue;
                q.body = b;
                uint8_t rest[2];
                int k = 0;
                for (int i = 0; i < 3; i++) if (c[i] != b) rest[k++] = c[i];
                shuffle_In(q, b, rest, rng);
                return;
            }
            // Never reached with these lists; a safe question anyway.
            q.ask = SPX_HOME;
        }
        // fall through
        default: break;
    }
    switch (q.ask){
        case SPX_HOTTEST: q.body = SPX_VENUS; others(q.body, PLANETS, sizeof(PLANETS), two, rng, [](uint8_t){ return true; }); break;
        case SPX_RINGS:
            // Saturn and two with no rings at all (the other giants have faint ones).
            q.body = SPX_SATURN;
            others(q.body, level == SPX_ROOKIE ? ROOKIE_BODIES : PLANETS, level == SPX_ROOKIE ? sizeof(ROOKIE_BODIES) : sizeof(PLANETS),
                   two, rng, [](uint8_t b){ return b != SPX_JUPITER && b != SPX_URANUS && b != SPX_NEPTUNE && b != SPX_SUN; });
            break;
        case SPX_RED:
            q.body = SPX_MARS;
            others(q.body, pool, np, two, rng, [](uint8_t b){ return b != SPX_JUPITER && b != SPX_SUN; });
            break;
        case SPX_STAR: q.body = SPX_SUN; others(q.body, pool, np, two, rng, [](uint8_t){ return true; }); break;
        case SPX_SIDE: q.body = SPX_URANUS; others(q.body, PLANETS, sizeof(PLANETS), two, rng, [](uint8_t){ return true; }); break;
        case SPX_WINDIEST: q.body = SPX_NEPTUNE; others(q.body, PLANETS, sizeof(PLANETS), two, rng, [](uint8_t){ return true; }); break;
        case SPX_STORM: q.body = SPX_JUPITER; others(q.body, PLANETS, sizeof(PLANETS), two, rng, [](uint8_t){ return true; }); break;
        default: q.ask = SPX_HOME; q.body = SPX_EARTH; others(q.body, pool, np, two, rng, [](uint8_t){ return true; }); break;
    }
    shuffle_In(q, q.body, two, rng);
}

const char* spx_Question_Text(const Spx_Question_t& q){
    switch (q.kind){
        case SPX_Q_PICK: return PICKS[q.ask < SPX_ASKS ? q.ask : 0].shown;
        case SPX_Q_FACT: return FACTS[q.fact < FACT_COUNT ? q.fact : 0].question;
        default: return q.body == SPX_SUN || q.body == SPX_MOON || q.body == SPX_COMET ? "WHAT IS THIS?" : "WHICH PLANET IS THIS?";
    }
}

void spx_Prompt(const Spx_Question_t& q, char* out, size_t n){
    switch (q.kind){
        case SPX_Q_PICK: snprintf(out, n, "%s", PICKS[q.ask < SPX_ASKS ? q.ask : 0].said); break;
        case SPX_Q_FACT: snprintf(out, n, "%s", FACTS[q.fact < FACT_COUNT ? q.fact : 0].question); break;
        default: snprintf(out, n, "%s", q.body == SPX_SUN || q.body == SPX_MOON || q.body == SPX_COMET ? "What is this?" : "Which planet is this?"); break;
    }
}

const char* spx_Choice_Text(const Spx_Question_t& q, int c){
    if (c < 0 || c > 2) return "";
    if (q.kind == SPX_Q_FACT) return FACTS[q.fact < FACT_COUNT ? q.fact : 0].answers[q.order[c] % 3];
    return SPX_INFO[q.choice[c] % SPX_BODIES].name;
}

void spx_Answer_Text(const Spx_Question_t& q, char* out, size_t n){
    if (q.kind == SPX_Q_FACT){ snprintf(out, n, "%s.", FACTS[q.fact < FACT_COUNT ? q.fact : 0].answers[0]); return; }
    const Spx_Info_t& b = SPX_INFO[q.body % SPX_BODIES];
    if (q.kind == SPX_Q_PICK) snprintf(out, n, "%s! %s", b.spoken, b.fun[0]);
    else snprintf(out, n, "It's %s.", b.spoken);
}
