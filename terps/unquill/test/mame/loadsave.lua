-- loadsave.lua: loadsave.sh's script on MAME's Spectrum. Starts the game,
-- gets past its title pages, types LOAD, gives it the saved position on
-- tape, then types the commands in UQ_COMMANDS.
local machine = manager.machine
local cpu = machine.devices[":maincpu"]
local mem = cpu.spaces["program"]
local cas = machine.cassettes[":cassette"]
local out = os.getenv("UQ_OUT")

local function log(s) io.stderr:write("loadsave.lua: " .. s .. "\n") end

local function in_ld_bytes()
  local pc = cpu.state["PC"].value
  return pc >= 0x0556 and pc <= 0x0604
end

-- Let `seconds` of the machine's time pass.
local function wait(seconds)
  local till = machine.time:as_double() + seconds
  repeat coroutine.yield() until machine.time:as_double() >= till
end

-- A key at a time: posted as one string, a doubled letter is lost.
local function type_line(s)
  for key in (s .. "\n"):gmatch(".") do
    machine.natkeyboard:post(key)
    wait(0.25)
  end
end

local shots = 0
local function shot()
  local name = string.format("%s/%02d.scr", out, shots)
  local f = assert(io.open(name, "wb"))
  for a = 0x4000, 0x5AFF do f:write(string.char(mem:read_u8(a))) end
  f:close()
  shots = shots + 1
end

-- The game's tape: played through to its end, or until the ROM's loader has
-- been left alone for a while by a program running below 0x8000.
local function load_game()
  wait(2)
  machine.natkeyboard:post('j""\n')
  wait(2)
  cas:play()
  local quiet
  local start = machine.time:as_double()
  repeat
    coroutine.yield()
    local now = machine.time:as_double()
    if in_ld_bytes() then quiet = nil else quiet = quiet or now end
    assert(now - start < 1200, "the tape didn't load")
  until cas.position >= cas.length - 1
    or (quiet and now - quiet > 20 and cpu.state["PC"].value < 0x8000)
  cas:stop()
  wait(5)
end

-- The saved position: played while the ROM's loader is listening.
local function load_save()
  cas:stop()
  machine.images[":cassette"]:load(os.getenv("UQ_SAVE_TAP"))
  cas:stop()
  cas:seek(0, "set")
  local start = machine.time:as_double()
  repeat
    coroutine.yield()
    assert(machine.time:as_double() - start < 60,
           "the game didn't ask for a tape: check UQ_ENTERS and UQ_LOAD")
  until in_ld_bytes()
  cas:play()
  repeat
    coroutine.yield()
    assert(machine.time:as_double() - start < 120, "the position didn't load")
  until cas.position >= cas.length - 0.05 and not in_ld_bytes()
  cas:stop()
end

local script = coroutine.create(function()
  if os.getenv("UQ_TAPE") then load_game() else wait(4) end
  for _ = 1, tonumber(os.getenv("UQ_ENTERS") or "6") do
    type_line("")
    wait(3)
  end
  type_line(os.getenv("UQ_LOAD") or "load")
  wait(2)
  load_save()
  wait(5)
  shot()
  for command in io.lines(os.getenv("UQ_COMMANDS")) do
    type_line(command)
    wait(8)
    shot()
  end
end)

emu.register_periodic(function()
  if machine.debugger.execution_state == "stop" then
    machine.debugger.execution_state = "run"
  end
  if coroutine.status(script) == "dead" then return end
  local ok, err = coroutine.resume(script)
  if not ok then log(err) end
  if not ok or coroutine.status(script) == "dead" then machine:exit() end
end)
