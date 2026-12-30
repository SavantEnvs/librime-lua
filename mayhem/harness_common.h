// Shared set-up for the librime-lua harnesses: a new Lua state per input with all of the
// plugin's bindings registered (types_init, the same call modules.cc:lua_init makes).
// Nothing is kept across inputs.
#pragma once
#include <functional>
#include <glog/logging.h>
#include <lua.hpp>
#include "lib/lua.h"

void types_init(lua_State *L);

namespace harness {

// Names of the globals Lua itself defines, snapshotted before the plugin adds its own.
static const char *kSnapshot = "__std = {} for k in pairs(_G) do __std[k] = true end";

// Fuzzed scripts must not touch the host: drop the standard libraries that reach files,
// processes and arbitrary code loading, and string.rep (a one-line out-of-memory).
static const char *kSandbox =
    "os = nil io = nil debug = nil package = nil require = nil dofile = nil "
    "loadfile = nil load = nil string.rep = nil";

// Constructors the harness does not call, and why:
//  - Schema: rime::Schema(id) dereferences librime's Service/Deployer, which only exist after
//    RimeSetup + a deploy; calling it without them is misuse of librime, not a plugin bug.
//  - UserDb / LevelDb / TableDb and Config:save_to_file: they create or write files in the
//    user-data directory (the working directory when librime is not set up).
static const char *kUnsupported =
    "Schema = nil UserDb = nil LevelDb = nil TableDb = nil "
    "local c = Config() "
    "local mt = getmetatable(c) "
    "if type(mt) == 'table' and type(mt.methods) == 'table' then mt.methods.save_to_file = nil end";

// A fresh Lua state with every binding registered, per input: nothing a script does to the
// library tables or the registered metatables can reach another input.
inline void with_fresh_lua(const std::function<void(lua_State *)> &f) {
  FLAGS_minloglevel = 3;  // glog would otherwise write to files under /tmp
  Lua lua;
  lua.to_state([&](lua_State *L) {
    if (luaL_dostring(L, kSnapshot)) abort();
    types_init(L);
    if (luaL_dostring(L, kUnsupported)) abort();
    if (luaL_dostring(L, kSandbox)) abort();
    f(L);
  });
}

}  // namespace harness
