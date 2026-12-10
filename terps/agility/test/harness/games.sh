# The walkthrough table, sourced by run_walkthroughs.sh.
#
# play <label> <game file under games/> <golden title> <win marker> <status> [<script title>]
#
# <status> is where the script gets to: WON (a win), PARTIAL (furthest point
# reached; not yet a win) or NOWIN (the game has no win), then the score
# reached against the game's stated maximum where it keeps one.  The runner
# prints it after each result.  Notes on a row are the comment lines above it.

# max without farming: 605 room points + 396 PlusScore (kiss Erzulie once
# after the orchids, CMD 1083); the other 90 PlusScore points are exclusive
# alternatives of commands already fired; the candle relight loop (CMD
# 957/960) is not used
play soggy97 'soggy97/SHADES.D$$' 'Shades of Gray 1997' 'YOU HAVE WON THE GAME' 'WON 1001/1000'

# all PlusScore cmds done; score exceeds stated max (janitor creature pts +
# rooms)
play abloodylife 'abloodylife/BLOODY.D$$' 'A Bloody Life' 'Saved the hospital, saved three patients' 'WON 1070/1020'

# shareware build: CMD 106 ends the game on the 30th command (TurnsEquals 30).
# 70 in 29 commands: crucifix from the oak tree (10), snake (10), circle and
# square (20), shovel fetched for the three snake pit digs (30); the pastor
# (10) would need a third spare command and his random arrival
play aland_sw 'aland_sw/ALANDRIA.D$$' 'The Search for Princess Alandria' 'this is a shareware copy of this game' 'NOWIN 70/200'

# Weapons drop on kill (AGT rule) so re-take them for full score; key-object
# room specials (
play alice 'alice/ALICE.D$$' 'The Adventures of Alice Who Went Through the Looking-Glass' 'Mama and Papa step out of the house' 'WON 272/272'

# score display fluctuates with carried/room objects; 10000 not reachable by
# design. Coin before batteries in the device (CMD 46 + 49 = 1645, against
# 1436 the other way round). Entering the Pod (CMD 13) sends everything
# carried to room 150 and no point noun is wearable, so the cardigan (1036)
# and the rest cannot count at the win
play cardigan 'cardigan/ALIENS.D$$' 'Space Aliens Laughed at My Cardigan' 'you are saved, you played well.' 'WON 6388/10000'

# CMD 358/359 (bun vs coin to Neville) are mutually exclusive, so 59 appears
# to be the reach
play cardigan2 'cardigan2/CARDI.D$$' 'Still Laughing at My Cardigan' 'Your mum doesn'\''t notice anything amiss' 'WON 59/60'

# Key machine works after the Together-through-open-containers fix (token.c
# case 29). On the 3rd floor the strength-fading message (CMD 2, DoneWithTurn)
# eats a turn, so 'e' is sent twice
play cliff 'cliff/CLIFF.D$$' 'Cliff Diver 1' '***** You have won! *****' 'WON 450/450'

# CLIFF2.SOL route plus the warehouse foreman confrontation (+50, answer no),
# without the Eastside drawer the wolfhound guards (-5). Every other scoring
# command is taken. What is left: bus rides (+5 each, unlimited, not farmed),
# the butler confrontation (+50, but it needs the bank statement and then ends
# in the arrest END room), and get/drop pairs that cancel out
play cliff2 'cliff2/CLIFF2.D$$' 'Cliff Diver 2' 'Way to go, pal!' 'WON 280/1000'

# max score; "talk to ynola" (bundled walkthrough) is ambiguous in AGiliTy
# (creature vs invi
play creatcook 'creatcook/creatcook.agx' 'Creative Cooking 1.5' '***** I have won! *****' 'WON 100/100'

# max score; same route as 1.5 but "throw yardvine" (no dip verb); same ynola
# ambiguity, use
play creatcook2023 'creatcook2023/creatcook.agx' 'Creative Cooking 1.00' '***** I have won! *****' 'WON 100/100'

# true maximum (header's 1000 is nominal): room 45 35 + all 12 point nouns 225
# (coins via opening chest at VICTORY) + princess 75 + horse 15 + kiss bonus
# 50 (CMD 133, the only PlusScore)
play crusade 'crusade/CRUSADE.D$$' 'Crusade' 'You marry the princess and live happily ever after' 'WON 400/1000'

# full score; potions are labelled per RNG (read with glasses); wand answer
# from read wand
play dsenchnt 'dsenchnt/DSENCHNT.D$$' 'Disenchanted' 'slam the glowing amulet into the depression' 'WON 42/42'

# score exceeds stated max; every PlusScore command fires (kid holds the chain
# end at the Store: CMD 217, +10, and the dog's jump takes it back without the
# MinusScore of CMD 221)
play ducksoup 'ducksoup/DUCKSOUP.D$$' 'Ducksoup' 'Flood is laying on a duck-shaped bed' 'WON 640/550'

# Party animal answers "charley, speak" (CMD 262; needed the scan_for_actor
# fix). Ending needs score exactly 160 (CMD 25) and a trailing blank line for
# WaitForReturn; route is tied to the fixed RNG sequence, so earlier edits
# shift it
play dudley 'dudley/DUDLEY.D$$' 'A Dudley Dilemma 1.2' 'VNIVERSITAS HARVARDIANA' 'WON 200/200'

# Full score. Party-animal token comes via AskQuestion so the 1.2
# actor-command bug does not
# archive.org release between 1.2 and 3.0: the 1.2 route with 2.0's changed
# puzzles (hairball for the brass key, conundrum for the Hansons, token by
# answering "charley", no "click"). Graduation needs score exactly 160;
# z padding keeps it on the fixed RNG sequence
play dudley2 'dudley2/DUDLEY.D$$' 'A Dudley Dilemma 2.0' 'VNIVERSITAS HARVARDIANA' 'WON 200/200'

play dudley3 'dudley3/DUDLEY.D$$' 'A Dudley Dilemma 3.0' 'VNIVERSITAS HARVARDIANA' 'WON 200/200'

# all treasures + all PlusScore puzzles; game's own total exceeds its stated
# max
play dyanty 'dyanty/DYANTY.D$$' 'Caves of Dyanty' 'You have escaped the caves of Dyanty' 'WON 510/440'

# max score
play earth 'earth/EARTH.D$$' 'Destination Earth' 'You are the hero of earth!' 'WON 250/250'

# max score; win is printed text only (no WinGame action), game continues
# after it
play easter 'easter/EASTER.D$$' 'Heather'\''s Easter Egg Hunt' 'CONGRATULATIONS YOU HAVE WON THE GAME!' 'WON 12/12'

# score = days taken; 16 is the minimum (Dijkstra over room points), via
# carpet from Karachi
play eighty 'eighty/EIGHTY.D$$' 'Around the World in Eighty Days' 'Congratulations!' 'WON 16/56'

# max score; pure weapon-combat game
play electra 'electra/ELECTRA.D$$' 'Electrabot' 'You saved your creator!!' 'WON 100/100'

# Suspected AGiliTy deviation: 'enter mirror' at the ice door (room 27)
# re-fires CMD17 (?Pre
play elf20 'elf20/ELF.D$$' 'The Elf'\''s Christmas Adventure' 'Congratulations and thank you for playing the Elf'\''s Adventure' 'WON 250/250'

# crown-room win (not the magic-word cheat ending); 2290 is the max for it:
# score is dynamic and the win is taken in exitless room 26, so only carried
# nouns (all 7 movable point nouns, 1280) + room 1000 + Parr-Syr 10 count;
# lost: immovable scenery 135 (nouns 202-205, 210), ogres 270 (creatures
# 300-304, 310), cheat room 30 100
play elfquest 'elfquest/ELFQUEST.D$$' 'Elf Quest' '***** You have won! *****' 'WON 2290/2795'

# win by taking the ELI certificate, carrying the doctor's note (it drops in
# Writing Class when the teacher dies); remaining 15 pts are creatures 301
# vampire (5) and 308 woman (10), which only count while visible and cannot be
# at the win room
play eli 'eli/ELI.D$$' 'Escape from the ELI' '***** You have won! *****' 'WON 118/133'

# max score; yes/no prompts answered with a y line
play escape 'escape/ESCAPE.D$$' 'Escape from Prison Island' '***** You have won! *****' 'WON 145/145'

# max score; random bladder explosion (Chance 1%) is turn-count sensitive, one
# spare turn av
play first 'first/first.d$$' 'My First Stupid Game' 'you have won the game' 'WON 5/5'

# max score; first command after start is a no-op turn (look added)
play ggollek 'ggollek/GGOLLEK.D$$' 'Ggollek I - The Dissolution' 'You have completed GGOLLEK I' 'WON 180/180'

# Win room 89 text; 100-unit carry limit forces leaving 12 pts (six gun,
# skillet, spitoon, p
play ghosttwn 'ghosttwn/GHOSTTWN.D$$' 'Ghost Town' 'You have won this game' 'WON 284/296'

# Treasure room 37 WIN; flashlight must be turned on
play gigantic 'gigantic/GIGANTIC.D$$' 'Secrets of the Gigantic' '***** You have won! *****' 'WON 140/140'

# No WinGame; best ending (theater + jail with Dana), plus hankerchief (+50)
# and the woman's name (+50). The return goes via the Triple Underpass to
# dodge the random arrest checks. Hospital branch (+100 for Jackie) loses the
# theater's 500; the cooler (+55) swaps with Dana. 715 is the sum of all point
# sources, not reachable in one game. The camera and cooler (5 each) vanish
# when used (SwapLocations <item> 0, CMD 105/106).
play gknoll 'gknoll/GKNOLL.D$$' 'Grassy Knoll' 'you'\''ve got a date next weekend with Dana' 'PARTIAL 700/715'

# Immense treasure (10) stays in the sea chest: open chest is caught by a game
# command that
play gothic 'gothic/GOTHIC.D$$' 'New England Gothic' '***** You have won! *****' 'WON 255/265'

# Grail=10000; CMDs 2-5 add/subtract random points every turn, so final score
# is a determini
play grail 'grail/GRAIL.D$$' 'The Misadventure of the Holy Grail' '***** You have won! *****' 'WON 9992/10000'

# Annoyware joke game with no WinGame; the data holds only 100 points (nouns
# 45, PlusScore 55) and THROW/FEED SANDWICH (10 each) share the one sandwich,
# so 90 is the ceiling. The dig and the tiger pit are both one-way; the route
# joins them by dying non-final deaths (10 lives, resurrection in room 3 with
# the inventory): groping for the cane in the dark, then two of the random
# 1%-a-turn deaths, which follow the turn number under the seed.
play hardest 'hardest/HARDEST.D$$' 'The World'\''s Hardest Adventure' 'Thank you for playing THE WORLD'\''S HARDEST ADVENTURE!' 'NOWIN 90/450'

# All seven snooker balls on the table turn it into the altar (win fires on
# the turn after t
play helvera 'helvera/HELVERA.AGX' 'Helvera, Mistress of the Park' 'You have now completed HELVERA' 'WON 500/500'

# One blank line for HIT ANY KEY. Bills leave on the first command in the
# hallway while carr
play highe 'highe/HIGHE.D$$' 'Highe' 'You managed to survive every evil creature in the game' 'WON 110/110'

# max score
play hobbs 'hobbs/HOBBS.D$$' 'Sir Ramic Hobbs and the High Level Gorilla' '***** You have won! *****' 'WON 163/163'

# Master's Edition casebook of 18 cases, 100 each, played in sequence; no
# WinGame, so it end
play holmes 'holmes/HOLMES.D$$' 'The Casebook of Sherlock Holmes' 'Your score is 1800 (out of 1800 possible)' 'WON 1800/1800'

# jail -> robe swap -> Mayor's diary -> evidence to Eve; needed the
# SendAllToRoom worn-item fix (token.c 1051). A 'z' absorbs the turn the
# Sergeant's return eats
play hotel 'hotel/HOTEL.D$$' 'Hotel Notell' '*** Congratulations.  You have won the game. ***' 'WON 200/200'

# all distinct PlusScore awards taken, plus the runtime's own 10 for PRINT
# ORDER FORM; the author's HURRY.SOL claims 450 but its source table counts 10
# for PLAY WITH REX/THROW STICK, which no metacommand awards (540 listed, 110
# are either/or duplicates: CMD 133/238, 86/172, 97/143, 98/241). Shoot the
# balloon down with the slingshot, then handcuff Boffo (needed the FIRE ... AT
# fix in parser.c)
play hurry 'hurry/HURRY.D$$' 'Hurry! Hurry! Hurry!!' 'Congratulations!  You have won the game.' 'WON 440/450'

# Random NPC timing (Vic, charity shop, Craig) handled by fixed waits for the
# deterministic
play jubilee 'jubilee/JUBILEE.D$$' 'Jubilee Road' '***** You have won! *****' 'WON 23/23'

# 50 Max Score is 0 (no defined max); author's 6-turn 50-point win via secret
# room laser pistol
play justin 'justin/Justin.d$$' 'Kill Justin' 'The laser blast completely disintegrates Justin! You win!' 'WON'

# All three parts and the ending in one run (klaus.c): each part ends with the
# game's own SAVE and QUIT, which keeps the position in a part file in the
# work folder and loads the next part; parts 2 and 3 RESTORE it at the
# Restoration Room, merged into KEEPME/KEEPME2 as INTER1/2.EXE did. Part 1
# 500/500; part 2 1000 (the header says 500 possible; the author's solution
# counts to 1000); part 3 1381 in KLAUS3 (all in-game score events but a
# clue-failure +5 and Transmute Graham +10, which the solution says is taken
# back), and ENDGAME.EXE's tour (klausend.c) adds 119. Yes/no and key prompts
# read single characters, so key prompts are blank lines. CHP stops cancel a
# move, so some directions repeat. Part 2: 'bid 75', board code C G A B;
# Squeal of Fortune 'guess delta', 'guess drachma'; Schleopardy double on the
# $1000 airports clue, 'write 4000', 'avignon'. The AATM push 3 voucher in
# part 3 needs 15000 miles, so parts 1 and 2 record every flight. Truck: b c
# a, speed right slow n, or Billie Jo doesn't pay. 'transmute empty can'
# brings back the dalmatian. The tour's score is the save's score adjustment +
# 9, then +110; its 'turns' is the save's .D$$ size field (4519).
play klaus 'klaus/KLAUS1.D$$' 'Klaustrophobia' 'Your score is 1500 out of a possible 1500 points' 'WON 1500/1500'

# max score; has a real win (room 18)
play klinrpg 'klinrpg/KLINGON.D$$' 'In the Year 2366' '***** You have won! *****' 'WON 15/15'

# Full score incl. fart (+1) and xyzzy/Colossal Cave detour (+1, exit via
# grate). Ending is
play lake 'lake/LAKE.D$$' 'LAKE Adventure' 'THE END.' 'WON 750/750'

# Projector off for launch; no space creature appears with this RNG sequence.
# Two key lines
play lostinsp 'lostinsp/LOSTINSP.D$$' 'Lost in Space - Dr. Smith Goes Home' '***** You have won! *****' 'WON 1/1'

# no WIN flag; win = Payoff Room victory text then quit; 6 pts unattainable
# together under 1
play lottery 'lottery/LOTTERY.D$$' 'Lottery' 'YOU ARE RICH!' 'WON 109/115'

# Demo WIN room 18, carrying the ghost (5). 888 unreachable: marble (100)
# never placed, zombie (10) never spawns (CMD 0 spawns 311), leopard (10)
# cannot be in room 18, candle/mirror/trapdoor (70) immovable
play lsmansion 'lsmansion/MANSION.D$$' 'The Lost Stone Mansion (demo)' '***** You have won! *****' 'WON 698/888'

# WinGame via vault pyramid; leopard respawns randomly and blocks, shoot with
# "fire crossbow to leopard" (+100 each, only when it blocks). The ducats ride
# in the worn, opened rucksack: worn things and their contents are not weighed
# (AGT 1.7 SPCTOOLS.PA4 Load_Weight counts Room_Location = Player only). Left
# out: cylinder (1000), gauze/bandage/bleeding Gunther (300), small torch (10)
# are used up by the win chain; tray (500, wt 200); safe/chest/mirror/trapdoor
# (210) fixed. The rest of 12000 is repeatable only (respawns, "push door")
play lsmansion11 'lsmansion11/MANSION.D$$' 'The Lost Stone Mansion 1.1' '***** You have won! *****' 'WON 10520/12000'

# Shareware v1.55 has no scoring (Max Score 0); its end is END room 100
# "CONGRATULATIONS". B
play lstdm15 'lstdm15/LOST.D$$' 'Lost Gold' 'You have found your way thru the Shareware Version' 'WON 0/0'

# max score; route checked against bundled Quest.agt source
play mhpquest 'mhpquest/Quest.d$$' 'Quest for the Magic Healing Plant' 'Well Done! You have saved Crystal'\''s life.' 'WON 140/140'

# 0 Max Score 0 (no scoring). After Katz answers, his arrival scene and
# question repeat every
play mmurder 'mmurder/MMURDER.D$$' 'Mop and Murder' '***** You have won! *****' 'WON'

# No scoring (max 0); win text is a message, game then continues in Victory
# room. Many key p
play myopia_1 'myopia_1/MYOPIA.AGX' 'Myopia' '***** You are reconciled to yourself and your role in life. *****' 'WON 0/0'

# max score
play nmr1 'nmr1/NMR.D$$' 'Adventures in NMR' '***** You have won! *****' 'WON 400/400'

# max score; BUG: hostile-creature messages print an empty name ("The  seems
# to be getting a
play nmr2 'nmr2/NMR2.D$$' 'Adventures in NMR II' '***** You have won! *****' 'WON 400/400'

# Two blank lines for intro menu + key prompt; bean/banana disambiguation
# answered with colo
play odieus 'odieus/QUEST.D$$' 'Odieus'\''s Quest for the Magic Flingshot' 'Buried among his various treasures is your precious flingshot' 'WON 150/150'

# Full score. The red vial comes from walking nw, se, nw around the Great
# Hall. Drop the cym
play oklib 'oklib/OKLIBCON.D$$' 'Oklib'\''s Revenge' '***** You have won! *****' 'WON 100/100'

# WIN room 68 Narrow Aisle. Score counts only visible point nouns (10 each, no
# metacommands) and only three are movable: penn id, leaflet and the jeweled
# crucifix (Lea Library, top floor; kill Lea's ghost with it, then pick it up
# again since a weapon drops on the kill). The other seven are fixed in rooms
# 11, 12, 13, 31, 50, 83
play ovanpelt 'ovanpelt/VANPELT.D$$' 'Orientation to Van Pelt Library' '***** You have won! *****' 'WON 30/100'

# max score; (side note: exec.c:1151 make_parserec(...,tmpcreat) discards
# result so hostile
play patzer1 'patzer1/patzer.agx' 'The Adventures of Peter Patzer' 'YOU WON THE GAME !!' 'WON 215/215'

# Three planned deaths (the classic runtime resurrects MAX_LIVES = 3 times):
# a jump from the Top of Cliff onto the Ocean Rocks (+10), the volcano for
# the ash, and the fall east of Warm Sand into the Coral Formation (+10).
# Left out: Volcano Rim (+5) - the eruption rule allows two turns in the
# crater, ash or Rim but not both, and a fourth death is final. Smythe's +20
# (CMD 122) is outside the 400: it needs the gun gone, and the magic words
# are dead game data (CMD 93 answers first).
play pearl 'pearl/PEARL.D$$' 'Quest for the Black Pearl' '***** You have won! *****' 'WON 395/400'

# Two-death route: scroll gives resurrection; self-impale with sword frees
# Cindy; blend 7 in
play philip 'philip/PHIL.D$$' 'The Battle of Philip against the Forces of Creation' '***** You have won! *****' 'WON 70/70'

# Win room 47 (no WinGame action; game says GAME OVER after congratulations).
# Timer messages Since SendAllToRoom leaves worn things worn, the candy stays
# in the worn pocket: 'remove candy from pocket'.
play pilot 'pilot/PILOT.D$$' 'The Pilot' 'C O N G R A T U L A T I O N S' 'WON 200/200'

# From PORK.SOL; 8x "fire collector" shifts the RNG so the tax-collector fight
# is won; wine
play pork 'pork/PORK.D$$' 'PORK I' 'You have completed your quest in PORK I' 'WON 160/160'

# FILL ESCALATOR -> PUT GASOLINE redirect works after the expand_redirect
# pre-1.5 fix (metacommand.c)
play pork2a 'pork2a/PORK2.D$$' 'PORK II' '***** You have won! *****' 'WON 100/100'

# Random portal lever; push counts tuned to seed. Drop+get trash for its 10
# pts (first get m
play portal 'portal/PORTAL.D$$' 'The Star Portal' '***** You have won! *****' 'WON 420/400'

# Win = QUIT in End of the Day after the 8 PM council. Score exceeds max
# because CMD 236 re-
play pp20 'pp20/PASTOR.D$$' 'Pastoral Pitfalls' '***** You have won! *****' 'WON 505/500'

# The win fires the turn after the score reaches 150 (CMD 8) and leaves behind
# any treasure not carried, and a treasure scores as soon as it is in sight.
# So the last one must arrive straight in the hands: carry the beaten-up
# flute and PLAY FLUTE after the halo, when Pan hands over the gold one.
# (Nothing fits in the purse: every noun is size 1.)
play property 'property/SCHOOL.D$$' 'Lost Property' 'allows you to leave school 4329 microseconds early' 'WON 150/150'

# No WinGame; end is the Road room description. Golden mirror (120) must be
# carried from Mountain Pass; do not "get all" the rowboat at the Dock
# (weight)
play recovery 'recovery/RECOVERY.D$$' 'The Game of Recovery' 'A happy feeling swells inside you.  You are free.' 'WON 780/780'

# Four waits before the last channel-4 trip: without them the TV is left on
# static and touch
play reruns 'reruns/RERUNS.D$$' 'Reruns Again' '***** You have won! *****' 'WON 133/133'

# max score
play ring 'ring/RING.D$$' 'Der Ring des Nibelungen' '***** You have won! *****' 'WON 315/315'

# Win via turn dial (CMD 25) after "sign name" (header-only noun fix). 219 is
# the ceiling: a second "open mailbox" after "read ticket" puts ticket 207
# (2) back (CMD 0); 35 pts sit on items the route must destroy (punched
# ticket 15, money 3, battery 10, soda 5, fish 2).
play spatent 'spatent/SPA.D$$' 'The Spatent Obstruction' 'YOU HAVE WON THE GAME. Congrats' 'WON 219/254'

# Full score. Uses the original "climb up the tree" / "climb down tree"
# (needed the pre-Magx verb-prep reparse fix in parser.c)
play squyn15 'squyn15/SQUYNCH.D$$' 'The Squynchia Adventure' 'You have been Squynched.' 'WON 250/250'

# max score
play stiffy2 'stiffy2/STIFFY.D$$' 'The Incredible Erotic Adventures of Stiffy Makane' 'You have won the game.' 'WON 100/100'

# max score
play susan 'susan/SUSAN.D$$' 'Susan' 'You have managed to score with Susan!' 'WON 100/100'

# All PlusScore+room points (160); header Max Score 30 is wrong in game data.
# Faerie arrival
play tarot 'tarot/TAROT.D$$' 'The Books of Tarotia - Book 1' '***** You have won! *****' 'WON 160/30'

# Keg/plank/vines bridge the quicksand; book maze is random until Chap. 5 (U
# to contents); r
play tempest 'tempest/TEMPEST.D$$' 'The Tempest' '***** You have won! *****' 'WON 980/930'

# No solution file; derived from dump. Win needs 50 points, but every
# chop-bushes variant only does ChangePassageway <dir> 0 (no exit into the
# Shrine), so the pot plant, toilet guard and brass key points are
# unreachable. The fault is in the published source too (ChangePassageway
# given `25;` for room 25, which the compiler reads as 0); a compile with that
# fixed is winnable 50/50, but the shipped game is not.
play the-game 'the-game/THE-GAME.D$$' 'Whatever We Decide to Call This Game' 'Score: 37  Moves: 162' 'PARTIAL 37/50'

# The same game with its fault set right: the eight CHOP BUSHES commands open
# the way to room 25, the Shrine, as the source plainly meant ("25;" there).
selected the-gamefix && patched the-game THE-GAME.DA5 23409 23540 23671 23802 24199 24330 24461 24592
# on the patched copy; derived from the dump. The plant must be picked up
# early (it turns to leaves at 70 turns) and the car is towed at turn 350.
play the-gamefix "$chain/the-game-fixed/THE-GAME.D\$\$" 'Whatever We Decide to Call This Game (fixed)' 'Your score is 50 (out of 50 possible)' 'WON 50/50'

# Shareware trial: CMD 24 EndGame on entering room 21 (Hallway), which is the
# only way to the shuttle (WinGame CMD 49 unreachable). 22 is all that lies
# before it: 7 rooms, 5 nouns (the flashlight switched off again, since the
# lit one is a 0-point noun) and the Rift Creature killed with the waste
# bottle (+10, the bottle's 1 lost)
play therift 'therift/RIFT.D$$' 'The Rift' 'THIS GAME NEEDS TO BE REGISTERED' 'NOWIN 22/39'

# Parody re-skin of lostinsp; same command script wins unchanged
play tossed 'tossed/TOSSED.D$$' 'Tossed into Space' '***** You have won! *****' 'WON 1/1'

# maximum: remaining 20 pts are immovable nouns 201/203/204/208 (5 each) that
# only count while visible; WIN room 22 holds none
play vita 'vita/VITA.D$$' 'Murder at the Folkestone Inn' '***** You have won! *****' 'WON 215/235'

# Full score; "say" (not "talk") for MAJIK/WARNING/EVIL; mask must be hidden
# to leave the Gu
play wanderer1 'wanderer1/DARKEST.D$$' 'The Black Wanderer 1 - The Darkest Road' '***** You have won! *****' 'WON 100/100'

# spider route (keycode door, flybox, spinner, web+adhesive); "speak shroud"
# (not talk) for
play wanderer2 'wanderer2/UNBORN.D$$' 'The Black Wanderer 2 - The Unborn One' '***** You have won! *****' 'WON 100/100'

# No WinGame: the ending Msg is followed by KillPlayer (decline resurrection);
# die at room 3
play wanderer3 'wanderer3/DREAD.D$$' 'The Black Wanderer 3 - Twas a Time of Dread' 'Legion is no more upon the face of the land.' 'WON 100/100'

# - choose-your-path game with no score (max 0); shortest path to the winning
# speech
play weekend 'weekend/WEEKEND.D$$' 'Weekend Survival' '***** You have won! *****' 'WON'

# - no score (max 0); boy route
play wizcastle2 'wizcastle2/CASTLE2.D$$' 'The Wizard'\''s Castle' '***** You have won! *****' 'WON'

# Vial forms: biff fence, compress via armour foot, vi+drink, grep, pwd
play wok 'wok/wok.d$$' 'Sir Ramic Hobbs and the Oriental Wok' '*** Congratulations.  You have won the game. ***' 'WON 55/55'

# Eat bread before move ~90 (hunger death at Cnt6=100); river crossings rely
# on fixed RNG; o
play xanth 'xanth/XANTH.D$$' 'A Journey into Xanth' '***** You have won! *****' 'WON 126/126'

# All 34 treasures carried (rucksack worn to dodge weight limit); turn carkeys
# in car (room
play zanfar 'zanfar/ZANFAR.D$$' 'Zanfar' '***** You have won! *****' 'WON 550/550'

# Every PlusScore event (xyzzy, licorice rescue by the dragonet, chocolates,
# sandcastle, pendant). The game has no WinGame: the Council Room is
# unreachable and the only EndGame is refusing the Council; the other 50 are
# Eclipse presence points, left behind after ride eclipse.
play dragons 'dragons/DCL.D$$' 'Dragons in Chocolate Land' 'I will not forget.' 'PARTIAL 275/319'

# max score; ending is a final room with THE END text (no WinGame)
play fable 'fable/FABLE.D$$' 'A Fable' 'T H E      E N D' 'WON 75/75'

# max score
play mst3k2 'mst3k2/MST3K2.D$$' 'MST3K - A Fable' 'Congratulations.  You have won the game.' 'WON 75/75'

# max score
play detect13 'detect13/DETECT.D$$' 'Detective' '***** You have won! *****' 'WON 355/355'

# max score
play mst1agt 'mst1agt/MST3K1.D$$' 'MST3K - Detective' 'Congratulations. You have won the game.' 'WON 355/355'

# same script as the 1997 release (which scores 1001; the folder award is 99
# here)
play soggy 'soggy/SOGGY.D$$' 'Shades of Gray' 'YOU HAVE WON THE GAME' 'WON 1000/1000'

# Full route: password puzzles, forum downloads and conferences, shop, pizza,
# VR, theatre/casino, hotel, skydive, doctor, duct virus, endgame.
play cosmosrv 'cosmosrv/COSMOS.D$$' 'CosmoServe' 'Your score is 1001 (out of 1000 possible)' 'WON 1001/1000'

# Full route; the timeline runs about an hour later than the 1993 release
# (Shrieker conference at 8:00, adventure after midnight).
play cosmos97 'cosmos97/COSMOS.D$$' 'CosmoServe 1997' 'Your score is 1000 (out of 1000 possible)' 'WON 1000/1000'

# the grand ending: two healings and the mirror, the blue flower brought out
# of the dream, SAY DARDHAD on the flying carpet (the identity ending); score
# is what is carried or present at the end, so the tamed camel is kept and the
# street of thieves avoided; SUMMON CARPET at the end is the game's own magic,
# as the carpet is left in the minaret
play apprenti 'apprenti/APPRENTI.D$$' 'Apprentice' 'Your score is 83 (out of 83 possible)' 'WON 83/83'

# (over the nominal max): all 15 treasures - troll paid with the eggs, fee fie
# foe foo brings them back, two treasures parked at End of road so the cave
# doesn't close early
play firstadv 'firstadv/FIRSTADV.D$$' 'Colossal Cave - The First Adventure' 'conquering adventurer' 'WON 360/350'

# score = 3 per gadget still held at the End (13 held, the most that can be).
# Cream sends lightsabre and pot back to the Plain Room, crank picked up again
# in the Small Room, coin from the Kansas barn kept, paper fetched through the
# hole in the Guardsman's Room wall (no coin spent at the turnstile),
# slippers, glasses and cloak worn so the load fits, waits at the Hall for the
# dwarves diamond (turn 268). Never holdable at the End: amulet (goes in the
# door), three gems (the sphere burns them in the Void), catalogue and its
# other three items (one order only). 50 is not a multiple of 3
play mdthief1 'mdthief1/THIEF.D$$' 'The Multi-Dimensional Thief' 'just beaten the game' 'WON 39/50'

# All 37 treasures; the cave closes, zorton/xyzzy lead out to End of road,
# then s, s, d through the slit in the streambed reaches the Treasure room
# (room 53, WIN END, +30). 'foobar' then 'agt' sets flag 53 (no lamp drain,
# dwarves or freezing). Jewelry first, before room 245's two-way
# ChangePassageway cuts it off. Eggs thrown to pay the troll come back via
# fee/fie/foe/foo to the fallen tree (axe). Seven treasures go in the
# Peelgrunt safe beyond the wheatstone bridge. Every one-off bonus is taken
# once: djinn flask opened in the pentagram (then 'open pentagram', or the
# djinn blocks the exit), pray with the lit candle, Gates of Hell bell, pulpit
# sign, bell rope, read disk, smell rose (after watering), kiss toad, help on
# the North ledge after throwing the ashes, magazine at Witt's end, whirlpool
# and sceptre each with mushroom strength (the mushroom regrows in Toad's Hall
# once the strength wears off; three are eaten). The last 10 points are the
# runtime's built-in PRINT FORM (agil.c print_order_form), typed once at the
# start; the original gives them every time it is typed
play hugecave 'hugecave/HUGECAVE.D$$' 'Adventure in Humongous Cave' 'You have now completed your quest for treasure!' 'WON 1000/1000'

# locations in five trips (move 934). Mongolia's portrait buys off the Danger
# Island con artist on trip 3 (floppy home via the tent computer); trip 4 gets
# the small key (Greece/Italy) and uses 'erase card game'; trip 5 takes the
# stroller's surf board to fix the sleigh at Guam and ends in Tokyo. Blank
# line for HIT ANY KEY before the final look.
play clause 'clause/CLAUSE.D$$' 'Sanity Clause' 'out getting a bologna sandwich' 'WON 18/18'

# max score
play library 'library/LIBRARY.D$$' 'Library' '***** You have won! *****' 'WON 300/300'

# Score is awards plus every scoring noun and creature in sight at the end, so
# it passes the listed 333. Brings every scoring object bar the mecha fuel
# (explodes when you are hit) to the Operations Room with the robot,
# Broohilda, servitor and bear; feeds the bear, heals and delivers the
# centaur. Left out: captive mousegirl (50, only counts in her cavern),
# healing Broohilda, and the repeatable 'view' / Smashed-building awards.
# RNG-sensitive: the pistol lines answer random monsters, and even a no-op
# line removed breaks the route
play toho 'toho/TOHO.D$$' 'Toho Academy' 'Congratulations.  You have won the game.' 'WON 406/333'

# Script has timing-sensitive waits for random events; three "score" commands
# shift RNG so a random event takes turn 30, the shareware cutoff. The pool
# bacterium's +20 only fires on the author's mis-nouned ATTACK THRONEKING
# (plain kill gives nothing); every PlusScore is taken, the last 5 of the
# header max do not exist
play hou2hou 'hou2hou/HOU2HOU.D$$' 'House 2 House' 'Wow you have finished the game' 'WON 475/480'

# maximum. "throw water" wins from anywhere (unconditional metacommand in game
# data); script takes the intended full route. Skinny book via "get all" in
# the Library ("get book" is refused by CMD 31) and the sticky paper from the
# bier room. Data ceiling is 405, and the harp's 5 are traded for the +10 of
# hanging it (CMD 81)
play cercla 'cercla/CERCLA.D$$' 'Cercla' 'triumphed over the forces of chaos' 'WON 400/410'

# full score, best ending; timing/RNG sensitive (watch checks and waits
# matter)
play tsquared 'tsquared/TSQUARED.D$$' 'TimeSquared' 'honored member of the timeline' 'WON 500/500'

# full score
play joh 'joh/JOH.D$$' 'Jack of Hartz' 'YOU HAVE RESCUED PRINCESS ZANDRIA' 'WON 100/100'

# WinGame banner fires on final "score"
play arthur 'arthur/ART.D$$' 'Sir Arthur' 'No wedding for you' 'WON 90/90'

# (102 of 117 locations). Thief tamed with the chest gift; nymph, leprechauns
# and good witch kisses/gifts; three Hydra amulets and the eight crown jewels
# (spent on the Hydra by design; the crown replaces them); Abaddon kills the
# witch doctor; Black Death kills the Hydra; a post-Hydra tour (harpy, python,
# manticore, gnome, giant, roc, chimera...) banks the rest at the Main
# Entrance; crown picked up again before the gazebo; crown, robe, scepter;
# salohcin.
play alchemist 'alchemist/ALCHEMST.D$$' 'Castle of the Alchemists' 'and to all a good night!' 'WON 1000/1000'

# full route; final score exceeds stated max (game scoring)
play sirguy 'sirguy/GALLANT.AGX' 'Sir Guy Gallant and the Deadly Warning' 'Sir Guy takes his evidence of the Barons' 'WON 10400/9650'

# full score. Besides the repairs: green and white chips to the spider
# (kitchen and mining consoles), short range scan gives vector and range of
# the alien ship, a normal-space flight there, EVA across for the warped
# gadget (50). Ration bar under the pillow and a cooked meal against hunger.
# Home marker typed as 5646 plus the current vector (the game subtracts it),
# three hops re-roll the vector until that fits in four digits. The shuttle
# bonus rules never run (the win room ends the game first) and the starfish
# (50 more) is left alone
play mule 'mule/MULE.D$$' 'Space Mule' 'interior of the shuttle to your home world' 'WON 200/200'

# food regenerates health only after open foodpouch
play labyrint 'labyrint/LAB.D$$' 'The Deadly Labyrinth' 'Remember, remember the pain' 'WON 120/120'

# max score. Needs classic file-order command scan (ANY CMDs between lever
# CMDs). Ring charge drains twice per move, so the 2nd courtyard visit uses
# the mummy wrappings
play mars 'mars/MARS.D$$' 'The Pyramids of Mars' '***** You have won! *****' 'WON 105/105'

# "get in car" / "get in truck" run the game's GET commands (classic GET IN is
# not ENTER)
play shifter 'shifter/!SHIFTER.D$$' 'Shape Shifter Adventure' 'Your the winner!  I hope you enjoyed' 'WON 420/420'

# Full route. The hangar's yes/no prompt reads the next line as its answer and
# that line also runs as a command, hence the yes after e.
play oceana 'oceana/OCEANA.D$$' 'Oceana' 'You have won the game.' 'WON 300/300'

# max score (final screen prints 0 as the ending moves the manacords away);
# spirituality 95/100
play tark 'tark/TARK.D$$' 'The Adventure of Tark Simmons' 'With a soft trill of delighted freedom' 'WON 50/50'

# shareware 75-turn EndGame skipped by game-logic ordering (earlier
# any-command ends turn 75); one deliberate death to get back to ship
play tarab_sw 'tarab_sw/TARABITH.D$$' 'Escape from Tarabithia' 'successfully over come all the hazards' 'WON 200/200'

# best ending with every scoring item still held: envelope, brass key (licence
# dropped so the urn can be lifted), pamphlet, silver key, balloon bought from
# the park vendor, cutters relayed via the Intersection, newspaper, and the
# Moebius device (wave wand at wood at the Woodpile behind the house, on the
# last pass through the Living Room). The listed maximum is exceeded because
# the Fortune Teller's crystal ball (+5) is unreachable in this release (the
# mirror that deflects the lightning does not exist). Wand teleport is random:
# the waits before 'wave wand' and the walk after it are tuned to the seed;
# two 'e' moves are doubled where a timed event swallows a turn
play storms 'storms/STORMS.D$$' 'Storms I' 'The (Final) End.' 'WON 133/120'

# Mansion, burrow (exit needs the GET OUT fix), chasm and dragon, hag, carpet
# flights, pool box ('dive into pool', 'get out'), crystal ball, crown/sceptre
# boulder, cloak past the serpent, witch banished with owattagoosiam, mirror
# maze, frog/princess, nilbogboh to Happy Ever After. Snowflake kept in the
# closed cooler; spare looks after 'wear cloak' dodge the crow's Chance 20.
# Cottage extras after the iron key: horn from the powder (4), music box from
# the lounge (9), turn box (+5).
play witch 'witch/WFINDER.D$$' 'Witchfinder' '***** You have won! *****' 'WON 310/310'

# Cross, dog grave, vault, werewolf, sheriff cell, pigeon/statue, coffin ring;
# vampire (wave cross x3), gasoline lamp, swing/amulet, lake, forest (fly,
# spider/mantis scepter, pack rat talisman), back gate KABOOM, house (rat,
# ball, orb), console and archway world (cross, scepter, amulet, shadow,
# shrine, ring), win in the lab. Use 'go through archway' and 'go on
# swingset'.
play tamoret 'tamoret/TAMORET.D$$' 'Tamoret' 'You have succeeded in saving my world and your world' 'WON 500/500'

# rank 762 (Master), 30366 credits. One fire laser while docked makes the
# first flight survivable; rarities Pleasant Valley 22 -> Roosbahl 175 to
# ~14000; disintegrator + Class 4 shield, 36 rounds of shooting the best ship
# in Roosbahl orbit for rank; trade to just over 30000 (under 32767);
# Keenobate Park wins.
play wraith 'wraith/WB.D$$' 'Wraith Blaster' 'Congratulations.  You have won the game.' 'WON'

# Dies once to Malwin (fixed RNG), resurrects, returns and wins; score exceeds
# max because the game re-awards 5 for the second river crossing
play querido 'querido/QUERIDO.D$$' 'Querido' 'U realiseert zich verheugd dat uw rechtmatig eigendom' 'WON 105/100'

# Day/night clock: day ends at Cnt1 75, night at Cnt2 50. Small key from the
# warehouse flask, iron key and long sword before nightfall; castle at turn
# 124; three dungeon-guard fights (rooms 285/296; needs the IsLocated-room and
# creature timecounter fixes), Marion +50; out through the Brewer's Shop cover
# to the moat (the drawbridge guards are a death), win at the East-West
# Passage (CMD 306, +125). Location scores land one command after arrival
# (metacommands run before the move).
play sherwood 'sherwood/SHERWOOD.D$$' 'Adventures in Sherwood' 'This is the HALL OF FAME where all the outstanding gamers congregate' 'WON 300/300'

# Full route ending with the reclaim given to the genie. The -50 (CMD 29,
# falling north from North End of Hall) is unavoidable: the chest must ride
# the counterweight while the curtain is down, and the only other way
# backstage (the Rehearsal Hall hatch) needs the girl or guy, who only exist
# after the chest is delivered. 19900 itself counts the In Hall by Stream
# first-visit +100 three times (it fires every turn of the first stay, as in
# AGT 1.7 describe.pa4).
play sos 'sos/SOS.D$$' 'Son of Stagefright' '***** You have won! *****' 'WON 19850/19900'

# All four chapters, every bonus: sandals from the attic keep the slippers
# clean for the Star Room, stones game and repaying the boy, Leron's codicil,
# box on the roof. The artist's house number is random (script reads 74 off
# the newspaper), so any earlier edit can change it
play tja 'tja/TJA.D$$' 'The Jeweled Arena' '*** Congratulations.  You have won the game. ***' 'WON 300/300'

# Compiled from source (compile_games.sh). Window, hand, bookcase passage,
# mirror key, magazine, wastebasket letter, chest diary; the accusation has to
# read 'the butler' (the stored answer; a bare 'butler' is wrong)
play murder 'murder/MURDER.D$$' 'The Murder of Jane Kranz' 'Correct! How in the world did you deduce that?' 'WON 100/100'

# no clone lost; tubecar and Goods Hall are RNG-dependent
play paranoia 'paranoia/PARANOIA.D$$' 'Paranoia' 'Training Course bill totalling 1,523 credits' 'WON 100/100'

# the one winning room of 17 endings
play rapture 'rapture/RAPTURE.D$$' 'Love'\''s Fiery Rapture' 'knight in shining armour, with the eggs and milk' 'WON 10000/10000'

# the loose diamond (10) must be set in the necklace to win
play bigdate 'bigdate/BIGDATE.D$$' 'Betty Carlson'\''s Big Date' 'You did it!  Good luck on your date!' 'WON 160/170'

# all six companions, 224 coins spent exactly; swamp capture timing is
# RNG-dependent; uses TELL x TO y (see STATUS)
play andkara 'andkara/ANDKARA.D$$' 'Andkara - Baby, the Rain Must Fall' 'in the mirror, you can see the bracelet!' 'WON 300/300'

# no winning room; the shack (GAME_END) is the only ending
play undergnd 'undergnd/UNDERGND.D$$' 'An Underground Adventure' 'This game has no happy ending.' 'NOWIN 11/11'

# the 1988 release, compiled with AGT 1.0 (the suite's only 1.0 game); same
# route. The 1988 RUN.EXE ends with 10 points and 42 locations, apparently not
# counting the last room; it prints the literal INTRO line too, and no death
# message
play undergnd10 'undergnd10/UNDERGND.D$$' 'An Underground Adventure (AGT 1.0)' 'This game has no happy ending.' 'NOWIN 11/11'

# unwinnable as written: SITON CHAIR needs the gray stone that THROW SPELL AT
# STONES destroys
play water 'water/WATER.D$$' 'What - No Low Alcohol Mineral Water' 'There is a leather chair placed near the hole here.' 'NOWIN 4398/10000'

# one death and resurrection: the Baxter scene (50 points) has no way out
# alive
play mold 'mold/MOLD.D$$' 'Mold - Deep Space Awakening' 'You see the main bulk of the starship drifting away' 'WON 235/235'

# the source totals 360; emerald fetched again before the last move for its 15
play muna 'muna/MUNA.D$$' 'The Pyramid of Muna' 'you discern a single word, "Hun"' 'WON 360/365'

# 146 (declared 105)  jewels taken out of the chest; repeatable awards taken
# once
play pyramid 'pyramid/PYRAMID.D$$' 'The Pyramid' 'It'\''s a fake! This isn'\''t the real thing.' 'WON'

# built with the two COMMAND GO ON headers kept (see compile_games.sh)
play fastlane 'fastlane/FASTLANE.D$$' 'Fast Lane' 'As you flip the coin, it comes up HEADS.' 'WON 200/200'
play house 'house/HOUSE.D$$' 'The House of O'\''s' '!!!! CONGRATULATIONS, YOU HAVE WON THE GAME !!!!' 'WON 270/270'

# 144 moves of 240
play wpc 'wpc/WPC.D$$' 'What Personal Computer' 'She hands over the cheque for 250 pounds' 'WON 300/300'

# five rewarded deaths, resurrecting at the Bend in Trail
play twoways 'twoways/TWOWAYS.D$$' 'Two Ways' 'You have arrived at the place of fellowship' 'WON 77/77'
play cave 'cave/CAVE.D$$' 'Colossal Cave Adventure (350 points)' 'burying the Dwarves in the rubble' 'WON 350/350'

# stays with the lady (south from the White Space)
play lady 'lady/LADY.D$$' 'The Lady in Green' 'celebrates your rebirth into a more romantic age' 'WON 250/250'
play mansion 'mansion/MANSION.D$$' 'Magic Mansion' 'You find the door open and step inside your house' 'WON 33/33'
play stcadv 'stcadv/STCADV.D$$' 'The Spelunker'\''s Tremendous Cave Adventure' 'You are the smartest spelunker in the Scrubbs.' 'WON 250/250'

# (the 50 are two creatures that must be killed)
play zimlab 'zimlab/ZIMLAB.D$$' 'Zim Greenleaf'\''s Laboratory' 'Thank you for wishing to return' 'WON 1821/1871'

# Other releases of the games above, won by the same command script (the
# sixth field names it); each keeps its own transcript.  See GAMES.md,
# "Versions and duplicates".
play agtk1988-alice 'agtk1988/ALICE.D$$' 'The Adventures of Alice [1988 AGT disk]' 'Mama and Papa step out of the house' 'WON 272/272' 'The Adventures of Alice Who Went Through the Looking-Glass'
play agtk1988-crusade 'agtk1988/CRUSADE.D$$' 'Crusade [1988 AGT disk]' 'You marry the princess and live happily ever after' 'WON 400/1000' 'Crusade'
play agtk1988-cave 'agtk1988/CAVE.D$$' 'Colossal Cave Adventure [1988 AGT disk]' 'burying the Dwarves in the rubble' 'WON 350/350' 'Colossal Cave Adventure (350 points)'
play cave_ia 'cave_ia/CAVE.D$$' 'Colossal Cave Adventure [archive.org CAVE-AGT]' 'burying the Dwarves in the rubble' 'WON 350/350' 'Colossal Cave Adventure (350 points)'
play hugecave_ia 'hugecave_ia/HUGECAVE.D$$' 'Adventure in Humongous Cave [archive.org HUGECAVE]' 'You have now completed your quest for treasure!' 'WON 1000/1000' 'Adventure in Humongous Cave'
play hurry93 'hurry93/HURRY.D$$' 'Hurry! Hurry! Hurry!! [1993]' 'Congratulations!  You have won the game.' 'WON 440/450' 'Hurry! Hurry! Hurry!!'
play cdadvt 'cdadvt/CLIFF.D$$' 'Cliff Diver 1 [1991 shareware]' '***** You have won! *****' 'WON 450/450' 'Cliff Diver 1'
play muna137 'muna137/MUNA.D$$' 'The Pyramid of Muna 1.37' 'you discern a single word, "Hun"' 'WON 360/365' 'The Pyramid of Muna'

# Malmberg's Master's Edition sample, compiled here with MCOMPILE 1.56 (route
# from PIRATE.AGT). Both treasures score while held; SCORE in the London
# apartment with them ends it. The "look" after digging up the rum on
# Treasure Island is the pirate's 80% rum grab, tied to the RNG sequence.
# The parrot's lines print cut short (check the chest!") because MCOMPILE
# compiled each PrintMessage [label] whose label holds a quote as inline text
# from the quote on; MRUN.EXE 1.56 in DOSBox-X prints the same cut lines
play pirate 'pirate/PIRATE.D$$' "Pirate Adventure [AGT Master's Edition]" 'You are also a winner!' 'WON 100/100'

# Malmberg's Master's Edition sample, compiled here with MCOMPILE 1.56 (route
# from ADVLAND.AGT). The lamp starts empty: oil from the Dismal Swamp. 100 is
# the ceiling: the hot and cold firestone are two 8-point nouns and only one
# exists. SCORE typed in the swamp at 100 ends it
play advland 'advland/ADVLAND.D$$' "Adventureland [AGT Master's Edition]" 'You are also a winner!' 'WON 100/108'

# Brainscape! (Wilson & Ostergren 1985), the Master's Edition sample, compiled
# here with MCOMPILE 1.56 (route from BRAIN.AGT). All 55 rooms; each treasure
# is carried in a short hop to a ventricle (DROP there washes it to the
# Foramen) because Golgi's ghost steals at 10%/turn while one is held and then
# blocks the Accumbens for good; all collected at the Foramen at the end with
# the hormone and pill eaten. The ghost throw (+100) cannot score: it needs the
# vial AND the stain, and READ LABEL turns one into the other; the hormone's
# +100 still makes 1150. RNG: one 2-wait steer at the Raphe
play brain 'brain/BRAIN.D$$' 'Brainscape!' 'You found the growth hormone! Now you can return to your normal size!' 'WON 1150/1150'

# The Master's Edition kit's HURRY.AGT (May 1993), compiled here with MCOMPILE
# 1.56: same sizes as hurry93's files, different bytes. The base route wins
# unchanged at the same 440 (see hurry)
play hurry_me 'hurry_me/HURRY.D$$' "Hurry! Hurry! Hurry!! [AGT Master's Edition]" 'Congratulations!  You have won the game.' 'WON 440/450' 'Hurry! Hurry! Hurry!!'

# The Master's Edition kit's PORK.AGT, compiled here with MCOMPILE 1.56: an
# earlier revision than pork (no UNPLUG verb: "pull plug" silences the band).
# The 1991 PORK.SOL route, adapted: one "z" before the bare-handed sumo fight
# makes the third "kill sumo" win; the tax collector dies on the third attack
# with no steering. 10 z's to let the lamp die
play pork_me 'pork_me/PORK.D$$' "PORK I [AGT Master's Edition]" 'You have completed your quest in PORK I' 'WON 160/160'

# The Master's Edition kit's SQUYNCH.AGT (Oct 1992), compiled here with
# MCOMPILE 1.56; the 1.5 route wins unchanged at full score
play squyn_me 'squyn_me/SQUYNCH.D$$' "The Squynchia Adventure [AGT Master's Edition]" 'You have been Squynched.' 'WON 250/250' 'The Squynchia Adventure'

# archive.org shareware release (Classic runtime): same map and treasures as
# the IF Archive release, own script. No PRINT FORM in this runtime (its 10
# points are the gap); Witt's end east needs two tries under the seed; CMD 678
# "feed bear" destroys the red apple even when deposited, so "throw food"
play hugecave_sw 'hugecave_sw/HUGECAVE.D$$' 'Adventure in Humongous Cave [1990 shareware]' 'You have now completed your quest for treasure!' 'WON 990/1000'

# Humongous Cave renumbered with Windows joke rooms; the Classic runtime has
# no PRINT FORM (the 10 missing points). A dwarf's axe blocks the Awkward
# canyon under the seed (extra "e"); Witt's end east is 20% (CMD 136)
play wincave 'wincave/WINCAVE.D$$' 'Windows Humongous Cave' 'SECRET WORD #10 -- TURPITUDE' 'WON 990/1000'

# Colossal Cave retitled by search-and-replace of "Treasure" with "'orbs'" in
# the source (the release's BAJORAN.CMD), which broke it: IsCarrying'orbs' 5
# compiled as IsCarrying <5:Forest> and Send'orbs'sToRoom was dropped, so the
# pirate never steals and the chest never appears. DA1's treasure room is
# 3000 (no such room), so treasures score only while in view: the release's
# own RUN.EXE (AGT 1.5) in DOSBox-X, restored from a #classicsave of this
# end position, also shows 270 inside the building and 60 at the end of the
# road. The closing needs ScoreGT 271, as in Cave; a fair route tops out at
# 270 (14 treasures piled in the building, plus every one-time bonus)
play bajoran 'bajoran/BAJORAN.D$$' 'Bajoran Mercenary Adventure' 'Your score is 270 (out of 350 possible)' 'PARTIAL 270/350'

# Mark Welch's In the Year 2093, the SAMPLE game on the 1988 AGT disk; full
# 15 (rooms 3, 9, 12, 16, the RT module, and 10 for the escape-pod room 18).
# The wolf's death drops the crowbar, which is the light in room 4.
play agtk1988-sample 'agtk1988/SAMPLE.D$$' 'In the Year 2093' 'You emerge from the pod to find the sun shinning brightly' 'WON 15/15'

# Kithe #14 (Mistigris e-magazine, 1997): no metacommands and no score; the
# win is reaching room 99 through the issue's menu room. The articles are
# skipped.
play kithe14 'kithe14/KITHE-14.D$$' 'Kithe #14' 'You have "won" whatever paltry prize' 'WON 0/0'

# Mad Cow Man: no metacommands and no score; rooms, exits and magic words
# (the phone number in the W.C.) only. The shipped B.DAT matches the game,
# but its ROOM_DESC/END_ROOM_DESC blocks for rooms 190/191 were dropped by
# the compiler, so the win room prints no text before the win line.
play madcow 'madcow/B.D$$' 'Mad Cow Man and Deep Fried Beef Fat Boy' '***** You have won! *****' 'WON 0/0'

# E-mailbox (IFComp): the "read real mail" ending, CMD 45/46, the only good
# one of seven EndGames; 9 of 9 tasks. The box is opened while bulging,
# before Var0 reaches 11 and it explodes.
play emailbox 'emailbox/emailbox.agx' 'E-mailbox' "YOU'VE GOT E-MAIL!" 'WON 0/0'

# Mission's End: A Personalized Adventure Sample (AGT 1.2); full 137. NoBlow
# stops the turn-40 stomach death. The rank messages at 25, 75 and 95 wait
# for a key during the next command, hence the blank lines after them.
play pag 'pag/PAG.D$$' "Mission's End" 'you have successfully completed this short sample game!' 'WON 137/137'

# Cruising the Strip (AGT 1.0); full 50, all from the groupie in the
# Renegades restroom. The bars take only loose money, so it comes out of the
# wallet first; the win fires on the turn after the fourth flag (cigarette).
play thestrip 'thestrip/THESTRIP.D$$' 'Cruising the Strip' 'Your score is 50 (out of 50 possible).' 'WON 50/50'

# Void: Corporation (IFComp). The score counts carried and in-room nouns, so
# it dips while things are dropped. 7701/8001: the large fan (300) weighs 99,
# goes only in empty hands, lights the Electronics Room and stays there; the
# win room 34 has no way back. Hostile spawns follow the seed; the kill lines
# match this run.
play void 'void/void.d$$' 'Void - Corporation' 'YOU HAVE WON THE GAME!!!!' 'WON 7701/8001'

# The Detective (Kit W. Carson), compiled from source; route from
# DETECTIV.CMD/.DAT. 796/816: the score counts carried and visible nouns,
# and the two muggers (10 each) count only while alive and in view, never
# in the police car at the end. The candy is eaten and the watch, newspaper
# and ledger dropped to make room for the wallet.
play detectiv 'detectiv/DETECTIV.D$$' 'The Detective (Kit W. Carson)' 'He slaps you on the back for a job well done.' 'WON 796/816'

# The Curse of Manorland (IFComp): the route of the game's own VIEW SOLUTION
# (CMD 165). 218 against a header maximum of 35; the game's death text says
# the score is out of 200, and the win alone gives 60. Repeatable +1 talks
# and examines are taken once. Until the sweater is worn the cold eats some
# commands, hence the repeats; the extra waits at the anchor time the sword
# fight's 20% lunge to this seed.
play curse 'curse/curse.agx' 'The Curse of Manorland' 'You hand the skull to King Centrall' 'WON 218/35'

# The Stolen -- Landmark?! -- of Delos 1.2: no score; the endings are ranked
# by stars, set by the bowl the statue goes in (blue with Duella present is
# the 6-star best). Both EndGame commands are the end menu's Exit. The
# grotto's PLOP! can replace a command's result, hence the repeated examine.
play delos 'delos/land.agx' 'The Stolen Landmark of Delos 1.2' 'You have won the 6-star ending!' 'WON 0/0'

# The Artisan's Tomb: the Atari ST release (AGT 1.3, big-endian and
# even-padded records; see st_agt in agtread.c). Push the statue before
# taking the vase, or the stone warrior blocks the way out; the pouch from
# the jars drives off the werebear, whose rule fires on the next command
# outside. The chainmail would bring the tunnel down, so it stays behind.
play artisan 'artisan/ARTISAN.D$$' "The Artisan's Tomb" '***** You have won! *****' 'WON 100/100'

# The Tomb of the Ancient Pharaohs 3.1: its .D$$ text is encrypted, which
# the old letter count took for plain (see count_descr_words). The score is
# rooms + what is carried at the win + PlusScores; the 785 also counts every
# creature (lost when killed), fixed scenery, both copies of the book and
# lamp, and two rooms nothing leads to, so 537 is the fixed ceiling. Each
# random gallinipper swatted adds 15 (CMD 10; they come at 5% a turn, without
# limit, so anything over 537 is luck); the route's seven "smile" turns shift
# the seeded draws to nine of them and a nobbler-free last leg.
play tomb 'tomb/TOMB.D$$' 'The Tomb of the Ancient Pharaohs 3.1' '***** You have won! *****' 'WON 672/785'

# Atari ST releases from AtariMania (st_* folders; see GAMES.md), played
# with the DOS releases' scripts. ST Susan has no '$20' noun, so the shared
# script takes 'get bill'. ST Eighty and ST Elf are earlier versions with
# scripts of their own (below).
play st-crusade 'st_crusade/CRUSADE.D$$' 'Crusade (Atari ST)' 'You marry the princess and live happily ever after' 'WON 400/1000' 'Crusade'
play st-cave 'st_crusade/CAVE.D$$' 'Colossal Cave (Atari ST)' 'burying the Dwarves in the rubble' 'WON 350/350' 'Colossal Cave Adventure (350 points)'
play st-fable 'st_crusade/FABLE.D$$' 'A Fable (Atari ST)' 'T H E      E N D' 'WON 75/75' 'A Fable'
play st-odieus 'st_crusade/QUEST.D$$' 'Odieus'\''s Quest for the Magic Flingshot (Atari ST)' 'Buried among his various treasures is your precious flingshot' 'WON 150/150' 'Odieus'\''s Quest for the Magic Flingshot'
play st-tark 'st_crusade/TARK.D$$' 'The Adventure of Tark Simmons (Atari ST)' 'With a soft trill of delighted freedom' 'WON 50/50' 'The Adventure of Tark Simmons'
play st-hobbs 'st_dslayer/HOBBS.D$$' 'Sir Ramic Hobbs and the High Level Gorilla (Atari ST)' '***** You have won! *****' 'WON 163/163' 'Sir Ramic Hobbs and the High Level Gorilla'
play st-rapture 'st_dslayer/RAPTURE.D$$' 'Love'\''s Fiery Rapture (Atari ST)' 'knight in shining armour, with the eggs and milk' 'WON 10000/10000' 'Love'\''s Fiery Rapture'
play st-susan 'st_dslayer/SUSAN.D$$' 'Susan (Atari ST)' 'You have managed to score with Susan!' 'WON 100/100' 'Susan'
play st-undergnd 'st_dslayer/UNDERGND.D$$' 'An Underground Adventure (Atari ST)' 'This game has no happy ending.' 'NOWIN 11/11' 'An Underground Adventure'
play st-dudley 'st_dudley/DUDLEY.D$$' 'A Dudley Dilemma (Atari ST)' 'VNIVERSITAS HARVARDIANA' 'WON 200/200' 'A Dudley Dilemma 1.2'

# Around the World in Eighty Days, ST v1.1: an earlier version with no
# commands at all; each city scores on the first visit, and the 7 points
# missed belong to rooms that end the game (Tahiti, Siberia, Reykjavik).
play st-eighty 'st_eighty/EIGHTY.D$$' 'Around the World in Eighty Days (Atari ST)' 'You made it to London in one piece.  Congratulations!' 'WON 48/55'

# The Elf's Christmas Adventure, ST: an earlier version. The ice door opens
# with OPEN DOOR both ways, and the mirror takes you back from it (until the
# snowflake forms), so no drowning. The flake forms wherever you stand two
# turns after the thermometer goes in the cooler: stay in the barn.
play st-elf 'st_crusade/ELF.D$$' "The Elf's Christmas Adventure (Atari ST)" 'Congratulations and thank you for playing Elves' 'WON 250/250'

# The following three are Atari ST only. Their puzzles are room key objects
# (push or turn them) and creatures that die to one weapon; a kill drops the
# weapon, and the score counts treasures carried, so weapons are picked up
# again.
# Christian Text Adventure: the scepter weighs 50 of 100, so the papers wait
# in the study until the way back.
play st-cta 'st_cta/CTA.D$$' 'Christian Text Adventure' 'you have been dreaming at the computer again' 'WON 40/40'
# Deena of Kolini (AGT 1.2): the prince is the light for the last caves.
# Freedom is not an end room; its text asks for Q, hence q/y at the end.
play st-deena 'st_deena/DEENA.D$$' 'Deena of Kolini' 'You have reached freedom. You dash across the field toward the forest' 'WON 241/241'
# Dragonslayer (AGT 1.2): the girl lights the way past the grate. The torch
# (1 point) stays on the ledge for weight. The magical sword (10) sits in a
# stone that is neither open nor closable; the ST RUN.TTP (in Hatari) says
# "There is no sword here." too, so it is out of reach. The spear route
# reaches the ledge without it.
play st-dragons 'st_dslayer/DRAGONS.D$$' 'Dragonslayer' 'You have won the game!' 'WON 247/258'
# Droolig and the King's Gold: no score. SHAZAAM, read off the wizard's
# picture, carries you on; the coins and ruby are optional.
play st-droolig 'st_droolig/DROOLIG.D$$' "Droolig and the King's Gold" "Married a beautiful princess and got the king's gold" 'WON 0/0'

# Amiga releases (am_* folders; see GAMES.md), AGT 1.3 for the Amiga,
# played with the DOS releases' scripts. Crusade is the Amiga kit's sample,
# compiled with its Compile under FS-UAE; its transcript matches the DOS
# build's. Humongous Cave is the 1992 Amiga release; the 1990 shareware
# script fits it (the 990 ceiling: no 'print form'). The Amiga compiler
# drops a room name's leading quote, so the status line reads 'Y2"'.
play am-crusade 'am_crusade/CRUSADE.D$$' 'Crusade (Amiga)' 'You marry the princess and live happily ever after' 'WON 400/1000' 'Crusade'
play am-hugecave 'am_hugecave/HUGECAVE.D$$' 'Adventure in Humongous Cave (Amiga)' 'You have now completed your quest for treasure!' 'WON 990/1000' 'Adventure in Humongous Cave [1990 shareware]'
# Oklib's Revenge PD: the public domain version ends the game after the
# brambles, at 50 of 100 points, so it has a script of its own.
play am-oklib 'am_oklib/OKLIBPD.D$$' "Oklib's Revenge (Amiga PD)" '***** You have won! *****' 'WON 50/100'

# --- AIF Community archive games (2026-12-10) ---
# The goldens of xtrek, troi, gettinglaid and luola are sexually explicit and
# kept out of git (.gitignore), so these SKIP on a fresh checkout.

# Win at 150 of 160: the security holodisk (+10) is reachable only through a
# scene the suite leaves out (see STATUS.md). Tasha Yar's random visits (CMD
# 73) eat a command, which is sent again.
play xtrek 'xtrek/Xtrek.d$$' 'ST-NG (X-Trek)' '***** You have won! *****' 'WON 150/160'

# No win and no score (Max Score 0, no WinGame/EndGame): a tour of the scenes
# that ends in the shower.
play troi 'troi/Troi.d$$' 'ST-NG A Night with Troi' 'the shower spraying you merrily' 'NOWIN 0/0'

# Unfinished game with no score and no WinGame: the last scene (CMD 178,
# engage back to Voyager with Flg13) ends in EndGame. Wait on the Bridge for
# the turn-75 summons (CMD 2/3), set course twice, take the shuttle with
# Torres to the comet (25 turns, CMD 0), scan, beam the sample and engage home.
play ntr 'ntr/NTR.D$$' 'XTREK Voyager - Naked Time Revisited' 'Voyager has locked a tractor beam on you' 'NOWIN 0/0'

# 263 = 3 one-point reads + 16 pickups x5 + 18 partners x10. The front door
# opens at score >= 260 (CMD 1/2). The basement east wall opens on
# "fishfilet" while carrying the rubber (CMD 187). Used items stay in the
# inventory, so each is dropped to stay under the 4-item carry limit.
play gettinglaid 'gettinglaid/TRY.D$$' 'Getting Laid in All the Wrong Places' '***** You have won! *****' 'WON 263/263'

# Max Score 0 and no WinGame or EndGame: a sandbox with no win. The route
# says the office magic word "car", tours the caves with Ann and ends on
# CMD 42, the marker.
play luola 'luola/LUOLA.D$$' 'Luola 1.2' 'enjoy the sight of her face twisting in pleasure' 'NOWIN'
