#ifndef LUA_X6502_H
#define LUA_X6502_H



typedef struct _lua_cpu {
    int flags;

    uint8_t hooks[0x10000 / 8];
} lua_cpu_t;



typedef struct _lua_cpu_d {
    uint16_t pc[1024];
    int pc_idx;
} lua_cpu_d_t;



void lua_X6502_init();
void lua_X6502_reset();
void lua_X6502_Run();
int X6502_Run_slice(int step);


#define HOOK_PC  1

#define CPU_WAIT 0x100      // 1-cycle nop
#define CPU_FAST 0x200      // 0-cycle time
#define CPU_SKIP 0x400      // post-hook resume

extern lua_cpu_t lua_cpu;
extern lua_cpu_d_t lua_cpu_d;

FORCE_INLINE int pc_hook_break(int pc)
{
    int trap = lua_cpu.hooks[(uint16_t)pc >> 3] & (1u << (pc & 7));

    if (unlikely(trap))
        lua_cpu.flags |= HOOK_PC;

    // Intentional: unconditional 1024-PC ring trace for post-mortem jam/crash debugging (no live debugger)
    lua_cpu_d.pc[lua_cpu_d.pc_idx] = (uint16_t)pc;
    lua_cpu_d.pc_idx = (lua_cpu_d.pc_idx + 1) & 1023;

    return trap;
}



FORCE_INLINE int pc_wait_loop(int addr)
{
    (void)addr;
    return lua_cpu.flags & CPU_WAIT;
}



FORCE_INLINE int pc_fast_loop(int addr)
{
    (void)addr;
    return lua_cpu.flags & CPU_FAST;
}


#endif
