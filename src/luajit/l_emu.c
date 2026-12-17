#include <stdio.h>
#include <stdint.h>
#include <stdarg.h>
#include <string.h>
#include <stdlib.h>

#include "lua.h"
#include "lualib.h"
#include "lauxlib.h"

#include "l_emu.h"

#include "l_cpu.h"
#include "l_input.h"
#include "l_memory.h"
#include "l_ppu.h"
#include "l_state.h"


static void lua_log(const char *format, ...)
{
    char buffer[2048];
    va_list args;

    va_start(args, format);
    vsnprintf(buffer, sizeof(buffer), format, args);
    va_end(args);

    extern void FCEUD_Message(const char *s);
    FCEUD_Message(buffer);
    fprintf(stdout, "%s", buffer);
}



static void lua_warn(const char *format, ...)
{
    char buffer[2048];
    va_list args;

    va_start(args, format);
    vsnprintf(buffer, sizeof(buffer), format, args);
    va_end(args);

    extern void FCEUD_Message(const char *c);
    FCEUD_Message(buffer);
    fprintf(stderr, "%s", buffer);
}



// ffi init functions
typedef void (*InitFunc)(void);


static const InitFunc lua_init_modules[] = {
    lua_X6502_init,
    lua_ppu_init,
    lua_input_init,
    lua_memory_init,
    NULL
};


static void run_lua_inits(void)
{
    for (int i = 0; lua_init_modules[i] != NULL; i++) {
        lua_init_modules[i]();
    }
}


// Global Lua State pointer
lua_State *g_lua = NULL;
static int cached_pre_frame_ref  = LUA_NOREF;
static int cached_draw_frame_ref = LUA_NOREF;
static int cached_post_frame_ref = LUA_NOREF;


void lua_append_to_symbol_table(lua_State *L, const char *table_name, const lua_CoreSymbol *symbols)
{
    if( L == NULL )
        L = g_lua;


    lua_getglobal(L, table_name);


    // If it doesn't exist, create it
    if (lua_isnil(L, -1)) {
        lua_pop(L, 1);       // Pop the nil

        lua_newtable(L);
        lua_pushvalue(L, -1); // Duplicate for setglobal
        lua_setglobal(L, table_name);
    }


    for (int i = 0; symbols[i].name != NULL; i++) {
        lua_pushlightuserdata(L, symbols[i].ptr);
        lua_setfield(L, -2, symbols[i].name);      // Pops pointer, saves to table
    }


    // Clean up the stack by popping the table when done (getglobal)
    lua_pop(L, 1);
}



static const char *lua_format_print_args(lua_State *L)
{
    int n = lua_gettop(L);
    luaL_Buffer b;
    luaL_buffinit(L, &b);

    lua_getglobal(L, "tostring");
    for (int i = 1; i <= n; i++) {
        lua_pushvalue(L, -1);  /* tostring */
        lua_pushvalue(L, i);   /* arg i */
        lua_call(L, 1, 1);

        const char *s = lua_tostring(L, -1);
        if (!s)
            return NULL;

        if (i > 1)
            luaL_addchar(&b, '\t');
        luaL_addstring(&b, s);
        lua_pop(L, 1);
    }
    lua_pop(L, 1); /* pop tostring */
    luaL_addchar(&b, '\n');
    luaL_pushresult(&b);
    return lua_tostring(L, -1);
}

static int lua_base_print(lua_State *L)
{
    const char *msg = lua_format_print_args(L);
    if (!msg)
        return luaL_error(L, "'tostring' must return a string to 'print'");

    extern void FCEUD_Message(const char *s);
    FCEUD_Message(msg);
    lua_pop(L, 1);
    return 0;
}

static int lua_base_error_log(lua_State *L)
{
    const char *msg = lua_format_print_args(L);
    if (!msg)
        return luaL_error(L, "'tostring' must return a string to 'log_error'");

    extern void FCEUD_Message(const char *c);
    FCEUD_Message(msg);
    fprintf(stderr, "%s", msg);
    lua_pop(L, 1);
    return 0;
}



void CloseLua(void)
{
    lua_X6502_reset();
    lua_ppu_reset();
    lua_input_reset();
    lua_state_reset();

    cached_pre_frame_ref  = LUA_NOREF;
    cached_draw_frame_ref = LUA_NOREF;
    cached_post_frame_ref = LUA_NOREF;

    if (g_lua) {
        lua_close(g_lua);
        g_lua = NULL;
    }
}



void RegisterLua(const char *base_dir)
{
    char init_path[1024];
    const char *root = (base_dir && base_dir[0]) ? base_dir : ".";

    CloseLua();

    lua_State *L = luaL_newstate();

    if (!L) {
        lua_warn("Failed to initialize LuaJIT state.\n");
        return;
    }

    g_lua = L;


    luaL_openlibs(L);

    lua_pushcfunction(L, lua_base_print);
    lua_setglobal(L, "print");

    lua_pushcfunction(L, lua_base_error_log);
    lua_pushvalue(L, -1);
    lua_setglobal(L, "log_warn");
    lua_setglobal(L, "log_error");


    run_lua_inits();

    lua_newtable(L);
    lua_pushstring(L, "nes");
    lua_setfield(L, -2, "platform");
    lua_pushstring(L, "fceumm");
    lua_setfield(L, -2, "core");
    lua_setglobal(L, "raw_system");

    lua_getglobal(L, "package");
    lua_getfield(L, -1, "path");
    lua_pushfstring(L, "%s/luajit/?.lua;%s/luajit/?/init.lua;./luajit/?.lua;./luajit/?/init.lua;./?.lua;./?/init.lua;%s",
                    root, root, lua_tostring(L, -1));
    lua_setfield(L, -3, "path");
    lua_pop(L, 2);

    snprintf(init_path, sizeof(init_path), "%s/luajit/_init.lua", root);
    if (luaL_loadfile(L, init_path) != LUA_OK &&
            luaL_loadfile(L, "luajit/_init.lua") != LUA_OK &&
            luaL_loadfile(L, "_init.lua") != LUA_OK) {
        lua_warn("Syntax Error: %s\n", lua_tostring(L, -1));
        lua_pop(L, 1);

        lua_close(L);
        g_lua = NULL;
        return;
    } else {
        // Use a strict, protected lua_pcall with an explicit error handler if desired
        // (Passing 0 arguments, LUA_MULTRET results, and 0 for no custom msgh)
        int status = lua_pcall(L, 0, LUA_MULTRET, 0);
        if (status != LUA_OK) {
            lua_warn("Lua error: %s\n", lua_tostring(L, -1));
            //lua_pop(L, 1);  // close wipes anyway

            lua_close(L);
            g_lua = NULL;
            return;
        }
    }


    lua_log("Lua state initialized successfully.\n");
}


static void run_emu_frame_cb(lua_State *L, const char *field_name, int *cached_ref)
{
    if (!L) return;

    if (*cached_ref == LUA_NOREF) {
        lua_getglobal(L, "emu");

        if (lua_istable(L, -1)) {
            lua_getfield(L, -1, field_name);

            if (lua_isfunction(L, -1)) {
                *cached_ref = luaL_ref(L, LUA_REGISTRYINDEX);
            } else {
                lua_pop(L, 1);
            }
        }
        lua_pop(L, 1);
    }

    if (*cached_ref == LUA_NOREF) return;

    lua_rawgeti(L, LUA_REGISTRYINDEX, *cached_ref);

    if (lua_pcall(L, 0, 0, 0) != LUA_OK) {
        lua_warn("Lua frame error (%s): %s\n", field_name, lua_tostring(L, -1));
        lua_pop(L, 1);
    }
}


void lua_pre_frame_run(void)
{
    run_emu_frame_cb(g_lua, "pre_frame_run", &cached_pre_frame_ref);
}


void lua_draw_frame_run(void)
{
    run_emu_frame_cb(g_lua, "draw_frame_run", &cached_draw_frame_ref);
}


void lua_post_frame_run(void)
{
    run_emu_frame_cb(g_lua, "post_frame_run", &cached_post_frame_ref);
}
