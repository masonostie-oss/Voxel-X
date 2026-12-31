/* 1.9.7: texture packs: how the whole game looks. Drawing only: nothing here is seen by the World or the Sim, so a
 * replay plays the same with any pack.
 *   pack.c        the looks, the one place to ask for a picture, and each picture's file name
 *   pack_file.c   reads a pack from a folder or a .zip, writes a starter pack (not in the DSi's program)
 *   tex_classic.c the game's pictures as they were up to 1.9, frozen
 *   tex_classic_new.c  what came after 1.9, drawn in that style
 *   tex_retro.c   Retro, 8 x 8
 *   pack_skin.c   the creatures' painted pictures (1.9.8)
 *   pack_vxp.c    a pack saved for the DSi: made on the PC, read on the DSi
 *   pack_page.h   the Texture packs page (part of app.c)
 * SPDX-License-Identifier: MIT */
#ifndef OV_PACK_H
#define OV_PACK_H
#include "app.h"
#include "../core/skin.h"

/* every picture a pack can change, numbered: the blocks' (T_...), the items' (from I_STICK), the sun, the moon and the
 * digging cracks. These numbers are this version's own: files go by name */
enum { PIC_ITEM = T_COUNT, PIC_SUN = PIC_ITEM + (I_END - I_STICK), PIC_MOON, PIC_CRACK, PIC_COUNT = PIC_CRACK + CRACK_STAGES };

/* the looks the game has itself; LOOK_PACK is one read from a file; LOOK_SAVED one saved for the DSi */
enum { LOOK_MAIN, LOOK_CLASSIC, LOOK_RETRO, LOOK_PACK, LOOK_SAVED };

#define PACK_NAME 32
#define PACK_ERR  96
#define PACK_BIG  128                     /* the largest picture, across */
#define COATS 45                          /* 1.9.8: painted creatures' pictures, one for each colouring (pack_skin.c) */
typedef struct { uint32_t *px; int size; } PackPic;   /* size x size, bytes red green blue alpha; NULL: not in the pack */
typedef struct {
    char name[PACK_NAME], by[PACK_NAME];
    PackPic pic[PIC_COUNT], coat[COATS];  /* a creature's is size x size / 2 */
    int n, size;                          /* pictures in it, and the size of the largest */
    int odd;                              /* .png files with names the game doesn't know, */
    char odd_name[48];                    /* and the first of them */
} Pack;

/* a picture of a look as the game keeps it: 16 x 16 RGB555, bit 15 = drawn. A larger picture is shrunk, an 8 x 8 one
 * doubled; one the look doesn't have comes from the main set. A picture that is solid in the main set stays solid */
void look_pixels(int look, const Pack *p, int pic, uint16_t out[256]);
/* the look in use: pack_use puts one on (p for LOOK_PACK only, and it must outlive its use) */
void pack_use(int look, const Pack *p);
int  pack_look(void);
uint32_t pack_rev(void);                  /* goes up with each change, so the platforms know to load their pictures again */
void pack_pixels(int pic, uint16_t out[256]);
void pack_tex(int t, uint16_t out[256]);  /* a block picture (T_...) */
void pack_icon(item_t it, uint16_t out[256]);
void pack_stub(item_t it, uint16_t out[256]);   /* a worn-out tool */
void pack_armor(item_t it, int stage, uint16_t out[256]);   /* 1.9.8: copper armor, 1 to 3: how green */
/* the PC: the picture at its own size when the look in use has one larger than 16 or in more colours: size x size bytes
 * red green blue alpha (0 or 255) in *px, made in a buffer of its own that the next call uses again. 0: use pack_pixels */
int  pack_full(int pic, const uint8_t **px);

/* names: "blocks/stone", "items/stick", "sky/sun"; pic_find gives -1 for one the game doesn't know. The names are for
 * good: a pack made for 1.9.7 must work in any later version */
const char *pic_name(int pic, char buf[48]);
int  pic_find(const char *name);
/* a picture that can be made from another by turning or moving it (a bed from each side, a torch on a wall, Spark wire
 * joined each way): the picture it's made from, or -1. A starter pack leaves these out */
int  pic_from(int pic);

/* 1.9.8: a painted creature's picture: a coat for each skin and kind of it. look_coat gives it as a look has it, 64 x 32, and 1
 * if it is the look's own and not the game's; pack_coat the look in use. pack_coat_full, on the PC: a pack's at its own size
 * (gives its width; out has room for the largest), 0 if it's the game's. coat_name: "creatures/cow", names for good too */
const char *coat_name(int c, char buf[48]);
int  coat_find(const char *name);
int  coat_of(int skin, int kind);
int  look_coat(int look, const Pack *p, int c, uint16_t out[SKIN_W * SKIN_H]);
int  pack_coat(int skin, int kind, uint16_t out[SKIN_W * SKIN_H]);
#define COAT_BIG 256                      /* the widest */
int  pack_coat_full(const Pack *p, int c, uint32_t *out);
const Pack *pack_worn(void);              /* the pack in use, or NULL */

/* the DSi: pictures of 16 colours or fewer share palettes, since its palette memory holds 512. pal_join puts a picture's
 * colours (len dots) into the palette that needs the fewest more, or a new one: its number, or -1 for more than 16
 * colours or no room (most). Ask for every picture first, then upload: a palette grows until the last has joined */
typedef struct { uint16_t c[16]; uint32_t has; uint8_t n, clear; } PackPal;   /* clear: colour 0 is see-through */
int  pal_join(PackPal *pal, int *pals, int most, const uint16_t *px, int len);

/* tex_classic.c: 1.9's pictures. classic_has: whether 1.9 had it (1.9.8 put new items between the old ones) */
int  classic_has(int pic);
int  classic_new(int pic, uint16_t out[256]);   /* tex_classic_new.c: 1.9.8's gear and ores in the old style; 0 if it is nothing new */
void classic_tex(int t, uint16_t out[256]);
void classic_icon(item_t it, uint16_t out[256]);
void classic_stub(item_t it, uint16_t out[256]);
void classic_sky(int moon, uint16_t out[256]);
void classic_crack(int stage, uint16_t out[256]);

/* tex_retro.c: 0 if Retro doesn't draw it */
#define RETRO_COLOURS 36
extern const uint8_t RETRO_RGB[RETRO_COLOURS][3];
int  retro_pic(int pic, uint16_t out[64]);

/* pack_file.c. path is a folder or a .zip. NULL if the pack can't be used, with why in plain words in err */
Pack *pack_open(const char *path, char err[PACK_ERR]);
/* only the n pictures in want, for a list of packs; the rest are counted, not opened */
Pack *pack_peek(const char *path, const int *want, int n, char err[PACK_ERR]);
void  pack_free(Pack *p);
/* writes a whole pack of the look (LOOK_PACK: p) into the new folder dir, ready to draw over; 0 with why in err */
int   pack_write(const char *dir, const char *name, int look, const Pack *p, char err[PACK_ERR]);
/* pack_vxp.c: a pack saved for the DSi */
typedef struct {
    char name[PACK_NAME], by[PACK_NAME];
    int n, pals;                          /* pictures, palettes */
    uint8_t *d;                           /* the whole file; the rest point into it */
    const uint8_t *pal, *rec, *still_pal, *still;   /* still: the menus' scene in this look */
    const uint8_t *skin;                  /* 1.9.8: painted creatures, */
    int16_t at[PIC_COUNT], coat[COATS];   /* each picture's place in it, or -1 */
} Vxp;
#define VXP_COAT (36 + SKIN_W * SKIN_H / 2)   /* a creature in the file: its name's hash, 16 colours, the dots */
Vxp *vxp_open(const char *path, char err[PACK_ERR]);
void vxp_free(Vxp *v);
int  vxp_pixels(const Vxp *v, int pic, uint16_t out[256]);   /* 0: not in it */
int  vxp_coat(const Vxp *v, int c, uint8_t px[SKIN_W * SKIN_H], uint16_t pal[16]);   /* v NULL: the one in use. 0: not in it. Colour 0 is the gap, dark ones first */
int  vxp_save(const char *path, const char *name, const char *by, int look, const Pack *p, char err[PACK_ERR]);
void pack_use_saved(const Vxp *v);        /* puts it on: pack_use(LOOK_SAVED) */
/* the parts, for the tests. png_read: px gets size x size x 4 bytes from malloc */
uint32_t *png_read(const uint8_t *in, size_t n, int *size, char err[PACK_ERR]);
uint32_t *png_read_coat(const uint8_t *in, size_t n, int *size, char err[PACK_ERR]);   /* a creature's: half as high as wide */
uint8_t  *png_write(const uint32_t *px, int size, size_t *n);
uint8_t  *png_write_wide(const uint32_t *px, int w, int h, size_t *n);
long      inflate_to(const uint8_t *in, size_t n, uint8_t *out, size_t cap, size_t *used);   /* -1: damaged */
#endif
