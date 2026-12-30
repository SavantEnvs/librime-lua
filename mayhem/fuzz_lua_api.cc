// Structured fuzzing of the exported API: the bytes pick constructors, methods, variable
// reads/writes and arguments (including values of the wrong type) from every type the
// plugin exports. Reaches the argument-type checks of lua_templates.h and the wrappers in
// types.cc / types_ext.cc / opencc.cc without needing the input to be valid Lua.
#include "harness_common.h"

static const char *kDriver = R"LUA(
local std = __std
local getmetatable, pcall, type, pairs, ipairs, error = getmetatable, pcall, type, pairs, ipairs, error
local unpack, sort, remove = table.unpack, table.sort, table.remove
local sbyte, ssub = string.byte, string.sub
local END = {}

local function sorted_keys(t)
  local ks = {}
  for k, v in pairs(t) do if type(k) == "string" then ks[#ks + 1] = k end end
  sort(ks)
  return ks
end

-- constructors / free functions the plugin registered (everything beyond Lua's own globals)
local fns = {}
for _, k in ipairs(sorted_keys(_G)) do
  local v = _G[k]
  if type(v) == "function" and not std[k] then fns[#fns + 1] = v end
  if (k == "rime_api" or k == "log") and type(v) == "table" then
    for _, k2 in ipairs(sorted_keys(v)) do
      if type(v[k2]) == "function" then fns[#fns + 1] = v[k2] end
    end
  end
end

local names_cache = {}
local function names_of(o)
  local mt = getmetatable(o)
  if type(mt) ~= "table" then return nil end
  local c = names_cache[mt]
  if not c then
    c = { get = {}, set = {}, call = {} }
    if type(mt.vars_get) == "table" then c.get = sorted_keys(mt.vars_get) end
    if type(mt.vars_set) == "table" then c.set = sorted_keys(mt.vars_set) end
    if type(mt.methods) == "table" then c.call = sorted_keys(mt.methods) end
    names_cache[mt] = c
  end
  return c
end

local data, pos, pool
local function u8()
  pos = pos + 1
  local b = sbyte(data, pos)
  if not b then error(END) end
  return b
end

local value
local function pick(list)
  if #list == 0 then return nil end
  return list[u8() % #list + 1]
end

value = function(depth)
  local k = u8() % 13
  if k == 0 then return nil
  elseif k == 1 then return true
  elseif k == 2 then return false
  elseif k == 3 then return u8() - 100
  elseif k == 4 then return (u8() << 24 | u8() << 16 | u8() << 8 | u8()) - 2147483648
  elseif k == 5 then return (u8() - 128) / 7
  elseif k == 6 then
    local n = u8() % 24
    local s = ssub(data, pos + 1, pos + n)
    pos = pos + n
    return s
  elseif k == 7 then
    if depth > 2 then return nil end
    local t = {}
    for i = 1, u8() % 4 do t[i] = value(depth + 1) end
    return t
  elseif k == 8 then
    if depth > 2 then return nil end
    return { [value(depth + 1) or "k"] = value(depth + 1) }
  else
    return pick(pool)
  end
end

local function args()
  local n = u8() % 6
  local a = {}
  for i = 1, n do a[i] = value(0) end
  return a, n
end

local function add(...)
  for i = 1, select("#", ...) do
    local v = select(i, ...)
    if v ~= nil and i <= 3 then
      pool[#pool + 1] = v
      if #pool > 40 then remove(pool, 1) end
    end
  end
end

local function object()
  for _ = 1, 4 do
    local o = pick(pool)
    if type(o) == "userdata" then return o end
  end
end

local function step()
  local op = u8() % 6
  if op == 0 then
    local f = pick(fns)
    local a, n = args()
    add(select(2, pcall(f, unpack(a, 1, n))))
  elseif op == 1 or op == 5 then
    local o = object()
    local c = o and names_of(o)
    if not c then return end
    local name = pick(c.call)
    if not name then return end
    local self = o
    if op == 5 then self = value(0) end   -- wrong receiver type
    local a, n = args()
    local ok, f = pcall(function() return o[name] end)
    if ok and type(f) == "function" then add(select(2, pcall(f, self, unpack(a, 1, n)))) end
  elseif op == 2 then
    local o = object()
    local c = o and names_of(o)
    if not c then return end
    local name = pick(c.get)
    if not name then return end
    local ok, v = pcall(function() return o[name] end)
    if ok then add(v) end
  elseif op == 3 then
    local o = object()
    local c = o and names_of(o)
    if not c then return end
    local name = pick(c.set)
    if not name then return end
    local v = value(0)
    pcall(function() o[name] = v end)
  else
    local f = pick(pool)
    if type(f) ~= "function" then return end
    local a, n = args()
    add(select(2, pcall(f, unpack(a, 1, n))))
  end
end

return function(input)
  data, pos, pool = input, 0, {}
  for _ = 1, 64 do
    local ok, e = pcall(step)
    if not ok and e == END then break end
  end
  data, pool = nil, nil
end
)LUA";

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
  static const size_t kMaxSize = 1024;
  if (size > kMaxSize) return -1;
  harness::with_fresh_lua([&](lua_State *L) {
    int top = lua_gettop(L);
    if (luaL_dostring(L, kDriver)) abort();
    lua_pushlstring(L, (const char *)data, size);
    lua_pcall(L, 1, 0, 0);
    lua_settop(L, top);
  });
  return 0;
}
