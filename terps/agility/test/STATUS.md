# Walkthrough status

Where each corpus game stands.  `harness/games.sh` carries the same status
as the last field of each row.  WON rows end in the game's own win; PARTIAL rows
stop at the furthest point reached and use an end-state marker (the final
status line) instead of a win marker, so they still guard everything up to
there; NOWIN games have no reachable win.

## Not won yet

| game | status | score | why |
| --- | --- | --- | --- |
| The Search for Princess Alandria | NOWIN | 70/200 | Shareware build: CMD 106 ends the game on the 30th command (TurnsEquals 30); the win (love alandria at the forest) needs far more. The 29 commands take the crucifix from the oak tree's nest (10), kill the snake (10), touch circle and square (20) and bring the shovel from the north beach for the three snake pit digs (30). The pastor (10) would need one more command than is left, plus his random arrival |
| Grassy Knoll | PARTIAL | 700/715 | No WinGame; best ending (theater + jail with Dana) plus the hankerchief and the woman's name. The hospital branch loses the theater's 500 and the cooler swaps with Dana, so 715 (the sum of all point sources) is not reachable in one game. |
| The World's Hardest Adventure | NOWIN | 90/450 | Annoyware joke game with no WinGame. The data holds 100 points, and THROW and FEED SANDWICH (10 each) share the one sandwich, so 90 is the ceiling. The dig and the tiger pit are both one-way; the route joins them through three non-final deaths (10 lives, resurrection with the inventory) |
| Whatever We Decide to Call This Game | PARTIAL | 37/50 | No solution file; derived from dump. Win needs 50 points, but the Shrine (pot plant -> dried leaves -> toilet guard -> brass key -> car-park door/Volvo/sticker, 13 pts) is unreachable: all 8 "chop bushes" ChangePassageway commands have destination room 0 in the game data, so the passage is closed instead of opened. Game data: the original RUN.EXE also says "You can't go west from here!" after the chop (checked 2026-12-08) |
| Whatever We Decide to Call This Game (fixed) | WON | 50/50 | The shipped files with the eight CHOP BUSHES commands patched to open the Shrine (room 25), done by the harness on a copy; 202 moves. |
| The Rift | NOWIN | 22/39 | Shareware trial: CMD 24 EndGame on entering room 21 (Hallway), which is the only way to the shuttle (WinGame CMD 49 unreachable). 22 is everything before it: the flashlight switched off again (the lit one is a 0-point noun) and the Rift Creature killed with the waste bottle (+10, the bottle -1), timed with waits since it appears and kills at random |
| Dragons in Chocolate Land | PARTIAL | 275/319 | Every PlusScore event collected. No WinGame: the Council Room is unreachable and the only EndGame is refusing the Council; the other 50 are Eclipse presence points. |
| Bajoran Mercenary Adventure | PARTIAL | 270/350 | Colossal Cave retitled by replacing "Treasure" with "'orbs'" in the source (the release's BAJORAN.CMD), which broke IsCarryingTreasure and SendTreasuresToRoom: the pirate never steals and the chest never appears. The treasure room is 3000, which does not exist, so treasures score only while in view; the release's own RUN.EXE (AGT 1.5) also gives 270 in the building and 60 outside (checked 2026-12-09 from a `#classicsave`). The closing needs more than 271. |

## Internet Archive and other releases (2026-12-09)

Releases added from outside `games/agt/` (see GAMES.md).  Those whose data
matches a corpus game play that game's command script (the sixth `play`
argument): the three 1988 AGT disk samples (Alice, Crusade, Cave), Cave and
Humongous Cave from archive.org, Hurry! Hurry! Hurry!! 1993, Cliff Diver 1
(1991 shareware), The Pyramid of Muna 1.37, and the Master's Edition kit's
own builds of Hurry! Hurry! Hurry!! and Squynchia (`hurry_me`, `squyn_me`).
The rest have their own
scripts:

| Game | Result | Notes |
|---|---|---|
| Adventureland (Master's Edition) | WON 100/108 | Compiled with MCOMPILE. The hot and cold firestone are two 8-point nouns and only one exists. |
| Pirate Adventure (Master's Edition) | WON 100/100 | Compiled with MCOMPILE. The parrot's cut lines (`check the chest!"`) are MCOMPILE's: a quote in a `PrintMessage [label]` starts inline text. MRUN 1.56 prints the same. |
| Brainscape! (Master's Edition) | WON 1150/1150 | Compiled with MCOMPILE. The ghost throw (+100) cannot score: it needs the vial and the stain together, and READ LABEL turns one into the other; the hormone's +100 still makes 1150. Treasures carried in short hops (the ghost steals 10%/turn). |
| PORK I (Master's Edition) | WON 160/160 | Compiled with MCOMPILE; an earlier revision than `pork` (no UNPLUG verb, `pull plug`). Sumo and tax-collector fights won bare-handed, one wait steers the sumo. |
| Adventure in Humongous Cave (1990 shareware) | WON 990/1000 | Classic runtime: no PRINT FORM (10). CMD 678 `feed bear` destroys the red apple even when stored, so `throw food`. |
| Windows Humongous Cave | WON 990/1000 | Same game renumbered with joke rooms; no PRINT FORM. |
| A Dudley Dilemma 2.0 | WON 200/200 | The 1.2 route with 2.0's changed puzzles. |
| Bajoran Mercenary Adventure | PARTIAL 270/350 | See "Not won yet". |
| In the Year 2093 (1988 AGT disk SAMPLE) | WON 15/15 | The wolf's death drops the crowbar, the light in room 4. |
| Kithe #14 | WON 0/0 | No score; the win is room 99, reached through the issue's menu room. |
| Mad Cow Man and Deep Fried Beef Fat Boy | WON 0/0 | No score. The compiler dropped the win rooms' descriptions, so only the win line prints. |
| E-mailbox | WON 0/0 | The "read real mail" ending, the only good one of seven. |
| Mission's End | WON 137/137 | |
| Cruising the Strip | WON 50/50 | |
| Void: Corporation | WON 7701/8001 | The large fan (300) has to stay in the Electronics Room, and the win room has no way back. |
| The Detective (Kit W. Carson) | WON 796/816 | Compiled from source. The two muggers count only while alive and in view. |
| The Curse of Manorland | WON 218/35 | The game's VIEW SOLUTION route; the header maximum is wrong (the death text says 200). |
| The Stolen -- Landmark?! -- of Delos 1.2 | WON 0/0 | The 6-star ending (blue bowl with Duella present). |
| The Artisan's Tomb (Atari ST) | WON 100/100 | Loaded since 2026-12-09 (`st_agt` in agtread.c): ST AGT 1.3 stores integers big-endian, booleans as 16-bit words and pads strings to even lengths; its .TTL is a compiler scratch file and is ignored. |
| The Tomb of the Ancient Pharaohs 3.1 | WON 672/785 | Its text is encrypted but was read as plain until 2026-12-09, when `open_descr` began counting common words under both readings. 537 is the fixed ceiling; each random gallinipper swatted adds 15, nine in this run. |
| Atari ST releases from AtariMania (`st-*` rows) | as the DOS release | Crusade, Colossal Cave, A Fable, Odieus's Quest, Tark Simmons, Sir Ramic Hobbs, Love's Fiery Rapture, Susan, An Underground Adventure and A Dudley Dilemma play the DOS scripts. |
| Around the World in Eighty Days (Atari ST) | WON 48/55 | v1.1, earlier than DOS and with no commands; the 7 points missed are in rooms that end the game. |
| The Elf's Christmas Adventure (Atari ST) | WON 250/250 | Earlier than DOS 2.0: OPEN DOOR at the ice door, and the mirror brings you back. |
| Christian Text Adventure (Atari ST) | WON 40/40 | |
| Deena of Kolini (Atari ST) | WON 241/241 | Freedom asks for Q; the script quits there. |
| Dragonslayer (Atari ST) | WON 247/258 | Torch (1) left behind for weight. The magical sword (10) is in a stone that is neither open nor closable; the original ST RUN.TTP (run in Hatari) also answers "There is no sword here." and doesn't list it under EXAMINE STONE; the scroll says the prize is for those who cheat. |
| Droolig and the King's Gold (Atari ST) | WON 0/0 | No score. Its room synonym fields hold compiler leftovers (`HANGE_LOCATION`, `BOA\x10CHAN`), read as stored. |
| Amiga releases (`am-*` rows) | as the DOS release | Loaded since 2026-12-10 (`am_agt` in agtread.c). Crusade (compiled here) plays the DOS script, and its transcript is identical to DOS. Humongous Cave (1992 Amiga) plays the 1990 shareware script to WON 990/1000. Its compiler dropped the leading quote of `"Y2"` and `"Carpal Tunnel"`. |
| Oklib's Revenge (Amiga PD) | WON 50/100 | The Public Domain version ends the game after the brambles; the script is the full game's up to there. |

The original runtimes do not take bare `OUT`, `IN` or `GO OUT` (RUN.EXE 1.5
has EXIT, LEAVE, ENTER and GO IN).  AGiliTy's built-in synonyms are kept as a
convenience: a game's own synonyms win over them (Little Shop of Horrors
Mansion's OUT is EXTINGUISH, Easter's a douse verb).

## Compiled from source (2026-12-08)

The 19 games built by `compile_games.sh`.  Walkthroughs are our own, derived
from the sources; all are in `harness/games.sh`.

| Game | Result | Notes |
|---|---|---|
| The Murder of Jane Kranz | WON 100/100 | The shipped solution's answer `BUTLER` is wrong: the stored answer is `the butler`. |
| Paranoia | WON 100/100 | No clone lost.  Tubecar and Goods Hall are random; the script relies on the fixed seed. |
| Love's Fiery Rapture | WON 10000/10000 | The one winning room of 17 endings. |
| Betty Carlson's Big Date | WON 160/170 | The loose diamond's 10 are lost when it is set in the necklace, which the win needs. |
| Andkara | WON 300/300 | Swamp capture is random (fixed seed).  Uses `TELL x TO SIT/ATTACK/OPEN/ENTER`, see below. |
| Mold | WON 235/235 | One death and resurrection: the Baxter scene (50 points) has no way out alive.  `open section_b door` matches the section_A metacommand, as in the original (headers ignore adjectives). |
| The Pyramid of Muna | WON 360/365 | The source totals 360.  The emerald is fetched again before the last move for its 15 (345 without). |
| The Pyramid | WON 146 (declared 105) | The jewels must be taken out of the chest.  Repeatable awards taken once.  Built from a corrected listing, see below. |
| The House of O's | WON 270/270 | |
| What Personal Computer | WON 300/300 | 144 moves of 240. |
| Fast Lane | WON 200/200 | 188 from the 44 PlusScore actions plus the jacket, shoes and wallet still held.  Built with the two `COMMAND GO ON` headers kept, see below.  Three ANY rules swallow a command (attic, judge), so the script has a `look`, a `talk to judge` and five waits as filler. |
| An Underground Adventure | NOWIN 11/11 | No winning room; the shack is the only ending. |
| An Underground Adventure (AGT 1.0) | NOWIN 11/11 | The 1988 release as compiled with AGT 1.0. Its own `RUN.EXE` ends at 10 points and 42 locations where AGiliTy gives 11 and 43 (the last room seems not to be counted there); it prints no death line in the `GAME_END` room, which AGiliTy did until `agtread.c` stopped taking 1.0 end rooms for deadly ones. |
| What - No Low Alcohol Mineral Water | NOWIN 4398/10000 | Unwinnable as written: `SITON CHAIR` needs the gray stone that `THROW SPELL AT STONES` (the only way in) destroys.  All PlusScore actions sum to 4882. |
| Two Ways | WON 77/77 | Five rewarded deaths.  Bare `unlock case`/`unlock book` (as in the author's solution) ask for a tool, as the classic Unlock does (`EXECSUBS.PA4` wants WITH); the script names the key. |
| Colossal Cave (350) | WON 350/350 | |
| The Lady in Green | WON 250/250 | |
| Magic Mansion | WON 33/33 | Built from a corrected listing, see below. |
| The Spelunker's Tremendous Cave Adventure | WON 250/250 | Both parts in one run.  The log is carried through the dark to bridge the fissure; `drop log` is typed twice there, as the original also needs (see below). |
| Zim Greenleaf's Laboratory | WON 1821/1871 | The 50 creature points cannot be had. |

Source corrections made by `compile_games.sh` before compiling:

- *Two Ways*: header line `RESURRECTION ROOM 3` to `RESURRECTION_ROOM 3`.
- *Magic Mansion*, *The Pyramid*: their `.CMD` files are decompiler
  listings.  The decompiler printed VariableEquals as `VariableGT` (its
  comment on the line still reads "is equal to"; a real VariableGT reads
  "is greater than"), 7 lines in Mansion and 5 in Pyramid, and in Mansion
  ran four ChangePassageway room numbers into the comment's semicolon
  (`2   23;`), which compiles as room 0.  Uncorrected, Mansion cannot be
  won and Pyramid prints its desert messages on every turn.

- *Fast Lane*: its two `COMMAND GO ON` headers (GO a dummy verb, ON a
  preposition with no noun) are dropped by the 1.35, 1.5 and 1.7 compilers,
  whose parsers want a noun after ON, which leaves question 15 and
  everything downstairs out of reach.  The game's documentation says AGT
  1.18, and no 1.18 compiler is on the IF Archive, so we assume that
  compiler kept them: the script compiles them as `GO DOOR` and patches the
  two headers in the `.DA5` back to noun ON.  The 1.18 runtime cannot read
  1.35-compiled data well enough to check this in DOSBox.

Interpreter fixes these games led to:

- *Two Ways*: the author's solution types `LOOK BEHIND TREE` at the Bend in
  Trail (LOOK is a room synonym of PUSH there).  AGiliTy refused it ("Look
  doesn't take behind as a preposition"): PUSH lists WITH as its preposition,
  so checkgram() rejected any other.  The classic runtimes' Push ignores the
  preposition and its object altogether (AGT 1.7 `SPECIALS.PA4`), and AGT
  1.35 `RUN.EXE` in DOSBox takes the command and opens the path (score 12,
  as AGiliTy now shows).  Fixed in `runverb.c` for classic games.
- *The Spelunker's Tremendous Cave Adventure*: things lying in a dark room
  could not be picked up ("You don't see any log here").  The classic
  Is_Visible (AGT 1.7 `SPCTOOLS.PA4`) never asks about light, only whether
  the thing is in the room, carried or worn; hiding things in the dark came
  with the Master's Edition.  Checked in DOSBox with the AGTBIG `RUNB.EXE`,
  restoring a save written by AGiliTy (`#classicsave`) in the dark Chamber
  with pillar: `GET LOG` answers "You are now carrying the hefty log."
  `visible()` in `object.c` now ignores light for classic games.  ScoreValue
  uses the same test, so treasures in a dark room now count in the status
  line; five older transcripts (first, firstadv, tempest, tark, witch)
  changed in their status lines only, final scores as before.
  The same DOSBox session settled a second doubt: after the game's
  `DROP LOG` metacommand swaps the log for the log bridge, the original
  also goes on to "What log?  There is no log here.", as AGiliTy does.
- *Magic Mansion* (and any classic game): the number of resurrections.
  The classic runtimes resurrect the player MAX_LIVES times (AGT 1.7
  `EXECSUBS.PA4`: Current_Life starts at 1 and Resurrect asks while it is
  no more than Max_Lives; only MAX_LIVES 0 turns it off), so Mansion's
  `MAX_LIVES 1` gives one second chance.  AGiliTy gave one fewer, and none
  here.  Checked in DOSBox: AGT 1.35 `RUN.EXE`, restoring an AGiliTy save
  and eating the food, asks "Would you like me to try to get you
  resurrected?".  Fixed in `agil.c` for classic games other than 1.8x
  (which stay without resurrection); the Master's Edition is unchanged.
  The wording is still AGiliTy's own ("Hmmm.... so you've gotten yourself
  killed", "dark green smoke" for the original's "Oh dear, you seem to
  have gotten yourself killed", "thick orange smoke"), as are its score
  and death lines: AGiliTy uses the Master's Edition's standard messages
  for classic games throughout.
- *Magic Mansion*, *The Pyramids of Mars* (and any classic game): lists of
  objects.  The classic `List_Contents` (AGT 1.7 `DESCRIBE.PA4`) differs
  from what AGiliTy printed in three ways, all now in `object.c` for
  classic games other than 1.8x:
  - an entry listed inside another ends in " (in the <noun>)" with the
    holder's bare name, and shows no position of its own;
  - what an INVISIBLE noun holds is not listed with the room, and
    nothing is ever marked "(Inside <noun>)" as AGiliTy marked it;
  - the ShowContents action prints short descriptions even for a
    container the player carries (AGiliTy printed bare names);
  - EXAMINE lists a noun's contents as such nested entries, with no
    "Which contains:" line.

  Checked in DOSBox with AGT 1.35 `RUN.EXE` from AGiliTy saves: Mansion's
  kitchen shows "There is a cold chicken drumstick here. (in the
  refrigerator)"; in Mars the corridor does not show the remains in the
  hidden chest, and `EXAMINE CHEST` prints "The charred remains of Ibrahim
  Namin are here. (in the chest)" straight after the description.  The
  original also indents two spaces a level; AGiliTy keeps three, because
  the Glk front end tells lists from paragraphs by indentation.  That
  front end ran list entries together once one reached half the screen
  width; the interpreter now flags them (`list_line`) and `os_glk.c` keeps
  each on its own line, in every AGT version.  A noun described by its
  short description alone no longer has its contents glued to that line.
- *Quest for the Black Pearl (and any classic game)*: a noun that is not
  here.  `YKKVIZ KNIFE` with no knife about said "Sorry, you can't do
  that....", and the built-in verbs said "You don't see any knife here."
  `RUN.EXE` 1.35 says "What knife?  There is no knife here." for every
  verb, its own or the game's (EXAMINE, GET, DROP, OPEN, PUT x IN y, ASK,
  YKKVIZ), names the noun and not the synonym typed ("What doctor?" for
  SMYTHE), and lets DOOR through.  This is `Check_If_Here` in AGT 1.7
  (`animate.pa4`, called from `run.pas`), run once the game's commands
  have not ended the turn; runverb.c now does the same for the classic
  versions other than 1.8x.  It also covers directions: `EXIT TUB` in
  Dudley 1.2 gets "What bathtub?  There is no bathtub here." in 1.35
  (the tub is a noun in the bathroom, the player is in the room Bathtub),
  so that script and Star Portal's `ENTER CRAFT` now use the bare verb.
  `ATTACK SMYTHE` with no doctor about hangs `RUN.EXE` 1.35 for good:
  the game's command 130 redirects ATTACK DOCTOR to ATTACK DOCTOR (very
  likely a KILL or HIT header, which the compiler folds into ATTACK), and
  the commands before it all want the doctor present.  AGiliTy gave up
  after 50000 redirects and ended the turn without a word; it now hands
  the turn to the built-in verb, which says "What doctor?  There is no
  doctor here."  A deliberate difference: the original never answers.
- *Magic Mansion*: the thin girl seen in the original's kitchen but not in
  AGiliTy's is chance, not a difference.  The four maids are put in the
  room by `COMMAND ANY` rules with `Chance 2` (15 in the Pink Servants'
  Room) and leave on `Chance 20`; a restored AGiliTy save shows the same
  kitchen in `RUN.EXE` 1.35, without her.  Her rule uses `OR`; AGiliTy's
  reading of it (metacommand.c) is the same as AGT 1.7's (`COMMAND.PA4`):
  a failed test ends the command unless `OR` comes right after it.
- *Andkara*: `TELL KARALYN TO SIT` gave "I don't understand 'sit' as a
  verb", and `TELL CHRISTOPHER TO ATTACK` became the actor command
  `CHRISTOPHER, ATTACK`, which the game's `TELL ANY TO ATTACK` never saw.
  The classic parser has no actors and wants a noun after the preposition
  (AGT 1.7 `PARSE.PA4`); Andkara defines nouns SIT, ATTACK, OPEN, ENTER for
  this.  `parser.c` now leaves TELL x TO y alone when y is not a verb, and
  in classic games when y is a noun.  Checked in DOSBox: AGT 1.35
  `RUN.EXE`, restoring saves written by AGiliTy just before each command,
  gives the same replies to `TELL KARALYN TO SIT`, `TELL CHRISTOPHER TO
  ATTACK`, `TELL KARALYN TO OPEN` and `TELL YALDA TO ENTER`, with the same
  scores.

Looked at and found faithful: `ASK KARALYN TO SIT` answers from the earlier
`ASK ANY ABOUT ANY` (classic headers match verb, noun and object, not the
preposition); FirstVisitToRoom stays true until the player changes room
(`DESCRIBE.PA4` sets the flag only on a move).

## Cosmoserve and Shades of Gray runtimes (2026-12-08)

These four games load as their own version (`AGTCOS`, "enhanced 1.3x"),
not 1.8x.  Their DOS runtimes were tried in DOSBox-X (Shades 1992
`RUN.EXE`, Cosmoserve 1991 `RUNC.EXE`; the 1997 runtimes carry the same
strings but were not run) against the gates that set classic behaviour:

- lists of objects: classic format, " (in the wallet)", no "Which
  contains:".  AGiliTy had excluded these games; now included.
- a noun that is not here: "Not sure what you're referring to..." in
  both, for the 1.35 "What X?  There is no X here."  Now printed.
- a verb with a noun and no action: Shades says "Better try something
  else...", Cosmoserve "Sorry, you can't do that....".  Now so.
- turn conditions: Shades' TurnsGT 30 command (its Chance patched to 100
  in a copy) fires on the 31st command, as in AGiliTy.  No change.
- LoadWeight and lives: none of the four games uses either.

Not changed: the inventory heading ("You are carrying the following:"
there), and `X`, which the 1991 Cosmoserve runtime does not know.
The real 1.8x gates (1.82/1.83) are untested: no such runtime at hand.

## Wins below the listed maximum (2026-12-08)

A pass over every won game whose script ended short of the header's maximum. The routes below are the best found without repeatable scoring loops or cheat verbs; the notes above each `harness/games.sh` row say what is left out and why.

| game | before | now | what stops it |
|---|---|---|---|
| Colossal Cave - The First Adventure | 315/350 | 360/350 | Nothing: all 15 treasures. The troll gets the golden eggs, FEE FIE FOE FOO brings them back, and two treasures wait at End of road so the score stays at 271 or less (the cave closes above that, and PLUGH stops working) until everything is home. |
| Storms I | 88/120 | 133/120 | Over the header: every scoring item is still held at the best ending, the Moebius device from the woodpile included. The Fortune Teller's crystal ball (+5) needs a mirror the game file doesn't contain. |
| The Jeweled Arena | 240/300 | 300/300 | Full score. |
| The Game of Recovery | 660/780 | 780/780 | Full score. |
| House 2 House | 455/480 | 475/480 | Every PlusScore taken; the header's last 5 don't exist. |
| Ducksoup | 630/550 | 640/550 | Over the header; every PlusScore fires. |
| Shades of Gray 1997 / 1.0 | 991/1000, 990/1000 | 1001/1000, 1000/1000 | Anything above this needs the candle relight loop, which gives points without end. It is not used. |
| Adventure in Humongous Cave | 829/1000 | 1000/1000 | Full score: all 37 treasures, plus the runtime's PRINT FORM (see "PRINT ORDER FORM" in LOG.md). |
| The Lost Stone Mansion 1.1 | 9890/12000 | 10420/12000 | Gold ducats are too heavy to carry out. |
| The Lost Stone Mansion (demo) | 693/888 | 698/888 | Marble never placed, zombie never spawns, fixed scenery. |
| Space Aliens Laughed at My Cardigan | 6179/10000 | 6388/10000 | The Pod strips everything carried; 10000 is nominal. |
| Cercla | 390/410 | 400/410 | Data ceiling is 405, and the harp's 5 are traded for +10. |
| Toho Academy | 35/333 | 180/333 | Town, hills and caverns: giant insects attack outdoors after turn 120. |
| Escape from the ELI | 113/133 | 118/133 | Two creatures that can't be at the win room. |
| Space Mule | 150/200 | 200/200 | Full. The 50 missing points were the warped gadget in the alien ship: green and white chips to the spider bring up the kitchen and mining consoles, the short range scan gives the ship's vector and range, and an EVA from there reaches it. The shuttle bonus rules never run (the win room ends the game first), and a hatched starfish would be 50 over the maximum; not attempted. |
| Cliff Diver 2 | 275/1000 | 280/1000 | Leaves out the Eastside drawer the wolfhound guards (-5). Every one-off scoring command is taken; the rest of the 1000 is bus rides (+5 each, without limit; not farmed), the butler confrontation (+50, but it ends in the arrest END room) and get/drop pairs that cancel out. |
| The Multi-Dimensional Thief | 18/50 | 39/50 | 3 per gadget held at the End, and nothing else scores; 13 held is the most there can be (the amulet goes in the door, the sphere burns the three gems, the catalogue allows one order), so 50 can't be reached. `logs/mdthief.log` ends at 30 with either the present or the pre-9e7f2f4b6 random numbers. |
| Orientation to Van Pelt Library | 20/100 | 30/100 | Only three point nouns can be moved. |

Checked and left at their ceiling: Elf Quest 2290, Crusade 400, Vita 215, Hurry 440 (430 from the game's commands, 10 from the runtime for PRINT ORDER FORM; the author's solution claims 450, counting 10 for PLAY WITH REX, which nothing awards). Apprentice went from 3 to 83/83 with a route derived from the game data: the grand ending (two healings, the broken mirror, the blue flower brought out of the dream, SAY DARDHAD on the carpet), keeping the tamed camel and every treasure to the last turn. Not improved: Gothic, Ghost Town, Lottery, Property, Pearl.

## Second score pass (2026-12-09)

| game | before | now | what stops it |
|---|---|---|---|
| Lost Property | 140/150 | 150/150 | Full score. The win fires the turn after the score reaches 150 and leaves behind whatever is not carried, and a treasure scores as soon as it is in sight, so the last one has to arrive straight in the hands: the beaten-up flute is carried and played after the halo, when Pan hands over the gold one. |
| Quest for the Black Pearl | 385/400 | 395/400 | A third planned death (the cliff jump onto the Ocean Rocks, +10). The Volcano Rim (+5) would need a fourth, which is final. |
| The Spatent Obstruction | 217/254 | 219/254 | A second OPEN MAILBOX after READ TICKET puts the first ticket (2) back. The other 35 are on items the route destroys. |
| The World's Hardest Adventure | 80/450 | 90/450 | See "Not won yet". |
| The Tomb of the Ancient Pharaohs 3.1 | 616/785 | 672/785 | Fixed part 526 to 537 (Annex, alabaster cup, game pieces), which is the ceiling for what can be held at the win. The rest is 15 for each gallinipper swatted: they come at random, 5% a turn and without limit, and seven filler turns move the seeded draws from six of them to nine. |

Checked and left: New England Gothic 255 (`open chest` always meets CMD 96, which also gives its +30 every time; taken once), Lottery 109 (sign and train button are fixed, and four 1-point things stay behind for weight), Still Laughing at My Cardigan 59 (every skipped award excludes one taken), Mineral Water 4398 (the missing 484 are SITON CHAIR).

Ghost Town stays at 284/296. A 296 route exists in AGiliTy (gun, postcard, dust and shotgun put in the money bags, which are picked up last: a container is weighed without its contents), but it leans on a difference from the original: AGT 1.7's Put refuses a thing as large as the container (`EXECSUBS.PA4`: `IF N[num]^.size >= N[dest]^.size`), where `check_fit` in `object.c` refuses only a larger one. The gun, postcard and shotgun are size 10, the bags too. Checked in DOSBox with Klaustrophobia's own RUNB.EXE (BIG 1.35), from a `#classicsave` made just before the two commands: "The checkbook won't fit in the bucket!", "The bag won't fit in the bucket!", while the key goes in. `check_fit` now refuses an equal size for the classic runtimes, and the two refused commands are gone from Klaustrophobia's script (still 1500/1500). The 284 route stands.

The Lost Stone Mansion 1.1 went from 10420 to 10520/12000: the gold ducats (weight 50) come out in the rucksack, opened and worn first, since worn things and what they hold are not weighed (AGT 1.7 `SPCTOOLS.PA4`, `Load_Weight`: only `Room_Location(i) = Player`; not run in an original runtime). The four turns replace four idle ones, so the random draws are the same. What is left is used up by the win chain (cylinder 1000, gauze, bandage and bleeding Gunther 300, small torch 10), too heavy (tray 500) or fixed (210); the rest of 12000 is repeatable only. The demo holds at 698/888: marble and zombie are never placed, the leopard cannot be in the end room, candle, mirror and trapdoor do not move.

Toho Academy went from 180 to 406/333. The score is the awards plus every scoring noun and creature in sight at the end, so the listed 333 (the object points alone) is no ceiling. The route now goes through the town, hills and caverns, shooting the insects as they come, and brings every scoring object but the mecha fuel to the Operations Room, with the robot, Broohilda, the Chaos servitor and the bear in the group; it feeds the bear (+20), heals the centaur (+20) and delivers him to the beached transport (+50). It gives Broohilda a second food item, the lunchpack (+10 per edible thing given, the durian being the first): each item is unique, so it is counted as one-off. `view` and waiting in the Smashed building are still not farmed. Left out: the captive mousegirl (50, counts only in her cavern) and healing Broohilda. Very RNG-sensitive: removing even a no-op line breaks it.

The Misadventure of the Holy Grail went from 9928 to 9992/10000 by moving three waits: its score is random noise around 10000, and the gain says nothing about the game.

## Third score pass (2026-12-09)

The Rift went from 12 to 22/39 and The Search for Princess Alandria from 40 to
70/200 (see "Not won yet"); both are shareware cut-offs, so these are the most
that can be reached before the trial ends.

Checked and left: Betty Carlson's Big Date 160 (the win requires the diamond
to have gone to the BLANK room, CMD 0), Zim Greenleaf's Laboratory 1821 (every
room and noun; the other 50 are the two hostile creatures), Dragons in
Chocolate Land 275 (no exit leads back from the Glass Forest to Eclipse's
Perch).

## AIF Community archive games (2026-12-10)

Five games from the AIF Community's archive (GAMES.md). The routes keep to
consensual scenes between adults; where a game also has other scenes, the
route avoids them. The command scripts and transcripts of all but *Naked Time
Revisited* are sexually explicit, so they are ignored by git and stay on this
machine only; without them the suite reports those four as SKIP (missing
files).

| Game | Result | Notes |
|---|---|---|
| ST-NG (X-Trek) | WON 150/160 | The security holodisk (+10) is reachable only through a scene involving a teenage character, which the suite leaves out; the win (CMD 65) needs only the replicated diary. |
| ST-NG A Night with Troi | NOWIN 0/0 | No score, no WinGame or EndGame; ends in the shower. |
| XTREK Voyager - Naked Time Revisited | NOWIN 0/0 | Unfinished: no score and no WinGame; CMD 178 ends it in EndGame mid-sentence (the text is cut short in the game data too). The holodeck scenes are off the route. |
| Getting Laid in All the Wrong Places | WON 263/263 | The published walkthrough is for a later, expanded version (360+ points); this one scores 3 reads, 16 pickups and 18 partners. |
| Luola 1.2 | NOWIN | Max Score 0 and no WinGame or EndGame; the forced scenes (CMDs 0-4, 6-8, 10-12, 20, 34, 46, 48-51, 57) are off the route. |

## Open questions

Each points to the section with the details: in [LOG.md](LOG.md), or above.

- RUNF 1.5F scores an object only while it is carried or worn; the 1.7
  source and AGiliTy also count objects in the player's room
  ("Original-format saves").
- AGiliTy doesn't count meta commands (score, save, verbose...) as turns;
  RUNB 1.7 and MRUN 1.56 do. Left as it is: following them changes 8 goldens
  and House to House's timed waits ("Bug confirmation").
- The real 1.8x gates (1.82/1.83) are untested; no such runtime at hand
  ("Cosmoserve and Shades of Gray runtimes", above).
