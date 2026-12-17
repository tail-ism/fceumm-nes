#include <stdint.h>
#include <stdbool.h>
#include <stdio.h>

#include "l_emu.h"
#include "l_state.h"


static int cached_load_ref = LUA_NOREF;
static int cached_save_ref = LUA_NOREF;


void lua_state_reset(void)
{
    cached_load_ref = LUA_NOREF;
    cached_save_ref = LUA_NOREF;
}


static void run_emu_state_cb(lua_State *L, const char *field_name, int *cached_ref)
{
    if (!L) return;

    // globals tend to decouple across lua files - cache it instead
    if (*cached_ref == LUA_NOREF) {
        lua_getglobal(L, "emu");

        if (lua_istable(L, -1)) {
            lua_getfield(L, -1, field_name);

            if (lua_isfunction(L, -1)) {
                // Pin it in the registry so the GC can't move it,
                *cached_ref = luaL_ref(L, LUA_REGISTRYINDEX);
            } else {
                lua_pop(L, 1); // pop non-function
            }
        }
        lua_pop(L, 1); // pop emu table
    }

    if (*cached_ref == LUA_NOREF) return;

    lua_rawgeti(L, LUA_REGISTRYINDEX, *cached_ref); // O(1) direct array access

    if (lua_pcall(L, 0, 0, 0) != LUA_OK) {
        extern void FCEUD_Message(const char *c);
        FCEUD_Message(lua_tostring(L, -1));
        lua_pop(L, 1);
    }
}


void lua_load_state(void)
{
    run_emu_state_cb(g_lua, "loadstate_run", &cached_load_ref);
}


void lua_save_state(void)
{
    run_emu_state_cb(g_lua, "savestate_run", &cached_save_ref);
}
