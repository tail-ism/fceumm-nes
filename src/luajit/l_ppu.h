#ifndef LUA_PPU_H
#define LUA_PPU_H

#define LUA_EXT_CHR_BASE  0xFE00
#define LUA_EXT_CHR_TILES 511           // 0xFE00..0xFFFE (0xFFFF = passthrough)

extern uint8_t  lua_spr_pal[64][4];
extern uint8_t  lua_nt_pal[4][960][4];
extern uint16_t lua_nt_tile[4][960];
extern uint8_t  lua_ext_chr[LUA_EXT_CHR_TILES][16]; // 2bpp NES planar tiles (8B plane 0 + 8B plane 1)

void lua_ppu_init();
void lua_ppu_reset();

void lua_scanline_run(void);

#endif
