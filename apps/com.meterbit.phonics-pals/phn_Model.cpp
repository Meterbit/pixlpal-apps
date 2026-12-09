// Phonics Pals: words, pictures, levels and questions. No panel or sound here (tested on a PC).
#include "phn_Model.h"
#include <stdio.h>
#include <string.h>
#include <ctype.h>

// Same order as the pictures in phn_Art.cpp.
const Phn_Word_t PHN_WORDS[] = {
    {"ant", "ant"}, {"apple", "apple"}, {"bed", "bed"}, {"bee", "bee"}, {"bus", "bus"}, {"box", "box"}, {"cat", "cat"},
    {"cup", "cup"}, {"dog", "dog"}, {"duck", "duck"}, {"egg", "egg"}, {"fish", "fish"}, {"fox", "fox"}, {"gift", "gift"},
    {"hat", "hat"}, {"hen", "hen"}, {"house", "house"}, {"jam", "jam"}, {"kite", "kite"}, {"leaf", "leaf"},
    {"moon", "moon"}, {"nest", "nest"}, {"owl", "owl"}, {"pig", "pig"}, {"rocket", "rocket"}, {"sun", "sun"},
    {"star", "star"}, {"tree", "tree"}, {"umbrella", "umbrella"}, {"van", "van"}, {"web", "web"}, {"yoyo", "yo-yo"},
};
const int PHN_WORD_COUNT = (int)(sizeof(PHN_WORDS) / sizeof(PHN_WORDS[0]));

const char* const PHN_SIGHT_WORDS[] = {
    "the", "and", "is", "to", "I", "you", "we", "go", "a", "in", "it", "he", "she", "my", "me", "see", "can", "look",
    "up", "no", "yes", "said", "was", "for", "at", "on",
};
const int PHN_SIGHT_COUNT = (int)(sizeof(PHN_SIGHT_WORDS) / sizeof(PHN_SIGHT_WORDS[0]));

static bool is_Vowel(char c){ return c == 'a' || c == 'e' || c == 'i' || c == 'o' || c == 'u'; }

bool phn_Is_Cvc(int i){
    if (i < 0 || i >= PHN_WORD_COUNT) return false;
    const char* w = PHN_WORDS[i].word;
    return strlen(w) == 3 && !is_Vowel(w[0]) && is_Vowel(w[1]) && !is_Vowel(w[2]) && w[2] != 'w' && w[2] != 'y';
}

// Settings ------------------------------------------------------------------------------------------------------------
void phn_Settings_Default(Phn_Settings_t& s){
    memset(&s, 0, sizeof(s));
    s.magic = PHN_SETTINGS_MAGIC;
    s.startLevel = PHN_BY_AGE;
    s.letterCase = PHN_CASE_AUTO;
    s.activities = PHN_ALL_ACTIVITIES;
    s.voice = PHN_VOICE_UK;
    memset(s.level, 0xFF, sizeof(s.level));
}

void phn_Settings_Clamp(Phn_Settings_t& s){
    s.magic = PHN_SETTINGS_MAGIC;
    if (s.startLevel >= PHN_LEVELS && s.startLevel != PHN_BY_AGE) s.startLevel = PHN_BY_AGE;
    if (s.letterCase > PHN_CASE_AUTO) s.letterCase = PHN_CASE_AUTO;
    s.activities &= PHN_ALL_ACTIVITIES;
    if (!s.activities) s.activities = PHN_ALL_ACTIVITIES;
    if (s.voice > PHN_VOICE_US) s.voice = PHN_VOICE_UK;
    for (int i = 0; i < PHN_CHILDREN; i++) if (s.level[i] != 0xFF && s.level[i] >= PHN_LEVELS) s.level[i] = 0xFF;
    s.smallReady &= 0x07;
    for (int i = 0; i < PHN_CHILDREN; i++){
        s.letters[i] &= 0x03FFFFFFu;
        if (s.right[i] > s.asked[i]) s.right[i] = s.asked[i];
    }
}

// Levels --------------------------------------------------------------------------------------------------------------
uint8_t phn_Level_For_Age(uint8_t age){
    if (age <= 4) return PHN_LV_LETTERS;
    if (age == 5) return PHN_LV_SOUNDS;
    if (age == 6) return PHN_LV_SPELL;
    return PHN_LV_READ;
}

const char* phn_Level_Name(uint8_t level){
    static const char* const names[PHN_LEVELS] = {"LETTERS", "SOUNDS", "SPELL", "READ"};
    return level < PHN_LEVELS ? names[level] : names[0];
}

uint8_t phn_Enabled_Level(uint8_t level, uint8_t activities){
    activities &= PHN_ALL_ACTIVITIES;
    if (!activities) activities = PHN_ALL_ACTIVITIES;
    if (level >= PHN_LEVELS) level = PHN_LEVELS - 1;
    if (activities & (1u << level)) return level;
    for (int d = 1; d < PHN_LEVELS; d++){
        if (level - d >= 0 && (activities & (1u << (level - d)))) return (uint8_t)(level - d);
        if (level + d < PHN_LEVELS && (activities & (1u << (level + d)))) return (uint8_t)(level + d);
    }
    return 0;
}

uint8_t phn_Next_Level(uint8_t level, uint8_t right, uint8_t activities){
    level = phn_Enabled_Level(level, activities);
    if (right >= 7){
        for (int l = level + 1; l < PHN_LEVELS; l++) if (activities & (1u << l)) return (uint8_t)l;
    } else if (right <= 3){
        for (int l = level - 1; l >= 0; l--) if (activities & (1u << l)) return (uint8_t)l;
    }
    return level;
}

uint16_t phn_Stars(uint8_t right){
    return (uint16_t)(right + (right >= 7 ? 3 : right >= 5 ? 2 : right >= 3 ? 1 : 0));
}

uint32_t phn_Random(uint32_t& state){
    uint32_t x = state ? state : 0x9E3779B9u;
    x ^= x << 13; x ^= x >> 17; x ^= x << 5;
    state = x;
    return x;
}

bool phn_Use_Small(const Phn_Settings_t& s, uint8_t real, uint8_t level, uint8_t kind, uint32_t& rng){
    if (s.letterCase == PHN_CASE_CAPITALS) return false;
    if (s.letterCase == PHN_CASE_SMALL) return true;
    const bool ready = level > PHN_LV_LETTERS || (s.smallReady & (1u << (real % PHN_CHILDREN)));
    if (!ready) return false;
    return kind == PHN_LETTER ? (phn_Random(rng) & 1) != 0 : true;
}

uint8_t phn_Kind_For(uint8_t level, uint32_t& rng){
    switch (level){
        case PHN_LV_LETTERS: return PHN_LETTER;
        case PHN_LV_SOUNDS: return PHN_SOUND;
        case PHN_LV_SPELL: return PHN_SPELL;
        default: return phn_Random(rng) % 8 < 3 ? PHN_SIGHT : PHN_READ;
    }
}

uint32_t phn_Letter_Bit(char c){
    c = (char)tolower((unsigned char)c);
    return c >= 'a' && c <= 'z' ? 1u << (c - 'a') : 0;
}

// Questions -----------------------------------------------------------------------------------------------------------
static void copy(char* out, size_t n, const char* in, bool upper){
    size_t i = 0;
    for (; in[i] && i + 1 < n; i++) out[i] = upper ? (char)toupper((unsigned char)in[i]) : in[i];
    out[i] = 0;
}

// One of @p n, not in @p used (all of them free again once every one has been).
static int pick_Unused(int n, uint32_t& used, uint32_t& rng, bool (*ok)(int) = nullptr){
    for (int pass = 0; pass < 2; pass++){
        int free = 0;
        for (int i = 0; i < n; i++) if (!(used & (1u << i)) && (!ok || ok(i))) free++;
        if (free){
            int k = (int)(phn_Random(rng) % (uint32_t)free);
            for (int i = 0; i < n; i++) if (!(used & (1u << i)) && (!ok || ok(i)) && k-- == 0){ used |= 1u << i; return i; }
        }
        // Everything asked: start again.
        for (int i = 0; i < n; i++) if (!ok || ok(i)) used &= ~(1u << i);
    }
    return 0;
}

// Puts the answer at a random place among the three.
static uint8_t shuffle_In(uint32_t& rng){ return (uint8_t)(phn_Random(rng) % 3); }

// A letter from @p from, not any in @p not.
static char other_Letter(const char* from, const char* not_, uint32_t& rng){
    const int n = (int)strlen(from);
    for (int tries = 0; tries < 64; tries++){
        const char c = from[phn_Random(rng) % (uint32_t)n];
        if (!strchr(not_, c)) return c;
    }
    for (int i = 0; i < n; i++) if (!strchr(not_, from[i])) return from[i];
    return 'z';
}

static bool cvc_Ok(int i){ return phn_Is_Cvc(i); }

static const char ALPHABET[] = "abcdefghijklmnopqrstuvwxyz";
static const char CONSONANTS[] = "bcdfghjklmnprstvwz";
static const char VOWELS[] = "aeiou";

static void three_Letters(Phn_Question_t& q, char answer, const char* pool, uint32_t& rng){
    char have[4] = {answer, 0, 0, 0};
    // Small b, d, p and q look alike: sometimes one of them is there to tell apart.
    const char* mirror = answer == 'b' ? "dp" : answer == 'd' ? "bq" : answer == 'p' ? "qb" : answer == 'q' ? "pd" : nullptr;
    if (q.small && mirror && phn_Random(rng) % 2 == 0) have[1] = mirror[phn_Random(rng) % 2];
    else have[1] = other_Letter(pool, have, rng);
    have[2] = other_Letter(pool, have, rng);
    q.answer = shuffle_In(rng);
    int o = 1;
    for (int c = 0; c < 3; c++){
        const char l = c == q.answer ? have[0] : have[o++];
        q.choice[c][0] = q.small ? l : (char)toupper((unsigned char)l);
        q.choice[c][1] = 0;
    }
}

void phn_Make(Phn_Question_t& q, uint8_t kind, bool small, uint32_t& used, uint32_t& rng){
    memset(&q, 0, sizeof(q));
    q.kind = kind;
    q.small = small;
    q.picture = 0xFF;
    memset(q.choicePicture, 0xFF, sizeof(q.choicePicture));
    switch (kind){
        case PHN_LETTER: {
            const char l = ALPHABET[pick_Unused(26, used, rng)];
            q.target[0] = small ? l : (char)toupper((unsigned char)l);
            three_Letters(q, l, ALPHABET, rng);
            break;
        }
        case PHN_SOUND: {
            q.picture = (uint8_t)pick_Unused(PHN_WORD_COUNT, used, rng);
            const char l = PHN_WORDS[q.picture].word[0];
            q.target[0] = small ? l : (char)toupper((unsigned char)l);
            // The other letters start other pictures' words, so none looks made up.
            char firsts[32] = "";
            int n = 0;
            for (int i = 0; i < PHN_WORD_COUNT && n < 30; i++){
                const char f = PHN_WORDS[i].word[0];
                if (!strchr(firsts, f)){ firsts[n++] = f; firsts[n] = 0; }
            }
            three_Letters(q, l, firsts, rng);
            break;
        }
        case PHN_SPELL: {
            q.picture = (uint8_t)pick_Unused(PHN_WORD_COUNT, used, rng, cvc_Ok);
            const char* w = PHN_WORDS[q.picture].word;
            copy(q.target, sizeof(q.target), w, !small);
            q.steps = 3;
            for (int s = 0; s < 3; s++){
                char have[3] = {w[s], 0, 0};
                have[1] = other_Letter(s == 1 ? VOWELS : CONSONANTS, have, rng);
                // Not the word's own next letters either, so "cat" doesn't offer "t" first.
                char not_[6] = {have[0], have[1], w[0], w[1], w[2], 0};
                have[2] = other_Letter(s == 1 ? VOWELS : CONSONANTS, not_, rng);
                if (have[2] == have[0] || have[2] == have[1]) have[2] = other_Letter(s == 1 ? VOWELS : CONSONANTS, have, rng);
                q.stepAnswer[s] = shuffle_In(rng);
                int o = 1;
                for (int c = 0; c < 3; c++){
                    const char l = c == q.stepAnswer[s] ? have[0] : have[o++];
                    q.stepChoice[s][c] = small ? l : (char)toupper((unsigned char)l);
                }
            }
            q.answer = q.stepAnswer[0];
            break;
        }
        case PHN_READ: {
            const int t = pick_Unused(PHN_WORD_COUNT, used, rng);
            copy(q.target, sizeof(q.target), PHN_WORDS[t].word, !small);
            int pics[3] = {t, -1, -1};
            // One picture whose word starts the same way, when there is one, so the whole word is read.
            int same[8], ns = 0;
            for (int i = 0; i < PHN_WORD_COUNT && ns < 8; i++)
                if (i != t && PHN_WORDS[i].word[0] == PHN_WORDS[t].word[0]) same[ns++] = i;
            if (ns) pics[1] = same[phn_Random(rng) % (uint32_t)ns];
            for (int s = ns ? 2 : 1; s < 3; s++){
                int p;
                do p = (int)(phn_Random(rng) % (uint32_t)PHN_WORD_COUNT); while (p == pics[0] || p == pics[1]);
                pics[s] = p;
            }
            q.answer = shuffle_In(rng);
            int o = 1;
            for (int c = 0; c < 3; c++){
                const int p = c == q.answer ? pics[0] : pics[o++];
                q.choicePicture[c] = (uint8_t)p;
                copy(q.choice[c], sizeof(q.choice[c]), PHN_WORDS[p].word, !small);
            }
            break;
        }
        default: {   // PHN_SIGHT
            const int t = pick_Unused(PHN_SIGHT_COUNT, used, rng);
            const char* w = PHN_SIGHT_WORDS[t];
            const bool upper = !small && strcmp(w, "I") != 0;
            copy(q.target, sizeof(q.target), w, upper);
            int words[3] = {t, -1, -1};
            for (int s = 1; s < 3; s++){
                int p = -1;
                // Words about as long, so length doesn't give it away.
                for (int tries = 0; tries < 40; tries++){
                    const int c = (int)(phn_Random(rng) % (uint32_t)PHN_SIGHT_COUNT);
                    if (c == words[0] || c == words[1]) continue;
                    const int d = (int)strlen(PHN_SIGHT_WORDS[c]) - (int)strlen(w);
                    p = c;
                    if (d >= -1 && d <= 1) break;
                }
                if (p < 0) for (p = 0; p == words[0] || p == words[1]; p++){}
                words[s] = p;
            }
            q.answer = shuffle_In(rng);
            int o = 1;
            for (int c = 0; c < 3; c++){
                const int p = c == q.answer ? words[0] : words[o++];
                copy(q.choice[c], sizeof(q.choice[c]), PHN_SIGHT_WORDS[p], !small && strcmp(PHN_SIGHT_WORDS[p], "I") != 0);
            }
            break;
        }
    }
}

uint8_t phn_Answer(const Phn_Question_t& q){
    return q.kind == PHN_SPELL && q.step < 3 ? q.stepAnswer[q.step] : q.answer;
}

static const char* spoken(const Phn_Question_t& q){ return q.picture < PHN_WORD_COUNT ? PHN_WORDS[q.picture].spoken : ""; }
static char up(char c){ return (char)toupper((unsigned char)c); }

// A sight word as speech should read it: small letters ("in", not "I N"), but "I" stays.
static const char* said_Word(const char* t, char* w, size_t n){
    size_t i = 0;
    for (; t[i] && i + 1 < n; i++) w[i] = (char)tolower((unsigned char)t[i]);
    w[i] = 0;
    if (!strcmp(w, "i")) w[0] = 'I';
    return w;
}

// A word starting a sentence ("Sun").
static void capital(char* out, size_t n, const char* w){ copy(out, n, w, false); if (out[0]) out[0] = up(out[0]); }

void phn_Prompt(const Phn_Question_t& q, char* out, size_t n){
    char w[16];
    switch (q.kind){
        case PHN_LETTER:
            snprintf(out, n, q.small ? "Find the small letter %c." : "Find the letter %c.", up(q.target[0]));
            break;
        case PHN_SOUND:
            capital(w, sizeof(w), spoken(q));
            snprintf(out, n, "%s. What letter does %s start with?", w, spoken(q));
            break;
        case PHN_SPELL:
            snprintf(out, n, "Let's spell %s. What letter comes first?", spoken(q));
            break;
        case PHN_READ:
            snprintf(out, n, "Read the word. Which picture is it?");
            break;
        default:
            snprintf(out, n, "Find the word, %s.", said_Word(q.target, w, sizeof(w)));
            break;
    }
}

void phn_Answer_Text(const Phn_Question_t& q, char* out, size_t n){
    char w[16];
    switch (q.kind){
        case PHN_LETTER:
            snprintf(out, n, "This is the letter %c.", up(q.target[0]));
            break;
        case PHN_SOUND:
            capital(w, sizeof(w), spoken(q));
            snprintf(out, n, "%s starts with the letter %c.", w, up(q.target[0]));
            break;
        case PHN_SPELL: {
            const char* s = PHN_WORDS[q.picture < PHN_WORD_COUNT ? q.picture : 0].word;
            capital(w, sizeof(w), spoken(q));
            snprintf(out, n, "%c. %c. %c. %s!", up(s[0]), up(s[1]), up(s[2]), w);
            break;
        }
        case PHN_READ: {
            const uint8_t p = q.choicePicture[q.answer];
            capital(w, sizeof(w), p < PHN_WORD_COUNT ? PHN_WORDS[p].spoken : "");
            snprintf(out, n, "%s!", w);
            break;
        }
        default:
            snprintf(out, n, "This word says, %s.", said_Word(q.target, w, sizeof(w)));
            break;
    }
}

void phn_Spelt(const Phn_Question_t& q, char* out, size_t n){
    size_t i = 0;
    for (; i < 3 && i + 1 < n; i++) out[i] = i < q.step ? q.target[i] : '_';
    out[i < n ? i : n - 1] = 0;
}
