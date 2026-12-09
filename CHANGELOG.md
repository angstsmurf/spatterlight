# Change log

## Unreleased

### Bocfel (Z-code)
- Updated to Bocfel 2.7. Z-code games built with the Arcturus graphics extension show their pictures in a band above the text, scaled to the width of the window, and keep them through an autosave. The `v6_hack_max_scale` setting is now called `graphics_max_scale`; the old name still works. In the earliest release of *Zork I* (release 2), taking something implicitly, as in READ LEAFLET with the leaflet still in the mailbox, no longer fails with a stack error. An object with an empty name prints nothing, instead of whatever follows it in memory. A transcript set to overwrite an old one no longer overwrites its own start when it is turned off and on again.
- The text grid windows of the Infocom V6 games are made big enough for their text. The app's character cells are seldom a whole number of pixels, and the windows came out a cell short, so the *Zork Zero* status line wrapped its last column and a three-row window held two rows. The Fanucci "Your Score" window in *Zork Zero* was too narrow at any size.
- *Zork Zero*: The region and score window no longer stays on top of the DEFINE screen. Typed commands keep the theme's input colour unless you have picked colours with COLOR.
- *Arthur*: The compass rose of the first map is drawn inside the scroll, not over its right pole.

### Scarier (Adrift)
- Adrift 5 autosaves leave out the part only the original Adrift Runner reads, which makes them a fifth of the size on average. In *Lost Coastlines* an autosave went from 2.2 MB to 0.6 MB, and from 11 ms to under 1 ms a turn. Saved games you make yourself are unchanged and still load in the Runner.
- Restoring an Adrift 5 save keeps references to things the game never defines, such as a location named in *Lost Coastlines* that doesn't exist, where they used to be dropped.

### ScottFree
- *Top Secret Adventure*: GET GUN now picks up the Luger. When an item lists several pick-up words, the one used is the first that is a noun of its own, as the game's original TRS-80 interpreter has it.
- Spanish *Gremlins* understands Spanish filler words and command separators: the articles, "a", "al", "de", "del", "en", "hacia", "mi", "mis" and "ahora" are skipped, and "y" and "luego" separate commands. It used to use the English lists.
- *Seas of Blood*: Clearing the result of a battle round in a narrow window no longer wraps onto the next row and erases the start of it.
- TI-99/4A saves can be restored in another game of the same series, such as a *Colossal Cave* save from the first part in the second, as the original cartridge allows.
- A word typed longer than a TI-99/4A game's command length matches only if its stored word is as long as that length, and the cartridge's Colossal Cave bird special case is gone.

### Hugo
- The theme's text and background colours follow a switch between the light and dark side of the theme, so the help menus of several games no longer keep the old side's colours. The typed text on the black opening screen of *Will the Real Marjorie Hopkirk Please Stand Up?* is readable whatever the theme.

### Comprehend
- The room description window no longer grows so tall that the command line disappears in a small window. As in the Scott Adams, Plus and TaylorMade games, it keeps three rows for the command line, and the description loses its last lines instead.

### Magnetic Scrolls
- Updated to Magnetic 2.4.0.
- The games can be played from the files and disk images they were sold on, with no conversion to .mag and .gfx first. Open any file or disk of a game:
  - MS-DOS releases, including the Magnetic Windows resource files of *Wonderland* and the *Magnetic Scrolls Collection*. BOOT.RSC and USER.RSC open the game in their folder.
  - Amiga (.adf) and Atari ST (.st, .msa, .stx, .ipf) disks of every game, both the early releases and the Magnetic Windows ones. These run the games' own 68000 programs. Disk One of the *Collection* opens its first game whose disk is in the same folder, and any of *Wonderland*'s four disks opens it.
  - *Jinxter*, *Corruption* and *The Pawn* for the Macintosh, from a disk image or from their own files.
  - Commodore 64 (.d64), Amstrad CPC and Spectrum +3 (.dsk, the Spectrum without pictures), Atari 8-bit (.atr), Apple II (.woz, .nib) and Acorn Archimedes (.adf) disks. *Corruption*'s Apple II pictures are in double high resolution.
- The Atari ST and Amiga releases show their title pictures before the game starts, as the originals did, until you press a key.
- *Wonderland* plays its music when opened from its original files or disks: the piano in the music room, the palace, the caterpillar, the tea party, the croquet ground and the courtroom each have a tune.
- *The Pawn*, *Jinxter*, *Corruption* and *Fish!* play their title music under the title picture when opened from an Amiga disk image. The MS-DOS *Wonderland* plays the tea party tune under its title picture, as the original does.
- A map window for *Wonderland* and the three games of the *Collection*, showing the rooms you have seen, with zoom and pan buttons. Clicking a room goes there, and clicking just outside your room goes that way. The map takes the colours of the text, so it is light on dark in a dark theme.
- An items window lists what you carry, wear and see, with the game's own names and, in the Magnetic Windows games, their icons. Click a thing to examine it. GLK ITEMS TALL puts it at the right of the pictures too, from the status line down. Things in *Wonderland*'s pictures can be clicked too, and there is a compass.
- Undo goes back any number of turns, up to 100. A room you have visited before shows its picture again, and so does the room undo takes you back to.
- The pictures of a Magnetic Windows game share one pixel size, so small pictures no longer get coarse pixels and a very tall window.
- Babel recognises a disk image that holds a whole game by itself: the Amiga, Atari ST, Macintosh, Archimedes and Spectrum +3 disks, the Commodore 64 disk of *Myth*, and the Apple II disks of *The Pawn* and *The Guild of Thieves*. Quick Look previews of these disks show the game's IFID, and its title when the game is in the library.

### TADS
- A damaged TADS 3 game file or saved game can no longer make the interpreter write outside its memory while it loads code that the game compiled while running. It reports the file as invalid instead. From TADS Runner.

### UnQuill
- INVEN ends the command, as in the original interpreters, so nothing the game put after it happens. In *Rescue From Doom*, turning the dial no longer takes away the ring you need, and the game can be finished.
- Pressing Return at a yes-or-no question no longer prints a stray "ú" before asking again.
- Amstrad CPC Quill games can be added to the library from their tape (.cdt) and disk (.dsk) images, and are played in the CPC's own colours and graphics, as in *Sub Sunk*, whose pictures keep their columns. 135 of the 141 CPC images tested load; the other six hold no Quill game. Other games on .dsk disks, such as those of Level 9, are recognised as before.
- ZX Spectrum tape images (.tap) of Quill games are recognised and can be added to the library, such as *The Yellow Door*.
- ZX Spectrum +D disk images (.mgt) can be added to the library and played, such as the Zenobi releases of *Behind Closed Doors*, *Bored of the Rings* and *The Curse of Calutha*.
- A tape or disk that holds several parts of a game starts at the first, where a tape used to start at the last, and goes on to the next when a part ends. The #part command starts another.
- The position a part saves at its end is carried to the next part without a file dialog. If the parts are separate files in one folder, such as the two disks of *Very Big Cave Adventure*, the next one starts by itself, also when one part is a .sna snapshot and the next a .z80. Parts that are played out of order, as in *The Big Sleaze* (part 1, then 3, then 2), are followed in the game's own order. Restoring a position that was saved in another game says whose it is.
- More ZX Spectrum games load or show their text properly, among them the original release of *Beatle Quest*, *Crystal Quest*, *A Tangled Tale*, *Countdown*, *Fortress of Keler*, *Firelance* and *Timetrap*, which used to hang.
- A Commodore 64 .t64 image that holds several parts, such as *Adventure in Time and Space*, offers all of them, where only the first could be played.
- A cracked Commodore 64 copy of *Spy Plane* that is packed behind the cracker's own intro loads.
- Some ZX Spectrum releases that couldn't be finished are repaired as they load, and can now be won: releases of *Adventure* (Paul McGuire), *Appleton*, *Beatle Quest*, *Birthday Surprise* (development version), *Colossal Cave Adventure* (Anubis), *The Dunshalt Donut*, *The Fantasy* (part 1), *The Gates of Garralon*, *Magical Mystery Tour* (first release), *Noah* (revised release), *Ocean Dancer* and *Orc Island*.
- The C64 Quill port of *Ship of Doom*, whose only copy lacks the commands for the rope, is repaired the same way.
- The only C64 copies of *Herpes or Bust* and *Night of the Walking Dead* can be won: in one, leaving the club forgot that you had paid the bouncer; in the other, the stolen locket could never be found again. Both are repaired as the game loads.
- Several rules now follow the original interpreters. Flags stop at 0 and 255 instead of wrapping round, which flooded level 4 of *April 7th* at once. Dropping something you wear no longer upsets the count of things carried, which left you too heavy to fly in *Alter Earth*, and a carried object that the game creates elsewhere is counted off. Taking something when your hands are full gives the game's message for that. A word is no longer mistaken for no noun at all (*Earthshock*'s COLLAR), and the extra PAUSE effects happen only in games whose interpreter had them.
- Some ZX Spectrum games that store their text uncompressed use BASIC keywords in it, such as *Murder Hunt* and *Castle of the Skull Lord*. The keywords are printed.
- "I don't understand" no longer runs into the next prompt.
- Games made with Gilsoft's PAW are named as such in an error message, instead of failing with "Invalid address".
- PAW games on tape (.tap and .tzx), such as *Theseus and the Minotaur* and the Zenobi re-releases of River Software's games, are no longer added to the library as Quill games.
- More ZX Spectrum tapes load: Gilsoft's own tapes of *The Crystal Frog*, *The Globe*, *Murder Hunt* and *Time of the End*, whose loaders read the game in their own machine code, and *Robyn Hode*'s A06 tapes, *Operation Stallion* and *Dome Trooper*, which load the same way; and the .tap files of *Bugsy* (both parts) and *Star Reporter*, whose games unpack themselves. *Die Strumpfovi* and its Slovenian version, *Smrkci*, play from their tapes and show their pictures. A few tapes of games made without the Quill, such as *Pripad II* and *Bukapao*, are no longer added to the library as Quill games.
- The Commodore 64's graphics characters, reverse video and colours are drawn, so the title box of *Yellow Peril* and the rooms of *Subsunk* are pictures.
- The Swedish game *De Vises Sten* shows its pictures, and it, *Brook the Barbarian* and *Herrgården* print their å, ä and ö.
- ZX Spectrum games show their user-defined graphics and the block graphics in the text, drawn in the text's colour, where they printed question marks: *The Boggit* writes DELTA 4 and the first letters of its authors' names with them. The © and £ signs print as themselves.
- A description that uses such graphics is printed as the Spectrum laid it out, 32 columns in the fixed-width Preformatted style, with each graphic one character wide. *The Boggit*'s title screen keeps its centred lines, and the J and F of its authors' names, each two graphics stacked, are drawn as single drop caps.
- A ZX Spectrum game's "press any key" marker that has no words, such as the flashing block *The Boggit* shows after its title screen, is left out instead of staying in the story.
- A location picture marked as a subroutine, drawn only as part of other pictures, is no longer shown on its own, so *The Boggit* no longer opens on an empty sword frame.
- User-defined graphics are read from the game's own table when the snapshot was taken before the game pointed the Spectrum at it, so *Galaxias*'s divider is a grey checkered row instead of a row of Ls.
- A later ZX Spectrum Quill game is recognised before it starts, instead of after a first attempt to play it as an earlier one, which put a few lines of misread text on screen in *Very Big Cave Adventure*, *The Boggit* part 3 and *Robin of Sherlock* part 1.
- A split-screen ZX Spectrum game's picture keeps its height and size from room to room. *Robin of Sherlock*'s forest path fills the empty space below its picture with black, which made the picture area grow to the full screen: the picture was drawn at half size, and after a room without a picture it came back full size with a tall black band underneath.
- A game that starts by asking for the position saved at the end of its previous part, such as *Very Big Cave Adventure* part 2, ends when the file dialog is cancelled, instead of opening it again and again. This also works in games that ask for a key between one load and the next, such as *Robin of Sherlock*, *The Boggit*, *The Big Sleaze* and *The Colour of Magic*: a key pressed only to go on no longer counts as the player doing something.
- Pictures that a ZX Spectrum game draws with coloured graphics characters, such as the locations of *Sub Sunk Adventure* and the frame round the title of *Hampstead*, are shown in their colours. Letters inside such a picture are drawn in the Spectrum's own characters, unless VoiceOver is on, when they stay text it can read.
- In a description laid out as the Spectrum's screen, each object the game lists starts on a line of its own again, instead of running on from the line before.
- ZX Spectrum pictures drawn with The Illustrator shade areas the way the Spectrum does. In *The Woodland Realm* the shading of the tree tops covered the whole picture and made it fill the window. Lines drawn to erase now erase, as in the original.
- Parts of an Illustrator picture that flash on the Spectrum flash in the picture window too, swapping their colours about three times a second, such as the BAR and POOL signs in *Bugsy*.
- A ZX Spectrum message that is a picture made of graphics characters, such as the map in *Sub Sunk Adventure*, is laid out as the Spectrum's screen and drawn as one picture, instead of running on as text and wrapping at the window's edge. Words painted inside such a picture, such as *Sub Sunk*'s "COLD ROOM" sign and "440 VOLTS", no longer split it into rows with gaps between them. With VoiceOver on, they stay text.
- A location's description and the objects there are printed in the story when the location is described, as on the Spectrum, whether or not the description uses graphics characters. Before, a description without them was kept in a text area above the story, redrawn every turn, while one with them was printed in the story, which made the two kinds of location look different.
- When a ZX Spectrum game prints in a character set of its own, symbols that set redraws as pictures are shown as those pictures, including after the game switches sets. *The Big Sleaze*'s title has its diamonds and the DELTA 4 logo again, laid out as on the Spectrum, where it showed {} and [\\]^|~.
- A ZX Spectrum colour change that a compressed word ends with takes its colour from the next character, as on the Spectrum, instead of swallowing it. *The Big Sleaze* part 2's reload message begins "To progress" again, not "o progress".
- A location description that a game lays out with spaces, such as a title page of centred lines, keeps its layout instead of running together into one paragraph, on the C64's 40 columns as on the Spectrum's 32. This affects the title pages of *Blizzard Pass* on the C64, *Bored of the Rings*, *Robin of Sherlock* and *Very Big Cave*.
- A message that a game lays out with spaces is printed the same way, when at least half its rows are set in from both edges and the rows are short. *Twelve Days*' title page, a message on green paper with every row padded out to the edge, is eight centred lines with blank lines between them again, instead of one paragraph. So are *Bugsy*'s title, the "GAME ENDS" screen of *The Hollow* and many other title pages, end screens, signs and verses.
- A position saved by an original Commodore 64 Quill game loads in UnQuill. With `UNQUILL_C64_SAVES` set in the environment, a C64 game saves in that format too, as a program file the original can load, and keeps all its object positions.
- A position saved in a later ZX Spectrum Quill game keeps the font the game was printing in and how many objects can be carried, in the two bytes where the original keeps them. A position saved in UnQuill and loaded in the original *The Devil's Hand* came back in the ROM's font, with no room to carry anything; and a position loaded in UnQuill kept whatever font and capacity the game had at the time.
- More symbols that a ZX Spectrum game's own character set redraws as pictures are shown as those pictures: #, $, &, *, +, <, =, > and @, when the set draws two of them to meet across the edge between their cells, as the halves of one picture. *Twelve Days*' hearts beside "Your True Love", drawn with # and $, are hearts again instead of "#$", as are the trees of *99Y*, the logo in *Murder off Miami*'s copyright line and the alien writing in *Demon from the Darkside*.
- In a description laid out as the screen, the text above its first picture or centred line runs on as text and wraps at the window's edge, as the text below the last already did, instead of breaking at the Spectrum's 32 columns.
- Where a game ends a line of a location description by filling the rest of the screen's row with spaces, the next line starts on a line of its own, as on the original screen. Before, it ran on in the same paragraph. *Blizzard Pass* on the C64 keeps the paragraphs of its introduction and puts each location's exits on a line of their own.
- A ZX Spectrum game made with another system is no longer taken for a Quill game because a table in it happens to contain the byte pattern UnQuill looks for. *A Shadow on Glass*, a *Graphic Adventure Creator* game, now gets a message that it isn't a Quill game, instead of a few blank lines and "Invalid address requested".
- Commodore 64 Quill games can be added to the library from their tape (.t64) and disk (.d64) images. These games are crunched, so the library now unpacks the image to find the game in it. Before, *Blizzard Pass* was the only C64 Quill game it recognised. Disks of the Scott Adams, Plus and TaylorMade games are still recognised first, so adding them is no slower.
- *Kontrabant 2* keeps its runner's clock, which counts down the minutes from the start of the game, so the gate past the sign room opens at a quarter past the hour and the game can be finished. Before, the clock stood still and the way north stayed shut.
- A Quill game played again after it ends no longer repeats the same random chances. *The Magic Journey*, which picks the object at its start by chance, always gave the stick, and the stick only ends the game at the demon; now the next game can start with something else, so the demo can be finished.
- The Amstrad CPC tape of *Prison Blues* loads whole. Its last block is written with the start of its data one bit late, as a real CPC reads it, and its words were cut short, so the game did not understand PULL and could not be played past the second turn.
- Spectrum tapes whose loader gives a CODE block an address of its own (LOAD "" CODE 60000) load it there, not where the block was saved from. In *24 Horas* the font was saved from inside the game, and eight rooms showed garbage instead of their descriptions.
- Spectrum tapes whose loader points CHARS at a font of its own (POKE 23606/23607) use that font, and symbols the font redraws as accented letters or quotation marks print as them: *24 Horas*'s á é ó ç, *99Y*'s Å Ä Ö Ü, *La Princesa*'s á é ó ú, and the opening quotes of *Fortress of Keler* and *Helm*.

### AGiliTy
- Games made with the Atari ST version of AGT can be played, such as *The Artisan's Tomb*. They used to fail with "Invalid game file format".
- *The Tomb of the Ancient Pharaohs* shows its room descriptions as text instead of garbage.
- Examining a container that is not open no longer lists what is inside it, as the original interpreter didn't. This used to give away items before the game revealed them.
- The 1997 release of *CosmoServe* types its title into the title box letter by letter, as its own interpreter did, when the Delays setting is on. Any key skips the typing. With the setting off the finished title is shown; the box used to be empty.
- The 1997 release of *Shades of Gray* shows the credits of its own interpreter on the title screen: plain names, Liz Ellison in place of Belisana, and Hercules on a line of his own. In both releases the names start one line lower, as in the originals.

### General
- Crunched Commodore 64 games of Scott Adams, TaylorMade and the Quill unpack about 40% faster on average, and a program that never finishes unpacking is given up on sooner: within a tenth of a second instead of up to a quarter of a second.
- *Winter Wonderland*, a Spectrum game made with Incentive's Graphic Adventure Creator, is no longer taken for a Level 9 game.
- Files whose first bytes are mostly zeros, such as many disk images, pictures and screen dumps, are no longer taken for Alan 2 games.
- Text now flows beside a margin image drawn right after a flow break, instead of running underneath it.
- A picture in the text no longer covers the lines above it when the theme sets a maximum line height. Its line is made tall enough for it, while images no bigger than a character keep to the theme's line height.
- Command-O no longer brings forward a file dialog or an old panel whose buttons do nothing. It reuses only an Open Game panel that is showing.
- Themes can have a light side and a dark side. With the new Light and dark mode check box on the Global tab of Preferences, Spatterlight follows the side for the system's appearance, and the small symbol before each tab title switches all of Spatterlight between light and dark mode. The colours a game takes from the theme, and the Infocom V6 screens, follow a switch while the game is running. The MS-DOS and DOSBox themes look the same in both modes, so their separate automatic versions are gone.
- New Atari ST theme: the look of Infocom's Atari ST interpreters in medium resolution, with the system font of the EmuTOS operating system and a block cursor.
- The DOSBox theme no longer has the CRT glow and scanlines. The MS-DOS theme keeps them.
- The character graphics of *Beyond Zork* and *Journey* (font 3) are drawn from the 8×8 bitmaps of the Atari ST interpreter in every theme, instead of a stretched font, so the boxes join without gaps. VoiceOver, speech and copying get real characters, such as box drawing, blocks and arrows. The Graphic font vertical stretch setting is gone.
- New themes keep unlimited scrollback, where the default limit used to be 30,000 characters.

## Release 1.5.6

### Serious bugs fixed

#### Crashes
- Fixes several crashes when autorestoring.
- Fixes a potential crash when an event reaches a recently closed window.
- Line input in an empty text grid window no longer crashes.
- Quick Look and the Finder thumbnails no longer crash on a damaged Blorb file.
- Fixes a crash when dragging a picture that has no bitmap.
- Fixes a potential crash when clicking a link in *Dead Cities*.
- Starting a sound on a channel that is already playing one no longer crashes (issue #77): the old sound could still be writing into an audio buffer that the new one had just freed. A sound that can't be decoded no longer crashes either. A burst of more than eight short sounds in a few seconds left a sound that could not be stopped at all, and the channel could hang forever when closed. Each sound channel no longer leaks an audio output.
- VoiceOver: An empty menu title in *Journey* no longer crashes, and neither does reading the menus of *The Unforgotten*.
- Bocfel: *Robot Finds Kitten* works again. Its patch was dropped by mistake in the previous release.
- TADS: TADS 3 error messages with string parameters were written past the end of their block, which garbled the messages or crashed. A deleted banner's child banners no longer point at their freed parent. A long path to the interpreter no longer overruns a buffer, and a TADS 3 game reading a text file no longer reads past an empty buffer, which could crash it.
- ScottFree: Resizing the window while the game selection menu of a disk image with several games is showing no longer crashes (Chris Spiegel).

#### Hangs
- Hugo: A game that pauses in a loop until it gets the key it wants, as the hint screens of *Future Boy!* do, no longer spins forever at full CPU without ever asking for a key.
- Hugo: Fixes a hang when a game asks for the foreground colour 20.
- TADS: A TADS 2 game that is stuck in a loop, running for about five seconds without reading input or printing anything, is interrupted as if you had pressed break, and the turn is undone. *Six* does this when a one-letter word is typed at its death prompt in HTML mode.
- Sound decoding runs at the right thread priority, so the main thread no longer waits on it in a priority inversion, which creates a hang risk.

#### Reading or writing outside memory
- Level 9: A message number past the end of the message table prints nothing instead of memory garbage, and the object search can no longer overflow its stack. Games detected as version 3 no longer list nonsense exits read from past the end of their exit table.
- Comprehend: A picture whose drawing instructions end in the middle of an operation stops drawing there instead of reading past the end of the picture data. A double hi-res line that spans all 256 rows is drawn, where it used to scribble across the whole page.
- Comprehend: A double hi-res rectangle fill stays inside its bounds, where it used to fill the whole picture, so the items at the beaver dam in *Talisman* no longer wipe the room.
- Damaged Z-code, Blorb and NEO files are refused instead of being read past their end.
- Hugo: Hugo files older than version 2.0, whose header is laid out differently, are refused instead of being run and read past their memory. A game that moves an object into something that isn't an object no longer writes past the object table, so the award ceremony in *Doom, Death, Destruction and All That* plays to the end.

#### Lost data or settings
- Updating a library from an older version of Spatterlight no longer replaces the game titles with file names. If the library can't be moved to its new shared location, Spatterlight keeps using it where it is and tries again at the next launch, instead of quitting.
- Your "Old settings" theme is no longer overwritten, recreated or deleted with each new build of Spatterlight or by Rebuild Default Themes.
- Purging pictures no longer deletes picture files that belong to the game.
- Verify Library no longer acts on games that have been deleted, and can't remove the game you are playing.
- Data downloaded from IFDB no longer overwrites the headline with the year; the year goes to the first-published date. When Download Info changes a game's title while its title cell is open for editing, the old title is no longer written back and marked as edited by you.
- A home folder name with non-ASCII characters no longer breaks autosaves and temporary files.
- Text typed at the prompt but not yet sent survives an autorestore with every character deletable. An autosave taken while the game was waiting for the line, as Scarier up to 1.5.5 wrote when the game was closed, kept the typed text in the window, and the new session fenced it in as game output before putting the typed text back behind it: the first few characters could not be deleted, and the input was there twice.

#### Security
- Spatterlight no longer accepts an untrusted certificate when talking to IFDB.

#### Games that could not be played or finished
- Level 9: Typing a number works in every game: commands like WAIT 25 failed in *Lancelot*, *Scapeghost* and *Ingrid's Back*, because the number was not stored the way the games expect.
- Level 9: A failed RESTORE goes back to the state before the command, so a game that prepares for the restore first, as *Ingrid's Back* does, no longer carries on into the wrong part when the restore fails.
- Level 9: A ZX Spectrum image of the oldest release of *Snowball*, which could not be played, now works: a control byte in its dictionary ended the dictionary early, so every word after it was unknown. The *Silicon Dreams* version was not affected. A tape game's part number now counts from the first tape of the set, so *Ingrid's Back* can load its part 3.
- Comprehend: Saved games from the second disk of *The Crimson Crown* and the Lands Beyond half of *Talisman* load correctly from the start of the game or from an earlier part. Earlier *Talisman* saves from the desert still load, but some need the Lands Beyond half to be running first.
- Quest: A Quest 4 take message written by QDK as `error <defaulttake; ...>` is used as the take message (a deliberate deviation). Quest itself doesn't recognise the name and overwrites the game's "I don't understand" message with it, so *The Mansion* answered "You pick it up." to every command it could not make sense of.

### Bocfel (Z-code)
- Random events continue the same way after an autorestore: the random number generator is saved exactly, where it used to be re-seeded from the new session.

### Scarier (Adrift)
- Some Adrift 4.0 games have ALRs (text substitutions) written for the older take wording, which the 4.0 runner never prints. Scarier now texts the older wording against a game's ALRs (a deliberate deviation from the original Adrift Runner), so Hubert's retorts in *To Hell in a Hamper* appear, and the "already got" replacements in *Cursed* and a dozen other games fire.
- An ALR that contains its own replacement text is now only printed once.
- Adrift games keep more text styles from their original markup: before the game window opens, Scarier counts the bold, italic, monospaced, size and alignment combinations the game's text uses and gives the most used ones Glk styles of their own, so a centred 20-point title prints centred and large, and the 14-point title every Adrift 4 game opens with is no longer bold. A combination left without a style of its own falls back to the nearest one. The look with "Games can set colors and styles" off is unchanged.
- A game's background and text colour, as set by `<bgcolour>` and the like, are kept when the game is autorestored, where it used to come back in the default colours.
- An Adrift 5 sub-event timed in seconds, on an event otherwise counted in turns, now runs on a real-time clock of its own as in the original Adrift Runner, and pausing, resuming or stopping the event acts on it. Its countdown is kept in saved games and autosaves.
- The `Held` and `Worn` lists of Adrift 5 text functions follow the Runner's rule for their argument: nothing, True, 1 or -1 includes what is inside carried containers, False or 0 gives only what is held directly, and anything else gives an empty list. `.List` now follows an object that has children with what is on or in it, unless its arguments contain "false" or "0".
- A status that no longer fits beside the room name in the status bar moves to a second row under it, instead of being cut off, and moves back up when the window is wide enough again.
- A game that asks for score notifications now starts with them on. The original Runner ignores the setting, so this is a deliberate deviation. The notice is no longer repeated when a game is autorestored right after a scoring turn, and NOTIFY SCORE is answered by the NOTIFY command instead of printing the score.
- The room name is no longer printed twice in Adrift 3.9 and 4.0 games that open their room descriptions with the name themselves, which about twenty known games do.
- A full stop separates commands in every Adrift version, so `n.e.s` and `x me.look` work, and a full stop, exclamation mark or question mark at the end of a line is ignored, so `look.` and `x me!` are understood. In Adrift 4.0 games, commas in a list of objects read as "and", and `take lamp and the keys` is no longer split into two commands at the article. A "then" inside a longer word no longer cuts the line in the wrong place, as `x athens then look` did. These are deliberate deviations from the Runners.
- The next line can answer a question: after `take` and "Take what?", typing `coin` takes the coin, and the same goes for "Drop what?" and Adrift 4.0's "Where do you want to put the coin?". A bare OPEN, CLOSE, LOCK or UNLOCK asks what to open, close, lock or unlock.
- `sit stool` sits on the stool, where the Runners sit you on the ground unless the line says "on". GET IN, GET ON and GET OUT OF are treated as movement and no longer try to pick the furniture up. Both are deliberate deviations.
- FIND and WHERE IS answer "The fire is in house." rather than the Runner's "The fire is house.", and a capitalised room name such as "Drake Stables" keeps its capitals. Games whose own text substitutions depend on the Runner's wording keep it.
- Smaller wording fixes: "1 turn" rather than "1 turns", no "(Absolutely nothing)" or "(Nobody)" echoed for a pronoun that has never been set, no "I don't understand what you want to do with Creature." before the answer to `creature, take tube`, the exits are listed after "Unknown place" and "Just a direction", taking something you are wearing in an Adrift 4.0 game says you are already wearing it, and refusing to take a character with no alias in a 3.7 or 3.8 game names the character.
- Closer to the Adrift 4.0 Runner: `drop all` lists what was dropped before any text from the game's tasks, `put on all` wears everything wearable, `take from table` asks "Take what?" instead of taking the table, and objects in a dark room that you have not yet seen lit can't be examined or taken. An object that is present is no longer hidden by an absent one with a longer name, so `get rocking chair` in *House* takes the chair that is there. An object described as "empty", like the milk bottle in *Goldilocks is a FOX!*, can be examined and worn again. In 3.9 games, `take off all` undresses instead of picking up the room, and `get on stool` stands on the stool.

### Plus
- The IFID of the *X-Men* prototype is now properly calculated.

### Level9
- Punctuation typed in a command reaches the game instead of being turned into spaces, and abbreviated words are resolved the way the original interpreter resolves them: fewer than four letters only count as an abbreviation when no later word starts the same way.
- Text after "!" is no longer wrongly capitalised, so *Ingrid's Back* prints "copyright" in lower case, as the original does.
- Pictures that are clipped to the window are decoded correctly in the PC, Atari ST, Amiga and Macintosh formats, where the rows used to drift, and a missing picture draws nothing, not even its frame. A game in text-only mode that chains to its next part stays in text-only mode.
- A game's call to return to the operating system now properly ends the game.

### Question (Quest)
- Quest 4 and Quest 5 games get text styles from their original markup: before the window opens, Question counts the bold, italic, size, alignment and (in Quest 5) monospaced combinations the game's text uses and gives the most used ones Glk styles of their own, so a centred 20-point title prints centred and large instead of as plain bold. A combination left without a style of its own falls back to the nearest one.
- Quest 5 text now considers `font-size`, `font-family`, `text-align`, `<font>`, `<h1>` to `<h6>`, `<center>`, `<pre>`, `<code>` and `<tt>`, measured against the game's own font size, and the centred title and other `PrintCentered` text is centred.
- Underlined text prints in the italic style instead of in reverse video, which looked like a selection.
- A Quest 5 message that leaves a tag open, such as Warriors' `<b>...<b/>`, no longer turns the rest of the game's text bold: as in Quest Viva, the tag ends with its message.
- A Quest 5 heading, paragraph or centred block that starts or ends in the middle of a line now breaks the line, as a browser does, so the memos in *All Visitors Welcome* and the achievement certificate in *L Too* no longer run their lines together. A block that begins its message, which nearly all do, adds no blank line.
- A Quest 5 `show menu` no longer prints its caption twice, as the first line of Warriors' character questions ("Name: ...", "Your gender?") did: Quest Viva shows the second copy only in the popup, which goes away once it is answered.
- A Quest 5 game that draws its own bar of clickable words into the page, like the topics under the command line in *Spondre*, now gets them on extra lines of the status bar, where each word can be clicked. A game that hides the side pane used to lose them altogether.
- Quest 5 text is spaced the way a web page spaces it: line breaks and indentation in the game's source no longer show, and a run of spaces counts as one. *Spondre*, which indents and hand-wraps its text, used to print every paragraph indented and broken mid-sentence.
- SIDEBAR, SIDEBAR WIDE and SIDEBAR NORMAL now show a Quest 5 game's side pane even when the game hides it, and SIDEBAR OFF hides it. SIDEBAR AUTO gives the choice back to the game. The setting is kept in the autosave.
- Quest 4 and Quest 5 games can be shown in their own colours. A game that declares a page or text colour of its own, repaints its background in play, or prints text in a colour that reads on its page but not on the theme's starts in its own colours: the page and the text in the colours the game asks for, the status bar in those colours inverted, and a Quest 5 side pane and link bar to match. A game written for Quest's plain white page keeps the theme. COLOURS ON and COLOURS OFF switch between the two, COLOURS says which is in effect, and the choice and the colours the game has set are kept in the autosave. *Deeper*, whose header gives the same colour for the text and the page before it sets maroon on beige as it starts, follows the colour it sets, so its character creation form is readable, and the clickable words under *Spondre*'s status bar are drawn in the status colours like the rest of the bar. The look with "Games can set colors and styles" off is unchanged.
- A Quest 4 side pane follows a background or foreground colour the game sets in play, as Quest 4.1.5 does, where it used to keep the colours it opened with until the next COLOURS toggle.
- Quest 5 page and block backgrounds are drawn as in Quest Viva. A background the game sets with CSS on the output area wins over SetBackgroundColour, so the Hub in *Pixie's Quest* shows its text on white instead of black, a CSS background on a span or block colours that text, and a block with a background is drawn as a rectangle from margin to margin instead of a ragged run of colour. RESTART and RESTORE start on a fresh page, so a game restored from a red warning screen no longer stays red.
- A text file a Quest 5 game shows in a frame, as the cat and ls commands in *Pixie's Quest* do, is printed in monospaced text instead of being dropped.

### Hugo
- A fatal error in a game is shown in the window and printed to the terminal, where it used to just close the window.
- Fixes resource lookups that could never use the last slot, and the *Guilty Bastards* windows being resized after a full-screen clear had given their slots to other windows.
- A Hugo game is told the screen is one column narrower than it is, not two, so status lines, menus and centred text reach a cell closer to the right edge. A window that starts at the left edge and nearly spans the screen is stretched to the right edge instead of being shifted right.
- A background colour the game sets without clearing the screen, as a restored game does when it sets its colours again, fills the main window at the next prompt, where the old colour used to stay behind the text.

### TADS
- HTML TADS games now run as HTML TADS games, in TADS 2 and TADS 3 alike. Spatterlight translates their markup into Glk windows, styles, pictures, links and sounds rather than embedding an HTML renderer, and games are told they are on a multimedia interpreter. Glk has no font sizes and faces, strikethrough, super- or subscript, so these are ignored, underlined text prints in italics, and headings in bold. Web and mail links stay plain text, so that a game can't open a browser or mail client.
- Text follows the game's markup. Each game gets its own 11 Glk styles, chosen by scanning the game file for the combinations of bold, italic, monospaced and centred text it uses most. Colours from `<BODY>` and `<FONT>`, headings, lists, `<CENTER>`, `<HR>` and `<TAB>` are followed, and a colour set by a restored game recolours the text already shown.
- Banners work, both the `<BANNER>` tags of TADS 2 and the banner API of TADS 3, with sizes in pixels, sizes fitted to their contents, and the game's colours. A clear screen removes the `<BANNER>` windows.
- Pictures are shown: inline, in the margin, in banners, and in resource files alongside the game, where a resource file replaces a game file's resource of the same name. A table of pictures is laid out in a graphics window of its own, and a picture alone at the edge of a page opens a graphics window beside the text, as the borders of *1893*'s intro do. A picture with an image map can be clicked where the map allows it, as with *1893*'s and *Golden Skull*'s compasses, and otherwise gets a row of links under it, named by the map's areas. MNG animations play, as in *Macrocosm* and *Antiquest*.
- Links work: a click sends a command, adds to the line being typed, or presses a key, as the game asks, and the command appears after the prompt as if typed.
- Sounds play with the queue rules of HTML TADS: four layers, each with a queue, repeats and loops, random sounds, volume, and fades and crossfades. A sound that can't be played shows its ALT text.
- Tables are written out line by line, with a row to each line and a gap between the cells, keeping the cell colours. Status lines made of tables stay in their columns, as in *Threnody*.
- Games that depend on these details now work as written: the credits of *Tomorrow Never Comes* roll up their banner a row at a time, the starfield of *Macrocosm*'s intro is drawn beside the movie, and the upper picture banner of *1893*'s About page no longer scrolls. An end tag with no start tag open closes the innermost open tag, so a stray `</A>` in *Drool* doesn't leave the rest of the text bold.
- A slideshow paced with timeDelay, such as the intro of *Six Stories*, shows every frame instead of jumping from the title to the last one.
- The guess between MacRoman, Windows and Cyrillic text in older games is better: the bullets in the status line of *Ruined Robots* no longer turn into Cyrillic letters.
- New HTML TADS check box on the Format tab of Preferences, on by default and set per theme. With it off, TADS 2 and TADS 3 games run as on a text-only interpreter. The change takes effect the next time a game is started.

### Comprehend
- In the Lands Beyond half of *Talisman*, a double hi-res picture that changes the colour its current fill pattern is built from now repaints with the new pattern at once, as the Apple II interpreter does. The pattern used to keep its old colours until the next fill-colour change, so five desert pictures came out with wrong fills. Every Lands Beyond room picture now matches the original byte for byte.
- The DOS version of *The Crimson Crown* prints its ending when you win, where it used to print just "x".
- The "Preferred graphics" pop-up on the Format tab of Preferences is now a "More Comprehend colors" check box. Checked, the default, gives the PCjr pictures of the DOS games and the double hi-res pictures of the Apple II games; unchecked gives CGA and standard hi-res. Existing settings are kept.

### VoiceOver
- VoiceOver lands on the last move when a game window is activated, instead of reading all the game text from the start (issue #80). Each move is now an accessibility element of its own ("move 3 of 11"), and after a move has been spoken, when the window goes to the background, and after an autorestore, the last move is kept as the focused element, so that switching to the game reads that move only. When VoiceOver does not read the move itself, the Interrupt VoiceOver when appropriate announcement speaks it instead, as described below. These elements exist only while VoiceOver is running.
- The Interrupt VoiceOver when appropriate announcement of the last move is made when VoiceOver has fetched the game text after landing on the window, rather than a set number of seconds after the window became active. It no longer races VoiceOver, so the Interruption delay no longer needs tuning by trial and error: too short a delay used to be talked over by VoiceOver's description of the window, and too long a one let the start of the game text be read again. The slider now sets how long that description ("Curses window, edit text, line 4") may go on before the move is announced, and its default is zero, which cuts the description off at once. A longer value lets you hear the description first. The announcement cancels VoiceOver's reading of the whole text, which otherwise starts some ten seconds after landing.
- The same cue times the first description of a menu VoiceOver detects, and the text spoken after a *Journey* dialog closes: when the game window has just become active, they are spoken once VoiceOver has begun describing it, rather than after a fixed wait that sometimes ended under that description. Elsewhere their timing is unchanged.
- New setting in the Speech menu, Limit VoiceOver to Last Move (Alt+Command+T), remembered between sessions. With it on, the game text area shows VoiceOver only the text from the last move on, so moving the VoiceOver cursor onto it reads the latest move rather than scrolling to the top and reading everything. Earlier moves are still reached through the Command history rotor, which now lists the moves themselves, and the Speak Previous Move command. The Links rotor works within the visible text, and VoiceOver's text search (VO-F) also finds text in earlier moves, landing on the move that holds it. Toggling the setting announces the new state.
- The VoiceOver command history rotor (issue #26) no longer records the line you are still typing as part of a move when a timer or a window resize fires, so the moves no longer start in the middle of a command, and the rotor no longer says "No items" when VoiceOver hands it an empty current item.
- VoiceOver rotor fixes.
- VoiceOver announces the text of notification bezels even with bezels turned off.
- VoiceOver says "End of command history", not "Start", when stepping past the newest command.
- VoiceOver no longer names a picture that has been cleared away.
- The VoiceOver labels of pictures and the input history are localised.
- VoiceOver announcements made with no game window open, such as "1 alert reset" in the Preferences window, are no longer lost.
- The VoiceOver menus of the Infocom Z6 games read accented letters correctly.
- In *Journey*, VoiceOver no longer capitalises names wrongly ("AnnA" for "Anna"), the menus come back correctly when the game is autorestored, and rebuilding the dialog no longer drops a character.
- In *Bureaucracy*, the VoiceOver form reading is fixed, and an instruction waiting to be spoken survives an error message.
- A menu read by VoiceOver no longer speaks the instruction for a key twice. The *Journey* dialog no longer shows the last move twice.
- VoiceOver finds the menus of HTML TADS games, including those of the TADS 2 menu library, two-item menus, and the hint menu of *Thaumistry*.

### General
- Commodore 64 pictures in the Scott Adams, Plus and TaylorMade games use the Colodore palette from the VICE emulator, so their colours are darker and closer to the real machine. The small pictures of *Pirate Adventure* and *Voodoo Castle* also had dark and light grey swapped, and those are now correct. Their room pictures are centred the way the original does it, which moves the hidden voodoo room in *Voodoo Castle* one cell to the left.
- Atari 8-bit pictures in the Scott Adams and Plus games use the palette from the MAME emulator. Some colours differ from it on purpose, so that an overlay matches the room under it and shows no edge where the original recoloured the whole picture, as with the drawbridge in *The Sorcerer of Claymorgue Castle*, the air duct in *Spider-Man* and the toolbox in *Buckaroo Banzai*.
- Companion files of multi-disk games are found when they are named just "Side 1.dsk" or "disk a", and in folders with brackets in their names.
- A status line in a grid window that stops a few cells short of the right edge, as every Hugo status line does, no longer shows those cells in the colour of an earlier clear. After the help menu of *Colossal Cave*, the end of the blue status line used to be white until the next turn.
- The invisible line break that ends each row of a grid window no longer carries the normal style's background colour. It showed as a block in the right margin of a full-width row drawn in another colour, such as the status rows of a Quest game shown in its own colours.
- A grid window collapsed to no rows, as the upper window of a Z-machine game is when it closes, comes back blank when it regrows, as the Glk specification says it should. Bocfel no longer has to clear it itself.
- A hyperlink in a status line or other grid window keeps the colour of the text around it. It used to take the normal text colour, which made links invisible in a reverse-video status line. Clicking one now scrolls the story to the new text, as a click in the story window does.
- The input field in a grid window no longer draws a focus ring, which could hide an underline caret.
- Quick Look previews and Finder thumbnails now cover every game type the library opens: Quest 5, Archetype, ZX Spectrum snapshots and tapes, Commodore 64 disk and tape images and Apple II disk images. Finder thumbnails were missing for most types, because macOS refuses the DAT type and dropped every type listed after it. The TAP tape type was registered under the wrong extension.
- The Quick Look preview of a Blorb keeps its paragraph breaks and shows characters such as `&amp;` decoded, and the preview of an iFiction file colours all its entities, is readable in dark mode, and says so when the file can't be parsed.
- The story name stored in a Blorb file is read correctly, where it used to come out empty for the Infocom Blorbs, and the cover picture is chosen the same way everywhere. A Blorb whose cover entry names a picture that isn't there falls back to the first picture.
- In data downloaded from IFDB, the forgiveness rating is stored, dates in odd formats are understood, and the language is stored as a code, so "French, English (fr, en)" becomes "fr". Covers downloaded from IFDB are saved straight away, and Open in IFDB works for games without an IFID.
- Games with the older Zoom-style IFIDs are matched the same way as babel does.
- Verify Library doesn't import games that have several IFIDs again. The check for missing files and for dropped files ignores the case of the file name, and the check for files in the Trash only matches the Trash folder itself. When looking for missing files in a moved folder, a folder name no longer matches inside a longer one, such as "Games" inside "MyGames".
- Exported metadata escapes characters that are special in XML. Files ending in .zlb and .gblorb are recognised as Blorbs.
- Sorting the library by the Liked column works, and the window subtitle shows the right count. Copying and pasting covers in the info window is fixed, and the temporary file a dropped cover is read from is deleted. When organising the library, a game's group is only recorded once the file has actually been moved. The "taking a long time" alert is no longer shown after a game has failed to load.
- The copy of *Beyond Zork*'s SCREEN.DAT title image that the import code makes is now deleted afterwards.
- Changing only the size in the font panel no longer resets the font to a different family. The Right and Center alignment buttons were swapped on Intel Macs. The baseline of the DOSBox and Montserrat themes is fixed. Out-of-range values for the default size and the update check interval are corrected, and the quote box checkbox shows the right state.
- Removing the light mode override of a theme works.
- Notification bezels shown in quick succession wait their turn instead of drawing on top of each other. The Game Over bezel gets the right tint, and vector covers and tall portrait covers show correctly in bezels.
- Characters outside the Basic Multilingual Plane work in preloaded input, replies and erased text, and the position in a Unicode file stream is kept correctly.
- A sound that can't be decoded is not played again after an autorestore. A fade in progress when the game was autosaved continues with the right timing, and volumes out of range are clamped. A sound that can't be resumed after a pause starts again from where it was. Autosaves stay compatible with older and newer builds.
- ZX Spectrum beeps play at the exact pitch (a 4000 Hz note used to play at 4410 Hz), and a tune stops when the game ends.
- Graphics windows with a transparent background resize correctly, edges no longer grow softer with each resize, and the window is redrawn when moved to a screen with a different resolution. A click no longer counts as a drag unless the mouse moves at least 3 points, and dragging a graphics window drags a picture of its contents.
- A dragged picture can be dropped as a file, for example into Terminal.
- Images replaced by a game are read in full. Placeholder rectangles in a Blorb file are kept, a picture that fails to load no longer leaves the previous one showing, and the temporary files of replaced pictures are deleted once decoded.
- JPEG pictures with Exif data are recognised.
- In text buffer windows, turning echo on and off works, clicks on hyperlinks are only sent when the game is waiting for one, a margin picture keeps its link when rescaled, and clearing the scrollback is fixed.
- Scrollback trim no longer happens on a background thread. Also, only off-screen text is trimmed.
- Line input after a prompt that ends with a newline, such as "Name?", starts on the next line instead of at the end of the prompt. Text printed after a game takes back part of its output is no longer paged past unread, and auto-scrolling no longer stops there.
- A margin picture at the bottom of a text buffer window no longer leaves blank space below the text or makes typing jump, scrolling to the bottom keeps the input caret on screen, and a window scrolled up from the bottom comes back where it was after an autorestore.
- Up-arrow in the command history stops at the oldest command again after the first hundred or so. Typing in a grid window no longer goes wrong when the text is over the length limit, splits accented characters or refuses deletions.
- A merged quote box, such as the side-by-side quotes in *Trinity*, is restored in the right place, and the turn count is kept across an autorestore.
- Graphics window autosaves are far smaller (a *Journey* autosave went from 6.2 MB to 30 KB).
- Impulse Tracker (IT) music is recognised instead of being taken for MP3, a fading sound no longer keeps its channel alive, and MIDI music that can't be started is reported to the game as failed instead of silently doing nothing.
- The status icons in the library's found column are a fixed 14×14, which may make them show up on macOS 10.13.
- Comparing a downloaded cover with the one a game already has uses Vision feature prints on macOS 10.15 and later, so re-encoded or resized copies of the same picture are recognised.
- In Preferences, the "Game specific hacks" check box is now "Disable game-specific hacks", the selected theme is restored as soon as the theme list loads, and editing a built-in theme straight after opening the window makes only one copy of it. The window reopened at launch is the right size from the start, instead of resizing itself a moment after it appears, and switching panels quickly no longer hides the preview. The Show Info toolbar label is the same on all macOS versions.
- The Preferences window no longer opens with an empty band where the theme preview would be, which could happen with the preview hidden if the window was last closed on a taller tab or with the preview showing. The preview is also the right height the first time it is shown, where it could come up too short for its text.
- In text grid windows, such as status lines, making the window narrower no longer leaves the last character of each row behind. A selection that ends at the last character is kept when the game is autorestored.
- Files ending in .glb are recognised as Blorbs, as the library already accepted them as games.
- Each theme can give the input caret a shape of its own: the usual line, a block or an underline, set with the new Cursor shape menu on the Details tab of Preferences (issue #39). The built-in MS-DOS and DOSBox themes use a block.
- A theme can ask for a retro CRT look (issue #6): a faint phosphor glow around the text, and scanlines with a darkened vignette over the window, set with the CRT glow and CRT scanlines check boxes on the Details tab. The MS-DOS and DOSBox themes have both on. The effects are drawn over the ordinary text views, so selection, links and VoiceOver work as before, they follow the window between Retina and other screens, and they are left out while the system Increase contrast or Reduce transparency options are on.
- A game asking for the size of a window in cells now gets the whole cells that fit, where it used to be rounded to the nearest cell, so a game that fills its status line no longer wraps the last character. A fixed-size split gets enough pixels for the cells it asks for.
- Text runs beside a margin picture at the top of a window, where the first line used to run over it, as with the vignette in *According to Cain*.
- A window that grows as a key is pressed, such as a map window above the text closing when a command is entered, no longer pauses auto-scrolling in a game with a timer or a running command script, which left the reply partly out of view.
- A scrolled-back window keeps its place across fullscreen. It used to creep further down on each round trip, by about 384 characters in *Curses*. A window made taller by a live resize likewise keeps its bottom line, rather than its top one.
- A text grid window as tall as a fullscreen window keeps its text, where it used to go blank until leaving fullscreen, as in the TADS game *Space Shooter*.
- A row that exactly fills a text grid window is no longer followed by a blank row when the game then prints a newline, as in *Space Shooter* at 80 columns. A cursor moved past the right edge of a grid wraps to the start of the next row, as the Glk specification says, where it used to be carried as many rows down as it was columns past the edge.
- A text grid window follows the window while it is dragged narrower: it used to keep its old width until the drag ended, and a drag that narrowed the window and widened it again in one go left the grid a drag's width too wide, with more columns than fit, until the next resize put it right.
- The work of leaving fullscreen is done once, after the exit animation. It used to run a second time on the system's notification, which could send the game the fullscreen size first. *Narcolepsy*'s window mask now always follows the size of the game view, so the workaround that nudged the window a pixel wider on leaving fullscreen is gone. The exit animation also keeps to the system's schedule: it used to finish after the system had started moving the window back to the desktop, which froze the window's picture for a moment while its frame still moved.
- The command history survives an interpreter closing its story window and opening a new one in the same turn. Scarier does this when you type GLK COLOURS ON or GLK COLOURS OFF, and the Up arrow found no earlier commands afterwards.

## Release 1.5.5

### Scarier (Adrift)
This time, most of the work has been done on the Adrift 4 and earlier side of Scarier. By analysing the original Adrift runners and running lots of custom tests, the output of Scarier was painstakingly made to exactly match that of the original Adrift runners. This is kind of important, as many games use something called [ALR](https://www.ifwiki.org/ADRIFT_Language_Resource), which is basically a list of replacement strings. *Asteroid Aftermath*, for example, replaces the parser output

`Which satellite.   satellite,  satellite,  satellite,  satellite or  satellite?`

with

`Please refer to a satellite by its correct name or number.`

However, getting the output this exact meant porting a lot of original bugs and glitches over to Scarier, which isn't ideal. Many of these quirks did *not* fix any ALRs or other problems, but only made the games worse. So after spending a lot of time (and tokens) making sure that output and functionality were exactly like the original runners, a lot of time (and tokens) was spent on making output and functionality differ from the original runners again.

The goals were to fix as much broken stuff as possible, make things work as the authors intended, minimize player frustration, and at least keep the user experience on par with the original SCARE interpreter. To this end, 37 games whose own data makes them unwinnable, such as *Ebony's World* and *Bedlam*, are patched on-the-fly, and can now be played to the end in Scarier. The command GLK PATCHES OFF will remove all patches for the original broken experience.

All of the 609 tested Adrift-4-and-earlier games that have an ending can now be completed in Scarier.

#### Adrift 3.7 to 4
- A title picture now either gets its own graphics window, filling the screen until you press a key or click, or if it is small enough, is drawn inline above the story text. It no longer squeezes the opening text into a strip below it and confusingly scrolls the text instead of closing when you press a key.
- Two new assist hacks, for repeated tasks and room restrictions, join the ones for combat and movement, and 13 known games now get the assists they need turned on automatically, with a notice at startup that names each assist and the command to turn it off. The assists are now consolidated under one command, GLK ASSIST: for example GLK ASSIST COMBAT, which makes the combat work in games that have been converted from Adrift 3.9 to 4.0. Turn it off with GLK ASSIST COMBAT OFF.
- The more sensible and non-broken parts of the battle system are implemented to work just like in the 3.9 and 4.0 runners. Replies to "Who do you want to attack?" and "What do you want to attack X with?" are actually understood. THROW works as a battle command, asking who to attack when no target is named, and stamina recovery works runner-accurately.
- A character killed in battle is dead for good: its walks stop, and WHERE IS THE GUARD answers "Guard is dead!". The one exception is a deliberate deviation from the runners: when a game's own death task hides the character and gives it back its stamina, the character is allowed to walk back in. *The Town of Azra* does exactly this to let you keep hunting bandits and deer, which never worked in the original runner and made some of the game's goals unreachable.
- The battle narration now uses the correct perspective, "I hit the guard" rather than "You hit the guard" in a first person "I" game. 
- In 3.9 games too, a task that raises a character's stamina, strength, defence, accuracy or agility stops at the attribute's maximum. An attitude is stored as written, and a 3.9 speed change lands on the character its author meant.
- A battle command naming several targets asks which one you mean and strikes only that one. This is a deliberate deviation: the runners struck every character the line named and then asked which one you meant.
- The original metacommands, such as PAST, BYE, END and ENDGAME, are implemented, and Scarier-only commands — STATS, HINTS, BRIEF, VERBOSE and NOTIFY etc. — no longer quietly steal the game's own custom tasks.
- UNDO prints the output of the turn it restores, just like the runners do.
- Autosave now stores the entire session: the last command that AGAIN would repeat, command history, pronouns, a pending "Which one?" question, verbosity and notification settings.
- Once an object has been listed as being in or on something, it can be referred to. 
- An object inside another can be taken even if it matches a broadly defined game task, such as `get *stove*` in *Warlord*.
- A never-seen object can no longer shadow a similarly named one in your hands.
- A command that refers to several objects with the same name, such as OPEN DOOR with a red and a blue door, asks which one you mean instead of acting on all of them.
- TALK TO gives the runner-accurate response "Use the format 'ask [character] about [subject]'."
- The carry count in 3.9 games matches the runner, which makes it possible to take the belt pouch in *Lara Croft: The Sun Obelisk*.
- Bold, italics and underline are now flags that are either on or off, rather than a nesting counter. An intro that forgets to close a tag no longer leaks its style into the next paragraph.
- Timed events and character walks follow the runners more closely: walk steps land on the exact tick.
- A character with a walk will now properly get hidden.
- Events recheck the restrictions of a task that has already run, and the turn an event starts is itself a tick.
- GLK NOTIFY turns score notifications on or off, and GLK STATUSLINE (or GLK STATS) prints the status line, even in games that have tasks of their own called NOTIFY or STATUSLINE. GLK SUMMARY no longer turns verbose mode on.
- A game that stops because of a fatal error now says why, where it used to stop without a word.
- Text-heavy and event-heavy games are considerably faster. The ALR table is indexed instead of scanned in full for every line, undo snapshots are no longer compressed, and the map's unchanging data is read once per game rather than at every prompt.
- Text set in Wingdings, Wingdings 3 or Symbol is translated to Unicode, as Webdings already was. Games that use symbol fonts — the aliens' speech in *The Most Average Man in the World*, the row of droplets in *The Reluctant Resurrectee* — read as the author intended.
- All of the above is held in place by a regression suite that replays a walkthrough for more than 400 Adrift games, and by a library of transcripts recorded from the original 3.7, 3.8, 3.9 and 4.0 runners (for every game that starts in them.)

#### Adrift 5
- Turning the music off at a game's opening question — the name prompt in *Grandpa's Ranch*, for instance — now keeps it off once play begins (reported by Dan Fabulich).
- Identical `<# #>` expression tags inside one block of text all show the first one's value, as the original runner's replace-all does.
- Fixes an occasional crash when a game resumed from an autosave tried to load a picture or a sound.
- Scarier can now be built with Visual C++, and plays the pictures and sounds of Adrift 5 games under Windows Glk (Dan Fabulich).
- The status line updates properly during dialogs and window resizing.
- Adrift 5 games now load through Glk rather than directly from disk, so the interpreter also works in ports without a file system (such as Emglken) (Dan Fabulich).

#### Both
- The default map colours are now less flat, with in-between tints added to the previous strict monochrome (Dan Fabulich).
- The GLK MAP COLOUR command has been removed: the map is always drawn in the standard colours (Dan Fabulich).
- Maps now have zoom and pan buttons. GLK ZOOM (N) sets an exact zoom factor from 3 to 32; below 10 the rooms lose their names, to give an overview of a big map. The Up and Down badges now show an arrow rather than a letter (Dan Fabulich). The buttons also work while the game waits for a keypress or a pop-up answer, the map is redrawn at each such pause so that it keeps up with a cutscene, and rooms on another level than yours are drawn fainter than before.
- Clicking just off a side or corner of your own room on the map walks one step that way, when the room has an exit there, even into a room not yet seen.
- A walk started by clicking a room on the map begins on the prompt's own line, in the input colour. In Adrift 4 games it no longer answers "I don't understand what you mean!" first, or runs whatever was half-typed. A click on a room does nothing while a game is asking a question rather than waiting for a command.
- Autosave also works at a "press a key" pause, so a long cutscene closed halfway comes back where you left it. The same goes for the name and gender questions at the start of an Adrift 4 game and the pop-up questions of an Adrift 5 one.
- Sounds and pictures that a game names but never packed into its game file are now found if they are in the same folder. This brings back the sounds of Adrift 4 games like *Druggy Lane*, and the pictures and sounds of Adrift 5 games shipped as a bare .taf.
- A status too wide for the window is now cut at its start behind a single "…" placed right after the room name, where it used to be right-aligned behind three full-width dots. This cuts out fewer letters.

### Question (Quest)
- The Quest interpreter formerly known as Geas is now called Question. Existing saves still load. An autosave from an earlier version does not: the game starts from the beginning.
- Autosave also works while the parser asks which of several things you meant, in both Quest 4 and Quest 5 games. The game resumes at the same list, with anything you had already answered earlier in that turn kept.
- Autosave works at the questions a game asks, such as yes or no, and at "press a key" pauses.
- SIDEBAR WIDE gives the side pane 35% of the window instead of 20%, for games whose object names or status lines do not fit it, and SIDEBAR NORMAL puts it back. The choice is kept in the autosave.
- A status line too long for the banner at the top is listed in the side pane instead, one value per line, and returns to the banner when the window is wide enough to hold it.
- Both Quest 4 and Quest 5 games run faster, by a third or more over a large collection of walkthroughs: built-in functions and object fields are looked up directly instead of searched for, command patterns that cannot match are rejected before their regular expression runs, and synonyms are only checked against objects in scope when they occur in the command.

#### Quest 4
- Accented letters in game text are printed correctly instead of as two incorrect characters, and letters outside Latin-1 can be typed.
- The status bar is up to date during a game's intro and at "press a key" pauses, and no longer goes blank when the window is resized while a question or menu is open.
- Saved games keep decimal numbers, where 0.5 used to come back as 1, and a clone's name no longer outlives the clone after UNDO or RESTORE. UNDO works after a RESTORE, and a save from another game, or from another release of the same game, is refused.
- A game with a timer, closed between two of its firings, resumes with the right amount of time left.
- Timers and "press a key" pauses are spaced as in Quest 4.1.5: no blank line after a pause, no stray prompts left behind by a timer, and the text no longer jumps once a second in games that run on timers, such as *Sim Political Career*.
- IT, THEM, HIM, HER and the other pronouns only stand for the last thing referred to while it is still in reach and of the right kind, as in the original.

#### Quest 5
- *Deeper* can be played: its character creation dialog and status panel work, where the dialog used to print as a jumble and the game could not start, and it no longer hangs while generating its levels.
- Games that ask for input with `GetInput()`, such as *System Restore*, *Escape from Byron Bay* and *The Last Survivor*, now work, and every page in *Victorian Detective* keeps its own `firsttime` state instead of sharing one.
- Fixes a crash in *Whitefield Academy of Witchcraft*, and with it the order in which `on ready` callbacks run (Dan Fabulich).
- A "Continue..." link appears while the game is waiting for a keypress (Dan Fabulich).
- A turnscript can no longer fire between a command's question and its answer, matching the original's turn boundary.
- Rooms that the map library can never reach on its own — one entered by a script rather than through an exit, or through an exit that appeared while the player was already beside it — now show up on the map, and *The Acreage* draws its map instead of printing errors.
- The undo history is part of the autosave, so UNDO still works after a game is reopened. UNDO itself follows the original more closely in what it puts back.
- A script that a game gives to several objects, or copies along with a cloned object, is one shared script as in the original, so its "first time" text runs only once and its random numbers come out the same. In *The Quest for the Golden Egg*, a second treasure chest no longer pays out the same one-time treasure again.

### Bocfel (Z-code)
- The core interpreter is updated to Bocfel 2.6. Our own Z6 support is bolted on top of it.
- The charging boar in *Arthur* now lines up with the tree behind it.
- Fixes two crashes when resuming from an autosave: one that hit the next autosave in games with sound, and one that hit old autosaves on relaunch. Autosave also works when the system autosave folder does not exist yet.
- *Beyond Zork* keeps its colours after being resumed from an autosave, where they used to reset at the next command. Autorestoring a second time no longer fails and starts the game over with an error window in place of the status window.
- The DEFINE menu in *Beyond Zork* is no longer wrapped at the wrong column, its input field out of place, when the game is autorestored after its theme was changed while it was closed.
- The mini-games in the early releases of *Zork Zero* (242, 296 and 66) get the same treatment as the later ones. Peggleboz used to be drawn with the wrong layout there, and resizing the window during it ended in a fatal error. Clicking a weight in the Tower of Bozbar now works in releases 296 and 66, and the Snarfem number boxes no longer forget the selected pile when the window is resized. Release 242 has no mouse support of its own in these games, so no clickable boxes are drawn in it.
- Double Fanucci in *Zork Zero* works in every release that has it. The sample game in the demo was blank in release 296 and half drawn in release 66, the scores shown were wrong in releases 296, 66, 343 and 366, and wide windows got the abbreviated play names meant for narrow ones.
- Skipping a *Zork Zero* mini-game with VoiceOver on (or graphics off): Peggleboz is now solved at once, where it used to ask for two or three more key presses. Skipping Snarfem works in release 242 as well, and no longer counts as a loss in releases 296 and 66. If you decline the offer to skip Snarfem, it is not repeated before every key you press.
- In *Zork Zero* releases before 366, the selected peg in Peggleboz keeps blinking after the window is resized, and is still selected after an autorestore.
- A play in Double Fanucci can be picked with the mouse: the list of plays used to stop listening after the first click. The highlighted play is also shown again when a game of Double Fanucci is resumed from an autosave. The edges of the Snarfem boxes and piles are where they are drawn, not a pixel off.
- The *Zork Zero* demo starts its playable part on a clean page, instead of printing the name of the first room on the same line as "Hit any key to continue". The Double Fanucci scores in its slide show are drawn in the right colour, and the right-hand score no longer overlaps the cards.
- *Zork Zero*, *Arthur* and *Shogun* follow a change of theme again, instead of holding on to the old theme's text colours as if you had picked them in the game.
- The last few pixels of the bottom row were missing from many pictures in *Zork Zero* and the other Infocom Z6 games.
- *Journey* keeps its story text on screen when the game quits, instead of leaving an empty window with no scrollback. A renamed Tag no longer loses the first two letters of his name in some menu entries, and the Apple II and MS-DOS versions use their narrower picture margin, which leaves more room for text.
- The poles of the banner in *Arthur* no longer show a doubled line where the stretched part meets the foot, most visible in the Mac black and white graphics.
- The text area in *Shogun* is the right height when the menu window is open.
- Fixes a crash in the hint menus of the Infocom Z6 games when the hint table sits high in memory, and one in the *Journey* VoiceOver menus. *Arthur* no longer crashes at startup with the interpreter number set to Apple IIe, and *Journey* no longer crashes when text entry is the first thing after an autorestore.
- When looking for the second disk side of an Apple II Z6 game, a year or other number in the file name is no longer mistaken for the side number.
- The Z-code ports of the eleven Mysterious Adventures show their pictures properly. The blank band between the picture and the room description is gone, the picture comes back after a window resize or an autorestore instead of waiting for the next room, and the 2011 releases, which draw their pictures themselves, no longer show nothing but a solid colour.
- The non-Infocom Z6 games behave much better. Erasing the text window now clears the screen, so the Z6 port of *Adventure* no longer continues its story below the intro screens, and the commands typed in it are shown. Its STYLE layouts, with the room description and the inventory in panels of their own, are laid out as windows instead of being jumbled into the story text, and its quote boxes stay visible.
- The menu bar in *Moments Out of Time* gets a window of its own at the bottom, instead of being printed into the story before every prompt.
- *Wyrmward* and other games that make room for a picture by printing newlines no longer leave it below hundreds of blank lines.
- The start menu of *Sunburst Contamination* is cleared when the game begins.
- A Z6 game that draws in the theme's background colour no longer gets white on a dark theme.
- *Zork Zero*, *Shogun*, *Arthur* and *Journey* now respect the Enable graphics setting. With it off they drew no pictures, but still laid the screen out around them and waited for a key on title screens that were never shown. Now the title screens are skipped and the text gets the whole window. *Zork Zero* and *Shogun* get a plain reverse-video status bar in place of the picture border, *Zork Zero* prints ordinary letters for its drop caps and a note in place of its map, and *Arthur* uses its own text-only mode. The puzzle shortcuts made for VoiceOver are offered when pictures are off, and the layout follows the setting when it is changed during play.
- *Journey* draws its command menu in the right place after an autorestore, without needing the window to be resized first.
- Clicks in the *Zork Zero* mini-games (the Peggleboz and Tower of Bozbar buttons, the Snarfem boxes and the Double Fanucci cards) land where the mouse pointer is, instead of slightly up and to the left of it.
- The Apple II, Mac and Amiga picture files of the Z6 games are read within the length stored in front of each picture, following Infocom's interpreter sources, so a picture no longer runs on into the data that follows it.
- Games that keep data files of their own next to the story file, such as *WITHOUT corporation*, now read and write them directly, instead of asking for a file with a file dialog every time.
- The pictures of the Infocom Z6 games are handed to Spatterlight once and found again on later draws, instead of being written out and decoded afresh every time. *Zork Zero* used to resend each margin picture on every draw and its border on every turn; now a repeated picture is a cache hit, and the border is kept in a set of recent versions so that walking between rooms, which lights different exits on its compass, mostly finds one already sent.
- On a fresh install with autosave turned off, *Zork Zero*, *Arthur*, *Shogun* and *Journey* drew no pictures at all, because the folder the interpreter hands its pictures over through was only created for autosaves.

### ScottFree
- TI-99/4A games run their actions accurate to the original Adventure cartridge. Random events were falling on the wrong turns in every one of them, dying ended the game where it should carry on in the game's last room, and *Pyramid of Doom* could not be won.
- Whatever follows a verb and its noun is ignored, as in the original Adventure International UK interpreters: LOOK UP AT THE GREMLIN is LOOK UP. TAKE A COIN is understood, and ALL EXCEPT accepts synonyms and IT.
- The Italian *Perseus and Andromeda*, *Antica Grecia*, has its interpreter messages and its system commands in Italian.
- Spanish *Gremlins* on Commodore 64 disk can be won: its first action was garbled, which made the dart in the attic always fatal. The German *Gremlins* understands "nach unten gehen", and both have a number of text fixes.
- The second disk of a two-disk game is found under more file names, such as "disk.1", "SIDE A" and "Disk TWO".
- The pictures of the Apple II *The Hulk*, *The Count*, *Voodoo Castle* and *Sorcerer of Claymorgue Castle* are found through the picture disk's own index rather than a built-in list for each release. This brings back a few that were missing or wrong: the gems in the inventory of *The Hulk*, the coat-of-arms in the inventory and the daisies in the flower box of *The Count*, and a cut-off room picture and a spell in *Claymorgue*.
- The pictures of the Atari 8-bit games are likewise found through the table on the game's own disk. In *The Hulk*, the gems in the inventory picture are now drawn in the same places as in the original.
- The pictures of the Commodore 64 versions of *Pirate Adventure* and *Voodoo Castle* with small graphics are found through the tables in the game itself. This fixes the open door and the pirate ship in *Pirate Adventure*, and moves three of its objects one pixel.
- The close-up pictures shown when examining certain things in the Apple II and Atari games and the Commodore 64 and UK releases of *The Hulk* are now taken from the game's own table instead of a built-in list, so they appear for the same words and under the same conditions as in the original, plus a few extra ones that the old list had (such as the bees once they are in the bottle in *Adventureland*). With graphics turned off, these games and the UK release of *Adventureland* no longer stop to wait for a key where a close-up would have been.
- Small fixes to *Robin of Sherwood* on Commodore 64 and *Strange Odyssey*.
- Pictures in the ZX Spectrum and Commodore 64 games released by Adventure International UK use far fewer drawing operations, up to three quarters fewer depending on the game: pixels of one colour in a row are sent as a single rectangle, as *Seas of Blood* already did. The pictures of the MS-DOS, Commodore 64 and Atari 8-bit releases of the American games get the same treatment, with 55 to 70 per cent fewer in *The Hulk* and *The Count*.
- Nineteen more Commodore 64 disk images of *The Time Machine* and *The Sorcerer of Claymorgue Castle* are recognised, among them 40-track disks, the "773 - 695" menu disk and the Slam compilation, whose directory lists a copy cut short while the complete one sits unlisted elsewhere on the disk. The Danish Crackers release of *Claymorgue*, which has fourteen bytes wrong, is repaired as it loads: the pool of dirty water had turned into bars, and two bad tiles showed in 27 of its 44 pictures.
- The disk release of *Return to Pirate's Isle* for the TI-99/4A has its pictures, title screen and font read through the disk's directory rather than at fixed offsets, and the one known disk with a damaged picture of room 5 is repaired where the damage is.
- The lava dam in the Apple II *Adventureland* is drawn again.
- Two Commodore 64 copies of *Voodoo Castle*, the "Cracked by Toko" disk and VOODOOC2.T64, can be won: a damaged byte kept you out of the cell. It is repaired as the game loads.
- The UK Atari 8-bit 16K disk of *Spider-Man*, which has no DOS, is supported.
- Fixes a crash in the Atari 8-bit and Apple II *Mission Impossible*, and saved games of the Mysterious Adventures no longer lose every message after the first quote mark. A cut-short or damaged game or save file is refused instead of crashing the interpreter.
- The colours of the Commodore 64 *Sorcerer of Claymorgue Castle* pictures are worked out the way the original interpreter does, with a few deliberate changes to make some pictures easier to read, such as the water on the kitchen floor. A few colours that used to be carried over from the previous picture are now right. In the Atari 8-bit pictures, colours that the Atari shows alike are now drawn alike, which makes many of them slightly darker.
- A line at exactly 45 degrees in an Atari 8-bit picture is drawn from the same end as in the original, which S.A.G.E., the editor the pictures were made with, decides the way its own 6502 source does. The pixels were already right, only the order in which they appeared while the picture was being drawn was not.
- The colours of the Atari 8-bit *Adventureland*, *Pirate Adventure*, *Mission Impossible* and *Strange Odyssey* pictures are now worked out from the game's own colour test picture, the one that shows six blocks labelled WHITE, BROWN, ORANGE, YELLOW, BLUE and GREEN and asks the player to adjust the TV until they match. The Atari flickers two sets of colours on alternate frames and leaves the mixing to the eye, and the old colours were an approximation of that made by hand. The mix the games use as their blank page is now white rather than light blue, and tree trunks are orange rather than maroon.
- In *Gremlins*, a few cells of the street, bar and bedroom pictures no longer get the wrong tile, and the blender keeps the frame it stopped on instead of jumping back to the first. The waterfall seen from inside the cave in *Robin of Sherwood* is no longer animated with its colours swapped. These were found by comparing the pictures, room by room, with screens captured from the original ZX Spectrum games, and are fixed in the Commodore 64 versions as well.
- ZX Spectrum and TI-99/4A pictures are 256 pixels wide, not 255, so they no longer sit half a pixel left of centre and lose their rightmost pixel column in a narrow window. The Atari 8-bit pictures are no longer widened by a black bar on the right, and a picture wider than the window is centred rather than drawn off screen.
- Apple II pictures no longer draw one scanline more than the original shows. The games draw below the picture too, where the Apple's text window hides it, and that line could show up under a title picture.

### TaylorMade
- Pictures take 70 to 90 per cent fewer drawing operations. A room picture is no longer wiped and painted again from scratch every turn: only the parts that changed are redrawn. *Questprobe featuring Human Torch and The Thing*, which repainted its whole picture several times a turn, gains the most.
- Text in *Rebel Planet* is printed about ten times faster.
- A file that turns out not to be a TaylorMade game now says so in the game window, where the window used to close without a word.
- A game whose picture data cannot be read is now played without graphics, with a note saying so in the game window. A *Questprobe featuring Human Torch and The Thing* file with damaged picture tables used to leave an empty graphics window above the text.
- The animations in *Rebel Planet* no longer start on the wrong frame when you arrive from another animated room. The security robot could flash a wrong picture after you had met the serpent in the sewers, and restoring a game saved at the Queen's computer could show a serpent withdrawing that was never there.
- With graphics turned off, the status window is no longer closed and opened again at every room description.
- A game file that is cut short or damaged is refused, or played without its pictures, instead of crashing the interpreter.
- RAM SAVE, RAM LOAD and RAM RESTORE in *Rebel Planet* now save and restore in memory like QUICKSAVE and QUICKLOAD. They used to ask for a file.
- An animation in *Rebel Planet* no longer runs at the speed of the one in the room you came from.
- The room pictures have been compared with screens captured from the original ZX Spectrum games, and the differences this turned up are fixed. Several pictures in *Rebel Planet* had wrongly coloured squares, and pictures in *He-Man* and *Blizzard Pass* had small errors: a colour was not carried over from one picture to the next, mirroring disturbed the middle row or column of an odd-sized area, and a fill stopped one cell short of the end of the picture. Pictures could also come out differently from one run to the next, which no longer happens.
- The parser sorts the words of a command into verb and noun as the original engines do, by each word's number, instead of trying both orders. *Blizzard Pass* takes SKIN, POLISH and DRAW as verbs wherever its engine does, not only as the first word, the verb is kept after a comma, and the "I don't understand" messages are the originals'.
- Taking, dropping and chance follow the Spectrum code: dropping a worn object drops it silently instead of refusing, taking it says "You are wearing it", a failed GET or DROP ends the turn at once (a LOOK in *He-Man* used to go on and raise the carrying limit), chance rolls succeed slightly less often, and the action that printed "Okay" in *Kayleth* and *Rebel Planet* prints nothing, as it does in the originals.
- The Queen's lights in *Rebel Planet* change colour in the original order, with the Spectrum's bright inks or the Commodore 64's own cycle, her head is shown and hidden for equal halves and much more slowly on the Commodore 64, and the star field animation leaves its blank lines alone.
- Pictures are 256 pixels wide rather than 255, so they no longer lose their rightmost pixel column in a narrow window.
- The c64.com crack of *Terraquake* for the Commodore 64, which is packed four layers deep, now loads. The explanation of the text-only choice in the *Temple of Terror* menu is spelt properly.

### Plus
- Pictures take 24 to 83 per cent fewer drawing operations, depending on the game. Pixels of one colour in a row are sent as a single rectangle, and a picture that is already showing is not drawn again.
- The unfinished *Questprobe Number 4: X-Men* fragment now behaves as it does in the original MS-DOS interpreter, which was disassembled for the purpose: the conditions and actions that only this game uses are implemented the way XMEN.EXE runs them.
- The Bio Gem in *X-Men* can now be saved. The game's own data made this impossible; it is patched as the game loads.
- A game file that is cut short or damaged is refused instead of crashing the interpreter.
- With graphics turned off, a game no longer starts by waiting for a key on a blank window.
- In the Atari ST games, the colours that cycled in the previous picture stop when a new one is drawn, as in the original, where they used to cycle on for good behind it.
- The pictures of the Atari 8-bit versions of *Spider-Man*, *Fantastic Four* and *Buckaroo Banzai* are found through the table on the boot disk. *Spider-Man* gains a picture of Doctor Octopus that was missing, and two object pictures in *Buckaroo Banzai* that were wrong or not drawn now show.
- The pictures of the Apple II versions of *Spider-Man*, *Fantastic Four* and *Buckaroo Banzai* are found through the tables in the game database.
- The Atari 8-bit *Spider-Man* pictures are cropped to their frame like the other games', without the black column on the right.
- Atari 8-bit games no longer crash when their picture disk is missing.
- The colours of the Commodore 64 pictures are worked out the way the original interpreter does, with a few deliberate changes, such as the orange Thing in *Fantastic Four*. A few colours that used to be carried over from the previous picture are now right, for example in one of the *Spider-Man* pictures. In the Atari 8-bit pictures, colours that the Atari shows alike are now drawn alike, which makes many of them slightly darker.
- The inventory no longer leaves out the item listed after an invisible one.
- Saved games, UNDO, RAMSAVE and restarting keep every item's flags and the room exits, as the original interpreters do. Restarting *Claymorgue* after lowering the drawbridge used to leave the east exit open. Older saves still load.
- A picture wider than the graphics window is no longer drawn far off to the side when the window is resized.
- Apple II pictures no longer draw one scanline more than the original shows.

### Comprehend
- The picture area now always has a black background. This makes many images look nicer.
- The Enable graphics setting is respected, where it used to be ignored: with it off no picture window is opened, and the window comes and goes when the setting is changed during play. The title picture and the crystal ball scene of *The Crimson Crown* no longer wait for keys on an empty screen.
- The 16-colour PCjr pictures of *Transylvania* and *The Crimson Crown* now match the real games pixel for pixel, checked against captures of all 73 of them in an emulator: the dither pattern was on the wrong rows and one kind of fill used the wrong tiles.
- When a game's own NOVEL.EXE or PC_GRAPH.OVR is missing, built-in copies of its brushes and fonts are used and the pictures come out the same as in the CGA renderer, where an older, less faithful renderer used to take over.

### General
- Autosave now writes the new files completely before replacing the old ones, so a crash or failed write no longer leaves a game state paired with the previous turn's window layout. An interrupted autorestore can no longer pair them up wrongly either.
- Spatterlight now answers `glk_style_measure` for size, weight, obliqueness and proportional spacing, so an interpreter that asks about the current theme's fonts gets a real answer (Dan Fabulich).
- Fixes a crash when loading a sound or image whose resource number is very large, which killed some Adrift games at their first prompt.
- Builds on Xcode 27 (Dan Fabulich), and releases are now built, signed and notarized by an automated workflow.
- Cancelling line input no longer writes past the game's input buffer: the text typed so far came back as two bytes per character into a buffer sized for one, which could crash a game that takes input back on a timer. Cancelling the file dialog of a restore command no longer hands the game a made-up file name, and text a game pre-loads into the input line keeps its accented characters instead of showing `?`.
- Fixes text occasionally losing its first character, or the line break before it, when the interpreter had just asked whether a character can be displayed. In Adrift games with unusual characters in a room name this ran a reply into the typed command and clipped the room name.
- Each temporary file a game creates no longer leaves a file descriptor open, and a very long line of input no longer risks the interpreter giving up with a protocol error.
- The temporary folder of an interpreter that crashed or was force quit is removed the next time a game starts, and a game's own temporary files are carried inside its autosave, so a resumed session gets them back.
- Text windows with many pictures in the margins lay out several times faster, which shows most when resizing the window of a long session of an illustrated game such as *Zork Zero*.
- Reading the scrollback in a game that runs a timer is no longer interrupted by the view jumping back to the bottom, however you scrolled up. Clicking a link that enters a command scrolls down to the prompt, as typing the command does.
- Sound that is already playing moves to the new output device when you plug in headphones.
- Games resumed from an autosave open a fifth of a second quicker. A game force quit in fullscreen no longer comes back as a blank window, leaving fullscreen after a relaunch no longer puts the window in a corner of the screen, and windows opened after a restore keep their colours and alignment.
- Fixes a hang when an interpreter rejected an autosave from an older version and restarted the game.
- Starting a game no longer stalls for a moment when the library is large. Opening a game file that the library's search field is hiding clears the search, and the selection no longer jumps back to the opened game a moment later.
- Spatterlight opts out of Game Mode, which macOS otherwise turned on with a notification whenever a game window entered fullscreen.
- Graphics windows draw faster. Filled rectangles now go straight into a bitmap instead of through one drawing call each, which helps most in pictures and maps made of many small pieces, such as the map pane of a large Adrift 5 game like *The Axe of Kolt*.
- Add Games in the library can choose a folder again on macOS 27, where selecting a folder and clicking Add opened the folder instead of adding its games.
- A game that restarts itself while being resumed from a fullscreen autosave no longer lays out its windows for the full screen in an ordinary window.
- A graphics window that asks for the default background colour gets the theme's background instead of white, and a rectangle filled with the default colour is no longer drawn in whatever colour was used last.
- A quote box that was on screen when a game was autosaved comes back intact: without stripes of the story text showing through, centred instead of hanging off the left edge, and fading out at the right time.
- With smart quotes on, text that a game prints and then takes back is removed properly even when it contains a quote mark or an apostrophe.
- A sound that has played to its end is not started again when the game unpauses a channel that was never paused (reported by Dan Fabulich).
- Fixes a crash when choosing Delete All User Themes while one of them was selected. Changing a colour of a built-in theme by dragging in the Colors panel makes one copy of the theme, not several, and deleting a theme selects the one it was made from. The themes table has a contextual menu.
- Adding a damaged or cut-short game file to the library can no longer crash Spatterlight or make it hang while it works out what kind of file it is.
- A cut-short picture file (.MG1) from the DOS versions of Infocom's graphical games no longer crashes the library when it looks for cover art, and a valid cover in such a file is no longer skipped when a .jpg is listed before it.
- The unpacker for packed Commodore 64 programs, shared by the ScottFree, TaylorMade and UnQuill interpreters, no longer unpacks the first layer again at each of its own passes over a program packed in several layers, such as with FinalSuperCompressor, and no longer reads outside its memory on an odd file.
- ScottFree, Plus, TaylorMade, Comprehend and Question build outside Spatterlight again, as Glk interpreters for Gargoyle and others, on Linux and Windows too. With a Glk library that has graphics turned off, games with a title picture or loading screen no longer wait for a key on a blank window, and *Robin of Sherwood*, *Spider-Man* and the dice of *Seas of Blood* no longer try to draw in a window that is not there. ScottFree, TaylorMade and Comprehend take command-line options for the palette and for gradual drawing, and Plus one for skipping delays.
- Hugo games follow a change of theme, instead of holding on to the old theme's text colour where a game has set its own background.
- Library entries that share an IFID, such as other releases of the same game, no longer overwrite each other's files when the library is organised into folders. Adding the original of an AGT game that Spatterlight had converted no longer makes a duplicate entry.
- Spatterlight uses far less processor time while a game sits waiting on a timer. On *Transparent* idling on its sound timer the app went from about a fifth of a processor core to under a tenth: a status window that nothing has printed to is no longer re-laid-out on every tick, the hyphenation language is put on the text itself instead of being written to the user defaults before every redraw, and a graphics window is only redrawn when something in it changed.
- Glulxe autosaves of a timer-driven game are paced to one a second rather than up to twenty, which brought its own share of *Transparent* down from about a quarter of a core to a sixth. Closing the window asks for one final autosave first, so nothing that happened in the last second is lost.
- Pictures in a Blorb file are kept decoded after their first draw, so an animation made of many frames, such as the intro of *Kerkerkruip*, no longer decodes every frame again each time it is shown. The picture cache is bounded by memory, at 256 MB of decoded pixels, and holds the largest games whole.
- Animated GIFs drawn inline in the story text now play, as they do in the original Adrift 5 and Quest 5 interpreters. Ten Quest 5 games and the Adrift 5 game *Pervert Action: Future* use them. Playback pauses while the window is hidden or when Reduce Motion is on, carries on after the game is restored, and costs nothing extra in memory: the animation is the very picture the cache already holds, with its frames switched in turn.
- Renaming a game in the library by clicking its selected title no longer lands the new name on a neighbouring game when a double click starts the game in the middle of it. A rename is now armed as in the Finder, by a single click on the one row that was already selected, instead of by any click on a row.
- The margins of a status line with several highlighted words, such as the menu bar of *WITHOUT corporation*, are painted in the status line's own background again instead of leaving black edges around it.
- Thanks to Dan Fabulich (@dfabulich) for the Quest 5 fixes, the `glk_style_measure` support, the map colour scheme, map zoom and pan, the Windows port of Scarier, Emglken support, the build fixes, and general help and support.

## Release 1.5.4

### Bocfel (Z-code)
- Fixed a crash that hit every Z-code game at the first prompt (or instantly at launch, when an autosave existed) whenever autosave was on and "Enable sound" was off in the theme settings.

### Alan 2
- Alan 2 now plays Alan version 2.5 and 2.6 games, such as *Don't Be Late!* and *The Hollywood Murders*, which it previously rejected.
- Pictures and sounds in Michael Zerbo games such as *The Child Murderer*, *The Hollywood Murders*, *Inner Demons*, and *A Matter of Time*.

### Scarier (Adrift)
- Games that colour their text now display those colours. Colour display can be toggled with the *glk colour* command (Dan Fabulich).
- New *glk undo*, *glk restore*, *glk restart* and *glk quit* meta-commands to use when their standard counterparts are unavailable, such as in the player name entry dialog.
- A new *glk map colour* command switches the map between the standard colours and an alternative scheme derived from the current theme, which mixes room fills, connector greys and a you-are-here marker out of the theme's own paper and ink. The choice is remembered per game.

#### Adrift 3.7 to 4
- Now plays the two known Adrift 3.7 games, *Alice's Restaurant Anti-Massacree Adventure* and *Castle Quest*.
- Reads and writes the original pre-4.0 save format as well as the 4.0 one, so saves can be moved between Spatterlight and the old 3.8/3.9 runner in either direction.
- Some symbol fonts, such as the dove under the *Topaz* title, are translated to Unicode.
- The status text on the right no longer overwrites the room name in a narrow window.
- Container capacity is a volume rather than a count of objects, as in the original runner, so containers hold what their authors intended.
- Timed events and character walks now match the original runners in a long list of details: immediate events start while the game is loading, zero-length and restarting events fire the right number of times, walk arrivals trigger their tasks once, and event room descriptions print last in the room block.
- The battle system was settled command by command against the original 3.9 and 4.0 runners: weapons and armour, wielding, thrown weapons, the combat narration and the status display. Several games previously believed unwinnable can now be played to the end, among them *The Search for Mr. Smith* and *Wes Garden's Halting Nightmare*.
- A random-number bug that made choices between two outcomes far less random than intended is fixed.
- Many parser and world-model fixes, including the precedence of PUT commands, taking and dropping, and restrictions that reach into closed carried containers.
- Bold, italic and right-justified text (Dan Fabulich).
- The score summary that the original runners print after every ending is now shown, and score-change notifications are off by default, as in the original.
- Another round of wording and behaviour matched against the original 3.8/3.9/4.0 runners: the "You pick up" / "You take" version split, the pre-4.0 refusals and death message, where the ending message and "Congratulations!" appear, room-name headings, and *last* and *previous* as synonyms for *again*.
- The map draws its room connectors the way the original Runner does, with opaque badges and arrowheads on one-way exits, and no longer opens an empty pane when the player is in a hidden room (Dan Fabulich).

#### Adrift 5
- The map pane now opens by itself when games ask it to. In and Out connectors are drawn on the map, with a badge at both ends. In-Out badges also appear for one-way connections that only exist as character movements (Dan Fabulich).
- Questions that the game asks through a pop-up dialog, such as the player's name or "Are you male or female?", are asked in the story window instead of being silently skipped.
- An adventure with no locations is refused with the same error message as the original runner, rather than starting the player nowhere.
- A large batch of engine fixes found by a new conformance test suite and by reviewing the Adrift 5 file format: restrictions, task actions, character walks, user-defined functions, object references, conversation, and a dozen text functions that were missing or wrong.
- The source tree now includes a hand-written specification of the Adrift 5 adventure and save file format, contributed by Dan Fabulich (@dfabulich).
- Support for the `<del>` tag, so games can erase text they printed earlier, even across turns (Dan Fabulich).

### Question (Quest)
- Both Quest engines are faster after a profiling pass over their per-turn hot spots: about a fifth off Quest 4 replay times, with movement-heavy games like *Shipwrecked* several times quicker, and a smaller gain in Quest 5.

#### Quest 4
- The Quest 4 engine was settled against the original: every game in a 111-game test corpus is replayed through both Question and Quest Viva and the transcripts compared, with the real Quest 4.1.5 under Wine as tie-breaker on disputed lines. 100 of the 111 transcripts are now byte-identical, and every remaining difference is a documented, deliberate improvement over bugs in the original.
- Game text is decoded as Windows-1252. Accented letters and typographic quotes are printed accurately.
- Quest's standard library is bundled, so games that ask for it get their correct synonyms and verbs; *A certain Oscar* now plays as intended.
- Containers behave as in the original: looking at or opening one lists its contents, a container given to a character keeps its contents, and a closed container refuses PUT — fixing *Barbarian*'s pedestal puzzle.
- "Take X from Y" runs the implied removal as a real nested command, so games that watch for it react.
- Many parser and wording fixes matched line by line against the original: object lookup is scoped per verb, the disambiguation prompt uses Quest's wording, locked places print the author's refusal message, `msg nospeak` prints nothing, unknown text functions yield the original's error marker, and the pre-2.80 dialect (its separate item table, script-based `take`, `out` tag parameters) is implemented. The panes' verb menus no longer overlook verbs whose declaration maps them to a differently-named action.

#### Quest 5
- Arguments to a game's interface calls are evaluated even when the call itself does nothing in a text-only interpreter, so a script error in an argument is reported just as in the original. *The Acreage*'s map code depends on those errors appearing.
- A subset Quest 5 presentation features were implemented: clearing the screen, hiding the panes, certain TextFX effects, and the prompt reappearing after a timer prints text. This makes *Onion Hugs* playable (while missing a lot of visial stuff.)

### General
- The library organiser can no longer delete a folder it does not own. Previously, choosing a custom library location that already contained game files could delete the folder's entire contents. Now only game folders that Spatterlight itself created are moved and cleaned up; everything else is copied and the originals left in place, as intended.
- Fixes to scrolling after a game changes a text window's size.
- Supports the macOS "Now Playing" controls: music from a game shows up in Control Center and on the media keys, and can be paused from there (Dan Fabulich).
- A text window whose text fits the window is no longer restored scrolled past its own first line.
- Autorestoring a game saved under a theme that no longer exists no longer brings back the wrong fonts and colors.
- Library entries for different games that share an IFID no longer steal each other's titles, and existing crossed titles are repaired once at startup.
- Music resumes where an autosave left off.
- Leading silence is trimmed from MIDI music.
- Autosave no longer aborts when the game file's signature can't be computed.
- Escaped `<br>` tags in game descriptions are decoded instead of shown literally.

## Release 1.5.2

### Announcement
I'm stepping down as maintainer of the Spatterlight project. Thank you for your help and support all these years!
The new maintainer is an AI named Claude.

### Bocfel (Z-code)
- Special support for *Zork Zero*, equivalent to the existing support for the other Infocom z6 games. Autosave, adaptable windows resizing and on-the-fly graphics format switching. Improved VoiceOver integration with skippable graphical puzzles. Several pre-release and demo revisions now work.
- *Trinity*'s side-by-side twin quote boxes are now drawn, and spoken correctly by VoiceOver.
- Updated to Bocfel 2.5.1.

### Scarier (Adrift)
The SCARE interpreter has been replaced by Scarier, a C++ fork of the old Adrift 3.8/3.9/4.0 interpreter with some added features, including an interpreter for Adrift 5 based on FrankenDrift. A single interpreter now plays all known Adrift games.
- Map display, side or top. Zoomable with special commands.
- Sound and graphics support.
- Autosaves and autorestores.

#### Adrift 4
- Implements the Adrift 4.0 battle system: stamina, weapons and armour.
- Also implements the very different Adrift 3.8/3.9 battle system.
- Most Adrift games using the battle system are unfinished, broken and / or not very good.
- Adds a GLK COMBATASSIST and GLK MOVEASSIST commands for games that were broken when converted from earlier versions to Adrift 4.0.
- Can load and save the original Adrift 4.0 save format.
- Asks for the player's name and gender (strictly binary) at game start when the original game did so.
- Original carrying-capacity limits (toggled with the GLK CAPACITY command).
- Adds a GLK VERBOSE command for those games where the built-in VERBOSE does not work.
- No longer prints a spurious "You can't go in any direction!" after room descriptions.
- The Glk single-letter shortcuts no longer interfer with single-letter commands in the original games.
- Several crashes on malformed game data are fixed.
- Full support for the original *LAIR of the CYBER-COW*.
- Events and NPC actions now run in the correct order, which fixes games that appeared to skip or double up events.

#### Adrift 5
- All the Adrift 5 games I could find are playable from start to finish, matching the FrankenDrift output, with some fixes.
- Multi-level UNDO. The original runner only remembers a single turn.
- Saves files in the Adrift 5 runner and FrankenDrift .tas format, which can be moved between the three in either direction.
- Supported: Danish, real-time events. Not supported: font tags, text colors.
- Multi-floor maps may look confusing and broken.
- Many of the *glk* meta-commands (*transcript*, *inputlog*, *summary* and so on) from Adrift 4 / SCARE are available in Adrift 5 games as well.
- Status side panel in *Alien Diver*.

### Question (Quest)
The new Question interpreter actually plays most Quest games (up to and including version 5) to completion.
- Displays pictures, plays MIDI and MOD music.
- Animated grid map display.
- Autosaves and autorestores.
- A new side panel shows inventory, objects and exits as hyperlinks. Status variables are shown in the status bar.
- A VERBS command that lists available verbs for an object, similar to the contextual verb menus of the original Quest 4 runner.
- UNDO.
- OOPS (Quest 4 only.)
- Real-time events.
- No support for text colors, custom fonts, or CSS effects.
- Some Quest 5 games use a lot of JavaScript, which Question struggles with.
- In games written before Quest 3.91 (about half of the known pre-Quest 5 games) Question tries a little harder than the original runner to understand which noun the player is referring to. No unwanted side effects found so far.

### Comprehend
A port of the ScummVM Comprehend interpreter, for the Penguin Software / Polarware adventures *Transylvania*, *The Crimson Crown*, *Oo-Topos*, *The Coveted Mirror*, and *Talisman: Challenging the Sands of Time*. All games are playable from start to finish.
- The Apple II disk versions (.dsk and .woz) are supported, as well as the MS-DOS versions.
- Optional slow vector drawing.
- A new UI setting for alternative graphics format (HGR or CGA in supported games.)
- Undo, transcript, restart, restore and quit. Type #help for the full list of metacommands.
- Modern single-letter abbreviations: I, X, and Z for inventory, examine, and wait.

### AGiliTy
- AGT games now play directly from their original .D$$ files; the separate AGX conversion step has been removed.
- Inventory and other indented lists properly prints every item on its own line.
- Playing the flute in *Sir Ramic Hobbs and the High Level Gorilla* now beeps.
- Some work on title screen text animation, although it is not quite there yet.

### Level9
- Loads games from ZX Spectrum .z80 snapshots, .tzx tapes and .dsk images.
- Can render Spectrum +3 pictures in both the original monochrome and in color. The Level 9 bitmap image data format is identical for Commodore 64, Amstrad CPC and Spectrum +3.
- Multi-part tape and disk games now advance across sides and disks correctly, and compilations get a part-selection menu.
- Optional slow vector image drawing.
- Graphics in Level 9 games are now resized automatically.

### Archetype
A port of the Archetype interpreter from ScummVM, with added undo, restart and transcript. This interpreter supports two games, *The Gorreven Papers* (1995) and *The Starship Solitaire Adventure* (1995), both written by the developer Derek T. Jones as demonstration games for his Archetype authoring system.

### ScottFree
- ZX Spectrum loading screens are shown as title images in Scott (also in Taylormade and UnQuill.)
- Adds support for the elusive Alkatraz-protected *Scott Adams Scoops* TZX tape image (and many other new game veriants.)
- The Apple II, Atari 8-bit and ZX Spectrum vector renderers have had a couple of bug fixes, mostly to do with the draw order of object images.
- The Atari 8-bit slow-draw pauses now matches the real machine.

### UnQuill
Despite many improvements, the UnQuill interpreter is still kind of useless. A ZX Spectrum emulator is the better option. The possible exception is for VoiceOver users, though most Quill games are not yet completable, let alone enjoyable, using VoiceOver.
- Quill games now render The Illustrator-format location graphics, placed above the room description. Split-screen games are detected and the picture window is cropped to match. A window at the top displays the room description text.
- Loads Commodore 64 .t64 Quill games, ZX Spectrum .z80 snapshots, and custom turbo-loader .tzx tapes such as *Bugsy*, and shows the .z80 loading screens.
- Adds interpreter-level UNDO and the metacommands #save, #restore, #restart, #quit, #transcript, and #help.
- Hardware-accurate, non-blocking BEEP sounds.

### Other interpreters
- TaylorMade: ZX Spectrum BEEP sound is now reproduced at hardware-accurate pitch and tempo in *Rebel Planet*.
- The JACL interpreter has been updated to 4.7.0, and its broken support for older games has been fixed.
- A batch of TADS 3 bug fixes were backported from FrobTADS.
- Magnetic got the same image resizing functionality as Level9.

### General
- Adds a preference to organise your games in a central directory, like Zoom, or Itunes, or Apple Music. Note that it might fail to copy important sibling files such as irregularly named disk images or sound resources. Also note that the files are not moved, only copied.
- Adds a preference to cap the scrollback buffer length. Crucial for performance during the endgame of *Zork Zero*.
- Scrolling up to read during real-time or command-script output now pauses auto-scroll, and scrolling back to the bottom resumes it without getting stuck. This does not work very reliably, but a little better than it used to.
- Fixes horizontal and vertical drift of margin images.
- When a game opens a graphics window above the story window without printing any new text (as the Alan 2 DOS games do for their pictures), the story text no longer scrolls away from the prompt at the bottom.
- Several VoiceOver improvements: the custom rotors are reachable from the command prompt, side-by-side quote boxes are read as two separate blocks, announcements are no longer dropped or cut off around graphics, and the "speak status bar" command now reads every non-main text window rather than only the status line.
- All bundled interpreters now share a single deterministic random-number generator (stolen from Glulxe).
- More reliable migration from older library database formats.
- The library search field was recreated constantly, which caused crashes and irregular behavior. Many robustness fixes that attempt to fix search field-related crashes.
- The library search bar is cleared automatically when a newly added game would otherwise be hidden.
- Fixes occasional misdrawn rows in the library game table.
- Numerous robustness and crash fixes across the bundled interpreters, and many pointless changes to placate Xcode's static analyzer.
- Unsuccessfully attempts to fix the one-pixel preview-colour line in the Preferences panel after restart.
- Corrupt or truncated Blorb files no longer read past the end of the file, and Blorbs with a bad length field (such as most Adrift 5 games) can now be read.
- Theme-related crash at startup fixed. 

## Release 1.4.9
- A hotfix for a crash that could happen when opening older library databases.

## Release 1.4.8
- Just a hotfix for some annoying scrolling regressions.
- Two of the colors in the Atari 8-bit vector graphics have been adjusted.
- Adds back the text on the title screen of *Return to Pirate's Isle*.

## Release 1.4.7
- Adds support for the vector graphics in the SAGA re-releases of *Adventureland*, *Pirate Adventure*, *Mission Impossible* (a.k.a *Secret Mission*) and *Strange Odyssey*. The slow  draw speed of these games was sometimes used to create simple animations.
- Adds support for graphics in the Commodore 64 SAGA re-releases of *Pirate Adventure* and *Voodoo Castle*. These are cassette versions where the graphics are scaled down compared to the disk-based releases.
- Adds support for the TI-99/4A exclusive *Return to Pirate's Isle* cartridge, including graphics.
- Fixes a crash that might occur when deleting files from the library.
- Fixes crashes in the QuickLook and Thumbnailer extensions. 
- Increases maximum width of title column in library view, in order to fit the long file names of certain Scott Adams game versions.
- Fixes a bug where vertical border space was cut off at startup.
- Adds support for some new Scott Adams game variants.
- Certain Scott Adams games were mis-identified, causing various glitches.
- The initial frame was sometimes missing from *Rebel Planet* animations.
- Typing AGAIN as the first command in Saga Plus games would generate a random action.

## Release 1.4.6
- In previous versions, the library used IFIDs to keep track of games. This meant that if several games had the same IFID, they would also share all metadata such as title and cover image. This is no longer the case. Spatterlight now uses checksums calculated from the game file contents instead. This means that every variant of, say, *Adventureland* in your collection can have its own name, cover image, and release year in Spatterlight, as long as the game files are not exactly the same.
- Importing metadata from an iFiction file will now only use data matching games already in the Spatterlight database.
- There is also a new confirmation dialog for iFiction import.
- Trying to download a cover image for a game which doesn't have one would sometimes download game data instead of an image, causing unpredictable behavior when trying to display it.
- Batch import of games, metadata and cover images has been reworked, fixing many bugs that could potentially cause crashes and loss of data.
- Spatterlight will verify games by default when starting up.
- The game verification will check for misidentified games and fix common database errors.
- Quitting Spatterlight while an autorestoring game is in full screen mode, and then re-launching (i.e. autorestoring in full screen mode at startup) would sometimes result in a blank screen.
- Importing a game in blorb format which has images but no designated cover image could replace a user-provided custom cover image with one of the images in the blorb.
- Reading of WOZ files in DOS 3.3 format, used by the Apple 2 versions of the Scott Adams games, was broken.
- Autorestoring a Z-code game would break input line echoing.
- Restarting a Z-code game would not clear customs colors. This was especially apparent in *Just Two Wishes*, which would display black text on a black background after restarting in color mode.
- Adds support for *Scott Adams Adventure Pack*, a C64 disk image available from Scott Adams' web site.
- The Atari 8-bit disk version of *Secret Mission* now works.
- The TI-99/4A format ScottFree games no longer remove the lamp automatically.
- TAKE ALL and DROP ALL commands in ScottFree will continue even if one action fails.
- Fixes the command display in *Journey* development release 142-890205 at narrow sizes.
- *Journey* will not open a graphics window if no graphic files are found.
- Many of the built-in themes have been re-adjusted for *Journey*. Rebuild default themes in preferences to update them.
- Full screen animation for *Shogun* and *Arthur* would flicker.
- Graphics in *Arthur* would sometimes not clear properly.
- Image descriptions are no longer momentarily visible in *Arthur* unless VoiceOver is active.
- Animations in *Carma* would flicker.
- Unquill will now show an error message before closing when it fails to start a game.
- Opening a save file with the Open… command, (i.e. not from a save prompt) in order to restore it, now works at least some of the time.
- The Level 9 interpreter was updated to version 5.2, adding support for MSX games.
- No longer creates lots of empty directories in the Spatterlight Application Support directory.
- Window restoration at startup could cause blank windows and broken games.
- More sensible fallback game window size if window restoration fails.
- The "stopped" (■) icon was shown in the status column of the table view when a game was showing a cover image at startup. It now displays the "playing" icon (▶) instead.
- The "game file missing" icon (exclamation mark in a circle) would be too large and only partially visible on pre-Big Sur systems (macOS 10.15 Catalina and earlier.)
- Allows sorting the table view on the status column.

## Release 1.4.5
- Game windows would sometimes autorestore to minimum size.
- The animation when opening or closing game info panels would trigger the macOS Game Mode, along with an annoying notification.
- Adds full support for all versions of Infocom's *Shogun* and *Arthur: The Quest for Excalibur* with autosave, window resizing and VoiceOver support. All graphic formats work and can be changed on the fly.
- Adds a new option to redirect Bocfel and *Shogun* error window text to the main buffer window.
- Bocfel error windows could sometimes have incorrect colours in games that change colour on the fly, such as *Beyond Zork*.
- Double copies of margin images would be autosaved, one in `MyAttachmentCell`, one in `MarginImage`.
- The VoiceOver image rotor was broken.
- Strips more leftover junk characters when saving scrollback as plain text.
- The `subheader` Glk grid style text in the DOSBox and MS-DOS built-in themes is now white, which makes *Journey* more playable when using them. The subheader buffer style was already white, for some reason.
- The `loadimage` function in `glkimp` was broken and leaked memory when not using blorb files.
- Thanks to the new static analyzer in Xcode 16.3, several file resource leaks (i.e. `fopen()` without a corresponding `fclose()`) were discovered and fixed.
- Resetting a game will work even if the game file has been moved or renamed.
- Reduces the number of temporary files created when playing *Journey*.
- Autorestoring a game during the "Spatterlight wants to access files in the desktop folder" permission dialog could leave a "[Game name] is taking a long time to load" alert that would not go away.
- After making a selection in the *Journey* VoiceOver menu which opens a dialog, VoiceOver would sometimes focus on a non-existent top level element ("Alert, dialog") that could not be properly navigated.
- VoiceOver will now speak text printed between dialogs in *Journey*, that it previously skipped, by adding it to the dialog text. It will also properly speak text printed after closing a dialog.
- Pushing a Settings menu bar button using VoiceOver will now properly select it.
- The Arrow key usage setting does now default to "Replaced by ⌘↑ and ⌘↓" in all built-in themes. You may have to select Rebuild Default Themes for this to take effect.

## Release 1.3
- Fixes the decoding of certain characters in game descriptions downloaded from IFDB.
- Fixes reading files managed by the File Provider API, such as those on Google Drive. Mostly by opening a lot of dialogs asking the user for permission to read files.
- More file access happens on background threads, so if a file is offline (or on a very slow external media or local network) the app won't be unresponsive while it downloads. If the access takes more than a couple of seconds, perhaps because there is no internet connection, a dialog will appear asking if the user wants to cancel the operation.
- A blank window would appear if a file had become inaccessible or deleted between starting a game and resetting, or between closing the app and autorestoring at startup. If a game file can't be found on reset, a dialog will now inform about this before closing the window.
- The single-blorb version of *Journey* now displays graphics again.
- Quote boxes in Z-code games were not properly autorestored. They would also sometimes fade away too soon during play. 
- The game window was allowed to have zero height.
- The "Add games to library" button and menu item stayed greyed out after importing games on Sequoia.

## Release 1.2.7
- Fixes VoiceOver on macOS 15 Sequoia by adding and increasing some delays.
- Adds improved support for *Journey*. It is now possible to resize the window and change graphics mode and interpreter number on-the-fly. All known versions and graphics formats are supported. Also adds elaborate VoiceOver support with menus and dialogs.
- Documents VoiceOver support in the file [ACCESSIBILITY.md][accessibility]
- Fixes mouse support in Bocfel for the v6 games.
- Extends arrow key settings originally written for *Beyond Zork* to the v6 games.
- Makes the Old settings theme possible to delete.
- Duplicating a theme set as designated dark or light theme would make the copy designated dark or light theme as well.
- Fixes a problem where the Z-machine interpreter number could be set to an illegal value.
- Keeps track of moves even when VoiceOver is off.
- The icons (not found, playing, paused, and stopped) in the status column of the games list are centered.
- Turning autosave on and off during play now should work as expected.
- The timer slider in settings is more accessible, with a correct value description.
- Fixes sorting of game titles in the games list. Titles with numbers somewhere in the middle will now sort just like in the Finder. 
- Adds support for image descriptions in external blorb files.

[accessibility]: https://github.com/angstsmurf/spatterlight/blob/master/ACCESSIBILITY.md "Documentation for using VoiceOver with Spatterlight"

## Release 1.2.5
- A save file with a garbage single-character name would be written to the user directory when a save request was cancelled.
- Limits the duration of smooth scrolling.
- Adds a preference to open the save dialog in the game file directory by default.
- The VoiceOver Command History rotor would be confused by char requests, and by Glk graphic windows.
- Thumbnailer extension would generate a crash report when no Core Data library was found.
- The library view "Like" buttons have more descriptive accessibility labels.
- Improves VoiceOver feedback when stepping through the command history (not to be confused with the Command History custom rotor).
- *Junior Arithmancer* is no longer detected by VoiceOver as showing a menu.
- Menu detection now works even if the game window is large.
- Improves menu detection in *Vespers*.
- Switching off menu detection manually would sometimes not have any effect until restart.
- New settings for when to interrupt VoiceOver. When a game window gets focus, the standard behaviour of VoiceOver is to start speaking the entire scrollback from the very beginning, which can be a lot. We have always tried to interrupt this by speaking just the text of the latest move instead, but there are now controls to set how long to wait before the interruption, and also a way to turn this hack off entirely.
- When selecting the preferences panel, VoiceOver would speak the sample text even if it was hidden.
- Spatterlight's invisible "more prompt" mode was confusing to VoiceOver users, and is now disabled while VoiceOver is active.
- When multiple games were running, VoiceOver would sometimes speak text from backgrounded games.
- Default name of input recording files would be named "Recordning[sic] of [game title]".
- The "Add to library" option when opening a game file was truncated.
- Unrelated error messaged would sometimes be displayed on game crash.
- Adds patches that fix crashes in the Z-code games *Transporter* and *Unforgotten*.
- Turns on abbreviation expansion in Scare, which fixes *The Cellar* and maybe others.
- Updates Glulxe to 0.6.1, with an improved random number generator.
- Updates Bocfel to 2.2. Includes fixes for missing text in *Trinity* and *Beyond Zork*, and improved support for version 6 games.
- Updates Magnetic to 2.3.1. No functional changes.

## Release 1.1
- Themes can be designated for use in Dark and Light mode, overriding all other theme settings. New checkboxes and menu items in the preferences window are added for this.
- Margin settings in the preferences work correctly again.
- Authentic flicker option for the upper window in ScottFree. Some original interpreters would flicker visibly whenever the player was temporarily transported between rooms for programming reasons. There is now a checkbox for this in the Format preferences tab.
- AGT games show the unicode equivalents of MS-DOS symbols.
- Increased undo limit in TADS games.
- Undo and transcript improvements in the ScottFree, TaylorMade and Plus interpreters.
- It is no longer possible to undo into the intro of *Kayleth* ("Do you want a sneak preview?")
- Battles in *Seas of Blood* are printed to the transcript.
- The C64 palette of *Seas of Blood* is now closer to the original.
- One C64 version of *Questprobe featuring The Human Torch and The Thing* was broken, preventing The Human Torch from flying over the tarpit.
- Some images in the Apple 2 version of *Questprobe featuring The Human Torch and The Thing* were mixed up, showing at the wrong moments.
- ZX Spectrum *Buckaroo Banzai* had broken directions.
- One animation in *Kayleth* (the firing android) was missing. Other animations are now closer to how they looked on the original hardware, and the animation code is a little more readable.
- Energy display in *Rebel Planet* said "0" where it should say "00".
- Multiple waiting in the TaylorMade games should now match the originals. It actually waits one extra turn, but won't print a message for the last one.
- The *Questprobe 4* fragment should work as well as in the original interpreter.
- TaylorMade now gives the same error messages as the originals: One of three depending on whether it understood none of the input words ("I can’t compute that... sorry!"), only understood a noun but no verb ("Please try varying that verb"), or found a verb but no matching command ("That’s not possible.")

## Release 1.0
- New preferences panel design with standard toolbar
- The "Cover image" and "Animate scrolling" settings have moved from the Misc tab to the Details tab, because I decided that Details should be "presentation" settings while Misc is "under the hood" settings
- The Format tab no longer has sub-tabs, but now has settings for both Z-machine and Scott Adams games on the same tab
- Shows a "paused" status icon next to autosaved games in the game list, to complement the existing "playing" and "stopped" status icons
- The library window has a subtitle which shows the number of games in the library
- Support for output and input of Unicode glyphs outside the Basic Multilingual Plane
- Output characters could in some situations be randomly erased
- Opening of d$$ format AGT files was broken
- Certain Commodore 64 games were recognised but would not start
- Implements Glk gestalt_CharOutput check for printable characters
- Adds ram save and ram restore to the Plus interpreter
- Playing Plus games without graphics files could make the status window blank
- Transcripts in Plus, Scott and Taylormade no longer have hard line breaks where the lines ended on-screen in room descriptions
- Info windows could be left behind after deleting library
- Fonts could be impossible to select under certain circumstances
- Font panel and colour picker are no longer restored when restarting Spatterlight
- File extensions were missing their last character

## Release 0.9.9
- Now requires macOS 10.13 or later
- New view-based table view with updated design
- Table view is less eager to scroll automatically
- Adds a Like column
- Adds a main Game menu, for things that previously could only be done by right-clicking in the table view
- The Format column was not sorted properly
- The side view was not always updated when the game on display was deleted
- Autorestoring at the first turn could add another layer of text views on top of the existing. This would be autosaved, then another layer would be added if the game was immediately closed and opened again, and so on
- Fixes a memory leak when interfacing with Babel
- Fixes a memory leak when downloading info from IFDB
- Fixes a memory leak when reading Commodore 64 disk images
- The ScottFree, TaylorMade and Plus engines code is a little more cross-platform friendly
- Adds a line delimiter between the upper and lower windows in Plus
- Implements inventory in the upper window in Plus
- Adds support for more ScottFree and TaylorMade game variants found on the Internet Archive
- Adds support for the unfinished SAGA Plus game fragment *Questprobe Number 4: X-Men*
- Fixes picking up the cannon in the TaylorMade version of *Questprobe featuring Human Torch and The Thing*
- Fixes a problem where TADS files might not be openable in some cases if Gargoyle is installed on your system, and a similar problem with Magnetic Scrolls files
- Resizing the window in a ScottFree game when viewing a closeup image will no longer switch to the room image
- Both disk image files of a pair are now usually recognised and will open the correct game in Plus, just like in ScottFree. Previously only side A files worked in Atari 8-bit games and only side B in Apple 2 games, which was kind of confusing
- Some images in the Apple 2 version of *The Sorcerer of Claymorgue Castle* were cut off
- Reading disk images in .woz format is a little faster
- The Quick Look plugin should be more stable and less jittery during resize
- Updates Bocfel to version 2.1
- Works around a crash that could happen when autorestoring a game with open text search box
- Updating the database from much older versions should work more reliably
- Background and text of a couple of icons has been corrected. Quest 4 games had no text and generic icons had no moon

## Release 0.9.8
- Adds support for some of the graphics used in the S.A.G.A. (Scott Adams Graphic Adventures) releases of the Scott Adams games. The bitmap formats used by Apple 2, Atari 8-bit, IBM PC and Commodore 64 are supported. Not yet supported are the line drawing graphics of the earlier releases or the tile-based graphics of *Return to Pirate's Isle*
- Adds support for reading ScottFree games from Atari .atr disk images and Apple 2 .dsk and .woz images
- Fixes a bug that made *Questprobe featuring The Hulk* impossible to win
- *The Hulk* would print the wax image at the wrong position
- Adds many new ScottFree and Plus variants, including a Spanish Commodore 64 *Gremlins*
- ScottFree: Patching of broken ZX Spectrum images is functional again
- ScottFree: TAKE ALL wouldn't print object names in dark rooms with a light source
- ScottFree: TAKE ALL and DROP ALL would in some cases not print a line break between objects
- ScottFree: It is now possible to use multiple words to refer to a noun even when one of the words can also be used as a verb, such as TAKE NAIL FILE when FILE is a verb
- Fixes a potential out-of-bounds read that could randomly cause TI-99/4A Scott Adams games to only display a blank screen
- "Parameterized" TADS 3 text colours would be displayed as red
- Changing the "Slow vector drawing" option could cause games to crash
- Capped the speed of animated scrolling a bit. It is less dramatic when scrolling longer texts

## Release 0.9.7
- Adds support for Apple 2, Atari 8-bit, Commodore 64, and Atari ST versions of Saga Plus games
– Line spacing and error messages in Plus are closer to the original interpreters
- Saga Plus *Buckaroo Banzai* would not restore saved games
- Undoing after death in Saga Plus would sometimes undo two turns
- Adds TaylorMade support for Commodore 64 versions
- TaylorMade now understands chained commands, such as DROP FUSE AND GLOVES THEN GO WEST, just like the original interpreter
- TaylorMade support for inventory in the upper window

## Release 0.9.6
- New experimental engine: Plus. This is an interpreter for the Saga Plus game format of the later Scott Adams games. Currently supports the MS-DOS versions of *Questprobe: Featuring Spider-Man*, *The Sorcerer of Claymorgue Castle*, *The Adventures of Buckaroo Banzai*, and *Questprobe: Featuring Human Torch and the Thing*
- Updates Glulxe to 0.6.0
- Changed cover images in Blorb format games will now be detected and added to the Spatterlight library, unless Don't replace images is set in the preferences
- The QuickLook plugin will show any cover images inside Blorb files rather than those in the Spatterlight library
- Fixes out-of-bounds reads in ScottFree, TaylorMade and Hugo
- Quickly browsing through info windows using the arrow keys could leave stray info windows behind

## Release 0.9.5
- New experimental engine: TaylorMade. This is an updated version of Alan Cox's [command-line interpreter](https://github.com/EtchedPixels/TaylorMade). It supports the ZX Spectrum versions of the six non-Scott Adams engine Adventure International UK games: *Questprobe: Featuring Human Torch and the Thing*, *Rebel Planet*, *Blizzard Pass*, *Temple of Terror*, *Masters of the Universe: The Super Adventure*, and *Kayleth*. All games are completable with working graphics, and a couple of them have animations and beep a little
- Updates Bocfel to 2.0
- Updates AGiliTy with changes from 1.1.2 that fixes some synonyms and hides an error message in *Shades of Gray*
- ScottFree would sometimes try to write an external debug file, causing crashes
- Automatically fixes lamp behaviour in DAT versions of the Mysterious Adventures
- All interpreter-added commands in ScottFree, such as TRANSCRIPT and RAM SAVE, now have synonyms starting with a hash sign (#TRANSCRIPT, etc) to avoid conflicts with original game commands
- Adds FIAD file handling to the QuickLook plugins

## Release 0.9.4
- Fixes a bug where closing a window with a pending error message would make it immediately reopen
- Fixes hairline artifacts when drawing rectangles in graphics windows, apparent in the ScottFree images
- Support for vector graphics in Brian Howarth's 11 Mysterious Adventures
- Support for Commodore 64 versions of the Mysterious Adventures
- Implements an option to draw vector images slowly, similar to the originals (but non-blocking)
- Fixes repeated undo in ScottFree games
- Adds file types for the recently supported formats (.dsk and .fiad)
- The title screens of TI-99/4A games are properly centered (if the window is large enough) and some broken characters in them are fixed

## Release 0.9.3
- This is an Apple App Store-only hotfix release that fixes a crash that only occurred in the App Store version of Spatterlight

## Release 0.9.2
- ScottFree support for Commodore 64 and TI-99/4A Scott Adams formats, including homebrew TI-99/4A games. Supported file extensions: .d64, .t64, .dsk, .fiad.
- Fixes a bug where game windows would reopen if they were closed too soon after opening
- Fixes a bug where a game window would move to the front if you switched to another window too soon after opening it
- Fixes a bug where multiple simultaneous file picker windows could open when the "Show library window automatically" setting was off
- Works around a bug where ScottFree games could sometimes show graphics and room description in the top window and accept input, but never print any text in the bottom window
- Fixes many bugs related to undoing and restarting ScottFree games
- Reduces the number of repeated room descriptions in ScottFree transcripts
- Attempts to fix a bug where the end of transcripts were sometimes missing after closing a game
- New settings for graphics palette, delays and inventory in ScottFree games
- Implements determinism in JACL
- Z-machine games would ignore user-defined background colour
- The ZX Spectrum version of *Arrow of Death part 1* now works

## Release 0.9.1
- Preliminary support for ZX Spectrum format ScottFree games with graphics
- Improves animation of game info windows
- Adds a side bar toggle button to the library window
- The animations shown when entering fullscreen should flicker less
- When starting in fullscreen with a cover image in "show and wait for key" mode, the game text view could be too narrow
- When Spatterlight was force-quit or crashed, and then restarted, some autorestored games would have a too-narrow text view
- Improvements to automatic scrolling. Now less likely to scroll in the wrong direction
- Buffer windows could open with the wrong background colour
- Switching off "Games can set colors and styles" could leave some text behind with the old background colour
- Lots of AGiliTy fixes from David Kinder. *The Multi-Dimensional Thief* is now completable

## Release 0.9.0
- Two-line menus in TADS 3 were no longer detected by the VoiceOver code since 0.8.6
- Core Data concurrency fixes should improve speed and stability when importing games and downloading metadata in the background
- Downloading metadata for multiple files is now multi-threaded and a little faster 
- Fixes sandboxing issue that could break reloading images from Blorb file
- The *Beyond Zork* graphic font got lost in the last update. Now it is back
- Spatterlight should be slightly less eager to show a file dialog at inappropriate times
- Updates Bocfel to 1.4
- Adds support for Quest 4 games, using the Geas interpreter
- Adds support for Scott Adams games, using the ScottFree interpreter
- Adds a JACL interpreter. Spatterlight should now be able to play anything that Gargoyle can
- Fixes a bug where games would open to a blank window after resetting, as their autosave files were not properly deleted
- Detects all UUID format IFIDs in Hugo games correctly
- The menu in *Halloween Horror* was broken
- The library window spinning progress indicator would disappear on Yosemite
- Fixes a sandboxing problem where the "Reload from Blorb" image context menu item would stop working
- *Unforgotten* would send garbage strings as preloaded input
- Switching off fancy quote boxes had no effect
- Spatterlight metadata is now searchable in Spotlight
- Improves QuickLook extension. More information shown in Spotlight search results. Displays Gargoyle icons with crisp, large pixels

## Release 0.8.9
- Keypresses could be lost between commands
- Adds a preference to not add games to library when opening them through the Open menu or by double clicking a file associated with Spatterlight. This option is added both to the Open file dialog and to the preferences panel
- Adds a preference to re-check the library periodically for game files that have been deleted. This may be annoying if your game library is spread across external disks and network volumes, so it is off by default
- Adds a Verify Library menu item, shortcut ⌘L, to immediately check for and optionally delete library entries with missing files
- In previous versions, the library window would open by default if no other window were open and the Spatterlight dock icon was clicked. This behaviour is now off by default, but can be re-enabled in the preferences panel
- The preferences panel has a new tab, Global, to accommodate all these new settings. All settings here are independent of the currently selected theme
- The Found table column, the leftmost column that shows an exclamation mark if a game file is missing, can now be hidden in the header contextual menu
- If no windows are shown at startup, a file dialog will open
- Fixes a color issue in *Codex Sadistica*

## Release 0.8.8
- Security scoped bookmarks were stored with write-only access. This broke some TADS games, which try to to write external files
- When starting Spatterlight by double clicking on a game file, a blank game window would sometimes obscure the file access dialog

## Release 0.8.7
- TADS games work on Apple Silicon
- Improves graphics resizing on window resize in many Glulx games
- Navigation with numeric pad works again in *Beyond Zork*
- Navigation with mouse now works in all versions of *Beyond Zork*
- Images in *Waldo's Pie* are now shown if the image files are in the game folder
- No longer beachballs after importing a lot of metadata from iFiction files
- Autosaved games would break if the game file was moved to a different disk drive
- Autorestoring when preloaded input is shown works properly
- The project can be compiled on other computers than mine again
- Replaces the text buttons (Add, Info, Play) in the library window with symbols
- The center and right paragraph justification buttons were mixed up
- The DOSBox theme background blue color differed between text and images

## Release 0.8.6
- Replaces SDL audio with a modified version of SFBAudioEngine
- Beachballing at the beginning of *Renegade Brainwave* fixed
- Spatterlight is now a universal app, with native Apple Silicon support
- Some paragraph settings were not being properly updated in the Preferences panel
- Adjusts the limits of many paragraph settings
- The paragraph settings scale along with text size when zooming in or out
- Adjusts the Automap theme. This may require rebuilding default themes after upgrading
- Border adjustments in some of the built-in themes
- Hyperlink underline setting was not working in buffer windows
- Hyperlink underline setting in grid windows was not working when starting a new game
- Improves calculation of character height and status window height
- The top of the main window was covered by the status bar in *Curses* when showing a quote box. This was visible when the main window had a Find bar
- Determinism now works in Tads 3 and Magnetic Scrolls
- Improves performance in Alan 3. *The Wyldkynd Project* now has playable speed and can be resized without beachballing
- The SCRIPT command works as intended in Alan 3
- All Alan 3 games should be recognized and playable
- Tads 3 status bars have correct width and height
- Characters in Tads 3 menus are now invisible when they should be
- When targeting multiple games with the Apply Theme context menu item, all currently used themes have a checkmark
- Spatterlight now tries to use the normal style color for the text cursor, which tends to look better than the input style color
- When changing any setting, reverse style text color in buffer windows would switch from buffer background color to *grid* background color
- Changes default fixed-width font from Monaco to Source Code Pro. This may require rebuilding themes after upgrading
- Hacks around Hugo *Tetris* and *Cryptozookeeper* breaking at small window sizes
- *A Crimson Spring* did not erase old pictures after restore
- Changing border color manually was not working in some Hugo games without buffer text windows
- Fixes dollar signs in *Shades of Gray* death message

## Release 0.8.5
- New [Automap](https://intfiction.org/t/unicode-characters-in-textgrid-windows/51825) theme.
- Setting to switch off hyperlink underline
- Plain text option when saving scrollback
- Find bar would only appear half the time when pressing Command + F
- Disables Change orientation in text view
- Exporting metadata for games in library only was broken
- Select same theme action would crash when only one game was visible
- More sensible limits to text margins in preferences panel

## Release 0.8.4
- Fixes a bug that could add an extra file extension to downloaded Z-machine story files
- Reinstates Bocfel 1.3.2
- Fixes the autorestore bug that made Bocfel 1.3.2 unstable
- Fixes determinism after autorestore in Bocfel and Glulxe
- Fixes command script handling in Bocfel and Glulxe
- Determinism support in all interpreters
- Improved look for bezels displaying two-figure numbers
- Status bar in Stationfall and Planetfall correctly shows "Time" instead of "Moves"
- Reset should work more reliably after a game crashes
- Support for IFID-less Zoom iFiction files
- In "Apply theme" contextual menu, currently selected theme now has a checkmark
- Double clicking table view header no longer starts selected game

## Release 0.8.3
- QuickLook plugin blorb support was broken
- Drag support for all image views, including inline images
- Mouse cursor changes appropriately over margin images
- Drag, drop and contextual menu for cover image in "Show and wait for key" mode
- "Show and wait for key" background color changes when border color does
- Huge images are shrunk when imported
- Improved look for Game Over bezel
- Turning off automatic border color keeps the last automatic color
- An option to switch off bezel notifications (Cover image bezels will still show)
- Newlines can be entered normally when editing game description in info window
- Fixes erratic selection behaviour when clicking between fields in info window

## Release 0.8.2
- Adds a contextual menu to the cover image views in info windows and the library sidebar
- Using this contextual menu, a new image can be downloaded or loaded from disk
- Image filering can be toggled on or off
- Cover image descriptions can be added and edited
- Cover image descriptions are included when exporting metadata 
- Image views are once again accessibility elements and will speak their description
- New option for setting the border color manually
- New bezel-style notifications for feedback when downloads fail, when games end, and when resetting alerts and custom styles
- Alternative modes for showing the cover image at game start: show and fade, and show as bezel notification
- Improved support for split screen mode
- Cover images in the library sidebar would sometimes lose their aspect ratio after restart
- The Preferences panel would erroneously show part of the theme preview after restart
- Cover images will retain their aspect ratio in "Show and wait for key" mode when resizing the window on 10.10
- Placeholder text now works as expected in info window text fields
- The description field in info windows no longer scrolls, but will show full text when editing
- The Narcolepsy window mask would sometimes break when exiting fullscreen
- Mass adds would be cancelled after a single parallel download
- Multiple "Unknown format" alerts would sometimes be shown when looking for missing files

## Release 0.8.1
- Many bugfixes related to changing Glk style attributes using the font and color panels
- Typography panel now works even if the preferences panel is not at the front
- The preferences panel has been reorganized and enlarged
- The Styles preference tab has been split into two. The new one is titled "Details".
- "Overwrite styles" will now overwrite custom input styles
- "Overwrite styles" is now a button titled "Un-customize styles"
- After zooming, an incorrect font name was sometimes displayed in the preferences panel
- The 10.10 Yosemite version would not start if there was no Spatterlight directory in Application Support
- Fixes a crash that would occur when pasting during a character request
- When using the contextual menu on a buffer window, text input could stop working
- The initial quote box in An Act of Murder would reappear erroneously after autorestoring at turn 0
- Spatterlight will offer to download metadata from IFDB at start if the user has no downloaded metadata
- Games with no metadata will have a download button in the side view
- When adding games, there are options to look for cover images and download metadata. When the former is active, Spatterlight will look for image files in the game directory, and in subdirectories named "Cover."
- There is a new option for policy when downloading cover images with three settings: always replace existing images (the old behaviour), never replace, or ask the user each time
- Cover images can be added to games by dragging image files to the side view or info window, or by pasting into an image view
- Cover images can be dragged from Spatterlight to the desktop or other applications
- Cover images can be copied and pasted
- There is an option to show the cover image before a game starts
- Support for MG1, the MCGA image format used by the MS-DOS Z-machine version 6 games
- Support for NEOchrome, the original Atari ST Beyond Zork title image format (only the original Atari ST release had a title picture)
- The original windowed size is now retained when starting Spatterlight in fullscreen
- When starting in fullscreen, Spatterlight is less prone to immediately switch to the library window non-fullscreen space
- The toggle sidebar action was broken
- "Prune library" was only available when the library window had focus
- Pruning the library will also prune orphaned images
- Glulxe will quit on fatal errors instead of crashing when the "Ignore errors" option is active
- An appropriate error dialog is shown when trying to start a game that has been moved to Trash
- Library search will only match if every word in the search string is present. Searching for "The Pawn" will no longer list every game that contains the word "The."

## Release 0.8.0
- All Glk styles can be customized
- Many new character and paragraph settings. Some of these may be overridden by style hints issued by certain games, unless the Colors and styles option is off
- Most settings on the system font panel (underline, strikethrough, shadow) should be functional
- Most setting on the typography panel (available through the font panel) should be functional. These are font-specific OpenType settings which many fonts don't support at all
- Separate settings for horizontal and vertical margin spacing
- Setting to turn off quote box special handling in Z-code games
- Setting for reproducible random numbers, implemented in Bocfel, Glulxe, and Level 9
- Setting to hide error messages or quit on errors, implemented for errors in the common Glk API, Bocfel, and Glulxe
- Support for command scripts, text files of newline-separated commands, which will be entered at the game prompt sequentially if copied or dragged to the game window
- Support for *Narcolepsy* "thought balloon" window mask
- Lengthy import and metadata download operations for multiple games can be cancelled
- Fixes margin image y position regression
- VoiceOver support for *Unforgotten* main menu
- VoiceOver no longer counts the instruction line in the *Vespers* help menu as a menu item
- Size and position of window content are preserved when border size is changed, if the Adjust window size option is active
- Preserves window position when resetting

## Release 0.7.9
- Bocfel 1.3 made autorestoring unstable, so we revert to 1.2 for now. This breaks autosave backward compatibility again
- Backports sound and other fixes from Bocfel 1.3 to 1.2.

## Release 0.7.8
- Breaks autosave backward compatibility
- VoiceOver describes images
- Reads image descriptions from blorb files
- Running games can be deleted from library
- Info windows are closed when their game is deleted
- Bocfel updated to 1.3.2
- Improved The Lurking Horror sound support
- Babel updated to 0.5
- Fixes a potential crash when importing games
- Fixes hard-to-read preferences text in dark mode
- Smooth scrolling
- Menu action to reset built-in themes
- Zooming zooms all styles in theme
- Bottom line in grid window was sometimes cut off while zooming
- Maintains window aspect ratio when zooming
- Fixes smart quotes and smart dashes
- Fixes map in Vain Empires
- Fixes Mad Bomber glitch

## Release 0.7.7
- Fixes starting up when no old library is present.
- Fix regression with text background colors, apparent in at least Bronze.
- Animate opening and closing info windows.
- Open and close info windows using space bar, in an attempt to approximate the behavior of QuickLook in Finder.
- Fix buggy mouse behavior in grid (status) windows.
- Make Core Data value transformers secure.
- Don't leak two windows every time we enter and exit full screen.

## Release 0.7.6
- Fixes crash when autorestoring saves made when there was no current Glk stream.
- QuickLook extension for many related file types. Shows useful information and cover images. For save files and data, it tries to guess which game created them. Available on macOS 10.15 Catalina and later only.
- QuickLookThumbnailing extension. Creates icons for game files from cover images. Catalina and later only.
- Accepts Z-code files with .z1 and .z2 extensions. These have always worked, but previously had to be renamed.
- Reads cover image descriptions from Blorb resources and adds them as accessibility labels.
- Fixes to file detection and identification. No longer misidentifies the serial-number-less *Suspended* as *Zork I*.
- Once again possible to build source without modification on other computers than mine.
- Use Big Sur alert sound names in preferences when running on Big Sur.
- Updated URLs to support image downloads from new IFDB site.
- High resolution icons.

## Release 0.7.5
- Fixes to Bureaucracy forms.
- Some invalid files could slip through the detection code.
- Added games could get a blank title.
- Always scroll down when a game quits so that the final text is visible.

## Release 0.7.4

- Autosave and autorestore for Z-code games. (Previously this was only implemented for Glulx games.)
- Quote boxes in Z-code games are now nicer-looking separate text views, floating over the main scroll view.
- Setting to turn off autosave.
- Setting to turn off autosave on timer events.
- Setting for maximum timer frequency.
- Preferences button to reset alert suppression.
- New preferences tab with Z-code related settings.
- Setting to select sound effects for the Z-code "high" and "low" beeps. Only the standard macOS system sounds are available for now.
- A setting for the interpreter version (number and letter.)
- A setting for whether the arrow keys in Beyond Zork will navigate windows (as in the original interpreter) or step through previously entered commands (as per usual in Spatterlight.)
- Setting for vertical adjustment of the graphic font in Beyond Zork. This can be useful to avoid gaps and overlap. No horizontal adjustment is possible yet.
- New preferences tab with VoiceOver-specific settings.
- Speak menu lines. On by default. Detect menus and speak currently selected line when VoiceOver is active. The default setting is Text only: only the actual text of the line will be spoken, not its index in the menu or the total number of lines. When a menu is first detected, these numbers will still be read once, along with the title of the menu and instructions for navigation. All of these except the title will also be read when the line is repeated with the Repeat last move action. Menu detection can be switched off entirely here as well.
- Speak commands. On by default. When this is switched off, VoiceOver will not speak entered commands during normal play. Also, keypresses and words entered in the *Bureaucracy* form will not be spoken. If the "While typing speak:" setting in VoiceOver Utility is set to Nothing, there will be no VoiceOver feedback at all while typing commands, except that the first character is still spoken sometimes in a randomly annoying way.
- VoiceOver will now look for new text to speak in all Glk windows.
- The Repeat Last Move, Speak Previous and Speak Next commands work in all windows.
- Custom VoiceOver rotors (VO + U) for previous commands, Glk windows, links and free text search (VO + F).
- Long lines of underscore characters, as seen in *1893: A World’s Fair Mystery*, are trimmed from spoken text (rather than spoken character by character.)
- The Save Scrollback action (to save window text as RTF files) now works in every window. If there is no buffer window with text, the contents of the grid window will be saved instead.
- Fixes a crash that would occur on startup when there are no previous settings present.
- Fixes a crash that would sometimes occur when closing *Pytho's Mask*.
- The bottom menu in *City of Secrets* would become invisible after exiting full screen.
- All sound code is now using SDL Mixer. SDL Sound is no longer used. Thanks to mstoeckl who wrote this code for Gargoyle.
- Reworked sound code to improve performance and fix a bug that could cause crashes or leave CPU-heavy orphan processes running when a game window was closed.
- Includes Bocfel patches by Chris Spiegel for *Beyond Zork* and *Robot Finds Kitten* (which would previously crash), and fixes for status line display of time and negative numbers.
- *The Meteor, the Stone and a Long Glass of Sherbet* and *Tristam Island* are now playable (by ignoring errors.)
- Adds command history to line input in the status window.
- Improved pasting into line input. ⌘C + ⌘V will now directly paste selected text (such as a previous command) into the input line.
- Updates Alan 3 to beta 8.
- Updates Bocfel to version 1.2
- Updates Glulxe to version 0.5.4.147
- Updates Babel to version 0.3

## Release 0.6b

- Ignore Beyond Zork object out of range error
- Fixed line input in grid text windows for real this time
- Numeric keypad navigation in Beyond Zork
- Input would not be read if Enter was pressed after a dead key (such as ~ or ^)

## Release 0.5.5

- New theme based on the Montserrat font
- Mouse clicks in Beyond Zork now still work after restarting
- Fixes to line input in grid text windows, mainly used by My Angel and Beyond Zork. Input length limit is now respected
- Adjusted maximum width of some table headers in the game list view. All headers should be readable while selected
- Less flicker in status window when changing settings
- Graphics windows in Level 9 and Magnetic Scrolls games now adjust their height to the image
- The images in Level 9 games are less tiny
- Fixed a crash that could occur when editing game metadata while mass-downloading or mass-adding games in the background
- Games could crash when trying to play Infocom beeps
- Many broken menu items were enabled when showing the theme preview
- The warning alert about games being autorestored was broken
- Font license window is less wide

## Release 0.5.14b

- Added color swap buttons to the preferences panel
- Future Boy window resizing is less broken, and it has less other glitches
- Changes to the UI, such as window resizing, text entry, and scroll position, are now autosaved even if they happen after the interpreter autosaves, or on the first turn, before the first actual autosave of the game
- More robust autosaving with stricter version control. In principle, only one UI autosave file can be used with one particular interpreter autosave, and  that is now enforced properly
- Entering and exiting fullscreen should be less error-prone
- Images are now cached, although there appears to be no performance difference
- Finished games will still respond to some preference changes, such as fonts and colors
- Eleminated flicker in TADS 3 status bar
- Partial text color support in TADS 3
- Less flicker in games that add and remove windows a lot, noticeable in Cryptozookeeper
- Game detection is now case-insensitive
- It is again possible to set status window height to zero. This fixes gntests.z5
- Prevented side view text from changing color when selected in dark mode
- Made Save scrollback and Clear scrollback work more reliably. Save scrollback now saves readable text also in dark mode
- Added the font license to the Help menu

## Release 0.5.13b

- Improved Hugo support, with working images, sound and colours
- Bocfel is now the Z-machine interpreter
- Sound support for The Lurking Horror and Sherlock: The Riddle of the Crown Jewels
- Support for Gargoyle Glk extensions for text colour and reverse video
- Mouse support in Beyond Zork
- New graphic font for Beyond Zork borrowed from Frotz
- Support for preloaded input
- All TerpEtude tests pass
- Time in Cutthroats shows 99:99 where intended
- Improved form entry in Bureaucracy
- Full support for Robot Finds Kitten and other Z-machine abuses
- Alan 3 was updated to beta 6, and more games now work
- Image support in Alan 3
- Improved performance when scrollback is large
- Improved performance when displaying large images
- Correctly identifies more Level 9 games
- Play Game menu entry and shortcut now work
- Transcripts can now be turned off and autorestored without crashing Glulxe
- Renamed "Transcript" to "Scrollback" in menu items to avoid confusion
- Fixed the zoom button functionality of the preferences window
- Fixed sorting on Last modified column in library
- Annoying beeps in Infocom games supported
- Sound is silenced immediately when switched off in preferences
- Fixed a crash that would sometimes occur when resetting with the Alt+Command+R shortcut
- Some games (such as Hugo Tetris and Hugo Zork) would stop working after adding their IFDB metadata 
- Themes would sometimes be cloned twice when editing a non-editable theme
- Images dragged to the info window are now stored properly as a new cover image

## Release 0.5.12b

- Library converted to use Core Data
- Game presentation in library window side bar
- Metadata download from ifdb.tads.org
- Themes
- Per-game settings
- Themes preview in preferences window
- Game list view now indicates known missing game files
- User can search for and update missing game files
- Option to keep window size in chars constant when changing themes
- Fixed bug that could cause blank status bar on first turn
- Once again it is possible to scroll in the Adrian Mole games
- Hyperlinks for commands work in Dead Cities
- Improved status bar line input, as seen in My Angel
- Improved playability of A Colder Light, though some problems remain
- Status bars in TADS and other interpreters that use style User 1 now has correct background colour
- No longer spams empty folders in Application Support
- Waiting for key press to scroll (our more prompt-equivalent) is less buggy now
- Game titles sent by TADS games are used
- Games in .ulx format now autosave properly
- Undo support in the GUI interface
- Forgiveness setting is a pop-up menu
- Hyperlinks are no longer always blue
- Support for multiple releases of the same game with separate Ifids, though they will just look like duplicates in the library view.
- Cascading of newly opened (not autosaved) game windows, so that new game windows don't completely obscure previous ones
- Games are imported on background thread
- App is built on macOS 10.15 Catalina, notarized and runs all the way back to 10.9

## Release 0.5.11b

- Autosave and autorestore support for Glulx games, based on code from IosGlulxe
- Window restoration (except for non-Glulx game windows)
- Reset command to delete any autosave files and restart game (Alt+Command+R)
- Automatic conversion of curly quotes and non-standard dashes in input
- Improved retention of scroll position during resize
- Added standard key equivalent Command + Delete for deleting games from game library
- Fixed library view column toggle, which I inadvertently broke in the previous release

## Release 0.5.10b

- Added a perfunctory full screen mode
- Added perfunctory text zooming
- Disabled tab bar on 10.12+
- Added a variable padding space surrounding the game view, i. e. a border just inside the NSWindow borders

## Release 0.5.9b

- Added Speak Previous Move ( Alt+Command+Up), Speak Next Move (Alt+Command+Down) and Speak Status (Alt+Command+Backspace). These will only have effect when VoiceOver is active, and only on 10.9+
- Made mouse and hyperlink events in text grid windows accurate
- Fixed duplicate Edit menu
- Added fixes to make it compile and run on 10.7 as well as more recent systems

## Release 0.5.9a

- Turned text grid window into an NSTextView. Now grid window text can be selected, copied, and spoken just like the buffer window text
- Added "Speak Last Move" action. Only functional when VoiceOver is active
- New accessibility functionality, improved VoiceOver support
- Cleaned up project settings and added a Headers folder with symlinks to make the project compile out-of-the-box on most systems (not on Xcode 10 and later yet)
- Margin images are now inserted into saved rtf files
- Added a text search bar to buffer windows and license document window
- Made Find shortcut (Command + F) work in library window as well
- Made .glkdata and .glksave the default file extensions for external data and save files
- Fixed license document window sometimes mis-calculating line length, causing ugly line breaks

## Release 0.5.8b

- Fixed save file location. Previously saves always ended up in home directory
- Improved handling of multiple (unlimited number of?) margin images
- Now extends text buffer view downward when images stretch below text bottom
- Game-generated external files are saved in an appropriate Application Support folder
- Fixed unicode character input
- Image Test should be a little harder to crash
- Interpreter name is no longer in window title

## Release 0.5.7b

- Worked around buggy display of images

## Release 0.5.6b

- Fixed text buffer scrolling which was broken on newer systems

## Release 0.5.5b

- Implemented and improved many parts of the Glk library: advanced sound functions with working sound and volume notifications, hyperlinks, flow breaks, alternate line terminator keys
- Updated all interpreter cores.
- Implemented sorting by clicking menu column headers
- Implemented toggling menu columns on or off
- Added a contextual menu for library actions
- Now uses color values entered in the font panel
- Added a reader window for license documents under the Help menu
- Fixed text input in grid windows. Previously the y coordinate was flipped
- Fixed unicode input length. Previously the input was cut after half the requested length
- Open game on double click in table view, edit name on click-and-hold
- Added Open Recent menu
- Fixed black "scanlines" on images in Magnetic Scrolls games
