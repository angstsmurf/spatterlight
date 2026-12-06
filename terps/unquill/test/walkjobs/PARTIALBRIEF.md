# Partial-rows brief

Each row in your list is in T/walkthroughs.tsv with state `partial`: its
script does not reach the winning end. Its note says where it stops and
why. Most stop because the release differs from the published solution and
the route was never rebuilt. Rebuild it from the game's own database and
win the game.

T = /Users/administrator/spatterlight/terps/unquill/test

Read T/walkjobs/BRIEF.md first for the script format, the manifest columns,
how to run unquill_cli in a private temporary folder, and the rules; and
T/walkjobs/BRIEF2.md for deriving a route without a solution and for
multi-part files (`#N`, `-p N`, rows named NAME.1, NAME.2 that share a
folder so a saved position carries over).

Tools:
- Database dump (vocabulary, objects with start locations, locations,
  connections, process and response tables with every condact, messages):
  `T/unquill_cli -t [-p N] T/games/GAMEPATH`
  where GAMEPATH is the manifest's game column without any `#N`; give
  `-p N` for part N. Read-only. Save its output to a file in your
  scratch folder and grep it; it is the ground truth for what the game
  accepts. Work out the win from it backwards: find the entry that prints
  the end text, what it needs, and what sets each of those.
- One row: put the row in your own manifest and run
  `cd T && WALK_MANIFEST=/abs/path/your.tsv ./run_walkthroughs.sh`;
  the transcript is T/out/walk/NAME.txt.
- By hand: `T/unquill_cli [-p N] T/games/GAMEPATH < input.txt` in a private
  folder as BRIEF.md says (strip `#` lines first).

Rules:
- Do NOT call the Agent tool or the Workflow tool. Work alone, one game
  after another.
- Do not rebuild or edit unquill_cli or any source, and run no git command
  that changes anything.
- Never edit T/walkthroughs.tsv. Write every row you change, in its full
  new form (7 tab-separated columns, sha256 kept), to the output manifest
  named in your prompt. Rows you leave alone need not be listed.
- A script may be shared with rows that win (other releases). Do not break
  them: if your release needs other inputs, copy the script to a new name
  (SLUG_zx.txt, SLUG_c64.txt, SLUG_cpc.txt, SLUG_text.txt ...) and point
  your row at the copy. You may freely edit a script that only partial
  rows use.
- Keep helper files in the scratch folder named in your prompt.
- The RNG is fixed; a LOOK or WAIT inserted earlier shifts later random
  events. Use that against random deaths and wandering characters.
- If the game cannot be won, prove it from the dump (the entry that would
  be needed and why its conditions can never hold) and say so in the note.
  If the fault is a few damaged bytes that another release of the same
  game has right, say exactly which bytes and where: that can be repaired
  in the interpreter by the person who reads your report.
- If a shortfall looks like an interpreter fault (the dump says a command
  should work and it does not), report it with the evidence as
  "INTERPRETER?: ..."; do not work around it silently.
- Budget: about 80 tool calls per game (a game with several releases
  counts once, plus about 20 for each release that needs its own route).
  When the budget is spent, keep the furthest-reaching script and update
  the note: the score reached, where it stops, what is still missing.

Final report: one line per row: before → after (state, score), and what
blocks any row still partial. Then any suspected interpreter fault or
repairable data fault, with evidence. Keep it short.
