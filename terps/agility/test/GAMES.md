# The AGT corpus: manifest, fetching, and why the checksums matter

The walkthrough suite replays real AGT games -- every game in the IF Archive's
`games/agt/` directory, plus the AGT entries scattered elsewhere on the Archive
(the Dutch *Querido*, IFComp 2023's *LAKE Adventure* and *Creative Cooking*),
and the 20 games that `games/source/agt/` holds only as AGT source, compiled
here, with the two sample games of the AGT Master's Edition kit (see
"Source-only games" below), and the 1988 AGT 1.0 release of
*An Underground Adventure* from the Internet Archive's copy of the AGT 1.0
disk, the only game here compiled with 1.0.  It also has three IFComp games
that sit outside `games/agt/` (*Void: Corporation*, *The Curse of Manorland*,
*E-mailbox*), and the AGT games and releases that only the Internet Archive
has (see "From the Internet Archive" below), and five games from the AIF
Community's archive (see "From the AIF Community archive" below).  That is
185 folders (some hold a whole disk of games) in 1527 files.  The games are third-party and copyrighted,
so they are **not** committed: `games/` is gitignored, and the harness skips
when it is absent.

What *is* committed is `games.manifest.tsv`, which pins every file by sha256,
and `fetch_games.sh`, which reads it.

## Using it

```sh
cd terps/agility/test

sh fetch_games.sh            # verify what is on disk (default)
sh fetch_games.sh fetch      # download from the IF and Internet Archives, install
sh fetch_games.sh manual     # list rows nobody can download (the compiled games)

make gamescheck              # the same verify
make gamesfetch              # the same fetch
```

`fetch` keeps archives in `.game-cache/` (gitignored) and installs a file only
after its sha256 matches the manifest, so a re-uploaded archive can never
quietly replace a corpus file under a frozen transcript.  Existing files are
never overwritten.  Override the locations with `AGT_GAMES_DIR` and
`AGT_GAMES_CACHE`.  Archives from the Internet Archive are cached as
`ITEM__FILE`, since its items reuse file names (two hold a `HUGECAVE.zip`),
and `fetch` waits a few seconds before each one, so the Internet Archive is
never asked for them in a burst.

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
Folders for the Internet Archive's releases are named after the game, with a
suffix where the IF Archive already has a release of it (`cave_ia`,
`hugecave_sw`, `hurry93`); the Master's Edition kit's builds of corpus games
have `_me` (`hurry_me`, `pork_me`, `squyn_me`).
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
| `dudley`, `dudley3`, `dudley2` | A Dudley Dilemma 1.2, 3.0 and 2.0 |
| `cave`, `cave_ia`, `agtk1988` | AGT Colossal Cave: compiled from source, the Internet Archive's, and the 1988 AGT disk's |
| `hugecave`, `hugecave_ia`, `hugecave_sw`, `wincave` | Adventure in Humongous Cave, two other releases, and the Windows AGT release |
| `hurry`, `hurry93`, `hurry_me` | Hurry! Hurry! Hurry!!, the 1993 release, and the Master's Edition kit's source (May 1993) |
| `pork`, `pork_me` | PORK I, and the Master's Edition kit's source (a different revision) |
| `squyn15`, `squyn_me` | The Squynchia Adventure 1.5, and the Master's Edition kit's source (Oct 1992) |
| `cliff`, `cdadvt` | Cliff Diver, and the 1991 shareware release |
| `muna`, `muna137` | The Pyramid of Muna, compiled from source, and the author's 1.37 |

`lake` holds both `LAKE.D$$` and `LAKE.AGX`; they play identically and the
suite uses the `.D$$`.  *Klaustrophobia* (`klaus`) is three games in one
folder, `KLAUS1`-`KLAUS3`, played as one in a single walkthrough; the
folder's `KEEPME.$AV`, `KEEPME2.$AV` and `ENDGAME.EXE` are part of the
game (see `../klaus.c`).

`agtk1988` holds the four sample games of the 1988 AGT disk: *Alice*,
*Colossal Cave*, *Crusade* and Mark Welch's *In the Year 2093* (`SAMPLE`).

Thirteen folders also keep the release's `ORDERFRM.AGT`, which `PRINT ORDER FORM`
shows (see STATUS.md).

`soggy97/SHADES.D$$` is the release the app's UI test plays, as the AGX
`UITests/Supporting Files/Games/AGT-03201-0000E16C.agx` (an AGX conversion,
not byte-identical to what our agt2agx makes, but it plays the same).  The
command script here is the UI test's, and it wins both to the same 991/1000.

## Source-only games

Twenty games in the IF Archive's `games/source/agt/` were never distributed
compiled: `andkara`, `bigdate` (`bigd-src.zip`), `cave`, `detectiv`, `fastlane`, `house`,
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

*Adventureland* (`advland`) and *Pirate Adventure* (`pirate`), David
Malmberg's transcriptions of the Scott Adams games, are sample sources of
the AGT Master's Edition kit (`programming/agt/agtmastr.zip`; the Pegasus 5.0
CD's `AGTM1`-`AGTM4.ZIP` hold the same files).  So are *Brainscape!*
(`brain`, Wilson and Ostergren's 1985 neuroanatomy adventure, not on the
Archive in any other form) and the kit's own builds of three corpus games,
`hurry_me`, `pork_me` and `squyn_me`, which differ from the released
compiled games.  Each is one `.AGT` file for
the kit's own `MCOMPILE.EXE` (1.56), which writes the `.TTL`, `.INS` and `.VOC`
as well as the game, so every file in those folders is a compiled row;
it reads `STDDEFS.AGT`, `AGT.STD` and `AGT.VOC` from the kit's `MASTERS.ZIP`.
MCOMPILE's output, too, is the same on every run.

*Fast Lane* has two `COMMAND GO ON` headers that the surviving compilers
(1.35, 1.5, 1.7) drop, leaving the game unwinnable.  Its documentation says
AGT 1.18, whose compiler is not on the IF Archive; we assume it kept them.
The script compiles them as `GO DOOR` and patches the two headers in
`FASTLANE.DA5` back to noun ON.

## From the Internet Archive

These come from items on archive.org, not the IF Archive, and are pinned
like everything else (source `https://archive.org/download/ITEM/FILE`):

| folder | game |
| --- | --- |
| `delos` | The Stolen -- Landmark?! -- of Delos 1.2 (`land.agx`) |
| `dudley2` | A Dudley Dilemma 2.0 |
| `madcow` | Mad Cow Man and Deep Fried Beef Fat Boy |
| `thestrip` | Cruising the Strip |
| `tomb` | The Tomb of the Ancient Pharaohs 3.1 |
| `kithe14` | Kithe #14 |
| `bajoran` | Bajoran Mercenary Adventure, AGT Colossal Cave retitled |
| `pag` | Mission's End: A Personalized Adventure Sample |
| `artisan` | The Artisan's Tomb -- **Atari ST AGT 1.3** (big-endian, even-padded records; read since 2026-12-09) |
| `agtk1988`, `cave_ia`, `hugecave_ia`, `hugecave_sw`, `wincave`, `hurry93`, `cdadvt`, `muna137` | releases of corpus games (table above) |

*The Detective* (`detectiv`, Kit W. Carson; not *Detective* by Matt
Barringer, `detect13`) is on archive.org compiled by its uploader
(`agt_detectiv/detective-compiled.zip`); the corpus compiles the IF Archive
source instead, and the two compiles differ in every file but `.DA1`.

## From the AIF Community archive

Five adult AGT games from `aifcommunity.org/games/agt/`, the AIF Community's
archive (it began as the "aifarchive" Yahoo group). The site is gone; the
zips are on the Wayback Machine, byte-identical to a copy saved from the
group, and the rows download them from there
(`https://web.archive.org/web/TIMESTAMPid_/...`; the `id_` asks for the file
as captured).

| folder | game |
| --- | --- |
| `xtrek` | ST-NG (X-Trek), Badman, 1991: the first "XTREK" game |
| `troi` | ST-NG A Night with Troi, Badman |
| `ntr` | XTREK Voyager: Naked Time Revisited, Tenhawk |
| `gettinglaid` | Getting Laid in All the Wrong Places |
| `luola` | Luola 1.2 |

The archive's other AGT games are left out of the corpus on content grounds:
their routes depend on sexual content involving minors, or characters
whose age is not made clear, or without consent.
They are *Crusin'* (the AGT port of *Drive-In*), *An Afternoon Visit*, *Emy Discovers Life*, *The Smut City
Adventure*, *The Baby Sitter*, *Project Velvet*, *Casanova Captain Kirk*,
*Star Trek TNG: Close Contact*, *Star Trek: The Sexed Generation*, *XTREK:
Boffing Both Generations*, *XTREK Deep Space Nine* and *The Second Coming*,
*Docked at Deep Space Nine* and its *Dax*, and *XTREK Voyager: P/T 2* and
*The Body Snatcher*. The same folder has two AGT games the corpus already
had, byte for byte (`highe`, `susan`), and its *Pork 2* is `pork2a`. *Camp
Windy Lake* (`windy1.zip`, `Camp_Windy_Lake_Modded.zip`) is ADRIFT, not AGT.

## Atari ST disks from AtariMania

Seven floppy dumps from `https://www.atarimania.com/st/dumps/` (zipped
`.MSA` or `.ST` images). The manifest's `st:PATH` member makes
`fetch_games.sh` read the file off the disk with `harness/stdisk.py`
(Python 3, stdlib only). Every game on them is in the Atari ST layout
described under `artisan`. The disks also carry the ST runtime `RUN.TTP`,
which is not in the manifest.

| folder | games |
| --- | --- |
| `st_eighty` | Around the World in Eighty Days |
| `st_cta` | Christian Text Adventure |
| `st_crusade` | the "Crusade Adventure" disk: Colossal Cave, Crusade, The Elf's Christmas Adventure, A Fable, Odieus's Quest, Tark Simmons |
| `st_deena` | Deena of Kolini |
| `st_dslayer` | the "Dragonslayer" disk: Dragonslayer, Sir Ramic Hobbs, Love's Fiery Rapture (`RAPTURE.DA3` is empty on the disk), Susan, An Underground Adventure; its `DEENA` is byte-identical to `st_deena` |
| `st_droolig` | Droolig and the King's Gold |
| `st_dudley` | A Dudley Dilemma |

AtariMania lists two more ST titles as AGT, *Insanity Cubed* and *One Foot
Down*, but both disks hold TADS `.GAM` files, so they are left out.

The ST *Sir Ramic Hobbs* and the DOS *Tomb of the Ancient Pharaohs* are the
two games where the old letter-count guess at whether `.D$$` text is
encrypted got it wrong. `open_descr` now counts common English words under
both readings first.

## Amiga releases

Three games in the Amiga AGT 1.3 layout (Callesis Software's conversion;
read since 2026-12-10, `am_agt` in agtread.c). Its `.D$$` holds 80-byte
records of complemented C strings; `.DA2`-`.DA5` keep the DOS field order as
big-endian C structs, each string one byte shorter than the DOS Pascal field
and every string and integer on an even offset; `.DA1` adds two built-in verb
synonym lines and lists 48 dummy verbs instead of 50.

| folder | game |
| --- | --- |
| `am_crusade` | Crusade, compiled here (below) |
| `am_hugecave` | Adventure in Humongous Cave, the 1992 Amiga release (`games/amiga/hugecave.lzh`) |
| `am_oklib` | Oklib's Revenge, the Public Domain version: the TOSEC Commodore Amiga PD disk image on the Internet Archive (`commodore-amiga-games-public-domain-adf`); `fetch_games.sh` unpacks the `.adf` with unar |

No Amiga build of Crusade is online. `am_crusade` is the CRUSADE sample
source from `programming/agt/agtamdoc.lzh`, compiled with the `Compile` in
`programming/agt/agtamiga.lzh` under FS-UAE (A1200, Kickstart 3.1, the
source and compiler in a folder mounted as a hard drive, `Compile CRUSADE`
from the startup-sequence). Its rows are manual; the `.TTL` and `.INS` come
straight from `agtamdoc.lzh`. Its transcript is identical to the DOS
release's.

These are the only Amiga-compiled AGT games found online. Aminet's
sixteen "(AGT)" uploads in `game/text` ship DOS-compiled data that the
corpus already has, or that differs only in Pascal-string padding. The
SynTax PD library's Amiga AGT disks are not online.

## Not in the corpus

- `mst2snds.zip` is only the sound package for `mst3k2`; `competition95/mst3k1.zip`
  is the Inform port of the MiSTing, not AGT (the AGT original is `mst1agt`).
- The other archives in the IF Archive's `games/source/agt/` are sources of
  games the corpus already has compiled by their authors.
- The Pegasus CD's `CTA.ZIP` is GAGS, AGT's predecessor, not AGT.
- MobyGames' "GAGS / AGT games" group (56 entries, checked 2026-12-10) is
  all in the corpus except *Cloak of Darkness* (IFWiki lists an AGT port by
  Al Golden, 1999, but no copy has turned up) and *Drive-In*, whose AGT port
  *Crusin'* is left out (see "From the AIF Community archive"). MobyGames'
  *Love's Fiery Imbroglio* is `rapture`, *Purchased Sight Unseen* is
  `cliff2`, *Xtrek* is `xtrek`, and the *Adventure Game Toolkit* entry is
  the kit (`agtk1988`).
