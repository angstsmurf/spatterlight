# Brief: Quill walkthrough scripts from published solutions

Do all of this work yourself, one game after another. Do NOT call the Agent
tool or the Workflow tool, and do not start other sessions.

## Goal

For each game in your batch file (JSON, one object per game), turn its
published solution into a command script that plays UnQuill (a Quill
interpreter) from the start to the winning end, and run every corpus file
of that game through the script. Record where each file gets to.

## Paths

- Test folder: /Users/administrator/spatterlight/terps/unquill/test (call it T).
- Interpreter: T/unquill_cli (already built; do not rebuild, do not edit any
  source in terps/). Usage: `T/unquill_cli GAMEFILE < input > transcript`.
  Each stdin line is one input: a command line, or one key press when the game
  waits for a key (an empty line works for a key; the first character of a
  non-empty line is taken). EOF exits. RNG is deterministic (fixed seed), so a
  given script always produces the same transcript. Pictures print as
  `[pic HASH]`, beeps as `[beep ...]`.
- Corpus files: the batch JSON's `files` are paths under T/games/. Solutions
  (`sols`) are paths under T/ (T/games/solutions/casa/...). Read the whole
  solution file. `other_refs` and `sol_notes` are notes only; do not fetch anything from the
  network.
- Saving: SAVE writes a file named after the usage into the current folder,
  and LOAD reads it back from there. Always run unquill_cli inside a fresh
  temporary folder (mktemp -d), never inside T or its subfolders, with
  TMPDIR set to that folder, and delete the folder afterwards:
  `d=$(mktemp -d); (cd $d && TMPDIR=$d T/unquill_cli GAME < in > out); rm -rf $d`.
  (The glyph atlas goes in a per-run folder under TMPDIR and is removed at
  exit, but a crash can leave it behind, so keep TMPDIR private.)
- Runner: T/run_walkthroughs.sh reads a manifest (set WALK_MANIFEST to yours)
  and writes transcripts to T/out/walk/NAME.txt. Read its header comment.
  `WALK_MANIFEST=X T/run_walkthroughs.sh NAME` runs one row.

## What you write

1. Scripts: T/walkthroughs/SLUG.txt (SLUG from the batch JSON). One input per
   line, lowercase commands, `#` lines are comments (not sent). Start with a
   comment naming the game and the solution file it comes from (CASA id and
   author, as in the solution header). Add short comments where you departed
   from the solution or where an input is a key press. Spell out every
   direction and every command; no abbreviations the game does not accept.
   Only make a second script (SLUG_c64.txt, SLUG_cpc.txt, ...) when a version
   really needs different inputs.
   Multi-part games (Part 1/Part 2, Side A/B, Disk 1/2/3, separate files):
   one script per part, SLUG.1.txt, SLUG.2.txt, ..., and manifest rows named
   SLUG.1, SLUG.2 ... in order; they run in one folder, so part 1 should end
   by saving the position if part 2 asks to load it.
2. Manifest rows: append to YOUR manifest file (path given in the prompt),
   never to T/walkthroughs.tsv. One row per corpus file in `files` (per part
   for multi-part games), tab-separated, 7 columns:
   `name  game-path-under-games/  sha256  script  end-text  state  note`
   - name: SLUG for the main version; SLUG_2, SLUG_3 ... for the other files
     of the same game (SLUG_2.1, SLUG_2.2 for parts).
   - end-text: a distinctive piece of the winning message, as printed (case
     doesn't matter). It must not appear unless the game is won. For a part
     that ends by loading the next part, use the part's closing text.
   - state: `win` if the transcript contains the end-text, otherwise
     `partial`.
   - note: one short line: the final score if shown (e.g. "100%", "score
     230/250"), and for partial rows where and why it stops (e.g. "stuck at
     the troll: solution's PAY TROLL not understood"; "file is part 2 only";
     "different release, rooms differ"; "loader fails: Invalid address").
   Run the runner on your manifest at the end and make sure every row shows
   WIN or PART, none FAIL.

## How to work

- First run each file with a few inputs to see that it loads and what the
  opening looks like (some show a title page that waits for a key; count how
  many key presses are needed before the first prompt). A `[pic …]` line
  before a Spectrum game's first text is its loading screen: it waits for
  one key, so the script's first line goes to it, with nothing printed.
- Convert the solution to commands. Walkthroughs are often prose: take the
  commands in CAPITALS / the listed moves; "N twice" is two lines. Examine the
  transcript after each try, find the first command that failed or where the
  game diverged, fix the script, run again. Use the game's own vocabulary
  (it says "I don't understand" / "You can't" etc. for unknown words; try
  synonyms and the 4-letter-truncated word forms; EXAMINE is often needed to
  reveal objects; Quill parsers take VERB NOUN only, so drop "with X").
- The solution may be for a different platform or release than a file; if a
  version differs, try to adapt, and if that fails, record partial with a note.
- Timed events and random events (CHANCE) exist; since the RNG is fixed, a
  WAIT or a LOOK inserted earlier changes later outcomes. If a random death
  or a wandering character blocks you, try inserting or removing harmless
  turns (LOOK / WAIT / I) before that point.
- Aim for the full score: do the optional scoring actions the solution
  mentions. End the script with SCORE when the game supports it if the win
  doesn't print the score itself.
- When a game's ending asks "another game?", don't answer; let EOF end it.
- Budget: spend at most about 40 tool calls on any one game. If you cannot
  get further, keep the furthest-reaching script, mark rows partial and say
  exactly where it stops in the note.
- If you believe the interpreter misbehaves (garbled text, a command that
  should work by the game's own logic but doesn't, a crash, a hang, wrong
  room description), don't work around it silently: record it in the note
  as "INTERPRETER?: ..." with the evidence (input line number and output),
  and mention it in your final report.
- Search only inside T (and your own temporary folder). Always give grep and
  find an explicit folder or file; never `..` or a path that could end up as
  the system temporary folder or your home folder.
- Don't write anywhere else in the repository; don't run git commands that
  change anything; do not commit.

## Final report (your last message)

One line per game: SLUG, files tried, state per file (win/partial), score,
and the note. Then a list of every suspected interpreter problem with
evidence. Keep it short.

Reminder: do the work yourself, sequentially; do NOT use the Agent tool.
