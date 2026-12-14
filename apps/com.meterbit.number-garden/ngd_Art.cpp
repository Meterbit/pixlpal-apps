// Number Garden's things to count: original 16 x 16 pixel art. Each row is 16 characters; '.' is see-through, the
// other letters are colours (ngd_Art_Colour). Drawn at 1x or 2x.
#include "ngd_Model.h"

#define P(name) static const char* const name[16]

P(O_FLOWER) = {
"................",
"......PPP.......",
".....PPPPP......",
"...PPPPPPPPP....",
"..PPPPPYPPPPP...",
"..PPPPYYYPPPP...",
"...PPPPYPPPP....",
".....PPPPP......",
"......PPP.......",
".......G........",
"....GG.G........",
"....GGGG..GG....",
".......GGGGG....",
".......G........",
".......G........",
"................"};
P(O_BEE) = {
"................",
"................",
".....bb..bb.....",
"....bbbbbbbbb...",
"....bbbbbbbbb...",
".....bbb.bbb....",
"....YYnnYYnnY...",
"...YYYnnYYnnYY..",
"..YkYYnnYYnnYYn.",
"..YYYYnnYYnnYY..",
"...YYYnnYYnnY...",
"....YYnnYYnn....",
"................",
"................",
"................",
"................"};
P(O_LADYBIRD) = {
"................",
"................",
".....s..s.......",
"......ss........",
".....ssss.......",
"....ssssss......",
"...RRRRsRRRR....",
"..RRkRRsRRRRR...",
"..RRRRRsRRkRR...",
"..RkRRRsRRRRR...",
"..RRRRRsRRRkR...",
"...RRkRsRRRR....",
"....RRRsRRR.....",
"................",
"................",
"................"};
P(O_BUTTERFLY) = {
"................",
"................",
"...n......n.....",
"....n....n......",
".pp..n..n..pp...",
"pMMp.nnnn.pMMp..",
"pMyMp.nn.pMyMp..",
"pMMMMpnnpMMMMp..",
".pMMMpnnpMMMp...",
"..ppMpnnpMpp....",
"..pMMpnnpMMp....",
"..pMypnnpyMp....",
"...pp.nn.pp.....",
"................",
"................",
"................"};
P(O_APPLE) = {
"................",
".......n........",
".......n.gg.....",
"......n.GGg.....",
"...RRRnRRR......",
"..RRRRRRRRRR....",
".RRRWRRRRRRRR...",
".RRWWRRRRRRRR...",
".RRWRRRRRRRRR...",
".RRRRRRRRRRRR...",
".RRRRRRRRRRRR...",
"..RRRRRRRRRRr...",
"..RRRRRRRRRrr...",
"...RRRr.RRrr....",
"................",
"................"};
P(O_MUSHROOM) = {
"................",
"................",
".....RRRRRR.....",
"...RRWWRRRRRR...",
"..RRRWWRRRWWRR..",
".RRRRRRRRRWWRRR.",
".RRWWRRRRRRRRRR.",
".RRWWRRRWWRRRRR.",
"..RRRRRRWWRRRR..",
".....TTTTTT.....",
".....TTTTTT.....",
".....TTTTTT.....",
".....TTTTTT.....",
"......TTTT......",
"................",
"................"};
P(O_SNAIL) = {
"................",
"................",
"................",
"................",
"...........y.y..",
".....OOOO...y.y.",
"...OOooooO..y.y.",
"..OOoOOOOoO.y.y.",
"..OoOooOOoO.yyy.",
"..OoOoOoOoO.yyy.",
"..OooOOOooO.yyy.",
"..OOoooooOO.yyy.",
"yyyOOOOOOOyyyyy.",
"yyyyyyyyyyyyyyy.",
"................",
"................"};
P(O_CARROT) = {
"................",
"........G.G.....",
".........GG.G...",
"..........GGG...",
"........OOOG....",
".......OOOOO....",
"......OOOoOO....",
".....OOOOOO.....",
"....OOoOOO......",
"....OOOOO.......",
"...OOOoO........",
"...OOOO.........",
"..OOO...........",
"..O.............",
"................",
"................"};

const Ngd_Thing_t NGD_THINGS[NGD_THINGS_COUNT] = {
    {O_FLOWER, "flower", "flowers"}, {O_BEE, "bee", "bees"}, {O_LADYBIRD, "ladybird", "ladybirds"},
    {O_BUTTERFLY, "butterfly", "butterflies"}, {O_APPLE, "apple", "apples"}, {O_MUSHROOM, "mushroom", "mushrooms"},
    {O_SNAIL, "snail", "snails"}, {O_CARROT, "carrot", "carrots"}};

uint32_t ngd_Art_Colour(char c){
    switch (c){
        case 'W': return 0xFFFFFF; case 'R': return 0xE62828; case 'r': return 0x9A1C1C; case 'O': return 0xFF8C00;
        case 'o': return 0xB45A14; case 'Y': return 0xFFD200; case 'y': return 0xFFF096; case 'G': return 0x28C83C;
        case 'g': return 0x147828; case 'L': return 0xA0E632; case 'B': return 0x3C78FF; case 'b': return 0x78C8FF;
        case 'D': return 0x2846A0; case 'N': return 0x965A28; case 'n': return 0x643C19; case 'P': return 0xFF96B4;
        case 'p': return 0xAA50FF; case 'M': return 0xFF3CB4; case 'S': return 0x969696; case 's': return 0x5A5A5A;
        case 'w': return 0xD2D2D2; case 'T': return 0xF0BE8C; case 'k': return 0x1E1E1E; case 'C': return 0x50DCDC;
        default: return 0xFFFFFFFFu;        // see-through
    }
}
