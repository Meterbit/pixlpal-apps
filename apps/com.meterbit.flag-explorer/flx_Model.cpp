// Flag Explorer: the countries, levels, passport and questions. No panel or sound here (tested on a PC).
#include "flx_Model.h"
#include <stdio.h>
#include <string.h>

// The countries. Codes are the flags' file names (the same flag set as World Flags). Facts are short, checked and
// kept to two lines of the panel. Mexico and Ecuador are left out: the flag set draws them without their coats of
// arms, which makes Mexico's look like Italy's and Ecuador's like Colombia's.
// Passport bits are by place in this list: add new countries at the end.
const Flx_Country_t FLX_COUNTRIES[] = {
    // Africa
    {"ng", "Nigeria", "Abuja", FLX_AFRICA, 0, "Nigeria has more people than any other country in Africa."},
    {"eg", "Egypt", "Cairo", FLX_AFRICA, 0, "The great pyramids of Giza in Egypt are more than 4,000 years old."},
    {"za", "South Africa", "Pretoria", FLX_AFRICA, 0, "South Africa has three capital cities."},
    {"ke", "Kenya", "Nairobi", FLX_AFRICA, 0, "The equator, the line round the middle of the Earth, crosses Kenya."},
    {"gh", "Ghana", "Accra", FLX_AFRICA, 1, "Ghana grows lots of cocoa beans, which are made into chocolate."},
    {"et", "Ethiopia", "Addis Ababa", FLX_AFRICA, 1, "Coffee plants are thought to have first come from Ethiopia."},
    {"ma", "Morocco", "Rabat", FLX_AFRICA, 1, "Morocco has snowy mountains and part of the Sahara Desert."},
    {"tz", "Tanzania", "Dodoma", FLX_AFRICA, 1, "Kilimanjaro, the highest mountain in Africa, is in Tanzania."},
    {"mg", "Madagascar", "Antananarivo", FLX_AFRICA, 1, "Lemurs live wild on Madagascar and almost nowhere else."},
    {"sn", "Senegal", "Dakar", FLX_AFRICA, 2, "Senegal is the most western country on the African mainland."},
    {"cm", "Cameroon", "Yaounde", FLX_AFRICA, 2, "Mount Cameroon is a volcano that still erupts."},
    {"dz", "Algeria", "Algiers", FLX_AFRICA, 2, "Algeria is the biggest country in Africa."},
    {"ug", "Uganda", "Kampala", FLX_AFRICA, 2, "The River Nile flows out of Lake Victoria in Uganda."},
    {"rw", "Rwanda", "Kigali", FLX_AFRICA, 2, "Mountain gorillas live in the forests of Rwanda."},
    {"cd", "DR Congo", "Kinshasa", FLX_AFRICA, 2, "The Congo River is one of the deepest rivers in the world."},
    {"ci", "Cote d'Ivoire", "Yamoussoukro", FLX_AFRICA, 2, "Cote d'Ivoire grows more cocoa than any other country."},
    {"tn", "Tunisia", "Tunis", FLX_AFRICA, 2, "The most northern point of Africa is in Tunisia."},
    {"zw", "Zimbabwe", "Harare", FLX_AFRICA, 2, "The huge Victoria Falls is on Zimbabwe's border with Zambia."},
    {"na", "Namibia", "Windhoek", FLX_AFRICA, 2, "The Namib Desert is said to be the oldest desert in the world."},
    {"bw", "Botswana", "Gaborone", FLX_AFRICA, 2, "Botswana has more elephants than any other country."},
    // Asia
    {"jp", "Japan", "Tokyo", FLX_ASIA, 0, "Japan is made of thousands of islands."},
    {"cn", "China", "Beijing", FLX_ASIA, 0, "The Great Wall of China is thousands of kilometres long."},
    {"in", "India", "New Delhi", FLX_ASIA, 0, "India has more people than any other country in the world."},
    {"kr", "South Korea", "Seoul", FLX_ASIA, 1, "Korean is written with an alphabet called Hangul."},
    {"sa", "Saudi Arabia", "Riyadh", FLX_ASIA, 1, "Most of Saudi Arabia is desert."},
    {"tr", "Turkiye", "Ankara", FLX_ASIA, 1, "Turkiye is also called Turkey. Its city Istanbul is in Europe and Asia."},
    {"id", "Indonesia", "Jakarta", FLX_ASIA, 1, "Komodo dragons, the biggest lizards in the world, live in Indonesia."},
    {"th", "Thailand", "Bangkok", FLX_ASIA, 1, "The elephant is a national symbol of Thailand."},
    {"pk", "Pakistan", "Islamabad", FLX_ASIA, 1, "K2, the second highest mountain in the world, is in Pakistan."},
    {"np", "Nepal", "Kathmandu", FLX_ASIA, 1, "Nepal's flag is the only country flag that is not a rectangle."},
    {"sg", "Singapore", "Singapore", FLX_ASIA, 1, "Singapore is a city and a country at the same time."},
    {"vn", "Vietnam", "Hanoi", FLX_ASIA, 2, "Vietnam is one of the world's biggest growers of rice."},
    {"ph", "Philippines", "Manila", FLX_ASIA, 2, "The Philippines is made of more than 7,000 islands."},
    {"ae", "United Arab Emirates", "Abu Dhabi", FLX_ASIA, 2, "The tallest building in the world, the Burj Khalifa, is in Dubai."},
    {"bd", "Bangladesh", "Dhaka", FLX_ASIA, 2, "Bengal tigers live in the Sundarbans, a huge mangrove forest."},
    {"mn", "Mongolia", "Ulaanbaatar", FLX_ASIA, 2, "Many people in Mongolia live in round tents called gers."},
    {"my", "Malaysia", "Kuala Lumpur", FLX_ASIA, 2, "The Petronas Towers are the tallest twin towers in the world."},
    {"ir", "Iran", "Tehran", FLX_ASIA, 2, "Persian cats are named after Persia, the old name for Iran."},
    {"qa", "Qatar", "Doha", FLX_ASIA, 2, "Qatar hosted the football World Cup in 2022."},
    {"kz", "Kazakhstan", "Astana", FLX_ASIA, 2, "Kazakhstan is the biggest country in the world with no sea coast."},
    // Europe
    {"gb", "United Kingdom", "London", FLX_EUROPE, 0, "The United Kingdom is England, Scotland, Wales and Northern Ireland."},
    {"fr", "France", "Paris", FLX_EUROPE, 0, "The Eiffel Tower is in Paris, the capital of France."},
    {"de", "Germany", "Berlin", FLX_EUROPE, 0, "Germany has more people than any other country in the European Union."},
    {"it", "Italy", "Rome", FLX_EUROPE, 0, "Italy is shaped like a boot."},
    {"es", "Spain", "Madrid", FLX_EUROPE, 0, "Spanish, from Spain, is one of the most spoken languages in the world."},
    {"ru", "Russia", "Moscow", FLX_EUROPE, 0, "Russia is the biggest country in the world. It is in Europe and Asia."},
    {"nl", "Netherlands", "Amsterdam", FLX_EUROPE, 1, "About a quarter of the Netherlands is lower than the sea."},
    {"se", "Sweden", "Stockholm", FLX_EUROPE, 1, "In the far north of Sweden, the Sun shines all night in summer."},
    {"no", "Norway", "Oslo", FLX_EUROPE, 1, "Norway's coast has long, deep sea valleys called fjords."},
    {"gr", "Greece", "Athens", FLX_EUROPE, 1, "The first Olympic Games were held in Greece, long ago."},
    {"ie", "Ireland", "Dublin", FLX_EUROPE, 1, "Ireland is called the Emerald Isle because it is so green."},
    {"pt", "Portugal", "Lisbon", FLX_EUROPE, 1, "Portugal is the most western country on the European mainland."},
    {"ch", "Switzerland", "Bern", FLX_EUROPE, 1, "Switzerland's flag is square, not a rectangle."},
    {"ua", "Ukraine", "Kyiv", FLX_EUROPE, 1, "Ukraine's flag is said to show a blue sky over golden wheat fields."},
    {"pl", "Poland", "Warsaw", FLX_EUROPE, 1, "The scientist Marie Curie was born in Warsaw, Poland's capital."},
    {"dk", "Denmark", "Copenhagen", FLX_EUROPE, 1, "Denmark's flag is said to be the oldest country flag still used."},
    {"fi", "Finland", "Helsinki", FLX_EUROPE, 2, "Finland has so many lakes, it is called the land of a thousand lakes."},
    {"is", "Iceland", "Reykjavik", FLX_EUROPE, 2, "Iceland has volcanoes, glaciers and hot springs."},
    {"at", "Austria", "Vienna", FLX_EUROPE, 2, "The composer Mozart was born in Salzburg, in Austria."},
    {"be", "Belgium", "Brussels", FLX_EUROPE, 2, "Belgium is famous for its chocolate and waffles."},
    {"cz", "Czechia", "Prague", FLX_EUROPE, 2, "Prague has a clock on its old town hall over 600 years old."},
    {"hu", "Hungary", "Budapest", FLX_EUROPE, 2, "The River Danube flows right through Budapest."},
    {"hr", "Croatia", "Zagreb", FLX_EUROPE, 2, "Croatia has more than a thousand islands."},
    {"ro", "Romania", "Bucharest", FLX_EUROPE, 2, "The Carpathian Mountains curve through Romania."},
    // North America
    {"us", "United States", "Washington, D.C.", FLX_N_AMERICA, 0, "The flag has 50 stars, one for each state."},
    {"ca", "Canada", "Ottawa", FLX_N_AMERICA, 0, "Canada has the longest coastline of any country."},
    {"jm", "Jamaica", "Kingston", FLX_N_AMERICA, 1, "Jamaica's flag is black, green and gold, with no red, white or blue."},
    {"cu", "Cuba", "Havana", FLX_N_AMERICA, 1, "Cuba is the biggest island in the Caribbean Sea."},
    {"cr", "Costa Rica", "San Jose", FLX_N_AMERICA, 2, "Costa Rica has rainforests, volcanoes and two coasts."},
    {"pa", "Panama", "Panama City", FLX_N_AMERICA, 2, "Big ships go from one ocean to another through the Panama Canal."},
    {"gt", "Guatemala", "Guatemala City", FLX_N_AMERICA, 2, "Guatemala's money is called the quetzal, after a colourful bird."},
    {"bs", "Bahamas", "Nassau", FLX_N_AMERICA, 2, "The Bahamas is made of about 700 islands."},
    {"tt", "Trinidad and Tobago", "Port of Spain", FLX_N_AMERICA, 2, "The steelpan drum was invented in Trinidad and Tobago."},
    // South America
    {"br", "Brazil", "Brasilia", FLX_S_AMERICA, 0, "Most of the Amazon rainforest is in Brazil."},
    {"ar", "Argentina", "Buenos Aires", FLX_S_AMERICA, 0, "The Sun on Argentina's flag is called the Sun of May."},
    {"cl", "Chile", "Santiago", FLX_S_AMERICA, 1, "Chile is a very long, thin country."},
    {"co", "Colombia", "Bogota", FLX_S_AMERICA, 1, "Colombia has coasts on the Pacific Ocean and the Caribbean Sea."},
    {"pe", "Peru", "Lima", FLX_S_AMERICA, 1, "Machu Picchu, an old Inca city, sits high in Peru's mountains."},
    {"ve", "Venezuela", "Caracas", FLX_S_AMERICA, 2, "Angel Falls in Venezuela is the highest waterfall in the world."},
    {"bo", "Bolivia", "Sucre", FLX_S_AMERICA, 2, "Bolivia has two capital cities: Sucre and La Paz."},
    {"uy", "Uruguay", "Montevideo", FLX_S_AMERICA, 2, "Uruguay won the very first football World Cup, in 1930."},
    {"py", "Paraguay", "Asuncion", FLX_S_AMERICA, 2, "Paraguay's flag has a different picture on its front and back."},
    // Oceania
    {"au", "Australia", "Canberra", FLX_OCEANIA, 0, "Kangaroos and koalas live in the wild in Australia."},
    {"nz", "New Zealand", "Wellington", FLX_OCEANIA, 0, "New Zealand's kiwi is a bird that cannot fly."},
    {"fj", "Fiji", "Suva", FLX_OCEANIA, 2, "Fiji is made of more than 300 islands."},
    {"pg", "Papua New Guinea", "Port Moresby", FLX_OCEANIA, 2, "More than 800 languages are spoken in Papua New Guinea."},
    {"ws", "Samoa", "Apia", FLX_OCEANIA, 2, "Samoa is one of the first countries to see each new day."},
};
const int FLX_COUNTRY_COUNT = (int)(sizeof(FLX_COUNTRIES) / sizeof(FLX_COUNTRIES[0]));
static_assert(sizeof(FLX_COUNTRIES) / sizeof(FLX_COUNTRIES[0]) <= FLX_MAX_COUNTRIES, "the passport has 128 bits");

// Flags that look alike on the panel: never in one question.
static const char ALIKE[][2][3] = {
    {"it", "ie"}, {"ie", "ci"}, {"co", "ve"}, {"id", "pl"}, {"au", "nz"}, {"nl", "py"}, {"nl", "hr"}, {"cm", "sn"},
    {"bo", "gh"}, {"ru", "sk"}, {"hu", "it"}, {"ro", "td"}, {"no", "is"}, {"se", "fi"},
};

bool flx_Alike(int a, int b){
    if (a < 0 || b < 0 || a >= FLX_COUNTRY_COUNT || b >= FLX_COUNTRY_COUNT) return false;
    const char* x = FLX_COUNTRIES[a].code;
    const char* y = FLX_COUNTRIES[b].code;
    for (const auto& p : ALIKE){
        if ((strcmp(p[0], x) == 0 && strcmp(p[1], y) == 0) || (strcmp(p[0], y) == 0 && strcmp(p[1], x) == 0)) return true;
    }
    return false;
}

const char* flx_Continent_Name(uint8_t c){
    static const char* const N[FLX_CONTINENTS] = {"AFRICA", "ASIA", "EUROPE", "NORTH AMERICA", "SOUTH AMERICA", "OCEANIA"};
    return c < FLX_CONTINENTS ? N[c] : "THE WORLD";
}
const char* flx_Continent_Words(uint8_t c){
    static const char* const N[FLX_CONTINENTS] = {"Africa", "Asia", "Europe", "North America", "South America", "Oceania"};
    return c < FLX_CONTINENTS ? N[c] : "the world";
}
uint32_t flx_Continent_Colour(uint8_t c){
    static const uint32_t C[FLX_CONTINENTS] = {0xFFA020, 0xFF5070, 0x50A0FF, 0x40D070, 0xFFD030, 0x40E0E0};
    return c < FLX_CONTINENTS ? C[c] : 0xF0F0F0;
}

int flx_Explore_Order(uint8_t continent, uint8_t* out, int max){
    int n = 0;
    for (int c = 0; c < FLX_CONTINENTS; c++){
        if (continent != FLX_ALL && continent != c) continue;
        for (int tier = 0; tier < 3; tier++){
            const int from = n;
            for (int i = 0; i < FLX_COUNTRY_COUNT && n < max; i++){
                if (FLX_COUNTRIES[i].continent != c || FLX_COUNTRIES[i].tier != tier) continue;
                // By name within a tier (insertion sort: a few dozen at most).
                int j = n++;
                while (j > from && strcmp(FLX_COUNTRIES[out[j - 1]].name, FLX_COUNTRIES[i].name) > 0){ out[j] = out[j - 1]; j--; }
                out[j] = (uint8_t)i;
            }
        }
    }
    return n;
}

// Settings ----------------------------------------------------------------------------------------------------------------
void flx_Settings_Default(Flx_Settings_t& s){
    memset(&s, 0, sizeof(s));
    s.magic = FLX_SETTINGS_MAGIC;
    s.startLevel = FLX_BY_AGE;
    s.continent = FLX_ALL;
    s.questions = FLX_Q_MIXED;
    memset(s.level, 0xFF, sizeof(s.level));
}

void flx_Settings_Clamp(Flx_Settings_t& s){
    s.magic = FLX_SETTINGS_MAGIC;
    if (s.startLevel >= FLX_LEVELS && s.startLevel != FLX_BY_AGE) s.startLevel = FLX_BY_AGE;
    if (s.continent >= FLX_CONTINENTS && s.continent != FLX_ALL) s.continent = FLX_ALL;
    if (s.questions > FLX_Q_NAMES) s.questions = FLX_Q_MIXED;
    for (int i = 0; i < FLX_CHILDREN; i++){
        if (s.level[i] != 0xFF && s.level[i] >= FLX_LEVELS) s.level[i] = 0xFF;
        if (s.right[i] > s.asked[i]) s.right[i] = s.asked[i];
        // Bits past the last country are cleared.
        for (int b = FLX_COUNTRY_COUNT; b < FLX_MAX_COUNTRIES; b++) s.passport[i][b / 8] &= (uint8_t)~(1u << (b % 8));
    }
}

// Levels and progress -------------------------------------------------------------------------------------------------
uint8_t flx_Level_For_Age(uint8_t age){
    if (age <= 7) return FLX_FAMOUS;
    if (age <= 9) return FLX_EXPLORER;
    return FLX_EXPERT;
}

const char* flx_Level_Name(uint8_t level){
    static const char* const N[FLX_LEVELS] = {"FAMOUS", "EXPLORER", "EXPERT"};
    return N[level < FLX_LEVELS ? level : 0];
}

uint8_t flx_Next_Level(uint8_t level, uint8_t right){
    if (level >= FLX_LEVELS) level = 0;
    if (right >= 7 && level + 1 < FLX_LEVELS) return (uint8_t)(level + 1);
    if (right <= 3 && level > 0) return (uint8_t)(level - 1);
    return level;
}

uint16_t flx_Stars(uint8_t right){
    return (uint16_t)(right + (right >= 7 ? 3 : right >= 5 ? 2 : right >= 3 ? 1 : 0));
}

bool flx_Stamped(const Flx_Settings_t& s, uint8_t real, int c){
    if (real >= FLX_CHILDREN || c < 0 || c >= FLX_COUNTRY_COUNT) return false;
    return (s.passport[real][c / 8] >> (c % 8)) & 1;
}

void flx_Stamp(Flx_Settings_t& s, uint8_t real, int c){
    if (real >= FLX_CHILDREN || c < 0 || c >= FLX_COUNTRY_COUNT) return;
    s.passport[real][c / 8] |= (uint8_t)(1u << (c % 8));
}

int flx_Stamps(const Flx_Settings_t& s, uint8_t real, int continent){
    int n = 0;
    for (int c = 0; c < FLX_COUNTRY_COUNT; c++)
        if ((continent < 0 || FLX_COUNTRIES[c].continent == continent) && flx_Stamped(s, real, c)) n++;
    return n;
}

int flx_Count(int continent){
    if (continent < 0) return FLX_COUNTRY_COUNT;
    int n = 0;
    for (int c = 0; c < FLX_COUNTRY_COUNT; c++) if (FLX_COUNTRIES[c].continent == continent) n++;
    return n;
}

// Questions -----------------------------------------------------------------------------------------------------------
uint32_t flx_Random(uint32_t& s){
    s ^= s << 13; s ^= s >> 17; s ^= s << 5;
    return s;
}

static bool in_Continent(int i, uint8_t continent){ return continent == FLX_ALL || FLX_COUNTRIES[i].continent == continent; }
static bool used_Bit(const uint8_t* used, int i){ return (used[i / 8] >> (i % 8)) & 1; }

// The countries a level asks about: its tiers, widened while a continent has too few.
static int pool(uint8_t level, uint8_t continent, uint8_t* out){
    int top = level, n = 0;
    for (; top < 3; top++){
        n = 0;
        for (int i = 0; i < FLX_COUNTRY_COUNT; i++)
            if (in_Continent(i, continent) && FLX_COUNTRIES[i].tier <= top) out[n++] = (uint8_t)i;
        if (n >= 6) break;
    }
    return n;
}

void flx_Make(Flx_Question_t& q, uint8_t level, uint8_t continent, uint8_t questions, uint8_t* used, uint32_t& rng){
    memset(&q, 0, sizeof(q));
    if (level >= FLX_LEVELS) level = 0;
    // The kind: flags and names in turn; capitals now and then above Famous.
    if (questions == FLX_Q_FLAGS) q.kind = FLX_FLAG_TO_NAME;
    else if (questions == FLX_Q_NAMES) q.kind = FLX_NAME_TO_FLAG;
    else {
        const uint32_t r = flx_Random(rng) % 10;
        if (level >= FLX_EXPLORER && r < (level == FLX_EXPERT ? 3u : 2u)) q.kind = FLX_CAPITAL;
        else q.kind = r % 2 ? FLX_FLAG_TO_NAME : FLX_NAME_TO_FLAG;
    }
    // The country: one not asked this round.
    uint8_t list[FLX_MAX_COUNTRIES];
    const int n = pool(level, continent, list);
    int fresh = 0;
    for (int i = 0; i < n; i++) if (!used_Bit(used, list[i])) fresh++;
    if (fresh == 0){ memset(used, 0, FLX_PASSPORT_BYTES); fresh = n; }
    int pick = n ? (int)(flx_Random(rng) % (uint32_t)fresh) : 0;
    int country = n ? list[0] : 0;
    for (int i = 0; i < n; i++){
        if (used_Bit(used, list[i])) continue;
        if (pick-- == 0){ country = list[i]; break; }
    }
    used[country / 8] |= (uint8_t)(1u << (country % 8));
    q.country = (uint8_t)country;

    // Two wrong answers. Famous: any well-known country, so the choices look different. Explorer and Expert: the same
    // continent first (harder), then anywhere.
    int wrong[2] = {-1, -1};
    for (int w = 0; w < 2; w++){
        for (int pass = 0; pass < 3 && wrong[w] < 0; pass++){
            uint8_t cand[FLX_MAX_COUNTRIES];
            int m = 0;
            for (int i = 0; i < FLX_COUNTRY_COUNT; i++){
                if (i == country || i == wrong[0] || flx_Alike(i, country) || (wrong[0] >= 0 && flx_Alike(i, wrong[0]))) continue;
                const bool sameContinent = FLX_COUNTRIES[i].continent == FLX_COUNTRIES[country].continent;
                const uint8_t tier = FLX_COUNTRIES[i].tier;
                bool ok;
                if (pass == 0) ok = level == FLX_FAMOUS ? (tier <= 1 && in_Continent(i, continent)) : (sameContinent && tier <= level);
                else if (pass == 1) ok = level == FLX_FAMOUS ? in_Continent(i, continent) : sameContinent;
                else ok = true;
                // Capitals: never two the same (Singapore's is Singapore; none repeat, but be safe).
                if (ok && q.kind == FLX_CAPITAL && strcmp(FLX_COUNTRIES[i].capital, FLX_COUNTRIES[country].capital) == 0) ok = false;
                if (ok) cand[m++] = (uint8_t)i;
            }
            if (m) wrong[w] = cand[flx_Random(rng) % (uint32_t)m];
        }
    }
    q.answer = (uint8_t)(flx_Random(rng) % 3);
    int k = 0;
    for (int c = 0; c < 3; c++) q.choice[c] = (uint8_t)(c == q.answer ? country : wrong[k++]);
}

void flx_Prompt(const Flx_Question_t& q, char* out, size_t n){
    const Flx_Country_t& c = FLX_COUNTRIES[q.country];
    switch (q.kind){
        case FLX_NAME_TO_FLAG: snprintf(out, n, "Find the flag of %s.", c.name); break;
        case FLX_CAPITAL: snprintf(out, n, "This is the flag of %s. What is its capital city?", c.name); break;
        default: snprintf(out, n, "Which country's flag is this?"); break;
    }
}

void flx_Answer_Text(const Flx_Question_t& q, char* out, size_t n){
    const Flx_Country_t& c = FLX_COUNTRIES[q.country];
    if (q.kind == FLX_CAPITAL) snprintf(out, n, "The capital of %s is %s.", c.name, c.capital);
    else snprintf(out, n, "It's %s. Its capital is %s.", c.name, c.capital);
}

void flx_Explore_Text(int i, char* out, size_t n){
    if (i < 0 || i >= FLX_COUNTRY_COUNT){ if (n) out[0] = 0; return; }
    const Flx_Country_t& c = FLX_COUNTRIES[i];
    snprintf(out, n, "%s. The capital is %s. %s", c.name, c.capital, c.fact);
}
