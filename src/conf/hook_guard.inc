/* This is the sole configuration adapter to the maintained Lua kernel's
 * private hook countdown. Public lua_sethook resets it; restoring only the
 * base count would let repeated short transactions evade runtime budgets. */
#include "lstate.h"
#if LUA_VERSION_NUM != 505
#error "Review the configuration hook-countdown adapter when updating Lua"
#endif

typedef struct ConfHookGuard {
    lua_Hook function;
    int mask, base_count, remaining;
} ConfHookGuard;

static ConfHookGuard conf_hook_pause(lua_State *L) {
    ConfHookGuard guard={lua_gethook(L),lua_gethookmask(L),lua_gethookcount(L),L->hookcount};
    lua_sethook(L,NULL,0,0);
    return guard;
}

static void conf_hook_restore(lua_State *L, const ConfHookGuard *guard) {
    lua_sethook(L,guard->function,guard->mask,guard->base_count);
    L->hookcount=guard->remaining;
}
