# Addendum to BRIEF.md (batches b47 onward)

Read BRIEF.md first; this adds three kinds of entry.

## Entries with `existing` (other releases of a game that has scripts)

`existing` lists the manifest rows already in T/walkthroughs.tsv for this
game (name, game path, script, end-text, state). Your files are other
releases that those scripts do not win as they are (they were tried).
- Name your rows from `next_name` upward (e.g. `next_name: wolfman_8` →
  wolfman_8, wolfman_9 ...; parts as wolfman_8.1, wolfman_8.2).
- Never edit a script that an existing row uses. If a release needs other
  inputs, copy the script to a new name (SLUG_cpc.txt, SLUG_mgt.txt,
  SLUG_a06.1.txt ...) and change the copy.
- Find out why the existing script fails first (run it, read the
  transcript): often the file holds another part or side, the release has a
  different start (loading screen, title keys), or a room/word differs.
- A game path may end in `#N` to start at part N of a tape or disk holding
  several (`unquill_cli -p N FILE` does the same by hand). Disks (.dsk/.mgt)
  often hold all parts: try -p 1, 2, 3.

## Entries with no solution (`sols` empty)

There is no published walkthrough. Derive the route by playing:
- Read the game's own text first. Quill stores its text XOR 0xFF, so
  `python3 -c "import sys,re;d=bytes(c^255 for c in open(sys.argv[1],'rb').read());print('\n'.join(x.decode('latin-1') for x in re.findall(rb'[ -~]{4,}',d)))" GAMEFILE`
  prints the room descriptions, messages (including the winning message
  and the hints in failure messages), object names and the vocabulary
  (4-letter words in a block). Some games compress common words, so text
  may show gaps. This tells you what the game expects and what the end-text is.
- Then explore: map the rooms, EXAMINE everything, try the verbs from the
  vocabulary on the objects. Save time by playing from a script you keep
  extending, not by single steps.
- The game may be in Italian, Spanish, French, Swedish, Slovene, Croatian or
  Czech: use its own words (the vocabulary dump). Directions are often
  N/S/E/O/W or the local words (NORD, SUD, EST, OVEST; NORTE, SUR, ESTE,
  OESTE; NORR, SÖDER...).
- Budget: up to about 70 tool calls for such a game. If you cannot win,
  keep the furthest-reaching script (with a comment saying how far it
  gets and what is missing), mark the rows partial, and in the note say
  where it stops and, if you know, what the score is.
- The end-text must be a piece of the real winning message, which you can
  find in the XOR dump even before you reach it.

## Compilations (`compilation: true`)

The file holds several games. Find them with -p 1, 2, 3 ... (until it
fails or repeats). Give each game its own slug (the batch suggests a
prefix) and its own rows, `FILE#N`. Skip parts that are not Quill games or
that only say "No Quill database"; list them in your report.
