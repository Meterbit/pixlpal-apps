// Chore Stars' pictures: original 16 x 16 pixel art, one per Chr_Icon_t (same order), and the week's calendar. Each row
// is 16 characters; '.' is see-through, the other letters are colours (art_Colour). Drawn bigger on the panel.
#include "chr_App.h"
#include "mtb_kit_ui.h"

#define A(name) static const char* const name[16]

A(BED) = {
"................",
"................",
"................",
"N...............",
"N...............",
"N.WWWW..........",
"NWWWWWW.........",
"NWWWWWWBBBBBBBBN",
"NbbbbbbbbbbbbbbN",
"NBBBBBBBBBBBBBBN",
"NBBBBBBBBBBBBBBN",
"NNNNNNNNNNNNNNNN",
"N..............N",
"N..............N",
"................",
"................"};
A(TEETH) = {
"..............C.",
"...WWWW..WWWWCCC",
"..WWWWWWWWWWWWC.",
"..WWWWWWWWWWWW..",
"..WWWWWWWWWWWW..",
"..WWWWWWWWWWWW..",
"...WWWWWWWWWW...",
"...WWWWWWWWWW...",
"...WWWWWWWWWW...",
"...WWWW..WWWW...",
"...WWW....WWW...",
"...WWW....WWW...",
"....WW....WW....",
"....W......W....",
"................",
"................"};
A(TOYS) = {
"................",
"..........RRR...",
".........RRRRR..",
"..BBBB...RWRRR..",
"..BbbB...RRRRR..",
"..BBBB....RRR...",
"OOOOOOOOOOOOOOOO",
"OYYYYYYYYYYYYYYO",
"OYYYYYYYYYYYYYYO",
"OYYYYOOOOOOYYYYO",
"OYYYYYYYYYYYYYYO",
"OYYYYYYYYYYYYYYO",
"OYYYYYYYYYYYYYYO",
"OOOOOOOOOOOOOOOO",
"................",
"................"};
A(PLATE) = {
"................",
"S.S.S...........",
"S.S.S..WWWW...S.",
"SSSSS.WWWWWW.SS.",
"..S..WWbbbbWWSS.",
"..S.WWbbbbbbWSS.",
"..S.WbbbbbbbbSS.",
"..S.WbbbbbbbbSS.",
"..S.WbbbbbbbbWS.",
"..S.WWbbbbbbWWS.",
"..S..WWbbbbWW.S.",
"..S...WWWWWW..S.",
"..S....WWWW...S.",
"..S...........S.",
"................",
"................"};
A(PLANT) = {
"......b.........",
"....b...b.......",
"......b....G....",
"..........GGG...",
"....GG...GGGG...",
"...GGGG..GGG....",
"....GGGG.G......",
"......GGGG..GG..",
".......GGG.GGGG.",
".......GGGGGG...",
".......G........",
"...OOOOOOOOOO...",
"...OOOOOOOOOO...",
"....OOOOOOOO....",
"....OOOOOOOO....",
".....OOOOOO....."};
A(PET) = {
"................",
"..NN........NN..",
".NNNN.TTTT.NNNN.",
".NNNTTTTTTTTNNN.",
".NNTTTTTTTTTTNN.",
"..NTTkTTTTkTTN..",
"...TTkTTTTkTT...",
"...TTTTTTTTTT...",
"...TTTTkkTTTT...",
"....TTTkkTTT....",
"....TTTTTTTT....",
".....TTPPTT.....",
"......TPPT......",
".......PP.......",
"................",
"................"};
A(BOOK) = {
"................",
"................",
"..BBBBB..BBBBB..",
".BWWWWWBBWWWWWB.",
".BWsssWBBWsssWB.",
".BWWWWWBBWWWWWB.",
".BWsssWBBWssWWB.",
".BWWWWWBBWWWWWB.",
".BWsssWBBWsssWB.",
".BWWWWWBBWWWWWB.",
".BWssWWBBWsssWB.",
".BWWWWWBBWWWWWB.",
".BBBBBBBBBBBBBB.",
"................",
"................",
"................"};
A(BIN) = {
"................",
"......SSSS......",
"..SSSSSSSSSSSS..",
"..SSSSSSSSSSSS..",
"................",
"...GGGGGGGGGG...",
"...GgGGgGGgGG...",
"...GgGGgGGgGG...",
"...GgGGgGGgGG...",
"....GgGgGgGG....",
"....GgGgGgGG....",
"....GgGgGgGG....",
"....GgGgGgGG....",
"....GGGGGGGG....",
"................",
"................"};
A(CLOTHES) = {
"................",
"...PPPP..PPPP...",
"..PPPPPPPPPPPP..",
".PPPPPPPPPPPPPP.",
"PPPPPPPPPPPPPPPP",
"PPP.PPPPPPPP.PPP",
"....PPPPPPPP....",
"....PPPPPPPP....",
"....PPPWWPPP....",
"....PPWPPWPP....",
"....PPPWWPPP....",
"....PPPPPPPP....",
"....PPPPPPPP....",
"................",
"................",
"................"};
A(SHOES) = {
"................",
"................",
"................",
"................",
"..RRRR..........",
"..RWRR..........",
"..RRWRR.........",
"..RRRWRRR.......",
"..RRRRWRRRRR....",
"..RRRRRRRRRRRR..",
".RRRRRRRRRRRRRR.",
".RRRRRRRRRRRRRR.",
".WWWWWWWWWWWWWW.",
"................",
"................",
"................"};
A(HOMEWORK) = {
"...........PP...",
"...........YY...",
"..WWWWWWW..YY...",
"..WWWWWWW..YY...",
"..WsssssW..YY...",
"..WWWWWWW..YY...",
"..WsssssW..YY...",
"..WWWWWWW..YY...",
"..WssssWW..YY...",
"..WWWWWWW..YY...",
"..WsssssW..TT...",
"..WWWWWWW..TT...",
"............k...",
"................",
"................",
"................"};
A(STAR) = {
".......YY.......",
".......YY.......",
"......YYYY......",
"......YYYY......",
"YYYYYYYYYYYYYYYY",
".YYYYYYYYYYYYYY.",
"..YYYYYYYYYYYY..",
"...YYYYYYYYYY...",
"....YYYYYYYY....",
"....YYYYYYYY....",
"...YYYYYYYYYY...",
"...YYYY..YYYY...",
"..YYY......YYY..",
"..YY........YY..",
".Y............Y.",
"................"};
A(WEEK) = {
"................",
"...S........S...",
"RRRSRRRRRRRRSRRR",
"RRRRRRRRRRRRRRRR",
"WWWWWWWWWWWWWWWW",
"WGGWGGWGGWssWssW",
"WGGWGGWGGWssWssW",
"WWWWWWWWWWWWWWWW",
"WGGWGGWssWssWssW",
"WGGWGGWssWssWssW",
"WWWWWWWWWWWWWWWW",
"WssWssWssWssWssW",
"WssWssWssWssWssW",
"WWWWWWWWWWWWWWWW",
"................",
"................"};

static const char* const* const ART[CHR_ICONS + 1] = {BED, TEETH, TOYS, PLATE, PLANT, PET, BOOK, BIN, CLOTHES, SHOES, HOMEWORK, STAR, WEEK};

static uint32_t art_Colour(char c){
    switch (c){
        case 'W': return 0xFFFFFF; case 'R': return 0xE62828; case 'O': return 0xFF8C00; case 'Y': return 0xFFD200;
        case 'G': return 0x28C83C; case 'g': return 0x147828; case 'B': return 0x3C78FF; case 'b': return 0x78C8FF;
        case 'N': return 0x965A28; case 'P': return 0xFF78B4; case 'S': return 0xA0A0A0; case 's': return 0x5A5A5A;
        case 'T': return 0xF0BE8C; case 'k': return 0x1E1E1E; case 'C': return 0x50DCDC;
        default: return 0xFFFFFFFFu;        // see-through
    }
}

void chr_Draw_Art(int16_t x, int16_t y, uint8_t icon, int scale, uint8_t level){
    const char* const* a = ART[icon <= CHR_ICONS ? icon : CHR_IC_STAR];
    for (int r = 0; r < 16; r++){
        const char* row = a[r];
        for (int c = 0; c < 16; c++){
            const uint32_t col = art_Colour(row[c]);
            if (col == 0xFFFFFFFFu) continue;
            uint16_t px = MTB_KIT_RGB((col >> 16) & 0xFF, (col >> 8) & 0xFF, col & 0xFF);
            if (level < 255) px = mtb_Kit_Dim(px, level);
            const int16_t x1 = (int16_t)(x + c * scale), y1 = (int16_t)(y + r * scale);
            mtb_Panel_Fill_Rect(x1, y1, (int16_t)(x1 + scale - 1), (int16_t)(y1 + scale - 1), px);
        }
    }
}
