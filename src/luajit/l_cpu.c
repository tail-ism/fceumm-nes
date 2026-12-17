#include <stdint.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#include "l_emu.h"

#include "fceu.h"

#include "cart.h"
#include "x6502.h"
#include "x6502struct.h"

#include "l_cpu.h"



lua_cpu_t lua_cpu = {0};
lua_cpu_d_t lua_cpu_d = {0};
static int cached_run_ref = LUA_NOREF;


// global externs needed for lua scripts
static const lua_CoreSymbol lua_symbols[] = {
    { "regs", &X },
    { "run", (void*) X6502_Run_slice },
    { "rom_addr", (void*) GetRomAddress },

    { "cpu_hooks", &lua_cpu },
    { "cpu_d", &lua_cpu_d },

    { NULL, NULL }
};



void lua_X6502_init()
{
    cached_run_ref = LUA_NOREF;
    memset(&lua_cpu, 0, sizeof(lua_cpu));
    memset(&lua_cpu_d, 0, sizeof(lua_cpu_d));

    lua_append_to_symbol_table(NULL, "raw_cpu", lua_symbols);
}



void lua_X6502_reset()
{
    cached_run_ref = LUA_NOREF;
    memset(&lua_cpu, 0, sizeof(lua_cpu));
    memset(&lua_cpu_d, 0, sizeof(lua_cpu_d));
}



void lua_X6502_Run()
{
    lua_State *L = g_lua;


    if( !g_lua ) {
        X6502_Run_slice(0);
        return;
    }


    if (cached_run_ref == LUA_NOREF) {
        lua_getglobal(L, "emu");

        if (lua_istable(L, -1)) {
            lua_getfield(L, -1, "cpu_run");

            if (lua_isfunction(L, -1)) {
                cached_run_ref = luaL_ref(L, LUA_REGISTRYINDEX);
            } else {
                lua_pop(L, 1);
            }
        }
        lua_pop(L, 1);
    }

    if (cached_run_ref == LUA_NOREF) {
        X6502_Run_slice(0);
        return;
    }

    lua_rawgeti(L, LUA_REGISTRYINDEX, cached_run_ref);

    if (lua_pcall(L, 0, 0, 0) != LUA_OK) {
        extern void FCEUD_Message(const char *c);
        FCEUD_Message(lua_tostring(L, -1));
        lua_pop(L, 1);
        lua_cpu.flags &= CPU_FAST;
        X6502_Run_slice(0);
    }
}
