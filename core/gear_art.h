/* 1.9.8: the art: gear, ores and gems drawn by hand, for the main look. Part of tex.c.
 * A picture is 16 rows of 16 letters: S L M D K are its material from a glint to the outline, h H n the wooden handle from
 * light to dark, w cord, R r a red stone; '.' is see-through (or the rock, round an ore). Light comes from the top left.
 * Each material has a shape of its own as well as a colour: wood blunt and tied on, copper round, iron slim and pointed,
 * tungsten heavy and square, diamond jagged. Each ore too: coal round, iron flat slabs, gold nuggets, diamond kites,
 * lapis flecks, Spark stars, copper slanting, emerald tall, nitre a crust. Our own drawings, from the look of the things
 * themselves; none from anyone's game or pack.
 * SPDX-License-Identifier: MIT */
enum { G_WOOD, G_COPPER, G_IRON, G_TUNGSTEN, G_DIAMOND, G_LEATHER, G_AGED /* copper, 3 stages */, G_GOLD = G_AGED + 3, G_FLARE,
       G_RUBY, G_RAW_TUNGSTEN, G_COAL, G_RAW_IRON, G_RAW_GOLD, G_GEM, G_LAPIS, G_SPARK, G_RAW_COPPER, G_EMERALD, G_NITRE, G_MOSS, G_MATS };
static const char GEAR_KEYS[] = "SLMDKhHnwRr";
static const uint8_t GEAR_RGB[G_MATS][5][3] = {          /* S, L, M, D, K */
    { { 236, 204, 142 }, { 206, 166, 104 }, { 166, 124, 76 }, { 120, 84, 54 }, { 72, 48, 40 } },   /* wood */
    { { 255, 226, 186 }, { 244, 168, 116 }, { 210, 112, 70 }, { 152, 70, 54 }, { 88, 38, 42 } },   /* copper */
    { { 255, 255, 250 }, { 230, 232, 232 }, { 188, 192, 200 }, { 130, 134, 150 }, { 68, 70, 90 } },   /* iron */
    { { 214, 228, 246 }, { 146, 164, 196 }, { 98, 114, 148 }, { 66, 78, 110 }, { 34, 38, 62 } },   /* tungsten */
    { { 244, 255, 246 }, { 150, 246, 228 }, { 74, 214, 206 }, { 34, 150, 166 }, { 18, 78, 104 } },   /* diamond */
    { { 226, 166, 108 }, { 192, 124, 74 }, { 158, 92, 56 }, { 118, 64, 44 }, { 62, 36, 36 } },   /* leather */
    { { 236, 206, 164 }, { 214, 160, 118 }, { 178, 116, 82 }, { 104, 106, 88 }, { 62, 50, 46 } },   /* copper, a quarter worn */
    { { 206, 226, 186 }, { 150, 186, 148 }, { 140, 130, 100 }, { 76, 116, 98 }, { 42, 58, 56 } },   /* half worn */
    { { 206, 244, 216 }, { 134, 210, 176 }, { 84, 168, 138 }, { 46, 118, 104 }, { 24, 66, 66 } },   /* nearly gone */
    { { 255, 250, 204 }, { 255, 222, 100 }, { 240, 180, 48 }, { 188, 122, 30 }, { 104, 60, 30 } },   /* gold */
    { { 255, 236, 150 }, { 240, 96, 80 }, { 208, 44, 48 }, { 144, 20, 44 }, { 70, 16, 36 } },   /* the flare */
    { { 255, 226, 232 }, { 255, 120, 146 }, { 226, 34, 76 }, { 158, 10, 52 }, { 74, 10, 40 } },   /* ruby */
    { { 226, 238, 250 }, { 168, 186, 214 }, { 116, 134, 168 }, { 76, 90, 122 }, { 34, 36, 56 } },   /* raw tungsten */
    { { 150, 150, 164 }, { 84, 84, 96 }, { 44, 44, 52 }, { 26, 26, 34 }, { 14, 14, 20 } },   /* coal ore */
    { { 255, 240, 220 }, { 238, 200, 168 }, { 210, 158, 122 }, { 158, 106, 84 }, { 88, 60, 58 } },   /* iron ore */
    { { 255, 252, 206 }, { 255, 226, 96 }, { 244, 186, 44 }, { 186, 122, 24 }, { 98, 62, 30 } },   /* gold ore */
    { { 250, 255, 252 }, { 168, 250, 236 }, { 84, 222, 214 }, { 38, 150, 164 }, { 18, 82, 104 } },   /* diamond ore */
    { { 150, 184, 255 }, { 88, 130, 240 }, { 46, 84, 204 }, { 26, 48, 140 }, { 16, 26, 82 } },   /* lapis ore */
    { { 255, 206, 170 }, { 255, 104, 80 }, { 228, 30, 28 }, { 156, 12, 28 }, { 82, 8, 26 } },   /* redstone ore */
    { { 255, 206, 160 }, { 246, 158, 108 }, { 212, 110, 70 }, { 92, 152, 122 }, { 60, 56, 54 } },   /* copper ore */
    { { 232, 255, 236 }, { 142, 250, 168 }, { 48, 208, 104 }, { 16, 136, 70 }, { 10, 68, 46 } },   /* emerald ore */
    { { 255, 255, 250 }, { 244, 240, 226 }, { 222, 214, 192 }, { 170, 160, 138 }, { 96, 92, 86 } },   /* nitre ore */
    { { 134, 176, 74 }, { 134, 176, 74 }, { 92, 138, 58 }, { 54, 92, 50 }, { 40, 66, 44 } } };   /* moss */
static const uint8_t HANDLE_RGB[6][3] = { { 190, 142, 88 }, { 134, 92, 56 }, { 78, 52, 40 }, { 214, 180, 120 }, { 255, 120, 146 }, { 190, 20, 62 } };
typedef struct { int16_t what; uint8_t mat; const char *p; } GearArt;    /* what: an item, or a block picture T_... */
static const GearArt GEAR_ART[] = {
    { I_WOOD_PICK, G_WOOD,
        "................ .....KKKK....... ...KKSLLLKK..... ..KSLLMMMMLw.... "
        "..KLMMDDMMwHw... ...KKKKKKwwwHK.. .........wwwMK.. ........hHKMMDK. "
        ".......hH.KLMDK. ......hH..KLMDK. .....hH...KMDMK. ....hH....KMDK.. "
        "...hH.....KDMK.. ..hH.......KK... .hH............. ................" },
    { I_WOOD_SAW, G_WOOD,
        "................ ...........KKK.. ..........KSLMK. .........KSLMMK. "
        "........KSLMMDK. .......KSLMMDK.. ......KSLMMDDK.. .....KSLMMDKDDK. "
        "...nnnLMMDDKKK.. ..nhhHnMDKDDK... .nhnnnhnDDKK.... .nhn..nhnDK..... "
        ".nHhn.nhnK...... ..nHhhHn........ ...nnnn......... ................" },
    { I_WOOD_SHOVEL, G_WOOD,
        "................ ..........KKK... .........KSLL... ........KSLMMDK. "
        "........KLMMMDK. ........KLMMDMK. .........wDDMK.. ........wHKKK... "
        ".......hH....... ......hH........ .....hH......... ....hH.......... "
        "...hH........... ..hH............ .hH............. ................" },
    { I_WOOD_SWORD, G_WOOD,
        "...........KKK.. ..........KSLL.. .........KSLLMDK ........KSLLMDDK "
        ".......KSLLMDDMK ......KSLLMDDMK. ..KK.KSLLMDDMK.. ..KLKSLLMDDMK... "
        "...KLLLMDDMK.... ....KLMDDMK..... ....KwDDMK...... ...KhKKDK....... "
        "..KhK..KDK...... ..KK....KK...... ................ ................" },
    { I_WOOD_HELMET, G_WOOD,
        "................ ....KKKKKKKK.... ...KSLKSLKMLK... ..KSLMKLMKMMLK.. "
        "..KLLMKLMKMMMK.. ..KLMMKLMKMMMK.. ..KwwwKwwKwwwK.. ..KLMMKLMKMMMK.. "
        "..KLMDKKKKDMMK.. ..KLMDK..KDMMK.. ..KLMDK..KDMMK.. ..KKKKK..KKKKK.. "
        "................ ................ ................ ................" },
    { I_WOOD_CHEST, G_WOOD,
        "................ .KKKK......KKKK. KSLMKK....KKMMLK KLLMKSKKKKLKMMMK "
        "KLMMKLKSLKMKMMMK KDDDKLKLMKMKDDDK .KKKKLKLMKMKKKK. ...wwwwwwwwww... "
        "...KSLKLMKMLK... ...KLLKLMKMMK... ...KLLKMMKMMK... ...KLMKMMKMMK... "
        "...wwwwwwwwww... ...KLMKMMKMMK... ...KDDKDDKDDK... ...KKKKKKKKKK..." },
    { I_WOOD_LEGS, G_WOOD,
        "................ ...KKKKKKKKKK... ...KwwwwwwwwK... ...KKKKKKKKKK... "
        "...KSLKLMKMLK... ...KLLKLMKMMK... ...KLMKKKKMMK... ...KLMDKKDMMK... "
        "...KwwwKKwwwK... ...KLMDKKDMMK... ...KLMDKKDMMK... ...KLMDKKDMMK... "
        "...KwwwKKwwwK... ...KLMDKKDMMK... ...KKKKKKKKKK... ................" },
    { I_WOOD_BOOTS, G_WOOD,
        "................ ................ ................ ................ "
        "..KKKKK..KKKKK.. ..KSLMK..KMMLK.. ..KLMDK..KDMMK.. ..KwwwK..KwwwK.. "
        "..KLMDK..KDMMK.. ..KLMDK..KDMMK.. .KSLMDK..KDMMLK. KSLLMDK..KDMMMLK "
        "KLMMMDK..KDMMMMK KKKKKKK..KKKKKKK ................ ................" },
    { I_COPPER_PICK, G_COPPER,
        "....KKK......... ...KSLLKKKK..... ...KLMMLLLLK.... ....KDDMMMMLS... "
        ".....KKKDMMMDK.. ........KDDMMDK. ........KKLMMDK. ........hKKLMDK. "
        ".......hH..KMDK. ......hH...KLMDK .....hH....KLMDK ....hH......KDMK "
        "...hH........KK. ..hH............ .hH............. ................" },
    { I_COPPER_SAW, G_COPPER,
        "................ .........KKKK... ........KSLLMK.. .......KSLLMMDK. "
        "......KSLMMMDK.. .....KSLMSMMDK.. .....KLLMMMDKDK. ....KSLMMMDKKK.. "
        "..nnnLMMMDDK.... .nhhHnMMDKDK.... nhnnnhnDDK...... nhn..nhnDK...... "
        "nHhn.nhnK....... .nHhhHn......... ..nnnn.......... ................" },
    { I_COPPER_SHOVEL, G_COPPER,
        ".........KKKK... ........KSLLLK.. .......KSLLLMMK. .......KLLLSMMDK "
        ".......KLLMMMDDK ........KKMMDDDK .........KKDDDMK ........hHKDDMK. "
        ".......hH..KKK.. ......hH........ .....hH......... ....hH.......... "
        "...hH........... ..hH............ .hH............. ................" },
    { I_COPPER_SWORD, G_COPPER,
        "............KKK. ...........KSLLK ..........KSLMDK ........KKSLMDMK "
        ".......KSLLMDMK. ......KSLLMDMK.. ......KLLMDDK... ...K..KLMDDMK... "
        "..KSKKKMDDMK.... ...KLLKKKKK..... ....KKDK........ ...KhKDK........ "
        "..KhK.KMK....... .KSK...K........ .KK............. ................" },
    { I_COPPER_HELMET, G_COPPER,
        "......KKKK...... .....KSLMLK..... ....KKLMMMKK.... ...KSSLLMMLLK... "
        "..KSLLLLMMMMLK.. ..KSLLLMMMMMLK.. ..KLLLMMMMMMMK.. ..KLLMMMMMMMMK.. "
        "..KDSDDDDDDLDK.. ..KLKKKKKKKKMK.. ..KLMK....KMMK.. ..KLMDK..KDMMK.. "
        "...KDDK..KDDK... ....KK....KK.... ................ ................" },
    { I_COPPER_CHEST, G_COPPER,
        "................ .KKK........KKK. KSLLK......KMMLK KLLLLKKKKKKMMMMK "
        "KLLMMKLLMMKMMMMK KDSDKSLLMMLKDLDK .KKKKLLLMMMKKKK. ...KSLLMMMMLK... "
        "...KLLLMMMMMK... ...KLLMMMMMMK... ...KDSDDDDLDK... ...KLLLMMMMMK... "
        "...KLLMMMMMMK... ....KLMMMMMK.... ....KDDDDDDK.... .....KKKKKK....." },
    { I_COPPER_LEGS, G_COPPER,
        "................ ...KKKKKKKKKK... ...KDSDSLDLDK... ...KLLLLMMMMK... "
        "...KSLLMMMMLK... ..KSLLMMMMMMLK.. ..KLLMDKKDMMMK.. ..KLLMDKKDMMMK.. "
        "..KLLMDKKDMMMK.. ..KDSDK..KDLDK.. ...KLMDKKDMMK... ...KLMDKKDMMK... "
        "...KLMDKKDMMK... ...KDDDKKDDDK... ....KKK..KKK.... ................" },
    { I_COPPER_BOOTS, G_COPPER,
        "................ ................ ................ ...KKKK..KKKK... "
        "..KSLLK..KMMLK.. ..KDSDK..KDLDK.. ..KLLMK..KMMMK.. ..KLLMK..KMMMK.. "
        "..KLMDK..KDMMK.. .KSLMDK..KDMMLK. KSLLLMK..KMMMMLK KLLMMDK..KDMMMMK "
        "KDDDDDK..KDDDDDK .KKKKK....KKKKK. ................ ................" },
    { I_IRON_PICK, G_IRON,
        "................ ...KKKKKK....... .KKSSLLLLKKK.... KSLLMMMMMLLLK... "
        ".KKKKKDDMMMMDK.. ......KKKDMMDK.. .........KLMDK.. ........hHKMMDK. "
        ".......hH.KLMDK. ......hH..KLMDK. .....hH....KMDK. ....hH.....KMMK. "
        "...hH......KDMK. ..hH.......KDK.. .hH........KMK.. ............K..." },
    { I_IRON_SAW, G_IRON,
        "..............K. ............KKSK ...........KSLK. ..........KSLMK. "
        ".........KSLMDK. ........KSLMDK.. .......KSLMMDK.. ......KSLMMDK... "
        ".....KSLMMDK.... ...nnnLMMDKK.... ..nhhHnMDDK..... .nhnnnhnDK...... "
        ".nhn..nhnK...... .nHhn.nhn....... ..nHhhHn........ ...nnnn........." },
    { I_IRON_SHOVEL, G_IRON,
        ".............KKK ..........KKKSLK ........KKSSLMMK .......KSLLLMDK. "
        ".......KLLLMDMK. .......KLLMDDDK. ........KDDDDK.. ........hKDDMK.. "
        ".......hH.KKK... ......hH........ .....hH......... ....hH.......... "
        "...hH........... ..hH............ .hH............. ................" },
    { I_IRON_SWORD, G_IRON,
        "..............KK ............KKSK ...........KSLK. ..........KSLMK. "
        ".........KSLMK.. ........KSLMK... .......KSLMK.... .KK...KSLMK..... "
        ".KSKKKSLMK...... ..KLLLLMK....... ...KKDDK........ ....KKDK........ "
        "...K.KDK........ .KK...KMK....... .KK....KK....... ................" },
    { I_IRON_HELMET, G_IRON,
        "................ .....KKKKKK..... ....KSLLMMLK.... ...KSLLLMMMLK... "
        "..KSLLLMMMMMLK.. ..KLLLMDDMMMMK.. ..KLLMMDDMMMMK.. ..KKKKKDDKKKKK.. "
        "..KLLMKDDKMMMK.. ..KLKKKKKKKKMK.. ..KLMMKDDKMMMK.. ..KLLMMDDMMMMK.. "
        "...KLLMKKMMMK... ....KLMKKMMK.... .....KKKKKK..... ................" },
    { I_IRON_CHEST, G_IRON,
        "................ ..KKK......KKK.. .KSLLK....KMMLK. KSLLMKKKKKKMMMLK "
        "KLLMDKSLMLKDMMMK KLMDKSLLMMLKDMMK KDDKKLLLMMMKKDDK .KK.KLLMMMMK.KK. "
        "....KLLMMMMK.... ....KSLLMMLK.... ...KKDDDDDDKK... ...KSLLMMMMLK... "
        "...KLLMMMMMMK... ...KLMMMMMMMK... ...KDDDKKDDDK... ....KKK..KKK...." },
    { I_IRON_LEGS, G_IRON,
        "................ ...KKKKKKKKKK... ...KSLLLMMMLK... ...KDDDDDDDDK... "
        "...KSLLMMMMLK... ...KLLMDDMMMK... ...KLMDKKDMMK... ...KLMK..KMMK... "
        "..KSLMK..KMMLK.. ..KLLDK..KDMMK.. ...KDDK..KDDK... ...KLMK..KMMK... "
        "...KLMK..KMMK... ...KLMK..KMMK... ...KDDK..KDDK... ....KK....KK...." },
    { I_IRON_BOOTS, G_IRON,
        "................ ................ ................ ...KKKK..KKKK... "
        "...KSLK..KMLK... ...KLMK..KMMK... ...KDDK..KDDK... ...KLMK..KMMK... "
        "...KLMK..KMMK... ..KSLDK..KDMLK.. .KSLLDK..KDMMLK. KSLLMDK..KDMMMLK "
        "KDDDDDK..KDDDDDK .KKKKKK..KKKKKK. ................ ................" },
    { I_TUNGSTEN_PICK, G_TUNGSTEN,
        "...KKK.......... ..KSLLKKKKK..... ..KLMMSLLLLKK... ..KLMMLMMMMLKD.. "
        "..KDDDMMMMLSDK.. ...KKKKKDMMDMDK. ........KKMMMDK. ........hKLMMDK. "
        ".......hH.KMMDK. ......hH..KMDMK. .....hH...KLMMDK ....hH....KLMMDK "
        "...hH.....KLDDMK ..hH.......KKKK. .hH............. ................" },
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
    { I_DIAMOND_PICK, G_DIAMOND,
        "................ ......KKK....... ...KKKSLSKKK.... KKKSLMLMMSLLK... "
        ".KDLDMDDMMMMDK.. ..KKKDKKKDMMDK.. .....K...KLMMK.. ........hHKMMMK. "
        ".......hH.KLMDK. ......hH..KLDMK. .....hH..KLMMK.. ....hH....KLDK.. "
        "...hH.....KDMK.. ..hH......KLK... .hH........KK... ............K..." },
    { I_DIAMOND_SAW, G_DIAMOND,
        "............KK.. .........KKKSLK. ........KSSLMDK. .......KSLKMDKK. "
        "......KSLMMDK... ......KLMMDDK... ....KKSLMMKDDK.. ...KSLLMMDKKK... "
        "..nnnLMKDDK..... .nhhHnMMKDDK.... nhnnnhnDDKK..... nhn..nhnKDK..... "
        "nHhn.nhn.K...... .nHhhHn......... ..nnnn.......... ................" },
    { I_DIAMOND_SHOVEL, G_DIAMOND,
        "...........K.KKK ..........KSKSLK ........K.KLLMMK .......KSKSLMDK. "
        "........KSLMDDDK ........KKLDMKK. .........KKMK... ........hHKKMK.. "
        ".......hH...K... ......hH........ .....hH......... ....hH.......... "
        "...hH........... ..hH............ .hH............. ................" },
    { I_DIAMOND_SWORD, G_DIAMOND,
        "..............KK ...........KKKSK ..........KSKLK. ..........KSLKK. "
        "........KKSLMMK. .......KSKLMKK.. .......KSLKK.... ..KK.KKSLMMK.... "
        "..KSKSKLMKK..... ...KLSLKK....... ...KKLMMK....... ..KSKKDK........ "
        "...KMKKMK....... .KK.K..KK....... .KK............. ................" },
    { I_DIAMOND_HELMET, G_DIAMOND,
        "..K....KK....K.. .KSK..KSLK..KLK. .KLLKKSLMLKKMMK. ..KLSLLLMMMLMK.. "
        "..KSLLLMMMMMLK.. ..KLLLMMMMMMMK.. ..KLMMMMMMMMMK.. ..KDMDMDDMDMDK.. "
        "..KSKKKKKKKKLK.. ..KLMK....KMMK.. ..KLMDK..KDMMK.. ..KKMDK..KDMKK.. "
        "...KDK....KDK... ....K......K.... ................ ................" },
    { I_DIAMOND_CHEST, G_DIAMOND,
        ".K............K. KSKK........KKLK KLSLK......KMLMK KSLLMKKKKKKMMMLK "
        ".KLMMKSLMLKMMMK. KSLMDKLLMMKDMMLK .KDDKSLLMMLKDDK. ..KKKLLMMMMKKK.. "
        "...KSLLLMMMLK... ...KLLMMMMMMK... ...KDDMMMMDDK... ....KKDMMDKK.... "
        "....KSLDDMLK.... ....KLLMMMMK.... .....KLMMMK..... ......KKKK......" },
    { I_DIAMOND_LEGS, G_DIAMOND,
        "................ ...KKKKKKKKKK... ...KSLLSLMMLK... ...KDMDMMDMDK... "
        "...KSLLMMMMLK... ...KLLMMMMMMK... ..KSLMDKKDMMLK.. .KSLLMK..KMMMLK. "
        "..KKLMDKKDMMKK.. ...KLMDKKDMMK... ..KSLMK..KMMLK.. .KSLMDK..KDMMLK. "
        "..KKLMK..KMMKK.. ...KLDK..KDMK... ...KDDK..KDDK... ....KK....KK...." },
    { I_DIAMOND_BOOTS, G_DIAMOND,
        "................ ................ ................ ..K.KK....KK.K.. "
        "..KKSLK..KMLKK.. ...KSLMKKMMLK... ...KLMDKKDMMK... ..KSLMK..KMMLK.. "
        "..KLLMDKKDMMMK.. ..KLMDK..KDMMK.. KKSLMDK..KDMMLKK KSLLMMDKKDMMMMLK "
        "KDMDMDK..KDMDMDK .KKKKKK..KKKKKK. ................ ................" },
    { I_LEATHER_HELMET, G_LEATHER,
        "................ ....KKKKKKKK.... ...KSLLLMMMLK... ...KLLLMMMMMK... "
        "...KLLMMMMMMK... ...KDDDDDDDDK... ..KKwwwwwwwwKK.. .KSLLLMMMMMMMLK. "
        ".KKDDDDDDDDDDKK. ...KKKKKKKKKK... ................ ................ "
        "................ ................ ................ ................" },
    { I_LEATHER_CHEST, G_LEATHER,
        "................ ..KKKK.KK.KKKK.. .KSLLMKKKKMMMLK. .KLLMMDSLDMMMMK. "
        "KSLLMMMLMMMMMMLK KLLMKMMMMMMKMMMK KLMDKLMMMMMKDMMK KLMDKLMwwMMKDMMK "
        "KLMDKLMMMMMKDMMK KDDDKLMMMMMKDDDK .KKKKLMwwMMKKKK. ....KLMMMMMK.... "
        "....KLMMMMMK.... ...KLMMMMMMMK... ...KDDDDDDDDK... ...KKKKKKKKKK..." },
    { I_LEATHER_LEGS, G_LEATHER,
        "................ ...KKKKKKKKKK... ...KwwwSLwwwK... ...KDDDDDDDDK... "
        "...KSLMMMMMLK... ...KLLMDDMMMK... ...KLMMKKMMMK... ...KLMDKKDMMK... "
        "...KLMDKKDMMK... ...KLMDKKDMMK... ...KLMDKKDMMK... ...KLMDKKDMMK... "
        "...KLMDKKDMMK... ...KDDDKKDDDK... ...KKKK..KKKK... ................" },
    { I_LEATHER_BOOTS, G_LEATHER,
        "................ ................ ................ ..KKKKK..KKKKK.. "
        "..KwwwK..KwwwK.. ..KSwSK..KLwLK.. ..KLMDK..KDMMK.. ..KLMDK..KDMMK.. "
        "..KLMDK..KDMMK.. .KSLMDK..KDMMLK. KSLLMDK..KDMMMLK KLLMMDK..KDMMMMK "
        "KDDDDDK..KDDDDDK .KKKKKK..KKKKKK. ................ ................" },
    { I_GOLD_CROWN, G_GOLD,
        "................ ................ ..K....KK....K.. .KSK..KSLK..KMK. "
        "..K....KK....K.. .KSK..KSLK..KMK. .KLSKKSLLMKKMDK. .KLLSSLLMMMMMDK. "
        ".KLLLLLMMMMMMDK. .KDDDDDDDDDDDDK. .KSLRrLMMRrMMDK. .KDDDDDDDDDDDDK. "
        "..KKKKKKKKKKKK.. ................ ................ ................" },
    { I_FLARE, G_FLARE,
        "..........w.w... .........w.w.w.. ........w.Sw.... .........wSS.w.. "
        "........KnSw.... .......KSLKn.... ......KSLMDK.... .....KSLMDK..... "
        "....KwwLDK...... ....KLwwK....... ...KSLMDK....... ..KSLMDK........ "
        "..KLMDK......... ..KKDK.......... ...KK........... ................" },
    { I_RUBY, G_RUBY,
        "................ ................ ................ ....KKKKKKK..... "
        "...KSSLLLMMK.... ..KSLKLLLKMMK... .KSLKSLLMMKMDK.. .KKKKKKKKKKKKK.. "
        ".KLMKLLMMDKDDK.. ..KLMKLMMKDDK... ...KLMKMDKDK.... ....KLKMDKK..... "
        ".....KKDKK...... ......KKK....... ................ ................" },
    { I_RAW_TUNGSTEN, G_RAW_TUNGSTEN,
        "................ ................ .....KKKKKK..... ....KSSLLMK..... "
        "...KSLLLMMKKK... ...KLLLMMMDSLK.. ..KKKMMMMDKLLMK. .KSSLKDDDKLLMMK. "
        ".KSLLMKKKKMMMDK. .KLLLMMLMMDDDK.. .KLLMMMMMMDKK... ..KDMMMMDDDK.... "
        "...KDDDDKKK..... ....KKKK........ ................ ................" },
    { I_TUNGSTEN_INGOT, G_RAW_TUNGSTEN,
        "................ ................ ................ .....KKKKKKKK... "
        "....KSSSLLLLMK.. ...KSLLLLLLMMDK. ..KSLLLLLLMMDDK. .KSSSLLLLLKDDDK. "
        ".KLLLLLMMMKDDDK. .KLMMKKMMMKDDK.. .KLMMMMMMDKDK... .KDDDDDDDDKK.... "
        ".KKKKKKKKKK..... ................ ................ ................" },
    { I_EMERALD, G_EMERALD,
        "................ ......KKK....... .....KSLMK...... ....KSLLMMK..... "
        "...KSLLLMMMK.... ...KLSLLMMDK.... ...KLSLLMMDK.... ...KLSLLMMDK.... "
        "...KLSLLMMDK.... ...KLSLLMMDK.... ...KLLMMMDDK.... ....KLMMDDK..... "
        ".....KMDDK...... ......KKK....... ................ ................" },
};
static const GearArt ORE_ART[] = {                        /* the ores, and what grows over a block */
    { T_COAL_ORE, G_COAL,
        "................ ..KKKK.......... .KLSLMK...KKKK.. KLSLMMMK.KLSLMK. "
        "KMLMMMDK.KSLMMK. KMMMMDDK.KMMMDK. .KDDDDK...KKKK.. ..KKKK.......... "
        ".........KKKKK.. .KKK....KLSLMMK. KLSLK..KLSLMMMDK KSLMK..KMLMMMDDK "
        "KMMDK..KMMMMMDK. .KKK....KDDDDK.. .........KKKK... ................" },
    { T_IRON_ORE, G_RAW_IRON,
        "................ .KKKKKKK........ KSSLLLMMK....... KLMMMMDDK..KKKK. "
        ".KKKKKKK..KSLMMK ..........KMMDDK ....KKKK...KKKK. ...KSLMMK....... "
        "...KMMDDK....... ....KKKK........ ........KKKKKKK. .KKKK..KSSLLLMMK "
        "KSLMMK.KLMMMMDDK KMMDDK..KKKKKKK. .KKKK........... ................" },
    { T_GOLD_ORE, G_RAW_GOLD,
        "................ ....KK.......... ...KSLK....KK... ..KKLMK...KSLK.. "
        ".KSLKKKK..KLMK.. .KLMKSLK...KKKK. ..KKKLMK....KSLK .....KK.....KLMK "
        ".............KK. ..KK....KK...... .KSLK..KSLK..... .KLMK..KLMKKK... "
        "..KKKK..KKKSLK.. ...KSLK...KLMK.. ...KLMK....KK... ....KK.........." },
    { T_DIAMOND_ORE, G_GEM,
        "................ ....K........... ...KSK......K... ..KSLMK....KSK.. "
        ".KSLMMDK..KSLMK. ..KLMDK..KSLMMDK ...KDK....KLMDK. ....K......KDK.. "
        "............K... .....K.......... ....KSK......... ...KSLMK....K... "
        "..KSLMMDK..KSK.. ...KLMDK..KLMDK. ....KDK....KDK.. .....K......K..." },
    { T_LAPIS_ORE, G_LAPIS,
        "................ .SMK...KLD...... .MDK..KSMDK..LM. ..KK...KDK..KMDK "
        "............KKK. ...LMK.......... ..KSMDK..SMK.... ...KDK...MDK.LMK "
        "K.........KK.MDK MK............KK DK..KLMK........ ....KSMDK..LMK.. "
        ".SM..KDK..KSMDK. KMDK.......KDK.. .KK...LMK....K.. ......DDK......." },
    { T_REDSTONE_ORE, G_SPARK,
        "................ ...K.........K.. ..KLK.......KLK. .KLSMK..K..KLSMK "
        "..KMK..KLK..KMK. ...K..KLSMK..K.. .......KMK...... ........K....... "
        "..K..........K.. .KLK...K....KLK. KLSMK.KLK..KLSMK .KMK.KLSMK..KMK. "
        "..K...KMK....K.. .......K........ ................ ................" },
    { T_COPPER_ORE, G_RAW_COPPER,
        "................ ......KKK....... .....KSLMK...KKK ....KSLMDK..KSLM "
        "...KSLMDK..KSLMD ..KSLMDK..KSLMDK ..KLMDK...KLMDK. ...KKK.....KKK.. "
        "................ .......KKK...... ......KSLMK..... .KKK.KSLMDK..KKK "
        "KSLMKSLMDK..KSLM KLMDKLMDK...KLMD .KKK.KKK.....KKK ................" },
    { T_EMERALD_ORE, G_EMERALD,
        "................ ...KK........... ..KSLK......KK.. ..KSMK.....KSLK. "
        "..KSMK.....KSMK. ..KSMK..KK.KSMK. ..KSMK.KSLKKSMK. ..KLDK.KSMKKLDK. "
        "...KK..KSMK.KK.. .......KSMK..... .......KSMK..... ...KK..KLDK..KK. "
        "..KSLK..KK..KSMK ..KSMK......KSMK ..KLDK......KLDK ...KK........KK." },
    { T_NITRE_ORE, G_NITRE,
        "................ .SLLK....KLSLK.. KLMMLSLKKLLMMLK. .KKDKLMLLMKDKK.. "
        "....KKDLMDK..... .......LDK...... .......MK....KSL SLK....K...KSLMM "
        "MMLSK.....KLMMDK KDMMLK.....KDKK. ..KDMLSLK....... ....KKMMLLK..... "
        "......KDMMLSLK.. .........KDMMLK. ..........KKDK.. ................" },
    { T_RUBY_ORE, G_RUBY,
        "................ ..KKKK.....KK... .KSLLMK...KSMK.. .KLMMDK...KLDK.. "
        ".KLMDDK....KK... ..KMDK.......... ...KK........... .........KKKK... "
        "........KSLLMK.. ..KKK...KLMMDK.. .KSLMK..KLMDDK.. .KLMDK...KMDK... "
        ".KMDDK....KK.... ..KKK........KK. ............KSMK .............KK." },
    { T_TUNGSTEN_ORE, G_RAW_TUNGSTEN,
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

/* puts a drawing over what is in out already, in its own material or another (mat >= 0); 0 if there is none */
static int gear_draw(const GearArt *a, int n, int what, int mat, uint16_t out[256])
{
    int i, j;
    for (i = 0; i < n; i++) {
        if (a[i].what != what) continue;
        for (j = 0; j < 256; j++) {
            const char *k = strchr(GEAR_KEYS, a[i].p[j / 16 * 17 + j % 16]);
            const uint8_t *c;
            if (!k) continue;
            c = k - GEAR_KEYS < 5 ? GEAR_RGB[mat < 0 ? a[i].mat : mat][k - GEAR_KEYS] : HANDLE_RGB[k - GEAR_KEYS - 5];
            out[j] = rgb(c[0], c[1], c[2]);
        }
        return 1;
    }
    return 0;
}
#define GEAR_N(a) (int)(sizeof(a) / sizeof((a)[0]))
