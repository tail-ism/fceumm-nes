#include <stdint.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#include "l_emu.h"
#include "l_ppu.h"

#include "fceu.h"
#include "cart.h"
#include "ppu.h"


extern uint8_t PALRAM[0x20], SPRAM[0x100], SPRBUF[0x100];
extern uint8_t vtoggle;
extern uint8_t XOffset;
extern uint32_t TempAddr, RefreshAddr;
extern uint8_t *XBuf;

uint8_t  lua_spr_pal[64][4];
uint8_t  lua_nt_pal[4][960][4];
uint16_t lua_nt_tile[4][960];
uint8_t  lua_ext_chr[LUA_EXT_CHR_TILES][16];

static lua_CoreSymbol lua_symbols[] = {
    { "vtoggle", &vtoggle },
    { "xofs", &XOffset },
    { "tempaddr", &TempAddr },
    { "refreshaddr", &RefreshAddr },

    { "regs", PPU },            // 4
    { "ntaram", NTARAM },       // 0x800
    { "palram", PALRAM },       // 0x20
    { "spram", SPRAM },         // 0x100
    { "xbuf", &XBuf },          // 256x240 framebuffer

    { "sprpal", lua_spr_pal },  // 64x4 OAM shadow palette (0xFF = passthrough)
    { "ntpal", lua_nt_pal },    // 4x960x4 NT shadow palette (0xFF = passthrough)
    { "nttile", lua_nt_tile },  // 4x960 NT shadow tile + optional CHR bank (0xFFFF = passthrough)
    { "extchr", lua_ext_chr },  // 511 x 16B custom 2bpp CHR tiles

    { "ntpage", &vnapage },     // 4
    { "chrpage", &VPage },      // 8

    { "getcycle", (void*) PPU_GetCycle },
    { "getscanline", (void*) PPU_GetScanline },

    { NULL, NULL }
};


static int cached_run_ref = LUA_NOREF;


void lua_ppu_reset()
{
    memset(lua_spr_pal, 0xFF, sizeof(lua_spr_pal));
    memset(lua_nt_pal,  0xFF, sizeof(lua_nt_pal));
    memset(lua_nt_tile, 0xFF, sizeof(lua_nt_tile));
    memset(lua_ext_chr, 0, sizeof(lua_ext_chr));

    cached_run_ref = LUA_NOREF;
}


void lua_ppu_init(void)
{
    lua_ppu_reset();

    lua_append_to_symbol_table(NULL, "raw_ppu", lua_symbols);
}


void lua_scanline_run()
{
    lua_State *L = g_lua;
    if( !g_lua ) return;


    if (cached_run_ref == LUA_NOREF) {
        lua_getglobal(L, "emu");

        if (lua_istable(L, -1)) {
            lua_getfield(L, -1, "ppu_scanline_run");

            if (lua_isfunction(L, -1)) {
                cached_run_ref = luaL_ref(L, LUA_REGISTRYINDEX);
            } else {
                lua_pop(L, 1);
            }
        }
        lua_pop(L, 1);
    }

    if (cached_run_ref == LUA_NOREF) return;

    lua_rawgeti(L, LUA_REGISTRYINDEX, cached_run_ref);

    if (lua_pcall(L, 0, 0, 0) != LUA_OK) {
        extern void FCEUD_Message(const char *c);
        FCEUD_Message(lua_tostring(L, -1));
        lua_pop(L, 1);
    }
}
