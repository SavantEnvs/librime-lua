// Runs the fuzz bytes as a Lua script against a state that has every librime-lua binding
// registered (the way a user's rime.lua / lua/*.lua sees it): types.cc, types_ext.cc,
// opencc.cc and lua_templates.h argument checking and userdata handling.
#include "harness_common.h"

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
  // Bound for input size only: rime.lua-style scripts in sample/lua are up to ~5 KiB, so the cap
  // leaves room for several of them concatenated and keeps every shipped seed.
  static const size_t kMaxSize = 64 * 1024;
  if (size > kMaxSize) return -1;
  harness::with_fresh_lua([&](lua_State *L) {
    int top = lua_gettop(L);
    // The state is new for every input, so nothing a script defines or mutates outlives it.
    // Text chunks only: precompiled Lua bytecode is not safe to load, by Lua's own contract.
    if (luaL_loadbufferx(L, (const char *)data, size, "=fuzz", "t") == LUA_OK) {
      lua_newtable(L);                 // env
      lua_newtable(L);                 // env's metatable
      lua_pushglobaltable(L);
      lua_setfield(L, -2, "__index");
      lua_setmetatable(L, -2);
      lua_setupvalue(L, -2, 1);        // _ENV of the chunk
      lua_pcall(L, 0, 0, 0);
    }
    lua_settop(L, top);
  });
  return 0;
}
