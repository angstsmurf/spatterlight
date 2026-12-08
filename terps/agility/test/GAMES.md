# The AGT corpus: manifest, fetching, and why the checksums matter

The walkthrough suite replays real AGT games -- every game in the IF Archive's
`games/agt/` directory, plus the AGT entries scattered elsewhere on the Archive
(the Dutch *Querido*, IFComp 2023's *LAKE Adventure* and *Creative Cooking*),
and the 19 games that `games/source/agt/` holds only as AGT source, compiled
here (see "Source-only games" below), and the 1988 AGT 1.0 release of
*An Underground Adventure* from the Internet Archive's copy of the AGT 1.0
disk, the only game here compiled with 1.0.  That is 143 releases in 1135 files.  The games are third-party and copyrighted,
so they are **not** committed: `games/` is gitignored, and the harness skips
when it is absent.

What *is* committed is `games.manifest.tsv`, which pins every file by sha256,
and `fetch_games.sh`, which reads it.

## Using it

```sh
cd terps/agility/test

sh fetch_games.sh            # verify what is on disk (default)
sh fetch_games.sh fetch      # download from the IF Archive and install
sh fetch_games.sh manual     # list rows nobody can download (the compiled games)

make gamescheck              # the same verify
make gamesfetch              # the same fetch
```

`fetch` keeps archives in `.game-cache/` (gitignored) and installs a file only
after its sha256 matches the manifest, so a re-uploaded archive can never
quietly replace a corpus file under a frozen transcript.  Existing files are
never overwritten.  Override the locations with `AGT_GAMES_DIR` and
`AGT_GAMES_CACHE`.

`fetch` needs `curl`, `unzip` and, for four archives, `unar` (The
Unarchiver's command-line tool; `brew install unar`): `firstadv.zip` is
Imploded, which Info-ZIP cannot read, `easter.arc` is an ARC archive, and
*The Lost Stone Mansion 1.1* and *Lost Gold* ship as self-extracting DOS
executables inside their zips (member `OUTER.EXE|inner/path`).

`gamescheck` fails only on a **mismatch**, a file that is present but not the
recorded bytes; missing files are not an error.

## Layout

One folder per release, named after the IF Archive file it came from
(lower-cased, extension dropped): `games/cosmosrv/`, `games/soggy97/`, ...
Each holds only the game's own data files -- everything sharing the game's
stem with an extension AGiliTy reads (`.D$$`, `.DA1`-`.DA6`, `.TTL`, `.INS`,
`.VOC`, `.OPT`, `.CFG`, `.HNT`, `.STD`, or a single `.AGX`).  Runtimes,
documentation and the authors' solution files are left in the archives.

## Versions and duplicates

Several games are on the Archive in more than one release, and the corpus
keeps them all, each with its own walkthrough:

| releases | game |
| --- | --- |
| `cosmosrv`, `cosmos97` | CosmoServe, original and 1997 |
| `soggy`, `soggy97` | Shades of Gray, original and 1997 |
| `dudley`, `dudley3` | A Dudley Dilemma 1.2 and 3.0 |
| `lsmansion`, `lsmansion11` | The Lost Stone Mansion demo and 1.1 |
| `creatcook`, `creatcook2023` | Creative Cooking 1.5 and the IFComp 1.00 |

`lake` holds both `LAKE.D$$` and `LAKE.AGX`; they play identically and the
suite uses the `.D$$`.  *Klaustrophobia* (`klaus`) is three games in one
folder, `KLAUS1`-`KLAUS3`, played as one in a single walkthrough; the
folder's `KEEPME.$AV`, `KEEPME2.$AV` and `ENDGAME.EXE` are part of the
game (see `../klaus.c`).

Nine folders also keep the release's `ORDERFRM.AGT`, which `PRINT ORDER FORM`
shows (see STATUS.md).

`soggy97/SHADES.D$$` is the release the app's UI test plays, as the AGX
`UITests/Supporting Files/Games/AGT-03201-0000E16C.agx` (an AGX conversion,
not byte-identical to what our agt2agx makes, but it plays the same).  The
command script here is the UI test's, and it wins both to the same 991/1000.

## Source-only games

Nineteen games in the IF Archive's `games/source/agt/` were never distributed
compiled: `andkara`, `bigdate` (`bigd-src.zip`), `cave`, `fastlane`, `house`,
`lady`, `mansion`, `mold`, `muna`, `murder`, `paranoia`, `pyramid`, `rapture`,
`stcadv`, `twoways`, `undergnd`, `water`, `wpc` and `zimlab`.
`compile_games.sh` builds them the way their authors would have:

```sh
DOSBOX_X_BIN=/path/to/dosbox-x sh compile_games.sh   # or: make gamescompile
sh fetch_games.sh fetch                              # their .TTL/.INS, and verify
```

It downloads each source archive and the DOS compiler from the Archive's
`programming/agt/` -- `COMPILE.EXE` of AGT 1.35 (`agt135.zip`), or for
`stcadv`, whose source is numbered for the BIG version, `COMPILEB.EXE`
(`agtbig.zip`) -- and runs the compiler in a windowless DOSBox-X.  The
compiler's output does not depend on the date or on the run, so the manifest
pins the compiled `GAME.D$$`/`.DA1`-`.DA5` by sha256 like every other file;
those rows have source `-` and a note naming the source archive, which is why
`fetch_games.sh manual` lists them.  The `.TTL` and `.INS` files come
unchanged from the source archives and are ordinary fetch rows.

Four sources are altered on the way in.  *Two Ways* writes its header line as
`RESURRECTION ROOM 3`; the DOS compilers (1.35 through 1.7, and the 1.7
Pascal source confirms it) only recognise `RESURRECTION_ROOM` and skip the
line silently, which would resurrect the player in the starting room, where
the author's own solution has every resurrection land in room 3.  The script
rewrites that one keyword.  (*Water* has the same spelling but names its
starting room, the default.)

*Magic Mansion* and *The Pyramid* ship decompiler listings as their `.CMD`
source, and the decompiler printed VariableEquals as `VariableGT` (the
comment on each such line still reads "is equal to") and, in Mansion, ran
four ChangePassageway room numbers into the comment's semicolon.  The script
restores both; as shipped, Mansion compiles into a game that cannot be won.

*Fast Lane* has two `COMMAND GO ON` headers that the surviving compilers
(1.35, 1.5, 1.7) drop, leaving the game unwinnable.  Its documentation says
AGT 1.18, whose compiler is not on the IF Archive; we assume it kept them.
The script compiles them as `GO DOOR` and patches the two headers in
`FASTLANE.DA5` back to noun ON.

## Not in the corpus

- `mst2snds.zip` is only the sound package for `mst3k2`; `competition95/mst3k1.zip`
  is the Inform port of the MiSTing, not AGT (the AGT original is `mst1agt`).
- The other archives in the IF Archive's `games/source/agt/` are sources of
  games the corpus already has compiled by their authors.
