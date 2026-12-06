# Missing-points brief

Each game in your list is won by its walkthrough, but at less than a full
score. Find out whether the missing points can be had, and if so, get them.

T = /Users/administrator/spatterlight/terps/unquill/test

Tools:
- Database dump (vocabulary, objects, locations, connections, process and
  response tables with every condact, messages):
  `T/unquill_cli -t [-p N] T/games/GAMEPATH`
  where GAMEPATH is the manifest's game column without any `#N`; give
  `-p N` for part N. Read-only.
- One row: put the row (copied from T/walkthroughs.tsv, 7 tab-separated
  columns) in your own manifest file and run
  `cd T && WALK_MANIFEST=/abs/path/your.tsv ./run_walkthroughs.sh`;
  the transcript is T/out/walk/NAME.txt. Read BRIEF.md in T/walkjobs for
  the script format (empty lines are key presses, `#` lines are comments).
- By hand: `T/unquill_cli [-p N] T/games/GAMEPATH < input.txt` (strip `#`
  lines first).

Method, per game:
1. Find the score flag (usually flag 30) and list every award: each entry
   with PLUS 30 n / LET 30 n (and any MINUS 30, or a SCORE computed some
   other way). Note what each one needs (location, words, objects, flags).
2. Run the current script and find which awards fired and which did not
   (compare messages in the transcript, or add a SCORE command at points).
3. For each missing award: can it be got on the way to the winning end?
   Some can't: they are behind a bug in the game's data, need a condition
   that can never hold, are only given after the game has ended, or exclude
   another award. Say which, with the entry as evidence.
4. If points can be had, change the script so the run gets them and still
   reaches the end text. The RNG is fixed, so new turns can shift random
   events later on: run the whole thing to the end.

Rules:
- Do NOT call the Agent tool or the Workflow tool. Work alone, one game
  after another.
- Do not rebuild or edit unquill_cli or any source, and run no git command
  that changes anything.
- You may edit the scripts of your own games in T/walkthroughs/. A script
  is often shared by several rows (other releases): run every row that
  uses it after your change, and all must still win. If one release needs
  a different route, copy the script to a new file for it instead.
- Never edit T/walkthroughs.tsv. Write every row you want changed, in its
  full new form (all 7 columns: new script name if any, new note giving
  the score reached and, if below the maximum, why), to your own output
  manifest named in your prompt. Rows you leave as they are need not be
  listed, but say so in the report.
- Keep helper files in your own scratchpad subfolder (named in your prompt).
- If a shortfall looks like an interpreter fault (an award whose
  conditions the route meets but that does not fire), report it with the
  evidence; do not work around it silently.
- Budget: about 40 tool calls per game.

Final report: one line per game: score before → after, the maximum the
database allows on a winning route, and what blocks any remainder.
