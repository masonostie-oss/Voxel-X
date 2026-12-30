/* 1.9.8: the art: gear and ores drawn by hand, for the main look. Part of tex.c.
 * A picture is 16 rows of 16 letters: S L M D K are its material from a glint to the outline, h H n the wooden handle from
 * light to dark, w cord; '.' is see-through (or the rock, round an ore). Light comes from the top left. Each material has
 * a shape of its own as well as a colour: wood blunt and tied on, copper round, iron slim and pointed, tungsten heavy and
 * square, diamond jagged. Our own drawings, from the look of the things themselves; none from anyone's game or pack.
 * SPDX-License-Identifier: MIT */
enum { G_WOOD, G_COPPER, G_IRON, G_TUNGSTEN, G_DIAMOND, G_RUBY, G_TUNGSTEN_RAW, G_MOSS, G_MATS };
static const char GEAR_KEYS[] = "SLMDKhHnw";
static const uint8_t GEAR_RGB[G_MATS][5][3] = {          /* S, L, M, D, K */
    { { 236, 204, 142 }, { 206, 166, 104 }, { 166, 124, 76 }, { 120, 84, 54 }, { 72, 48, 40 } },   /* wood */
    { { 255, 226, 186 }, { 244, 168, 116 }, { 210, 112, 70 }, { 152, 70, 54 }, { 88, 38, 42 } },   /* copper */
    { { 255, 255, 250 }, { 230, 232, 232 }, { 188, 192, 200 }, { 130, 134, 150 }, { 68, 70, 90 } },   /* iron */
    { { 214, 228, 246 }, { 146, 164, 196 }, { 98, 114, 148 }, { 66, 78, 110 }, { 34, 38, 62 } },   /* tungsten */
    { { 244, 255, 246 }, { 150, 246, 228 }, { 74, 214, 206 }, { 34, 150, 166 }, { 18, 78, 104 } },   /* diamond */
    { { 255, 226, 232 }, { 255, 120, 146 }, { 226, 34, 76 }, { 158, 10, 52 }, { 74, 10, 40 } },   /* ruby, in its ore */
    { { 226, 238, 250 }, { 168, 186, 214 }, { 116, 134, 168 }, { 76, 90, 122 }, { 34, 36, 56 } },   /* tungsten, in its ore */
    { { 134, 176, 74 }, { 134, 176, 74 }, { 92, 138, 58 }, { 54, 92, 50 }, { 40, 66, 44 } } };   /* moss */
static const uint8_t HANDLE_RGB[4][3] = { { 190, 142, 88 }, { 134, 92, 56 }, { 78, 52, 40 }, { 214, 180, 120 } };   /* h H n w */
typedef struct { int16_t what; uint8_t mat; const char *p; } GearArt;    /* what: an item, or a block picture T_... */
static const GearArt GEAR_ART[] = {
    { I_WOOD_PICK, G_WOOD,
        "................ .....KKKK....... ...KKSLLLKK..... ..KSLLMMMMLw.... "
        "..KLMMDDMMwHw... ...KKKKKKwwwHK.. .........wwwMK.. ........hHKMMDK. "
        ".......hH.KLMDK. ......hH..KLMDK. .....hH...KMDMK. ....hH....KMDK.. "
        "...hH.....KDMK.. ..hH.......KK... .hH............. ................" },
    { I_COPPER_PICK, G_COPPER,
        "....KKK......... ...KSLLKKKK..... ...KLMMLLLLK.... ....KDDMMMMLS... "
        ".....KKKDMMMDK.. ........KDDMMDK. ........KKLMMDK. ........hKKLMDK. "
        ".......hH..KMDK. ......hH...KLMDK .....hH....KLMDK ....hH......KDMK "
        "...hH........KK. ..hH............ .hH............. ................" },
    { I_IRON_PICK, G_IRON,
        "................ ...KKKKKK....... .KKSSLLLLKKK.... KSLLMMMMMLLLK... "
        ".KKKKKDDMMMMDK.. ......KKKDMMDK.. .........KLMDK.. ........hHKMMDK. "
        ".......hH.KLMDK. ......hH..KLMDK. .....hH....KMDK. ....hH.....KMMK. "
        "...hH......KDMK. ..hH.......KDK.. .hH........KMK.. ............K..." },
    { I_TUNGSTEN_PICK, G_TUNGSTEN,
        "...KKK.......... ..KSLLKKKKK..... ..KLMMSLLLLKK... ..KLMMLMMMMLKD.. "
        "..KDDDMMMMLSDK.. ...KKKKKDMMDMDK. ........KKMMMDK. ........hKLMMDK. "
        ".......hH.KMMDK. ......hH..KMDMK. .....hH...KLMMDK ....hH....KLMMDK "
        "...hH.....KLDDMK ..hH.......KKKK. .hH............. ................" },
    { I_DIAMOND_PICK, G_DIAMOND,
        "................ ......KKK....... ...KKKSLSKKK.... KKKSLMLMMSLLK... "
        ".KDLDMDDMMMMDK.. ..KKKDKKKDMMDK.. .....K...KLMMK.. ........hHKMMMK. "
        ".......hH.KLMDK. ......hH..KLDMK. .....hH..KLMMK.. ....hH....KLDK.. "
        "...hH.....KDMK.. ..hH......KLK... .hH........KK... ............K..." },
    { I_TUNGSTEN_SAW, G_TUNGSTEN,
        "..........KKKK.. .........KSLLMK. ........KSLMMMDK .......KSLMMMDK. "
        "......KSLMMMDDK. .....KSLMMMDKDDK ....KSLMMMDK.KK. ..nnnSMMMDDK.... "
        ".nhhHnMMDKDDK... nhnnnhnDK.KK.... nhn..nhnK....... nHhn.nhn........ "
        ".nHhhHn......... ..nnnn.......... ................ ................" },
    { I_TUNGSTEN_SHOVEL, G_TUNGSTEN,
        "..........KKK... .........KSLLK.. ........KSLLMMK. .......KSLLMMMDK "
        "......KSLLMMMDDK .......KKLMMDDDK ........KDDDDDK. ........hKKDDK.. "
        ".......hH.KDK... ......hH...K.... .....hH......... ....hH.......... "
        "...hH........... ..hH............ .hH............. ................" },
    { I_TUNGSTEN_SWORD, G_TUNGSTEN,
        "............KK.. ...........KSLL. ..........KSLMDK .........KSLMDMK "
        "........KSLMDMK. ..KKK..KSLMDMK.. ..KSLKKSLMDMK... ..KLMLKLMDMK.... "
        "...KDMLMDMK..... ....KKDDKK...... ....KhKMDK...... ...KhKKLMDK..... "
        ".KKhK..KDMK..... .KSK....KKK..... .KKK............ ................" },
    { I_TUNGSTEN_HELMET, G_TUNGSTEN,
        "................ ....KKKKKKKK.... ...KSLLLLMMMK... ..KSLLLLMMMMDK.. "
        "..KLLLLLMMMMDK.. ..KLLMMMMMMDDK.. ..KKKKKKKKKKKK.. ..KSLLLLMMMMDK.. "
        "..KLMKKKKKKMDK.. ..KLMK....KMDK.. ..KLMK....KMDK.. ..KLMDK..KDMDK.. "
        "..KDDDK..KDDDK.. ...KKK....KKK... ................ ................" },
    { I_TUNGSTEN_CHEST, G_TUNGSTEN,
        "................ .KKKK......KKKK. KSLLMK....KLMMDK KLLLMMKKKKLMMMDK "
        "KLLMKSLLLMMKMMDK KDDDKLLLMMMKDDDK .KKKKLLLMMMKKKK. ...KLLLMMMMDK... "
        "...KDDDDDDDDK... ...KSLLLMMMDK... ...KLLLMMMMDK... ...KDDDDDDDDK... "
        "...KLLMMMMDDK... ...KLMMMMDDDK... ....KKKKKKKK.... ................" },
    { I_TUNGSTEN_LEGS, G_TUNGSTEN,
        "................ ...KKKKKKKKKK... ...KSLLLMMMDK... ...KDDDSLDDDK... "
        "...KLLLMMMMDK... ...KLLMDDMMDK... ...KLLMKKLMDK... ...KLMDKKLMDK... "
        "..KKKKKKKKKKKK.. ..KSLLMKKLLMDK.. ..KLMMDKKLMMDK.. ...KDDDKKDDDK... "
        "...KLMDKKLMDK... ...KLMDKKLMDK... ...KDDDKKDDDK... ...KKKK..KKKK..." },
    { I_TUNGSTEN_BOOTS, G_TUNGSTEN,
        "................ ................ ................ ..KKKKK..KKKKK.. "
        "..KSLMK..KLMDK.. ..KDDDK..KDDDK.. ..KLLMK..KLMDK.. ..KLLMK..KLMDK.. "
        ".KKLMMK..KMMDKK. KSLLMDK..KLMMMDK KLLMMDK..KMMMDDK KDDDDDK..KDDDDDK "
        "KKKKKKK..KKKKKKK ................ ................ ................" },
};
static const GearArt ORE_ART[] = {                        /* the ores, and what grows over a block */
    { T_RUBY_ORE, G_RUBY,
        "................ ..KKKK.....KK... .KSLLMK...KSMK.. .KLMMDK...KLDK.. "
        ".KLMDDK....KK... ..KMDK.......... ...KK........... .........KKKK... "
        "........KSLLMK.. ..KKK...KLMMDK.. .KSLMK..KLMDDK.. .KLMDK...KMDK... "
        ".KMDDK....KK.... ..KKK........KK. ............KSMK .............KK." },
    { T_TUNGSTEN_ORE, G_TUNGSTEN_RAW,
        "................ .KKKKK....KKKK.. .KSLLK....KSLK.. .KLMMKKK..KLMK.. "
        ".KLMMMDK..KMMKK. .KKDDDDK..KMMDK. ...KKKKK..KKDDK. ............KKK. "
        "....KKKK........ ..KKSLLK........ ..KSLMMK...KKKKK ..KLMMDK...KSLLK "
        "..KDDKKK...KLMDK ..KKKK.....KDDKK ...........KKK.. ................" },
    { T_MOSSY_COBBLE, G_MOSS,
        "LMD.LLLMD....LLL MD..DMMMMD..DMMM D....DMMD....DMM ......DD......DM "
        "...........LL..D ..LL......LMMD.. .LMMD.....DMMMD. .DMMMD.....DMD.. "
        "..DMD........... ...........LD... LD......LLMMMD.. MMD....LMMMMMMD. "
        "MMMD...DMMMMMD.L MMD.....DMMMD.LM MD..LL...DDD..DM MD.LMMD......LLM" },
};

/* puts a drawing over what is in out already; 0 if there is none */
static int gear_draw(const GearArt *a, int n, int what, uint16_t out[256])
{
    int i, j;
    for (i = 0; i < n; i++) {
        if (a[i].what != what) continue;
        for (j = 0; j < 256; j++) {
            const char *k = strchr(GEAR_KEYS, a[i].p[j / 16 * 17 + j % 16]);
            const uint8_t *c;
            if (!k) continue;
            c = k - GEAR_KEYS < 5 ? GEAR_RGB[a[i].mat][k - GEAR_KEYS] : HANDLE_RGB[k - GEAR_KEYS - 5];
            out[j] = rgb(c[0], c[1], c[2]);
        }
        return 1;
    }
    return 0;
}
#define GEAR_N(a) (int)(sizeof(a) / sizeof((a)[0]))
