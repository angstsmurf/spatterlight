# AGiliTy tests

A walkthrough regression suite for AGiliTy, the AGT interpreter: every AGT game
we could find, each played to a win by a command script of ours, with the
whole transcript diffed byte for byte against a committed golden.

```sh
cd terps/agility/test
make gamescompile      # once: build the 19 source-only games (needs DOSBox-X)
make gamesfetch        # once: download the rest of the corpus (see GAMES.md)
make check             # replay every walkthrough, diff every transcript
make asan              # the same under AddressSanitizer + UBSan
make toolscheck        # agtout, agt_ifid, agt2agx against goldens/tools.md5
sh harness/run_walkthroughs.sh --only cosmo          # just some games
sh harness/run_walkthroughs.sh --bless --only cosmo  # re-record their goldens
sh harness/run_walkthroughs.sh --win-only            # win markers, no diffs
```

## Layout

| path | what |
| --- | --- |
| `games/` | the corpus, gitignored; `games.manifest.tsv` pins it, `fetch_games.sh` fetches and verifies it (GAMES.md) |
| `compile_games.sh` | compiles the games the Archive holds only as AGT source, under DOSBox-X (GAMES.md) |
| `goldens/<Title> - command script.txt` | our winning walkthrough for one game |
| `goldens/<Title> - transcript.txt` | what AGiliTy prints replaying it |
| `STATUS.md` | which games are won, partial or unwinnable, and the open questions |
| `LOG.md` | engine bugs and runtime behaviour found while deriving the walkthroughs, oldest first |
| `harness/games.sh` | the table: label, game file, title, win marker, status |
| `harness/run_walkthroughs.sh` | plays the table, checks marker + transcript |
| `harness/corpus.sh` | what the two scripts share: finding the games, the temporary folder |
| `harness/run_tools.sh` | runs the three tools of `../Makefile.tools` on ten games; `make check` runs it after the walkthroughs |
| `goldens/tools.md5` | MD5 sums of those tool outputs (the outputs hold game text, so only sums are committed) |
| `harness/os_glk_headless.c` | links the shipping Glk port (`../os_glk*.c`) against CheapGlk |
| `harness/stdisk.py` | lists or extracts files from Atari ST disk images, for `fetch_games.sh` |
| `logs/` | command logs of games played by hand (MDThief, Shades of Gray); not part of the suite |
| `build/` | `agil_glk` and its objects (gitignored) |

## The interpreter under test

`build/agil_glk` is the Spatterlight build of AGiliTy with CheapGlk in place
of the app: the same sources and the same `GLK`, `__unix`, `GARGLK`, `SPATTERLIGHT`
defines as the Xcode `agility` target, and the real Glk port (`os_glk.c` and the
`os_glk_*.c` files) -- not a stand-in -- linked with `harness/os_glk_headless.c`.  That wrapper stubs the few
garglk/Spatterlight calls CheapGlk lacks and, before `main`, sets

- `gli_determinism`, so `get_random()` draws from `erkyrath_random()` seeded
  1234 -- the same stream the app uses in testing mode -- and every random
  event, fight and wandering creature replays identically;
- `gli_script_keys`, CheapGlk's emulation of Spatterlight's command-script
  reader: each input request, line or key, takes one line of the script, a
  key request using its first character; commands are echoed.

So a command script here plays the same in the app's *Read command script*.

## Command scripts and goldens

A script is one line per input request.  Title screens, the
*Choose \<I\>nstructions* menu, *Press any key*, *MORE* and yes/no questions
are key requests and each eat one line, which is why most scripts open with a
blank line or two.  Lines starting with `#` are comments.

Every script was derived here, from the game's own logic (dumped with
`agtout -v`) and by playing it, and verified to win; where the author or a
player published a solution we used it as a guide to the route, but nothing in
`goldens/` reproduces anyone else's text.  That is what lets the goldens be
committed while the games cannot.

The transcript is the interpreter's output with CheapGlk's one-line banner
dropped and runs of blank lines squeezed (`cat -s`: an AGT screen clear prints
a screenful of them).  A game passes when its win marker appears *and* the
transcript matches the golden exactly.

To add a game: put its files in `games/<folder>/` and a row in
`games.manifest.tsv`, write `goldens/<Title> - command script.txt`, add a
`play` line to `harness/games.sh`, and run `--bless --only <label>`.
