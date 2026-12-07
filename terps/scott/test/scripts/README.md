# Command script replays

`make -f Makefile.headless scriptcheck` (from `terps/scott`) plays each command
script in this folder through `scott_hl` on every image of its game in
`../formats/games/` and compares the transcript with a hash in `scripts.tsv`.
455 replays, about ten seconds.

Where `formatcheck` shows that the loaders still produce the same tables, this
shows that the interpreter still does the same things with them: the parser,
the action engine, the game-specific code and the text output, over whole
playthroughs and on every platform's wording of the game.

## What is compared

The transcript is game text, so only its SHA-256 and line count are kept. To
see what changed, save the transcripts of two builds and diff them:

    test/scripts/run_script_tests.py --save /tmp/before
    test/scripts/run_script_tests.py --save /tmp/after --hl <other scott_hl>
    diff -r /tmp/before /tmp/after

`--list` prints how each replay ends, `--bless` rewrites the hashes. CheapGlk's
"Glk library error" lines (window calls it cannot honour) are dropped before
hashing.

`scott_hl` forces the fixed-seed random generator (see `../README.md`), so a
replay is repeatable.

## The old random numbers

The plain-named scripts (see below) were written in the app with the
Determinism option on, when that meant `srand(1234)` and the C library's
`rand()`. In February 2026 the interpreter got the generator of Glulxe
instead. Which turn the bell tolls on in The Count, when Banner turns into the
Hulk, where a ship attacks in Seas of Blood: all of that is decided by the
random numbers, so a script written for the old ones wanders off with the new.

For the scripts listed as `OLD_RANDOM` in `run_script_tests.py` the runner
therefore sets `SCOTT_OLD_RANDOM`, and `scott_hl` hands the interpreter the
numbers of old (`../old_random.c`; a test build only, the app is not changed).
Those are the scripts that play to the end that way: `hulk`,
`hulk-uk`, `robin-of-sherwood`, both `seas-of-blood`, `the-count`, `the-count-ti99`, `bunyon-the-count` and `waxworks`. The
other plain-named ones do as well or better with today's numbers, some because
they were written later, some because they have been adapted since.

## How a script is read

One command per line. Three things are not commands:

- **Start-up keys.** What a release asks before the first prompt (the menu of
  a compilation disk, "restore a saved game?") is answered by the runner, from
  the manifest row and from the optional fifth column of `scripts.tsv`, so the
  script itself starts at the first command. The TI-99/4A images need `_N`.
  With `_Y` the runner answers yes to the restore question and the script's
  first line is the save file's name, read from this folder (the runner runs
  with this folder as its working directory). That is how `cave2` is played:
  Colossal Cave part 2 only starts from a CAVE1 save. The chain is
  `cave1-sign.glksave` (CAVE1 at the sign room) -> in CAVE2 take the chest at
  r17 (`w e`, `get treasure`) and `d n d` to its sign room -> `cave1-chest.glksave`
  -> `cave1-master` restores that in CAVE1, deposits all 15 treasures, waits
  for the cave to close (a 2% per-turn event, padded with `look`) and saves
  `cave1-closed.glksave` -> `cave2` restores it and says `blast`. The three
  `.glksave` files are committed fixtures. fiad-cave2-v2 cannot be restored
  from a cave1-v2 save (39 rooms against 91, so the save fails validation).
- **Key pauses.** The runner sets `SCOTT_SCRIPT_KEYS`, which makes CheapGlk
  answer a `<HIT ENTER>` pause from the script as the app would. A pause
  swallows the whole next line, so a command that pauses is followed by an
  empty line. On a release that does not pause there, the empty line is an
  empty command ("Huh?") and costs no turn; that is what lets one script run
  on every release.
- **Idle turns.** Where a script has to wait, `LOOK` takes a turn and
  `INVENTORY` does not. German Gremlins has no `LOOK`; `laufen`, which it does
  not understand, takes a turn all the same. Spanish Gremlins has `mirar`;
  a word it does not understand takes no turn there.

Seas of Blood's dice are thrown by timer and key events, which CheapGlk does
not have. `scott_hl` is built with `AUTOWIN` (`games/seas_of_blood.c`), as the
app was when the two scripts were written: a battle is won without a roll, and
takes only the `<HIT ENTER>` before it. So the dice code itself is not run
here.

## The scripts

Two sources. The plain names were written by hand in Spatterlight for one
release of each game, before the random generator was replaced. The `bunyon-`
ones are the walkthroughs that come with Bunyon 0.3 (`bunyon-0.3/scripts`),
written for the TI-99/4A releases; they also win on many of the others.
`gremlins-german` is the walkthrough on the C64-Wiki page
(c64-wiki.de/wiki/Gremlins_–_The_Adventure).
`knight-ironheart` was worked out from the game's own action table. So were
`savage-island-1`, `savage-island-1-us` and `savage-island-1-ti99`, with the
interpreter's random draws traced turn by turn: every turn costs a fixed
number of draws, and
`hold breath` costs one more without doing anything else on dry land, so a
`look` or a `hold breath` in the right place moves the hurricane's 5% death,
the bear and the raft's landing to other turns.

`gremlins-german-verb-first` is that walkthrough again with the verb moved to
the front of every command: `gehen nach unten` for `nach unten gehen`,
`holen saebel` for `saebel holen`, and `lass saebel fallen` and
`fallen lassen saebel` in turn for `saebel fallen lassen`. The game's
own examples have the verb last, but the original takes it in either place
(the ZX Spectrum release in MAME: `holen saebel`, `angreifen gremlin`,
`gehen nach oben`, `lass saebel fallen` and `fallen lassen saebel` all do what
the verb-last forms do), and so does the interpreter (`CommandFromStrings()`
in `scott_parser.c`). So besides its own hashes this script
has a second check (`SAME_AS` in `run_script_tests.py`): apart from the lines
that echo the commands, its transcript has to be that of `gremlins-german` on
every image. A command that is understood in one word order only fails the
test by name, and `--bless` does not get it past that.

`gremlins-spanish-filler` is the Spanish walkthrough again, for the parser's
Spanish word lists (`SpanishSkipList` and `SpanishDelimiterList` in
`scott_parser.c`). Every noun has a filler word or two before it
(`coger la espada`, `ir hacia la puerta`, `matar a los gremlins`,
`soldar una de las chapas`), some commands begin with `ahora`, and two or
three commands at a time share a line, joined by `y`, `luego`, a comma, a
full stop or a semicolon in turn. It uses every word of both lists and has to
win as `gremlins-spanish` does. `soltar tubo`, which the game refuses there,
ends its line: a refused command drops the rest of the line.

A replay that does not finish is still deterministic, and that is all a
regression test needs, but it covers less of the game.

| script | ends | notes |
| --- | --- | --- |
| `adultadv` | quit | the Fiad adult adventure has no win and no treasures, so the script ends on `quit` |
| `adventureland` | won, all 15 | the Bunyon route made portable: empty lines after the genie, `scream bear`, `unlock door`, the mud picked up twice |
| `adventureland-c64` | won, both | the C64 release has no tunnel before the bees and no endless corridor, so two moves fewer |
| `adventureland-sampler` | won | the Mini-Adventure Sampler: the rubies under the stump (chop the cypress with the keys in hand), the fruit in the grove, and the ox, which `say bunyon` in the bog sends to the grove together with the axe. The keys stay in the bog: only empty hands can `swim` out |
| `antica-grecia` | won | the Italian Perseus and Andromeda: `perseus-and-andromeda` put into Italian word for word |
| `arrow-of-death-1`, `-2` | won | all 9 and all 8 |
| `bunyon-adventureland` | won, both | `make holes` added after `get bees`: with the fixed seed they suffocate otherwise |
| `bunyon-ghost-town` | won, all 4 | the script takes far more turns than the bonus allows for, and counters have no floor: the bonus score is -81 on the TI-99/4A and -93 elsewhere |
| `bunyon-golden-voyage` | won, both | the TI-99/4A images |
| `bunyon-golden-voyage-c64` | won, both | the C64 Adventure Pack and the `.dat`. A `look` after `remove mask`: the blinded Cyclops steps on the player 45 times in 100 on each turn spent beside him, and with the shared script's draws he does. One turn more moves the roll |
| `bunyon-mission-impossible` | won, all 12 | the saboteur dies one room earlier with this seed, so the detour to find him is shorter |
| `bunyon-mystery-fun-house` | won, all 4 |  |
| `bunyon-pirate-adventure` | won, both | TI-99/4A only; the other releases differ. A `look` after `give rum` and a `wait` before `set sail`, for the pirate and the tide |
| `bunyon-pyramid-of-doom` | won, both | the TI-99/4A images. `get glove` added in the two places where it slips off |
| `bunyon-pyramid-of-doom-c64` | won | the Adventure Pack menu entry 8, where the glove slips off in the hallway (a `get glove` there) and `get key` twice would leave the large key in hand instead of the tiny one that opens the coffer: one `get key` takes the tiny one |
| `bunyon-pyramid-of-doom-dat` | won | `bunyon-pyramid-of-doom-c64` with four `look` before the last `wear glove`: the glove slips off one turn in ten, and here it did so as it was put on at the coffer, leaving the poison needle. The extra turns move the roll |
| `bunyon-savage-island-1` | dead | random nearly every turn: the hurricane and the bear |
| `bunyon-savage-island-2` | won, all 9 |  |
| `bunyon-strange-odyssey` | won, all 13 | an empty line after each `touch plastic`: the S.A.G.A. releases pause there |
| `bunyon-the-count` | won, all 3 | The two TI-99/4A images and the `.dat`. Old random numbers: with today's it is lost, the bell and nightfall coming on other turns than the script expects |
| `bunyon-voodoo-castle` | won, all 3 |  |
| `burglars-adventure` | won | |
| `cave1-master`, `cave1-master-v2` | closed | CAVE1 stores all 15 treasures; the cave closes and a save is the fixture the `cave2` chain needs (see above) |
| `cave2` | blast | restores that fixture, then `blast` |
| `circus-c64`, `-zx` | won, all 6 | the solution of Jacob Gunness (solutionarchive.com) as written. The seal of the C64 release is a sea-lion on ZX, so one command differs |
| `days-eden`, `doors-eden` | quit | no win exists in either Fiad game (0 treasures); the script ends on `quit` |
| `claymorgue` | won, all 28 | the Atari v3.9 image is not among them; it has `claymorgue-atari` |
| `claymorgue-atari` | won, both | the Atari v3.9 image and the `.dat`. `claymorgue` with two `look` before `look battlements`. Not a different game: the 45% daemon that drops a brick on the can is a roll, and on these all three bridge throws miss with the shared script's draws. Two extra turns move the rolls |
| `desert-adventure` | won | |
| `escape-from-pulsar-7`, `escape-from-pulsar-7-c64` | won, all 8 | the solution of Jacob Gunness as written. The C64 release has no watch to drop; its script looks around instead, which takes a turn and so keeps the dust in the air vent (one chance in ten a turn) from choking the player |
| `feasibility-experiment` | won, all 3 | the two C64 images and the `.dat`. The C64 original whispers "HURRY-DO NOT FAIL!" on two more turns late in the game, its decrement taking a counter from 0 to 255; here it goes to -1 as everywhere else |
| `feasibility-experiment-zx` | won, both | the ZX releases carry five things, the C64 six. So the can is fetched after the brazier trip (a second walk to the kitchen), the amulet is left in the ice vault on the way and taken out again for `pray` (which needs amulet and diamond in hand), the spear stays in hand for the dragon, and nothing else is carried a step further than it has to be |
| `gamma-world` | won | the suit is left on the cliff for the jump and fetched back with the plane; the ox-fish is hit with the rock on the turn after entering its cave; the burning branch lasts only a few moves |
| `ghost-king` | won | after the CASA solution |
| `golden-baton` | won, all 3 | the two C64 images and the `.dat`. The ZX releases have `golden-baton-zx` |
| `golden-baton-zx` | won, all 4 | the ZX releases carry at most five things, worn ones included. With the helmet on, the mirror is "too much" and the Gorgon turns the player to stone, so the helmet comes off (`remove helmet`, `drop helmet`) before `get mirror` |
| `gremlins` | won, all 6 | English only; the "alternate" ZX release and a Z80 snapshot of it have `gremlins-alternate` |
| `gremlins-alternate` | won, both | `drop bottle` before `join pipe`. A bug in that release: the plastic pipe has lost its word PIPE and action 191 its drop, so the half-inch pipe stays carried and undroppable, and `go pool` refuses while it is held. The swap with the bottle leaves it in the room instead |
| `gremlins-german` | won, all 4 | C64 and ZX. Changed from the wiki: `holen` for `nehmen`, which the game does not know; `anzeige` for `ladentisch`, which only the C64 knows; `taste druecken` once more at the pool; `laufen` for the waits |
| `gremlins-german-verb-first` | won, all 4 | the same commands with the verb first; has to play out as `gremlins-german` does |
| `gremlins-spanish` | won, all 5 | C64 and ZX. The English script put into Spanish word for word, but: the camera button is pressed as soon as the gang is at the pool, and `mirar` for the waits |
| `gremlins-spanish-filler` | won, all 5 | the same commands with Spanish filler words before the nouns and several commands on a line |
| `hulk` | won, all 18 | old random numbers. The UK C64 and ZX images have `hulk-uk` |
| `hulk-uk` | won, all 5 | old random numbers. The UK C64 and ZX images and the `.dat`, which stop for a key after more of the changes into Hulk and back into Banner than the US ones, so a command was swallowed as the key and the player wandered off into limbo: fifteen empty lines more, put where the game stops |
| `james-bond` | won | |
| `knight-ironheart` | won | TI-99/4A home-brew (M. Weiand, Tex-Comp 1984). The full ending: the princess and the bag of diamonds, then `say yes`. No random event fires on the way; the open trapdoor and the sandstorm could |
| `marooned` | won | the repaired database (`dat-marooned-repaired`), not the original, which cannot be won. Take and drop exist only as actions for the things that need them. The parachute is dropped in the air to be able to swim; the batteries go into the flashlight on the first beach, before they get wet; DIG wants `with hands`, CHOP `with cutters` or `with chisel`; `go w` before digging between the trees; the ruby shows up in the hut after a flash of red light |
| `miners-adventure` | won | |
| `perseus-and-andromeda` | won, all 8 | C64 and ZX. The solution of Jacob Gunness (solutionarchive.com) as written |
| `robin-of-sherwood` | won, all 8 | old random numbers. Dawn breaks when the 18 turns of the night are over; it used to break as soon as Robin left the castle, when a counter of 0 was not decremented (see `OP_DEC_COUNTER` in `scott_actions.c`) |
| `romulan-adventure` | won | |
| `savage-island-1` | won, all 5 | the four ZX images and the UK C64 disk (`d64-savageis-1`), where the bear is always in the volcano before the storm. Password 123 (the bandanna is kept). `bunyon-savage-island-1` is for the TI-99/4A and dies there; `savage-island-1-ti99` wins it |
| `savage-island-1-us` | won, all 4 | the US C64 release and the `.dat`, whose action table has twelve more empty lines and so twelve more draws per turn |
| `seas-of-blood-c64`, `-zx` | won on 2 of 6, 4 of 6 | old random numbers and `AUTOWIN`. Both run on all six images; each wins on its own platform (2 C64 images, 4 ZX) and gets lost on the other |
| `secret-mission` | won, both | C64 only; every other release is covered by `bunyon-mission-impossible` |
| `spider-man-uk` | won, all 6 | the six Spectrum and Atari images. Derived from the game data (`scott_game_dump`), not from the Plus script `terps/plus/test/scripts/spider-man.txt`: the two releases share the puzzles but not the map or the wording (`look crib` gives the formula, the gems are found with `look niches`, `look conners`, `empty aquarium`, `feel north/south`, `shoot web` then `at <thing>` as two commands). The printing presses need more than 950 pounds in the paper room: Doc Ock 250, Electro 185, Conners 170, the ice statue 200, the desk 80 and the couch 70 make 957 with the 2 of the paper, so all six are carried through the ducts. The extra `look`s in it are turns that keep Electro's bolt from hitting in the basement |
| `spider-man-c64` | won, all 3 | the two C64 images and the `.dat`, where the same turns draw other random numbers and Electro kills the player at the basement; the same route without the `look`, `i`, `look dial` and similar turns that do not matter |
| `super-gran` | won | all 4 |
| `ten-little-indians` | won, all 6 | on the Z80 "Mysterious Adventure No.10" the mud timer (action 5) only runs if the counter is above 12, so it is never started. The original Spectrum interpreter lets counters go below 0, so the riverbank's "counter is 0" death never fires after the first decrement; ScottFree now does the same, for every game. The C64 releases wrap the low byte instead (0 becomes 255, checked in VICE and in the handler at $6090) and start the timer properly; that is not imitated |
| `*-lamp-out` (Golden Baton, Time Machine, Circus, Arrow of Death 2, Feasibility Experiment, Perseus, Ten Little Indians, Waxworks) | light burns out | the walkthrough up to the first light command, then `LOOK` until the timer is spent. The lit light source (item 9) must be destroyed by the interpreter itself (`TickLampTimer`, Mysterious subtype or `-p`); only Golden Baton, Time Machine and Circus have an unlit object the game's own action puts back, the others' light just disappears. Without that, a lit lamp stays in the inventory next to the Empty Lamp (checked by disabling the destroy). Pulsar 7 and Akyrz have no lamp, Arrow 1's light time is unlimited |
| `the-count` | won, all 12 | old random numbers. The TI-99/4A images have `bunyon-the-count` and `the-count-ti99` |
| `the-count-ti99` | won, both | old random numbers. One `wait` before the first `e`: the postman's bell, which brings the postcard, rings on another turn there, so the postcard is not outside yet |
| `time-machine-c64`, `-zx` | won, all 7 | the solution of Jacob Gunness. Where PRESS FOR lands is random until the three prisms are in, so each script has the number of presses that the random numbers of its release take |
| `top-secret-adventure` | won | the Luger is written `Luger/LUGER/GUN/`: LUGER is a synonym of GUN, so the loader takes GUN, the first of the two that is a noun of its own, as the pick-up word. The daylight counter must not be zero at Dr. Yes, so the route sleeps in the cot again on the island; the reactor escape arrives with one move to spare |
| `travllng` | won | Fiad TRAVELLING: `swi gre`/`thr key`/`swi red`, empty hands into the hole, `swi yel` disarms the bomb; land, jungle, volcano, lake in the diving suit, `swi on` + `pro con` clear the algae, `swi gro`, `hon`. The game keeps running after its win message ("Nothing happened!"). Needs the `_N` start-up key |
| `undersea-conquest` | ends at the hotel | "Undersea Conquest part I" is all the database holds, and it has no win: the only way on is the cab (`go cab`, `pay driver`), which leaves the player outside the Hotel Grande, a room with no exits and nothing to do. The script first tours everything else that answers: the tickets, the window, the surf-board and the beach bum, the porter and the suitcase, the telephone book. The key, the coins, the flashlight and the padlock's hangar cannot be reached; nothing in the action table brings them into play |
| `voodoo-castle` | won | all 16 |
| `waxworks` | won, all 7 | old random numbers |
| `wizard-of-akyrz` | won | all 7 |

The TI-99/4A images (`fiad-adv*` and the `phd50*` disks) run every implicit
action of the game, which costs one more random draw per turn than the other
releases, so the random events come on other turns there. Five scripts have a
`-ti99` copy that those images replay in place of the shared one:

| Script | Outcome | Differs from the shared script by |
| --- | --- | --- |
| `adventureland-ti99` | won, both | a second `get bees` (they suffocate on the turn they are bottled) and a `look` before the meadow |
| `bunyon-adventureland-ti99` | won, both | `get mud`, `drop mud` after `get gas` to cure the chigger bites, and three `look`s before `drop bees` |
| `bunyon-mission-impossible-ti99` | won, both | the saboteur dies in the yellow room on the first `wait`, so the route fetches his picture there |
| `bunyon-strange-odyssey-ti99` | won, both | a `look` before `wake hound` |
| `savage-island-1-ti99` | won | `savage-island-1-us` retimed. On the TI-99/4A no command draws a random number, so what happens on each turn is fixed from the start and `hold breath` moves nothing: the `wait` that brings the hurricane comes three turns later (after the coconuts), five `look`s on the hot ledge until the puddle dries, and `look`s on the raft until the turn it lands where it should |

Scripts for the other two Scott Adams interpreters are in
`terps/taylor/test/scripts/` and `terps/plus/test/scripts/`.
