-- pictures.lua - dump the location pictures of a Spectrum Quill game, as the
-- game's own code draws them on MAME's Spectrum, for the picture test.
--
-- mame_pictures.sh runs it as MAME's -autoboot_script, with the game loaded
-- as a snapshot (-dump), the debugger on but with no window (-debug
-- -debugger none), and these in the environment:
--
--   UQ_PIC_OUT   the folder to write NNN.scr into, one per picture
--   UQ_PIC_WAIT  emulated seconds to let the game run first (default 4)
--   UQ_PIC_TAPE  set for a tape (-cass) rather than a snapshot: the script
--                types LOAD "", plays the tape to its end, and then waits
--
-- While it waits, the script presses Enter once a second as long as the CPU
-- is in the ROM's PAUSE (0x1F3A..0x1F53): The Big Sleaze was saved in its
-- "press a key" pause before the game proper starts, and its pictures never
-- finish from there. It presses nothing otherwise, as an Enter is not
-- harmless everywhere: Bored of the Rings part 2 waits for a key at the
-- start, and an Enter there wipes its picture tables.
--
-- Once the game has run, the script keeps its memory and registers. Then,
-- for each location that has a picture, it puts them back and calls the
-- game's own picture routine with a return address of 0. A breakpoint there
-- parks the CPU on a JP (HL) in the ROM with HL pointing at itself, where the
-- script finds it and saves the screen. (A breakpoint that stopped the CPU
-- would stop this script too: MAME runs no Lua while its debugger holds.)
--
--   The Illustrator: its routine for a location's picture (0xFAF5 in most
--   versions) ends PUSH IX; CALL setup; CALL draw; CALL ..., where setup sets
--   the location's colours and clears the screen (CLS) and draw draws; both
--   take the location in E. The script finds that sequence, as versions
--   put those routines at different addresses (setup is 0xFB2C in The
--   Woodland Realm, 0xFB1E in The Colour of Magic, 0xFB26 in St Brides).
--   A location has a picture if bit 7 of its flag byte is set and its
--   record is not just END, as UnQuill's picture_render decides.
--
--   De Vises Sten: 0xF7A9 with the location in 0x5B23, parked at 0xF834,
--   where it would wait for a key with the picture drawn.
--
--   Die Strumpfovi: the routine that draws a location's picture when the
--   location has changed (0x6230), with the location in 0x5B23 and the
--   last one drawn (0x6D12) set to another, parked at 0x629B, where it goes
--   on to print the location's text. Its frame (rows 0-11, columns 0-19) is
--   the loading screen's, in colours that an interrupt routine (0x6931)
--   turns one cell round the frame at every few interrupts. The script
--   runs the picture routine in interrupt mode 1, so that nothing turns
--   them, and then calls the game's routine until the top left cell is
--   white and the next one red, as UnQuill shows it. Only those 20 columns
--   are kept: to their right the game lists what the player carries.
--
-- Only the band a picture can draw into is kept (176 pixel rows for the
-- Illustrator, 96 for De Vises Sten and Die Strumpfovi): the rest of the
-- bitmap and attributes is zeroed, as unquill_cli does with
-- UNQUILL_CLI_PICTURES, so that the files compare whole.

local out = os.getenv("UQ_PIC_OUT")
local wait = tonumber(os.getenv("UQ_PIC_WAIT") or "4")
local machine = manager.machine
local tape = os.getenv("UQ_PIC_TAPE") and machine.cassettes[":cassette"]
local cpu = machine.devices[":maincpu"]
local mem = cpu.spaces["program"]
local dbg = machine.debugger
local PARK = 0x03F1	-- a JP (HL) in the 48K ROM (BEEPER)

local function rd(a) return mem:read_u8(a) end
local function rdw(a) return rd(a) | rd(a + 1) << 8 end

local function log(s) io.stderr:write("pictures.lua: " .. s .. "\n") end

-- Which engine the game has, and which locations have pictures.
local engine, pics, stop_at, band = nil, {}, nil, nil
local cols = 32
local ill_setup, ill_draw
local strumpf_draw, strumpf_last, strumpf_loc, strumpf_turn

-- PUSH IX; CALL setup; CALL draw; CALL x; POP IX, in the Illustrator.
local function find_illustrator_calls()
  for a = 0xFAC2, 0xFC00 do
    if rd(a) == 0xDD and rd(a + 1) == 0xE5 and rd(a + 2) == 0xCD
       and rd(a + 5) == 0xCD and rd(a + 8) == 0xCD
       and rd(a + 11) == 0xDD and rd(a + 12) == 0xE1 then
      return rdw(a + 3), rdw(a + 6)
    end
  end
end

-- Die Strumpfovi's picture routine: LD A,(last); LD BC,(location); CP C;
-- JR Z,..; ...; LD HL,(table); ADD HL,BC; ADD HL,BC; LD E,(HL); INC HL;
-- LD D,(HL); LD A,E; OR D; JR Z,..; EX DE,HL; LD BC,0xA708, as UnQuill's
-- strumpf_table finds it. Returns the routine, the table, and where the
-- picture is done: the LD HL,(texts) after its last JR.
local function find_strumpf()
  local pat = { 0x09, 0x09, 0x5E, 0x23, 0x56, 0x7B, 0xB2, 0x28, -1,
                0xEB, 0x01, 0x08, 0xA7, 0x16, 0x00 }
  for a = 0x5C00, 0x7FFF do
    local ok = rd(a) == 0x2A
    for i, b in ipairs(pat) do
      if ok and b >= 0 and rd(a + 2 + i) ~= b then ok = false end
    end
    if ok and rd(a - 0x13) == 0x3A and rd(a - 0x10) == 0xED then
      for e = a, a + 0x80 do
        if rd(e) == 0x18 and rd(e + 1) == 0xE6 and rd(e + 2) == 0x2A then
          return a - 0x13, rdw(a + 1), e + 2
        end
      end
    end
  end
end

-- The routine the interrupt calls to turn the frame's colours: PUSH AF;
-- PUSH BC; PUSH DE; PUSH HL; LD HL,0x5801; LD DE,0x5800; LD BC,0x0013.
local function find_strumpf_turn()
  local pat = { 0xF5, 0xC5, 0xD5, 0xE5, 0x21, 0x01, 0x58, 0x11, 0x00, 0x58,
                0x01, 0x13, 0x00 }
  for a = 0x5C00, 0x7FFF do
    local ok = true
    for i, b in ipairs(pat) do
      if ok and rd(a + i - 1) ~= b then ok = false end
    end
    if ok then return a end
  end
end

local function find_pictures()
  local sig = { 0xfe, 0x05, 0x20, 0x05, 0xfd, 0xcb, 0x05, 0xc6, 0xc9,
                0xfe, 0x06, 0x20, 0x05, 0xfd, 0xcb, 0x05, 0x86, 0xc9 }
  local vises = rd(0xF7A9) == 0xF3 and rd(0xF7AA) == 0xD9
  for i, b in ipairs(sig) do
    if rd(0xF86F + i - 1) ~= b then vises = false end
  end
  if vises then
    engine, stop_at, band = "vises", 0xF834, 96
    local hl, n = rdw(0xFFD5), 0
    while hl >= 0x5B00 and hl < 0xF7A9 and rdw(hl) > 2 and n < 256 do
      table.insert(pics, n)
      hl = hl + rdw(hl)
      n = n + 1
    end
    return
  end
  local draw, table_, done = find_strumpf()
  strumpf_turn = draw and find_strumpf_turn()
  if strumpf_turn then
    engine, stop_at, band, cols = "strumpf", done, 96, 20
    strumpf_draw, strumpf_last, strumpf_loc = draw, rdw(draw + 1), rdw(draw + 5)
    log(string.format("draw %04X, table %04X, turn %04X", draw, rdw(table_),
                      strumpf_turn))
    -- The table has a word for each location, 0 for none; the words after
    -- it, which the game never reads, are not pictures.
    local t = rdw(table_)
    for loc = 0, 255 do
      local p = rdw(t + 2 * loc)
      if p ~= 0 and p < 0x5C00 then break end
      if p ~= 0 then table.insert(pics, loc) end
    end
    return
  end
  local ptrs, flags, count = rdw(0xFAB8), rdw(0xFABA), rd(0xFABE)
  if count == 0 or ptrs < 0x5C00 or flags < 0x5C00 then return end
  ill_setup, ill_draw = find_illustrator_calls()
  if not ill_setup then return end
  engine, stop_at, band = "illustrator", 0x0000, 176
  log(string.format("setup %04X, draw %04X", ill_setup, ill_draw))
  for loc = 0, count - 1 do
    local rec = rdw(ptrs + 2 * loc)
    if rd(flags + loc) & 0x80 ~= 0 and rd(rec) & 7 ~= 7 then
      table.insert(pics, loc)
    end
  end
end

-- What the game had when we took over.
local saved_mem, saved = nil, {}
local regs = { "AF", "BC", "DE", "HL", "IX", "IY", "SP", "PC",
               "AF2", "BC2", "DE2", "HL2", "IM", "IFF1", "IFF2" }

local function take_over()
  saved_mem = mem:read_range(0x4000, 0xFFFF, 8)
  for _, r in ipairs(regs) do
    if cpu.state[r] then saved[r] = cpu.state[r].value end
  end
end

local function put_back()
  for i = 1, #saved_mem do
    mem:write_u8(0x3FFF + i, saved_mem:byte(i))
  end
  for r, v in pairs(saved) do cpu.state[r].value = v end
end

local function push(v)
  local sp = (cpu.state["SP"].value - 2) & 0xFFFF
  mem:write_u8(sp, v & 0xFF)
  mem:write_u8(sp + 1, v >> 8)
  cpu.state["SP"].value = sp
end

local function start_picture(loc)
  put_back()
  cpu.state["IY"].value = 0x5C3A
  if engine == "vises" then
    mem:write_u8(0x5B23, loc)
    push(0x0000)
    cpu.state["PC"].value = 0xF7A9
  elseif engine == "strumpf" then
    mem:write_u8(strumpf_loc, loc)
    mem:write_u8(strumpf_loc + 1, 0)
    mem:write_u8(strumpf_last, (loc + 1) & 0xFF)
    cpu.state["IM"].value = 1
    push(0x0000)
    cpu.state["PC"].value = strumpf_draw
  else
    cpu.state["DE"].value = loc
    -- The game calls the picture routine with SP at ERR_SP - 2 (Quill's
    -- main loop runs on the stack ERR_SP points at), and that pushes IX and
    -- calls setup and draw: their return address is at ERR_SP - 6. The fill
    -- sizes its seed stack from SP, so the depth matters.
    cpu.state["SP"].value = rdw(0x5C3D) - 4
    push(0x0000)		-- draw returns here
    push(ill_draw)		-- setup returns into draw
    cpu.state["PC"].value = ill_setup
  end
end

-- The display-file address of screen row r, column byte c.
local function row_addr(r, c)
  return 0x4000 | (r & 0xC0) << 5 | (r & 7) << 8 | (r & 0x38) << 2 | c
end

local function save_picture(loc)
  local scr = {}
  for a = 0x4000, 0x5AFF do scr[a - 0x3FFF] = 0 end
  for r = 0, band - 1 do
    for c = 0, cols - 1 do
      local a = row_addr(r, c)
      scr[a - 0x3FFF] = rd(a)
    end
  end
  for a = 0x5800, 0x5800 + band * 4 - 1 do
    if (a - 0x5800) % 32 < cols then scr[a - 0x3FFF] = rd(a) end
  end
  local f = assert(io.open(string.format("%s/%03d.scr", out, loc), "wb"))
  for i = 1, #scr do f:write(string.char(scr[i])) end
  f:close()
end

-- The steps, run from a periodic callback.
local state, index, started, deadline = "boot", 0, nil, nil
local last_key, out_since

local function parked()
  return cpu.state["PC"].value == PARK and cpu.state["HL"].value == PARK
end

local function step()
  local now = machine.time:as_double()
  if dbg.execution_state == "stop" then dbg.execution_state = "run" end
  if state == "tape" or (state == "boot" and tape) then
    -- The ROM's K mode takes J as LOAD. The tape plays while the ROM's
    -- loader (LD-BYTES, 0x0556..0x0604) runs and stops while the loader
    -- program shows its pages, as a player would stop it ("PLEASE STOP THE
    -- TAPE" in The Philosopher's Stone); there N is pressed once a second,
    -- as no to its questions ("instructions or story? [Y/N]"). Once the
    -- loader has been left with the Illustrator's tables or Die
    -- Strumpfovi's picture routine in, the game has loaded.
    started = started or now
    local pc = cpu.state["PC"].value
    if state == "boot" then
      if now - started >= 2 then
        machine.natkeyboard:post('j""\n')
        tape:play()
        state, out_since = "tape", nil
        log(string.format("tape: %.0f s", tape.length))
      end
    elseif pc >= 0x0556 and pc <= 0x0604 then
      out_since = nil
      if not tape.is_playing and tape.position < tape.length then tape:play() end
    else
      out_since = out_since or now
      if now - out_since > 0.2 and tape.is_playing then tape:stop() end
      if now - out_since > 1 then
        if (rd(0xFABE) ~= 0 and rdw(0xFAB8) >= 0x5C00
            and find_illustrator_calls())
           or (find_strumpf() and find_strumpf_turn()) then
          state, started, tape = "boot", nil, nil
        elseif tape.position >= tape.length - 0.5 then
          state, started, tape = "boot", nil, nil
        else
          local second = math.floor(now - out_since)
          if second ~= last_key then
            last_key = second
            machine.natkeyboard:post("n")
          end
        end
      end
    end
    return
  end
  if state == "boot" then
    started = started or now
    if now - started < wait then
      local second = math.floor(now - started)
      local pc = cpu.state["PC"].value
      if second ~= last_key and second >= 1 and pc >= 0x1F3A and pc <= 0x1F53 then
        last_key = second
        machine.natkeyboard:post("\n")
      end
      return
    end
    find_pictures()
    if not engine then
      log(string.format("no picture engine found (FAB8 %04X FABA %04X FABE %d)",
                        rdw(0xFAB8), rdw(0xFABA), rd(0xFABE)))
      machine:exit()
      return
    end
    log(engine .. ": " .. #pics .. " pictures")
    take_over()
    cpu.debug:bpset(stop_at, "1",
                    string.format("pc = %X ; hl = %X ; go", PARK, PARK))
    if engine == "strumpf" then
      -- The frame's colours are turned by a call that returns to 0.
      cpu.debug:bpset(0x0000, "1",
                      string.format("pc = %X ; hl = %X ; go", PARK, PARK))
    end
    state = "next"
  elseif state == "drawing" then
    if parked() and engine == "strumpf"
       and not (rd(0x5800) == 7 and rd(0x5801) == 2) then
      push(0x0000)
      cpu.state["PC"].value = strumpf_turn
    elseif parked() then
      save_picture(pics[index])
      state = "next"
    elseif now > deadline then
      log(string.format("picture %d: never finished", pics[index]))
      state = "next"
    end
  end
  if state == "next" then
    index = index + 1
    if index > #pics then
      state = "done"
      log("done")
      machine:exit()
      return
    end
    start_picture(pics[index])
    deadline = now + 60
    state = "drawing"
  end
end

emu.register_periodic(step)
