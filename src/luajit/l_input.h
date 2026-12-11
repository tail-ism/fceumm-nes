#ifndef LUA_INPUT_H
#define LUA_INPUT_H

#include <stdint.h>

#define LUA_MAX_PORTS 4

typedef struct _lua_input {
    uint16_t pad[LUA_MAX_PORTS];
    uint8_t nes_override[LUA_MAX_PORTS];
    uint8_t nes_mask[LUA_MAX_PORTS];
} lua_input_t;

extern lua_input_t lua_input;

void lua_input_init(void);
void lua_input_reset(void);

#endif
