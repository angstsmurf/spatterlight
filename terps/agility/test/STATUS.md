# Walkthrough status

Where each corpus game stands.  `harness/games.sh` carries the same status
in a comment on each row.  WON rows end in the game's own win; PARTIAL rows
stop at the furthest point reached and use an end-state marker (the final
status line) instead of a win marker, so they still guard everything up to
there; NOWIN games have no reachable win.

## Not won yet

| game | status | score | why |
| --- | --- | --- | --- |
| The Search for Princess Alandria | NOWIN | 40/200 | shareware build: CMD 12 forces EndGame at turn 30 (TurnsEquals 30); win (love alandria at forest, room 36) needs far more turns. Script plays 30 useful turns (snake, door symbols, hammer, pastor/torch, shovel) to the shareware end |
| Grassy Knoll | PARTIAL | 700/715 | No WinGame; best ending (theater + jail with Dana) plus the hankerchief and the woman's name. The hospital branch loses the theater's 500 and the cooler swaps with Dana, so 715 (the sum of all point sources) is not reachable in one game. |
| The World's Hardest Adventure | NOWIN | 80/450 | Annoyware joke game with no WinGame; every route dead-ends (tiger pit or dig/fog area, trapdoor in Small Low Room has no key). Best 80 = rug, key, painting, cane, rain-on-cups, dig, Hell bell; ends with quit. Random 1%/turn deaths after turn 30 dodged with 3 opening looks |
| Whatever We Decide to Call This Game | PARTIAL | 37/50 | No solution file; derived from dump. Win needs 50 points, but the Shrine (pot plant -> dried leaves -> toilet guard -> brass key -> car-park door/Volvo/sticker, 13 pts) is unreachable: all 8 "chop bushes" ChangePassageway commands have destination room 0 in the game data, so the passage is closed instead of opened. Game data: the original RUN.EXE also says "You can't go west from here!" after the chop (checked 2026-12-08) |
| Whatever We Decide to Call This Game (fixed) | WON | 50/50 | The shipped files with the eight CHOP BUSHES commands patched to open the Shrine (room 25), done by the harness on a copy; 202 moves. |
| The Rift | NOWIN | 12/39 | Shareware trial: CMD 24 EndGame on entering room 21 (Hallway), which is the only way to the shuttle (WinGame CMD 49 unreachable) |
| Dragons in Chocolate Land | PARTIAL | 275/319 | Every PlusScore event collected. No WinGame: the Council Room is unreachable and the only EndGame is refusing the Council; the other 50 are Eclipse presence points. |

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

A pass over every won game whose script ended short of the header's maximum. The routes below are the best found without repeatable scoring loops or cheat verbs; the comment on each `harness/games.sh` row says what is left out and why.

| game | before | now | what stops it |
|---|---|---|---|
| Colossal Cave - The First Adventure | 315/350 | 360/350 | Nothing: all 15 treasures. The troll gets the golden eggs, FEE FIE FOE FOO brings them back, and two treasures wait at End of road so the score stays at 271 or less (the cave closes above that, and PLUGH stops working) until everything is home. |
| Storms I | 88/120 | 133/120 | Over the header: every scoring item is still held at the best ending, the Moebius device from the woodpile included. The Fortune Teller's crystal ball (+5) needs a mirror the game file doesn't contain. |
| The Jeweled Arena | 240/300 | 300/300 | Full score. |
| The Game of Recovery | 660/780 | 780/780 | Full score. |
| House 2 House | 455/480 | 475/480 | Every PlusScore taken; the header's last 5 don't exist. |
| Ducksoup | 630/550 | 640/550 | Over the header; every PlusScore fires. |
| Shades of Gray 1997 / 1.0 | 991/1000, 990/1000 | 1001/1000, 1000/1000 | Anything above this needs the candle relight loop, which gives points without end. It is not used. |
| Adventure in Humongous Cave | 829/1000 | 1000/1000 | Full score: all 37 treasures, plus the runtime's PRINT FORM (see PRINT ORDER FORM below). |
| The Lost Stone Mansion 1.1 | 9890/12000 | 10420/12000 | Gold ducats are too heavy to carry out. |
| The Lost Stone Mansion (demo) | 693/888 | 698/888 | Marble never placed, zombie never spawns, fixed scenery. |
| Space Aliens Laughed at My Cardigan | 6179/10000 | 6388/10000 | The Pod strips everything carried; 10000 is nominal. |
| Cercla | 390/410 | 400/410 | Data ceiling is 405, and the harp's 5 are traded for +10. |
| Toho Academy | 35/333 | 180/333 | Town, hills and caverns: giant insects attack outdoors after turn 120. |
| Escape from the ELI | 113/133 | 118/133 | Two creatures that can't be at the win room. |
| Space Mule | 150/200 | 200/200 | Full. The 50 missing points were the warped gadget in the alien ship: green and white chips to the spider bring up the kitchen and mining consoles, the short range scan gives the ship's vector and range, and an EVA from there reaches it. The shuttle bonus rules never run (the win room ends the game first), and a hatched starfish would be 50 over the maximum; not attempted. |
| Cliff Diver 2 | 275/1000 | 280/1000 | Leaves out the Eastside drawer the wolfhound guards (-5). Every one-off scoring command is taken; the rest of the 1000 is bus rides (+5 each, without limit; not farmed), the butler confrontation (+50, but it ends in the arrest END room) and get/drop pairs that cancel out. |
| The Multi-Dimensional Thief | 18/50 | 39/50 | 3 per gadget held at the End, and nothing else scores; 13 held is the most there can be (the amulet goes in the door, the sphere burns the three gems, the catalogue allows one order), so 50 can't be reached. `tests/mdthief.log` ends at 30 with either the present or the pre-9e7f2f4b6 random numbers. |
| Orientation to Van Pelt Library | 20/100 | 30/100 | Only three point nouns can be moved. |

Checked and left at their ceiling: Elf Quest 2290, Crusade 400, Vita 215, Hurry 440 (430 from the game's commands, 10 from the runtime for PRINT ORDER FORM; the author's solution claims 450, counting 10 for PLAY WITH REX, which nothing awards). Apprentice went from 3 to 83/83 with a route derived from the game data: the grand ending (two healings, the broken mirror, the blue flower brought out of the dream, SAY DARDHAD on the carpet), keeping the tamed camel and every treasure to the last turn. Not improved: Gothic, Ghost Town, Lottery, Property, Pearl.

## Suspected AGiliTy bugs found along the way

Notes written down while each route was derived. All were checked against the original runtimes; the verdicts and fixes are under "Bug confirmation" below. Hotel Notell, Hurry and PORK II now win, so their entries are gone.

- **Creative Cooking 1.5**: max score; "talk to ynola" (bundled walkthrough) is ambiguous in AGiliTy (creature vs invisible stall noun with syn ynola; answering "ynola" re-asks), used "talk to woman"
- **A Dudley Dilemma 3.0**: Full score. Party-animal token comes via AskQuestion so the 1.2 actor-command bug does not bite. RNG-tuned waits (round room, admin, master office, subway, tracks).
- **The Elf's Christmas Adventure**: Suspected AGiliTy deviation: 'enter mirror' at the ice door (room 27) re-fires CMD17 (?Present mirror) because in_scope() counts flag nouns whose room flag is set, so CMD18 (return to bunkhouse) is unreachable; script drowns once (room 36) and resurrects to get back. Avoid cooler-warm and snowflake-melt penalties by dropping cooler in barn and winning within 10 turns of the flake.
- **Elf Quest**: crown-room win (not the magic-word cheat ending); score is dynamic (counts things present/carried) so 2795 is not reachable; suspected bug: exec.c:1151 make_parserec(..,tmpcreat) result discarded -> creature name blank in "The  seems to be getting angrier."/"suddenly attacks" msgs
- **Highe**: One blank line for HIT ANY KEY. Bills leave on the first command in the hallway while carrying Zorba Null. Blank creature names in "The  seems to be getting angrier" (AGiliTy bug)
- **Klaustrophobia**: Parts 2 and 3 begin with RESTORE START2/START3, which the DOS INTER1.EXE/INTER2.EXE made by copying the header, flags 14-20 and 255 (INTER1 also 81, 242, 243), variables 0-6 and 20, and carried/worn noun locations from the DONE save into the author's KEEPME save. AGiliTy now plays the three parts in one run (klaus.c): the SAVE where the game says to keeps the position in a part file, QUIT loads the next part, and its first RESTORE converts the position exactly as INTER does (checked byte for byte against the DOS START2/START3). A restored START2 matches RUNB.EXE's state in DOSBox.
- **The Lost Stone Mansion 1.1**: WinGame via vault pyramid; leopard respawns randomly, shoot with "fire crossbow to leopard" (SHOOT x AT y is rewritten to built-in kill, no CMD 59 points); ducats too heavy (Wt 50) so skipped; blank creature names (exec.c make_parserec NULL bug)
- **Mop and Murder**: Max Score 0 (no scoring). After Katz answers, his arrival scene and question repeat every turn while Cnt1 is on; only a wrong answer (CMD 2) turns Cnt1 off, so the script answers "harvey" once (sets Flg8) then a wrong answer. Looks like a game-logic quirk, not an engine bug
- **Adventures in NMR II**: max score; BUG: hostile-creature messages print an empty name ("The  seems to be getting angrier.") - exec.c increment_turn() calls make_parserec(i+first_creat,tmpcreat) with tmpcreat==NULL and discards the result, so curr_creat_rec stays NULL (regressed in a1b8d6f02 "Update AGiliTy"); bundled SOLUTION.2 has the safe directions reversed (right 31, left 41, right 59 works)
- **The Adventures of Peter Patzer**: max score; (side note: exec.c:1151 make_parserec(...,tmpcreat) discards result so hostile "angrier" msg prints empty creature name: "The  seems to be getting angrier." -- not in route)
- **Quest for the Black Pearl**: Magic words (ykkviz/xanord/wresto/zivkky) never fire their CMDs in AGiliTy (all on DUMMY_VERB4 = MAGIC_WORD synonym list; only CMD 126 answers), so the gun cannot vanish and Smythe is killed by the built-in throw-knife path (-20). Two planned volcano deaths (rim, ash).
- **Pastoral Pitfalls**: Win = QUIT in End of the Day after the 8 PM council. Score exceeds max because CMD 236 re-awards 10 for every second "tell kowalski" (game design). All other tasks done incl. Joe Patterson (needs >350 turns; idle in office) and homeless person (5%/turn on sidewalk). Driving needs "go to the X" (CMD headers carry X as both noun and object; bare "go X" gives sysmsg 185 - game data, not an interpreter bug).

## Open interpreter questions (2026-12-08)

- Adventures in Sherwood: the dungeon-guard kill commands (CMD 278-280) test `IsLocated <room 285> 0`. AGiliTy rejected a room as the item (argvalid), so the guards never died. AGT 1.7 (command.pa4 ImmediateLocation) gives 0 for anything not a noun or creature, so the test holds. Fixed in gamedata.c: IsLocated accepts a room as its first argument. No other game changed.
- Adventures in Sherwood again: a hostile creature's TimeThres count never started over, so the dungeon guards' second fight began with the first fight's count and they killed you mid-fight. AGT 1.7 (animate.pa4) resets it on every turn the creature isn't a hostile timed attacker in the player's room. Fixed in exec.c increment_turn. Only Tamoret changed: one "The dog seems to be getting angrier." line is gone.

- Son of Stagefright: `propose girl` gets "you want to PROPOSE to WHOM?"; `propose to girl` works. Game data: RUN 1.35 prints the same line. Only cosmetic difference: AGiliTy upper-cases `$VERB$` ("PROPOSE"), 1.35 prints "propose". Not changed.
- Son of Stagefright: the repeated +100 every turn of the first stay at In Hall by Stream matches RUN 1.35.

- The Pyramids of Mars: `pull lever` opened and closed the TARDIS doors in one turn. Fixed; see "Command order" below.
- The Multi-Dimensional Thief: `order 2471` took the number, not the object with that synonym. Fixed; see "Numbers that name objects" below.
- Grassy Knoll and Colossal Cave - The First Adventure: `SwapLocations <item> 0` was skipped without a message, because argvalid rejected 0 as the second item. AGT 1.7 (command.pa4) takes ImmediateLocation(0), which is 0, so the item goes nowhere. Fixed (gamedata.c, token.c). Grassy Knoll's camera and cooler now vanish when pushed or given (CMD 105/106), so 710 drops to 700. The First Adventure's "dragon sprawled out on a Persian rug" no longer stays next to the dead dragon (CMD 184). Checked in Grassy Knoll's own MRUN 1.56: after `push camera` the inventory is the quarter and hankerchief, the score is 105 and 10 locations are visited, as in AGiliTy.
- Shape Shifter and Witchfinder: AGiliTy made GET IN / GET INTO a synonym of ENTER and GET OUT / GET OUT OF a synonym of EXIT, both when parsing and in the game's commands (cmds_syns_canon). The DOS runtimes keep GET as the verb: MRUN 1.56 runs Shape Shifter's `get car in car` for `get in car` ("You hop in the car..."), and RUNB 1.35 keeps Witchfinder's three `GET OUT ANY` pool commands as GET, so the Cosy Burrow's EXIT command runs ("You scuttle out of the burrow..."). AGT 1.7's parse.pa4 folds only GO IN/GO INTO. Fixed in gamedata.c/parser.c (classic_get_comb): the GET multi-word synonyms apply to AGX games only. No golden changed; the Shape Shifter script now says `get in car` / `get in truck`.
- Oceana: the hangar robot's yes/no question. MRUN 1.55 reads a whole line there and the line is used up. AGiliTy's Glk port reads one key (a deliberate interface choice, kept), and the script line `yes` then ran again as a command ("I don't understand 'yes' as a verb."). Script fixed to answer `y`. Side note: MRUN 1.55 knows neither IN nor OUT as verbs; AGiliTy accepts both.
- Space Mule: `push 4` also printed "What do you want to push?". Fixed; see "Classic redirects" below.

## Bug confirmation (2026-12-07, original DOS runtimes in DOSBox)

Checked against the original runtimes: AGT 1.35 RUN.EXE with a purpose-built test game (TESTA.*), the games' own RUN.EXE or MRUN.EXE, and the AGT 1.7 Pascal source. The test game needed more than 300 characters of description text. With less, agtread.c's encryption sniffer takes it for AGT12 and garbles it.

| Suspect | Original | AGiliTy | Verdict and cause |
| --- | --- | --- | --- |
| Together, noun inside an open container | YES | NO | Confirmed: token.c case 29 |
| FIRE SLINGSHOT AT BALLOON metacommand | Matched as written | Matched the swapped "FIRE BALLOON WITH SLINGSHOT" | Confirmed: parser.c SHOOT/FIRE rewrite (Hurry, Lost Stone) |
| SendAllToRoom with a worn hat | Hat stays worn | Hat moved to the room | Confirmed: token.c case 1051 (Hotel) |
| "CHARLEY, YELL" with one actor command | Matched | "The charley doesn't want to." | Confirmed: scan_for_actor off-by-one in metacommand.c (Dudley 1.2) |
| TURN ANY -> ReDirectTo PUT ROCK IN $NOUN$ | Expanded | "You don't have that." | Confirmed: metacommand.c expand_redirect `aver<AGT15` gate. Without the gate, PORK II gets past the escalator (score 25 -> 35) |
| Creature name blank in messages | - | - | Confirmed regression: exec.c passes a NULL parse_rec to make_parserec (Gargoyle has `&tmpcreat`) |
| Elf's Christmas: "enter mirror" at the ice door | Back to the Bunkhouse (CMD18) | Re-fires CMD17 and stays at the ice door | Confirmed (MRUN.EXE): object.c in_scope counts the bureau mirror (noun 300, flag 9) as present because room 27 has flag 9 set, so `?Present 300` passes. AGT 1.7 Present is Is_Visible(location only) |
| Squynchia: "climb up the tree", "climb down tree" | "You climb up the tree." / "...make it to the ground safely." | "What up?" / "What drawbridge?" | Confirmed (squyn15 RUN.EXE). AGT 1.7 parse.pa4 tries word 2 as a real noun and otherwise treats a preposition there as VERB PREP NOUN. AGiliTy's parse_noun takes "up" as a direction noun (D_INTERN) and "down" as the drawbridge's adjective, so the pre-Magx VERB PREP NOUN conversion (lnoun empty) never fires |
| Black Pearl magic words | "That word is already in use" for ZIVKKY with the knife held, inventory unchanged (the game's own RUN.EXE, from an AGiliTy save in the temple) | The same | Refuted: game data, though the author's PEARL.WLK says they work |
| the-game ChangePassageway 0 | - | - | Refuted: game data (loc 0 closes the passage, as in AGT 1.7) |
| Creative Cooking "ynola" | - | - | Refuted: the 1.5 data made "ynola" a synonym of the stall (noun 332). AGX has no other runtime |
| Header-only noun (Grassy Knoll "ASK NAME" at Pergolas) | Matched: "His name is Abraham Zapruder..." (the game's own MRUN.EXE 1.56) | "I don't understand the word 'name' as a noun." | Confirmed: parser.c parse_noun now accepts a word as a noun when it appears in a COMMAND header and names nothing else. The 1.35 compiler rejects such games, so it can't build a test game for this |

All confirmed bugs are fixed (2026-12-08), and the affected goldens are re-blessed:
- metacommand.c: scan_for_actor bounds; expand_redirect without the pre-1.5 gate.
- token.c: Together resolves through open containers; SendAllToRoom leaves worn items; Present uses scope without the flag nouns (in_scope_noflag, object.c).
- exec.c: the creature-anger message uses a real parse_rec.
- parser.c: the SHOOT/FIRE AT swap is gone; pre-Magx `<verb> <word> <noun>` is tried with the word as a preposition; header-only nouns.
- os_glk.c: short indented list lines keep their line breaks (Eli).
- object.c: before AGT ME, the inventory shows no item positions, as in AGT 1.7 Inventory (execsubs.pa4). Confirmed in RUNB.
- savegame.c: native restore, restart and undo rebuild the last noun's position too. Before this, both loops stopped one noun early, and Oceana crashed on restore or undo after taking the gold card.
- exec.c: `$preposition$` is substituted like `$prep$`, as in AGT 1.7 describe.pa4.
- runverb.c: in AGT 1.7 games, a verb with no built-in action says "You need to specify a noun!" or "Sorry, you can't do that...." (execute.pa4), not "Don't know how to X here...". Confirmed in RUNB.
- Left as it is: AGiliTy doesn't count meta commands (score, save, verbose...) as turns, but RUNB 1.7 and MRUN 1.56 do (run.pas:289). Following them would change 8 goldens, and House to House's timed waits would have to be redone.

Results:
- Hurry wins 440/450.
- Hotel Notell wins 200/200.
- Dudley 1.2 wins 200/200.
- Spatent wins at 217/254, the game's ceiling.
- Cliff Diver 1 wins 450/450.
- PORK II wins 100/100.
- Pilot's script takes the candy out of the worn pocket.

## PRINT ORDER FORM (2026-12-08)

The original runtimes have a command no game defines. `strings` on every RUN.EXE/MRUN.EXE shipped with the corpus games, from AGT 1.0 (1988) to the Master's Edition, shows `PRINT ORDER FORM` and "You just received 10 extra points for printing the order form."; PORK I's 1.6 RUN.EXE and every MRUN.EXE also have `PRINT FORM`. Humongous Cave's intro and vocabulary list advertise it, the author's own solution (hugecv-s.zip, cave-sol.pt1) types it, and the source's points table counts "10 points -- Print AGT order form" in the 1000.

In DOSBox-X with Humongous Cave's MRUN.EXE (1.0): the line prints "OK", sends ORDERFRM.AGT to the printer while showing it on screen, clears the screen, prints the points message and adds 10. The move counter does not change. It gives 10 points every time it is typed (twice: Score 20, Move 0), and also when ORDERFRM.AGT is missing. `PRINT` alone and `PRINT SIGN` get "I don't understand PRINT as a verb." Crusade's RUN.EXE (1.35) does the same for `PRINT ORDER FORM` (Score 10, Move 0, no ORDERFRM.AGT in its folder) and then describes the room again; `PRINT FORM` is not a command there.

AGiliTy does the same for every game that is not AGX (agil.c, `print_order_form`), showing ORDERFRM.AGT from the game's folder if it is there and the runtime's "not on the disk" text otherwise. The corpus keeps ORDERFRM.AGT for the nine releases that ship one (elf20, hardest, holmes, hugecave, hurry, lake, pork, sos, squyn15).

Only Humongous Cave's walkthrough types it, once, because that game counts the 10 points in its maximum. The other games' scores in this file are without it.

## Command order in classic AGT (2026-12-08)

AGiliTy sorted all commands by verb.  The original runtimes before 1.5 don't sort them:
- They scan a verb from its first command to its last command, in file order.
- Every ANY command lying inside that range runs there as well, so an ANY command can run twice in one turn: once in the ANY pass at the start of the turn and again inside the verb's range.

Evidence:
- The AGT 1.7 Pascal source works this way: PERFORM_Special_CMDS with StartingIndex/EndingIndex.
- The 1.35 RUN.EXE agrees on a test game (LEV.*) with PULL, ANY, PULL, ANY and PUSH commands. `pull lever` prints the ANY messages M2 M4, then M1 M2 M3; AGiliTy now prints the same.

Fix:
- gamedata.c sort_cmd sorts only for AGT 1.5 and later.

Effect on the suite:
- The Pyramids of Mars: in the TARDIS, `pull lever` opens the doors, then an ANY command between the two lever commands ends the turn before the second one can close them. Mars now wins 105/105. The faithful order also drains the emerald ring twice per move, so the second courtyard visit uses the mummy wrappings.
- Random events moved in 12 other games:
  - Lost their wins and were re-routed: Heather's Easter Egg Hunt, My First Stupid Game, Jubilee Road, Quest for the Black Pearl, Philip, The Pilot, PORK II, The Game of Recovery, The Books of Tarotia.
  - Re-blessed, still winning: the-game, Dragons in Chocolate Land, House 2 House. House 2 House needed one more wait to keep 455.
- Quest for the Black Pearl now wins 385/400 (was 380): the clock rules run twice on get, put, read and turn, so the route was rebuilt to catch the 8 pm helicopter.

## Classic redirects (2026-12-08)

Space Mule: `push 4` runs a command that redirects to `read console`. The original (MULE's own RUN.EXE in DOSBox) prints the console's short description, "Facing the chair is the Main Control console."; AGiliTy printed "What do you want to push?".

The AGT 1.7 source gives two rules, both now in AGiliTy for versions before 1.5:
- ReDirectTo replaces the words. Noun_Number keeps the player's object when there is one; with none (or a number), it looks the header's noun up by name, a visible one first. metacommand.c classic_redirect_obj. The ANY pass redirects copies of the words, so it never changes the player's objects.
- READ on a readable noun with no TEXT prints its short description (Read_Noun -> Describe_It('TEXT')). runverb.c v_read.

## Numbers that name objects (2026-12-08)

The Multi-Dimensional Thief's mystery object has the synonyms 2471 and #2471. RUNF 1.5F in DOSBox answers `get 2471` and `examine 2471` with "There isn't any object here.", so the number names the object even out of sight. AGiliTy took it as a bare number ("You see nothing unexpected."). parser.c now adds the number record only when no object has the word; the object record still carries the value. AGiliTy's wording is "There isn't any 2471 here." (the typed word, not the noun's name). An adjective doesn't count: in The Jeweled Arena 212 is the adjective of the 212 warrant, and `enter 212` must still be the number (the first version of this fix broke it).

## Castle of the Alchemists' Thief (2026-12-08)

While you carry a treasure outside rooms 1-13 she steals it with Chance 2 each turn. Nothing else draws a random number on those turns, so with seed 1234 she strikes on fixed draws whatever the route does in between; with another seed from turn 90, 88 of 100 seeds let the old route's cups-and-ring trip through. The game's own answer is to give her a treasure worth 10 or more in her hideout (`move toys` in the Playroom): +20, no more thefts, and lying on the bed then gives back what she took. The route lets her take the pouch and then the coins so the chest arrives intact.

## Original-format saves (2026-12-08)

The harness binary (harness/os_glk_headless.c, not the app) has a command `#classicsave NAME` (the writer itself is ../classicsave.c, which Klaustrophobia's part hand-over uses too). It writes NAME.$AV in the current directory in the save format of the original DOS runtimes, so a position reached in AGiliTy can be restored in DOSBox:
- The format is AGT 1.7's (saverest.pa4): text, one value per CRLF line. RUNF 1.5F writes the same.
- Small games (nouns from 200) have counters and variables 0..25, big ones 0..50.
- A save at the start of MDThief matches RUNF's own save line for line, except the turn count.
- A save at move 147 of the MDThief walkthrough restores in RUNF to the same room, inventory and text.
- The Master's Edition save format is different and is not written.
- Klaustrophobia's ending is no longer a harness command: after the last SAVE and QUIT, AGiliTy shows what ENDGAME.EXE shows, its texts read from the ENDGAME.EXE in the game's folder (klausend.c). Captured from the real program in DOSBox-X, the text is the same as before; runs on edited saves showed it scores the save's score adjustment + 9, then +110, and prints the save's second line (the .D$$ size, 4519) as the turn count.

Open question found this way: RUNF 1.5F scores an object only while it is carried or worn (a ruby lying in the room gave 3 when taken, 0 when dropped). The 1.7 source and AGiliTy also count objects in the player's room. Checked 2026-12-08 with a purpose-built 1.35 game: RUN 1.35 counts an object lying in the player's room, like AGiliTy and the AGT documentation ("carrying, wearing or in the current room"). So only RUNF 1.5F differs; not gated. MRUN not checked.
