local k = KeyEvent("Control+a")
local s = KeySequence("abc")
local e = s:toKeyEvent()
local c = Candidate("t", 0, 3, "txt", "c")
local sg = Segment(0, 3)
sg.prompt = "p"
local r = rime_api.regex_replace("hello", "l+", "L")
Candidate({}, 1)
Segment("x")
