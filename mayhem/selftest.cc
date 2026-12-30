// Functional self-test for the plugin: runs a Lua script with known inputs against the real
// bindings (built with the project's normal flags) and prints the values it gets back.
// mayhem/test.sh diffs that output against mayhem/selftest.expected.
#include <cstdio>
#include <lua.hpp>
#include "lib/lua.h"

void types_init(lua_State *L);

static const char *kScript = R"LUA(
local function show(name, v) print(name .. "=" .. tostring(v)) end
local k = KeyEvent("Control+a")
show("key.repr", k:repr())
show("key.keycode", k.keycode)
show("key.modifier", k.modifier)
show("key.ctrl", k:ctrl())
show("key.shift", k:shift())
local k2 = KeyEvent(98, 0)
show("key2.repr", k2:repr())
show("key.eq", k:eq(KeyEvent("Control+a")))
show("key.lt", k2:lt(k))
local seq = KeySequence("abc")
show("seq.repr", seq:repr())
show("seq.n", #seq:toKeyEvent())
local c = Candidate("typ", 1, 4, "text", "cmt")
show("cand.type", c.type)
show("cand.start", c.start)
show("cand.end", c._end)
show("cand.text", c.text)
show("cand.comment", c.comment)
c.text = "changed"
show("cand.text2", c.text)
local s = Segment(2, 5)
show("seg.start", s.start)
show("seg.end", s._end)
show("seg.len", s.length)
show("regex.replace", rime_api.regex_replace("hello world", "o", "0"))
show("regex.match", rime_api.regex_match("abc123", "[a-z]+[0-9]+"))
show("regex.nomatch", rime_api.regex_match("abc", "[0-9]+"))
local r = rime_api.regex_search("key=value", "(\\w+)=(\\w+)")
show("regex.search", table.concat(r, ","))
show("wrong.type", pcall(Candidate, {}, "x"))
)LUA";

int main() {
  Lua lua;
  int rc = 0;
  lua.to_state([&](lua_State *L) {
    types_init(L);
    if (luaL_dostring(L, kScript)) {
      printf("script error: %s\n", lua_tostring(L, -1));
      rc = 1;
    }
  });
  return rc;
}
