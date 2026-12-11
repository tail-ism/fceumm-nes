#include <stdint.h>
#include <string.h>

#include "l_emu.h"
#include "l_input.h"

lua_input_t lua_input = {0};

static const lua_CoreSymbol lua_symbols[] = {
    { "pad",          lua_input.pad },
    { "nes_override", lua_input.nes_override },
    { "nes_mask",     lua_input.nes_mask },
    { NULL, NULL }
};

void lua_input_init(void)
{
    memset(&lua_input, 0, sizeof(lua_input));
    lua_append_to_symbol_table(NULL, "raw_input", lua_symbols);
}

void lua_input_reset(void)
{
    memset(&lua_input, 0, sizeof(lua_input));
}
