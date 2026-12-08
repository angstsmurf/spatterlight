# The walkthrough table, sourced by run_walkthroughs.sh.
#
# play <label> <game file under games/> <golden title> <win marker>
#
# The comment after each row is the status the script reaches: WON (score),
# PARTIAL (furthest point reached; not yet a win) or NOWIN (no win exists).

play soggy97 'soggy97/SHADES.D$$' 'Shades of Gray 1997' 'YOU HAVE WON THE GAME'   # WON 991/1000
play abloodylife 'abloodylife/BLOODY.D$$' 'A Bloody Life' 'Saved the hospital, saved three patients'   # WON 1070/1020 all PlusScore cmds done; score exceeds stated max (janitor creature pts + rooms)
play aland_sw 'aland_sw/ALANDRIA.D$$' 'The Search for Princess Alandria' 'this is a shareware copy of this game'   # NOWIN 40/200 shareware build: CMD 12 forces EndGame at turn 30 (TurnsEquals 30); win (love alandria at 
play alice 'alice/ALICE.D$$' 'The Adventures of Alice Who Went Through the Looking-Glass' 'Mama and Papa step out of the house'   # WON 272/272 Weapons drop on kill (AGT rule) so re-take them for full score; key-object room specials (
play cardigan 'cardigan/ALIENS.D$$' 'Space Aliens Laughed at My Cardigan' 'you are saved, you played well.'   # WON 6179/10000 score display fluctuates with carried/room objects; 10000 not reachable by design; red swi
play cardigan2 'cardigan2/CARDI.D$$' 'Still Laughing at My Cardigan' 'Your mum doesn'\''t notice anything amiss'   # WON 59/60 CMD 358/359 (bun vs coin to Neville) are mutually exclusive, so 59 appears to be the reach
play cliff 'cliff/CLIFF.D$$' 'Cliff Diver 1' '***** You have won! *****'   # WON 450/450 Key machine works after the Together-through-open-containers fix (token.c case 29). On the 3rd floor the strength-fading message (CMD 2, DoneWithTurn) eats a turn, so 'e' is sent twice
play cliff2 'cliff2/CLIFF2.D$$' 'Cliff Diver 2' 'Way to go, pal!'   # WON 275/1000 CLIFF2.SOL route plus the warehouse foreman confrontation (+50, answer no). Remaining poin
play creatcook 'creatcook/creatcook.agx' 'Creative Cooking 1.5' '***** I have won! *****'   # WON 100/100 max score; "talk to ynola" (bundled walkthrough) is ambiguous in AGiliTy (creature vs invi
play creatcook2023 'creatcook2023/creatcook.agx' 'Creative Cooking 1.00' '***** I have won! *****'   # WON 100/100 max score; same route as 1.5 but "throw yardvine" (no dip verb); same ynola ambiguity, use
play crusade 'crusade/CRUSADE.D$$' 'Crusade' 'You marry the princess and live happily ever after'   # WON 400/1000 Max 1000 is nominal; 400 = all treasures (incl. coins via opening chest at VICTORY), horse
play dsenchnt 'dsenchnt/DSENCHNT.D$$' 'Disenchanted' 'slam the glowing amulet into the depression'   # WON 42/42 full score; potions are labelled per RNG (read with glasses); wand answer from read wand
play ducksoup 'ducksoup/DUCKSOUP.D$$' 'Ducksoup' 'Flood is laying on a duck-shaped bed'   # WON 630/550 score exceeds stated max; kid/chain/trap and speak-dog side puzzles skipped
play dudley 'dudley/DUDLEY.D$$' 'A Dudley Dilemma 1.2' 'VNIVERSITAS HARVARDIANA'   # WON 200/200 Party animal answers "charley, speak" (CMD 262; needed the scan_for_actor fix). Ending needs score exactly 160 (CMD 25) and a trailing blank line for WaitForReturn; route is tied to the fixed RNG sequence, so earlier edits shift it
play dudley3 'dudley3/DUDLEY.D$$' 'A Dudley Dilemma 3.0' 'VNIVERSITAS HARVARDIANA'   # WON 200/200 Full score. Party-animal token comes via AskQuestion so the 1.2 actor-command bug does not
play dyanty 'dyanty/DYANTY.D$$' 'Caves of Dyanty' 'You have escaped the caves of Dyanty'   # WON 510/440 all treasures + all PlusScore puzzles; game's own total exceeds its stated max
play earth 'earth/EARTH.D$$' 'Destination Earth' 'You are the hero of earth!'   # WON 250/250 max score
play easter 'easter/EASTER.D$$' 'Heather'\''s Easter Egg Hunt' 'CONGRATULATIONS YOU HAVE WON THE GAME!'   # WON 12/12 max score; win is printed text only (no WinGame action), game continues after it
play eighty 'eighty/EIGHTY.D$$' 'Around the World in Eighty Days' 'Congratulations!'   # WON 16/56 score = days taken; 16 is the minimum (Dijkstra over room points), via carpet from Karachi
play electra 'electra/ELECTRA.D$$' 'Electrabot' 'You saved your creator!!'   # WON 100/100 max score; pure weapon-combat game
play elf20 'elf20/ELF.D$$' 'The Elf'\''s Christmas Adventure' 'Congratulations and thank you for playing the Elf'\''s Adventure'   # WON 250/250 Suspected AGiliTy deviation: 'enter mirror' at the ice door (room 27) re-fires CMD17 (?Pre
play elfquest 'elfquest/ELFQUEST.D$$' 'Elf Quest' '***** You have won! *****'   # WON 2290/2795 crown-room win (not the magic-word cheat ending); score is dynamic (counts things present/
play eli 'eli/ELI.D$$' 'Escape from the ELI' '***** You have won! *****'   # WON 113/133 win by taking the ELI certificate; remaining 20 pts are visibility-based (doctor note used
play escape 'escape/ESCAPE.D$$' 'Escape from Prison Island' '***** You have won! *****'   # WON 145/145 max score; yes/no prompts answered with a y line
play first 'first/first.d$$' 'My First Stupid Game' 'you have won the game'   # WON 5/5 max score; random bladder explosion (Chance 1%) is turn-count sensitive, one spare turn av
play ggollek 'ggollek/GGOLLEK.D$$' 'Ggollek I - The Dissolution' 'You have completed GGOLLEK I'   # WON 180/180 max score; first command after start is a no-op turn (look added)
play ghosttwn 'ghosttwn/GHOSTTWN.D$$' 'Ghost Town' 'You have won this game'   # WON 284/296 Win room 89 text; 100-unit carry limit forces leaving 12 pts (six gun, skillet, spitoon, p
play gigantic 'gigantic/GIGANTIC.D$$' 'Secrets of the Gigantic' '***** You have won! *****'   # WON 140/140 Treasure room 37 WIN; flashlight must be turned on
play gknoll 'gknoll/GKNOLL.D$$' 'Grassy Knoll' 'you'\''ve got a date next weekend with Dana'   # PARTIAL 710/715 No WinGame; best ending (theater + jail with Dana), plus hankerchief (+50) and the woman's name (+50). The return goes via the Triple Underpass to dodge the random arrest checks. Hospital branch (+100 for Jackie) loses the theater's 500; the cooler (+55) swaps with Dana. 715 is the sum of all point sources, not reachable in one game.
play gothic 'gothic/GOTHIC.D$$' 'New England Gothic' '***** You have won! *****'   # WON 255/265 Immense treasure (10) stays in the sea chest: open chest is caught by a game command that 
play grail 'grail/GRAIL.D$$' 'The Misadventure of the Holy Grail' '***** You have won! *****'   # WON 9928/10000 Grail=10000; CMDs 2-5 add/subtract random points every turn, so final score is a determini
play hardest 'hardest/HARDEST.D$$' 'The World'\''s Hardest Adventure' 'Thank you for playing THE WORLD'\''S HARDEST ADVENTURE!'   # NOWIN 80/450 Annoyware joke game with no WinGame; every route dead-ends (tiger pit or dig/fog area, tra
play helvera 'helvera/HELVERA.AGX' 'Helvera, Mistress of the Park' 'You have now completed HELVERA'   # WON 500/500 All seven snooker balls on the table turn it into the altar (win fires on the turn after t
play highe 'highe/HIGHE.D$$' 'Highe' 'You managed to survive every evil creature in the game'   # WON 110/110 One blank line for HIT ANY KEY. Bills leave on the first command in the hallway while carr
play hobbs 'hobbs/HOBBS.D$$' 'Sir Ramic Hobbs and the High Level Gorilla' '***** You have won! *****'   # WON 163/163 max score
play holmes 'holmes/HOLMES.D$$' 'The Casebook of Sherlock Holmes' 'Your score is 1800 (out of 1800 possible)'   # WON 1800/1800 Master's Edition casebook of 18 cases, 100 each, played in sequence; no WinGame, so it end
play hotel 'hotel/HOTEL.D$$' 'Hotel Notell' '*** Congratulations.  You have won the game. ***'   # WON 200/200 jail -> robe swap -> Mayor's diary -> evidence to Eve; needed the SendAllToRoom worn-item fix (token.c 1051). A 'z' absorbs the turn the Sergeant's return eats
play hurry 'hurry/HURRY.D$$' 'Hurry! Hurry! Hurry!!' 'Congratulations!  You have won the game.'   # WON 430/450 Shoot the balloon down with the slingshot, then handcuff Boffo (needed the FIRE ... AT fix in parser.c)
play jubilee 'jubilee/JUBILEE.D$$' 'Jubilee Road' '***** You have won! *****'   # WON 23/23 Random NPC timing (Vic, charity shop, Craig) handled by fixed waits for the deterministic 
play justin 'justin/Justin.d$$' 'Kill Justin' 'The laser blast completely disintegrates Justin! You win!'   # WON 50 Max Score is 0 (no defined max); author's 6-turn 50-point win via secret room laser pistol
play klaus1 'klaus/KLAUS1.D$$' 'Klaustrophobia 1' 'Well, you finally made it to LA'   # WON 500/500 Full 500 points. Yes/no and key prompts read single characters, so key prompts are blank l
play klaus2 'klaus/KLAUS2.D$$' 'Klaustrophobia 2' 'Use the name START2 to restore the file'   # NOWIN 0 The game starts in the Restoration Room, which has no exits and no commands; the only way 
play klaus3 'klaus/KLAUS3.D$$' 'Klaustrophobia 3' 'Use the name START3 to restore the file'   # NOWIN 0 Same as part 2: it starts in the Restoration Room and needs START3, which INTER2.EXE made 
play klinrpg 'klinrpg/KLINGON.D$$' 'In the Year 2366' '***** You have won! *****'   # WON 15/15 max score; has a real win (room 18)
play lake 'lake/LAKE.D$$' 'LAKE Adventure' 'THE END.'   # WON 750/750 Full score incl. fart (+1) and xyzzy/Colossal Cave detour (+1, exit via grate). Ending is 
play lostinsp 'lostinsp/LOSTINSP.D$$' 'Lost in Space - Dr. Smith Goes Home' '***** You have won! *****'   # WON 1/1 Projector off for launch; no space creature appears with this RNG sequence. Two key lines 
play lottery 'lottery/LOTTERY.D$$' 'Lottery' 'YOU ARE RICH!'   # WON 109/115 no WIN flag; win = Payoff Room victory text then quit; 6 pts unattainable together under 1
play lsmansion 'lsmansion/MANSION.D$$' 'The Lost Stone Mansion (demo)' '***** You have won! *****'   # WON 693/888 Demo WIN room 18. 888 unreachable: small marble (100) never placed, zombie never spawns (C
play lsmansion11 'lsmansion11/MANSION.D$$' 'The Lost Stone Mansion 1.1' '***** You have won! *****'   # WON 9890/12000 WinGame via vault pyramid; leopard respawns randomly, shoot with "fire crossbow to leopard
play lstdm15 'lstdm15/LOST.D$$' 'Lost Gold' 'You have found your way thru the Shareware Version'   # WON 0/0 Shareware v1.55 has no scoring (Max Score 0); its end is END room 100 "CONGRATULATIONS". B
play mhpquest 'mhpquest/Quest.d$$' 'Quest for the Magic Healing Plant' 'Well Done! You have saved Crystal'\''s life.'   # WON 140/140 max score; route checked against bundled Quest.agt source
play mmurder 'mmurder/MMURDER.D$$' 'Mop and Murder' '***** You have won! *****'   # WON 0 Max Score 0 (no scoring). After Katz answers, his arrival scene and question repeat every 
play myopia_1 'myopia_1/MYOPIA.AGX' 'Myopia' '***** You are reconciled to yourself and your role in life. *****'   # WON 0/0 No scoring (max 0); win text is a message, game then continues in Victory room. Many key p
play nmr1 'nmr1/NMR.D$$' 'Adventures in NMR' '***** You have won! *****'   # WON 400/400 max score
play nmr2 'nmr2/NMR2.D$$' 'Adventures in NMR II' '***** You have won! *****'   # WON 400/400 max score; BUG: hostile-creature messages print an empty name ("The  seems to be getting a
play odieus 'odieus/QUEST.D$$' 'Odieus'\''s Quest for the Magic Flingshot' 'Buried among his various treasures is your precious flingshot'   # WON 150/150 Two blank lines for intro menu + key prompt; bean/banana disambiguation answered with colo
play oklib 'oklib/OKLIBCON.D$$' 'Oklib'\''s Revenge' '***** You have won! *****'   # WON 100/100 Full score. The red vial comes from walking nw, se, nw around the Great Hall. Drop the cym
play ovanpelt 'ovanpelt/VANPELT.D$$' 'Orientation to Van Pelt Library' '***** You have won! *****'   # WON 20/100 has a real win (WIN room 68 Narrow Aisle); score counts only visible point nouns, so only 
play patzer1 'patzer1/patzer.agx' 'The Adventures of Peter Patzer' 'YOU WON THE GAME !!'   # WON 215/215 max score; (side note: exec.c:1151 make_parserec(...,tmpcreat) discards result so hostile 
play pearl 'pearl/PEARL.D$$' 'Quest for the Black Pearl' '***** You have won! *****'   # WON 385/400 Classic file-order scan runs the clock rules twice on get/put/read/turn, so the route dies once at the volcano (ash) and falls into the Coral Formation after the pearl to catch the 8 pm helicopter. Magic words (ykkviz/xanord/wresto/zivkky) never fire their CMDs in AGiliTy (all on DUMMY_V
play philip 'philip/PHIL.D$$' 'The Battle of Philip against the Forces of Creation' '***** You have won! *****'   # WON 70/70 Two-death route: scroll gives resurrection; self-impale with sword frees Cindy; blend 7 in
play pilot 'pilot/PILOT.D$$' 'The Pilot' 'C O N G R A T U L A T I O N S'   # WON 200/200 Win room 47 (no WinGame action; game says GAME OVER after congratulations). Timer messages Since SendAllToRoom leaves worn things worn, the candy stays in the worn pocket: 'remove candy from pocket'.
play pork 'pork/PORK.D$$' 'PORK I' 'You have completed your quest in PORK I'   # WON 160/160 From PORK.SOL; 8x "fire collector" shifts the RNG so the tax-collector fight is won; wine 
play pork2a 'pork2a/PORK2.D$$' 'PORK II' '***** You have won! *****'   # WON 100/100 FILL ESCALATOR -> PUT GASOLINE redirect works after the expand_redirect pre-1.5 fix (metacommand.c)
play portal 'portal/PORTAL.D$$' 'The Star Portal' '***** You have won! *****'   # WON 420/400 Random portal lever; push counts tuned to seed. Drop+get trash for its 10 pts (first get m
play pp20 'pp20/PASTOR.D$$' 'Pastoral Pitfalls' '***** You have won! *****'   # WON 505/500 Win = QUIT in End of the Day after the 8 PM council. Score exceeds max because CMD 236 re-
play property 'property/SCHOOL.D$$' 'Lost Property' 'allows you to leave school 4329 microseconds early'   # WON 140/150 win triggers when score reaches 150 (halo seen in Heaven); final tally then prints 140/150
play recovery 'recovery/RECOVERY.D$$' 'The Game of Recovery' 'A happy feeling swells inside you.  You are free.'   # WON 660/780 No WinGame; end is the Road room description. Score peaks at 780 at Mountain Pass and drop
play reruns 'reruns/RERUNS.D$$' 'Reruns Again' '***** You have won! *****'   # WON 133/133 Four waits before the last channel-4 trip: without them the TV is left on static and touch
play ring 'ring/RING.D$$' 'Der Ring des Nibelungen' '***** You have won! *****'   # WON 315/315 max score
play spatent 'spatent/SPA.D$$' 'The Spatent Obstruction' 'YOU HAVE WON THE GAME. Congrats'   # WON 217/254 Win via turn dial (CMD 25) after "sign name" (header-only noun fix). 217 is the ceiling: 37 pts sit on items the route must consume (tickets, money, battery, soda, fish)
play squyn15 'squyn15/SQUYNCH.D$$' 'The Squynchia Adventure' 'You have been Squynched.'   # WON 250/250 Full score. Uses the original "climb up the tree" / "climb down tree" (needed the pre-Magx verb-prep reparse fix in parser.c)
play stiffy2 'stiffy2/STIFFY.D$$' 'The Incredible Erotic Adventures of Stiffy Makane' 'You have won the game.'   # WON 100/100 max score
play susan 'susan/SUSAN.D$$' 'Susan' 'You have managed to score with Susan!'   # WON 100/100 max score
play tarot 'tarot/TAROT.D$$' 'The Books of Tarotia - Book 1' '***** You have won! *****'   # WON 160/30 All PlusScore+room points (160); header Max Score 30 is wrong in game data. Faerie arrival
play tempest 'tempest/TEMPEST.D$$' 'The Tempest' '***** You have won! *****'   # WON 980/930 Keg/plank/vines bridge the quicksand; book maze is random until Chap. 5 (U to contents); r
play the-game 'the-game/THE-GAME.D$$' 'Whatever We Decide to Call This Game' 'Score: 37  Moves: 162'   # PARTIAL 37/50 No solution file; derived from dump. Win needs 50 points, but every chop-bushes variant only does ChangePassageway <dir> 0 (no exit into the Shrine), so the pot plant, toilet guard and brass key points are unreachable: a game-data bug.
play therift 'therift/RIFT.D$$' 'The Rift' 'THIS GAME NEEDS TO BE REGISTERED'   # NOWIN 12/39 Shareware trial: CMD 24 EndGame on entering room 21 (Hallway), which is the only way to th
play tossed 'tossed/TOSSED.D$$' 'Tossed into Space' '***** You have won! *****'   # WON 1/1 Parody re-skin of lostinsp; same command script wins unchanged
play vita 'vita/VITA.D$$' 'Murder at the Folkestone Inn' '***** You have won! *****'   # WON 215/235 all rooms visited except the END room; remaining 20 pts are immovable nouns that only coun
play wanderer1 'wanderer1/DARKEST.D$$' 'The Black Wanderer 1 - The Darkest Road' '***** You have won! *****'   # WON 100/100 Full score; "say" (not "talk") for MAJIK/WARNING/EVIL; mask must be hidden to leave the Gu
play wanderer2 'wanderer2/UNBORN.D$$' 'The Black Wanderer 2 - The Unborn One' '***** You have won! *****'   # WON 100/100 spider route (keycode door, flybox, spinner, web+adhesive); "speak shroud" (not talk) for 
play wanderer3 'wanderer3/DREAD.D$$' 'The Black Wanderer 3 - Twas a Time of Dread' 'Legion is no more upon the face of the land.'   # WON 100/100 No WinGame: the ending Msg is followed by KillPlayer (decline resurrection); die at room 3
play weekend 'weekend/WEEKEND.D$$' 'Weekend Survival' '***** You have won! *****'   # WON - choose-your-path game with no score (max 0); shortest path to the winning speech
play wizcastle2 'wizcastle2/CASTLE2.D$$' 'The Wizard'\''s Castle' '***** You have won! *****'   # WON - no score (max 0); boy route
play wok 'wok/wok.d$$' 'Sir Ramic Hobbs and the Oriental Wok' '*** Congratulations.  You have won the game. ***'   # WON 55/55 Vial forms: biff fence, compress via armour foot, vi+drink, grep, pwd
play xanth 'xanth/XANTH.D$$' 'A Journey into Xanth' '***** You have won! *****'   # WON 126/126 Eat bread before move ~90 (hunger death at Cnt6=100); river crossings rely on fixed RNG; o
play zanfar 'zanfar/ZANFAR.D$$' 'Zanfar' '***** You have won! *****'   # WON 550/550 All 34 treasures carried (rucksack worn to dodge weight limit); turn carkeys in car (room 
play dragons 'dragons/DCL.D$$' 'Dragons in Chocolate Land' 'I will not forget.'   # PARTIAL 275/319 Every PlusScore event (xyzzy, licorice rescue by the dragonet, chocolates, sandcastle, pendant). The game has no WinGame: the Council Room is unreachable and the only EndGame is refusing the Council; the other 50 are Eclipse presence points, left behind after ride eclipse.
play fable 'fable/FABLE.D$$' 'A Fable' 'T H E      E N D'   # WON 75/75 max score; ending is a final room with THE END text (no WinGame)
play mst3k2 'mst3k2/MST3K2.D$$' 'MST3K - A Fable' 'Congratulations.  You have won the game.'   # WON 75/75 max score
play detect13 'detect13/DETECT.D$$' 'Detective' '***** You have won! *****'   # WON 355/355 max score
play mst1agt 'mst1agt/MST3K1.D$$' 'MST3K - Detective' 'Congratulations. You have won the game.'   # WON 355/355 max score
play soggy 'soggy/SOGGY.D$$' 'Shades of Gray' 'YOU HAVE WON THE GAME'   # WON 990/1000 same script as the 1997 release (which scores 991)
play cosmosrv 'cosmosrv/COSMOS.D$$' 'CosmoServe' 'Your score is 1001 (out of 1000 possible)'   # WON 1001/1000 Full route: password puzzles, forum downloads and conferences, shop, pizza, VR, theatre/casino, hotel, skydive, doctor, duct virus, endgame.
play cosmos97 'cosmos97/COSMOS.D$$' 'CosmoServe 1997' 'Your score is 1000 (out of 1000 possible)'   # WON 1000/1000 Full route; the timeline runs about an hour later than the 1993 release (Shrieker conference at 8:00, adventure after midnight).
play apprenti 'apprenti/APPRENTI.D$$' 'Apprentice' 'grand wizard king of New Dardhek'   # WON 3/83 author-described basic route (mirror destroyed, WinGame); score is carried-treasure based and the street of thieves robs you; grand ending (dream/blue flower) not pursued
play firstadv 'firstadv/FIRSTADV.D$$' 'Colossal Cave - The First Adventure' 'conquering adventurer'   # WON 315/350 full cave-closing endgame; throw-emerald troll toll and unvisited extras account for missing points
play mdthief1 'mdthief1/THIEF.D$$' 'The Multi-Dimensional Thief' 'just beaten the game'   # WON 18/50 
play hugecave 'hugecave/HUGECAVE.D$$' 'Adventure in Humongous Cave' 'You have collected 7 treasure(s) so far'   # PARTIAL 125/1000 7 of 37 treasures (silver, nugget, coins, pyramid, rug, chest, diamonds); dwarves killed with the axe. The jewelry room is cut off by a two-way ChangePassageway (likely original behaviour).
play clause 'clause/CLAUSE.D$$' 'Sanity Clause' 'You pick up the rock salt.'   # PARTIAL 4/18 locations: Queensland, Philippines, the Clause house, Singapore, with the side trips on the way. Stops at St Paul Rock: Sugarloaf needs the old rope from Trader Joe's (off Russia), so trip 1 needs replanning. No solution available.
play library 'library/LIBRARY.D$$' 'Library' '***** You have won! *****'   # WON 300/300 max score
play toho 'toho/TOHO.D$$' 'Toho Academy' 'Congratulations.  You have won the game.'   # WON 35/333 shortest winning route (optional rescues/scoring skipped); random encounters, script is RNG-sensitive
play hou2hou 'hou2hou/HOU2HOU.D$$' 'House 2 House' 'Wow you have finished the game'   # WON 455/480 Script has timing-sensitive waits for random events; two "score" commands shift RNG past the turn-30 shareware cutoff
play cercla 'cercla/CERCLA.D$$' 'Cercla' 'triumphed over the forces of chaos'   # WON 390/410 "throw water" wins from anywhere (unconditional metacommand in game data); script takes the intended full route
play tsquared 'tsquared/TSQUARED.D$$' 'TimeSquared' 'honored member of the timeline'   # WON 500/500 full score, best ending; timing/RNG sensitive (watch checks and waits matter)
play joh 'joh/JOH.D$$' 'Jack of Hartz' 'YOU HAVE RESCUED PRINCESS ZANDRIA'   # WON 100/100 full score
play arthur 'arthur/ART.D$$' 'Sir Arthur' 'No wedding for you'   # WON 90/90 WinGame banner fires on final "score"
play alchemist 'alchemist/ALCHEMST.D$$' 'Castle of the Alchemists' 'and to all a good night!'   # WON 1000/1000 (102 of 117 locations). Thief tamed with the chest gift; nymph, leprechauns and good witch kisses/gifts; three Hydra amulets and the eight crown jewels (spent on the Hydra by design; the crown replaces them); Abaddon kills the witch doctor; Black Death kills the Hydra; a post-Hydra tour (harpy, python, manticore, gnome, giant, roc, chimera...) banks the rest at the Main Entrance; crown picked up again before the gazebo; crown, robe, scepter; salohcin.
play sirguy 'sirguy/GALLANT.AGX' 'Sir Guy Gallant and the Deadly Warning' 'Sir Guy takes his evidence of the Barons'   # WON 10400/9650 full route; final score exceeds stated max (game scoring)
play mule 'mule/MULE.D$$' 'Space Mule' 'interior of the shuttle to your home world'   # WON 150/200 skip marker typed offset (the game adds the normal-course offset); the win room ends the game before the shuttle bonus rules run
play labyrint 'labyrint/LAB.D$$' 'The Deadly Labyrinth' 'Remember, remember the pain'   # WON 120/120 food regenerates health only after open foodpouch
play mars 'mars/MARS.D$$' 'The Pyramids of Mars' '***** You have won! *****'   # WON 105/105 max score. Needs classic file-order command scan (ANY CMDs between lever CMDs). Ring charge drains twice per move, so the 2nd courtyard visit uses the mummy wrappings
play shifter 'shifter/!SHIFTER.D$$' 'Shape Shifter Adventure' 'Your the winner!  I hope you enjoyed'   # WON 420/420 uses "get car in car" / "get truck in truck"
play oceana 'oceana/OCEANA.D$$' 'Oceana' 'You have won the game.'   # WON 300/300 Full route. The hangar's yes/no prompt reads the next line as its answer and that line also runs as a command, hence the yes after e.
play tark 'tark/TARK.D$$' 'The Adventure of Tark Simmons' 'With a soft trill of delighted freedom'   # WON 50/50 max score (final screen prints 0 as the ending moves the manacords away); spirituality 95/100
play tarab_sw 'tarab_sw/TARABITH.D$$' 'Escape from Tarabithia' 'successfully over come all the hazards'   # WON 200/200 shareware 75-turn EndGame skipped by game-logic ordering (earlier any-command ends turn 75); one deliberate death to get back to ship
play storms 'storms/STORMS.D$$' 'Storms I' 'The (Final) End.'   # WON 88/120 best ending; deliberate wrong alarm number to fetch black key, wand teleport out
play witch 'witch/WFINDER.D$$' 'Witchfinder' 'slight tingling sensation'   # PARTIAL 34/310 Locket, butler, silver key, secateurs, mallet, cellar chest/sword, ladder, wombat. Stops at the Cosy Burrow: exit hits the generic refusal before the game's own burrow exit (see STATUS.md).
play tamoret 'tamoret/TAMORET.D$$' 'Tamoret' 'Your score is 140 (out of 500 possible)'   # PARTIAL 140/500 Cross, dog grave, vault, werewolf, sheriff cell, pigeon/statue, coffin ring; forest, lab and boat dock not attempted.
play wraith 'wraith/WB.D$$' 'Wraith Blaster' 'Congratulations.  You have won the game.'   # WON rank 762 (Master), 30366 credits. One fire laser while docked makes the first flight survivable; rarities Pleasant Valley 22 -> Roosbahl 175 to ~14000; disintegrator + Class 4 shield, 36 rounds of shooting the best ship in Roosbahl orbit for rank; trade to just over 30000 (under 32767); Keenobate Park wins.
play querido 'querido/QUERIDO.D$$' 'Querido' 'U realiseert zich verheugd dat uw rechtmatig eigendom'   # WON 105/100 Dies once to Malwin (fixed RNG), resurrects, returns and wins; score exceeds max because the game re-awards 5 for the second river crossing
play sherwood 'sherwood/SHERWOOD.D$$' 'Adventures in Sherwood' 'killed the  Sheriff of Nottingham'   # PARTIAL 45/300 Five kills (bridge, drawbridge and tax guards, tax collector, the Sheriff); Friar Tuck heals. Win (Marion to the E-W passage) needs the long sword, but the iron-key detour (cave, room 208) pushes the town crossing past nightfall, when the patrol in the guard's day room (157) captures you.
play sos 'sos/SOS.D$$' 'Son of Stagefright' '***** You have won! *****'   # WON 19850/19900 Full route ending with the reclaim given to the genie. The one deliberate fall through the floor north of the stage (-50) is the only way found to get the chest onto the curtain counterweight while the curtain is down.
play tja 'tja/TJA.D$$' 'The Jeweled Arena' '*** Congratulations.  You have won the game. ***'   # WON 240/300 All four chapters. Missed: chapter 1 stones game and buy boy, open box, read star, and a bonus that depends on chapter 1 flags.
