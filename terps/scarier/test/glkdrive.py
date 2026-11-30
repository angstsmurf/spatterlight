#!/usr/bin/env python3
"""Minimal fake Spatterlight app: speaks the glkimp message protocol on the
terp's stdin/stdout so an autosave/autorestore cycle can be exercised without
the GUI.  Feeds scripted line inputs, records PRINT output and AUTOSAVE
messages, and ends the session with EVTQUIT (the autosave-preserving 'window
closed' exit).

This file is shared, byte for byte, between terps/question/test/ and
terps/scarier/test/ (each test tree stays self-contained); `make check` in
question/test compares the two.  Edit one, copy to the other.

    glkdrive.py [options] TERP GAME HOME [COMMAND ...]

      --transcript PATH   answer the file dialog with PATH instead of
                          cancelling it, so a SCRIPT / GLK SCRIPT command
                          really opens a transcript file

      --no-determinism    clear the determinism (testing mode) setting

      --timers            set sa_delays, so the frontends arm their real-time
                          Glk timer and "tick:N" entries have something to
                          deliver to

      --styles            after the transcript, report the style hints the
                          terp set (in order, CLEARHINTs included) and the
                          printed text as runs of one window and one style,
                          so a test can see which style each span landed in

Script entries that are not typed lines:

  link:N         click hyperlink value N in the last window that requested
                 links (link:PEER:N targets a window) -- the only way to reach
                 the Question frontends' link handling, since CheapGlk (the other
                 harnesses) reports no hyperlink support at all.  Scarier's
                 frontends set no links, so for it this entry is inert
  click:TEXT     click the most recent hyperlink whose text is TEXT (the
                 text between a SETLINK and its SETLINK 0), so a script can
                 name a pane entry or an inline object without knowing the
                 value the frontend gave it
  mouse:PEER:X:Y click at pixel X, Y of graphics window PEER, which must be
                 waiting for a mouse click (an INITMOUSE not yet answered or
                 cancelled); otherwise the entry is dropped with a note in
                 the log.  The Magnetic frontend's picture and map take
                 clicks this way
  key:X          answer the next CHAR request with X (a single character, or
                 a decimal keycode) instead of the default space
  tick:N         deliver N timer events while the terp is waiting for input,
                 for the frontends' real-time timers (Question: Quest 4 ticks once
                 per event, Quest 5 counts each as a second; Scarier: the
                 ADRIFT 4 <wait x.x> pause and, with determinism off, the
                 ADRIFT 5 real-time clock); needs the sa_delays setting on, or
                 no timer is ever armed and the entry is dropped with a note
                 in the log
  dark:1 dark:0  switch the theme to its dark / light side while the terp is
                 waiting for input: a forced arrange event that carries the
                 new colours, as the app sends one.  A script with such an
                 entry runs with a theme (see THEME_LIGHT below), and the
                 output ends with a STALE section: every colour the terp
                 sent after a switch that is one of the other side's, and
                 every one it had sent before and left standing (a window's
                 background, its colour hints, the colours it prints in)

Ending the script while a prompt is up sends EVTQUIT, the autosave-preserving
"window closed" exit, so "did this prompt autosave, and does the next launch
resume usably?" is answerable: run once to quit mid-prompt, then again with
no script to see what autorestore brings back.

Determinism is on by default, matching the app's testing mode: it is what
makes the walkthrough regressions reproducible.  Turn it OFF to reach code
paths it deliberately suppresses -- notably Scarier's ADRIFT 5 real-time
mode (gsc_a5_start_real_time forces real_time FALSE under determinism).

Autosaves are keyed by game content and land in the REAL
~/Library/Application Support (NSApplicationSupportDirectory ignores $HOME),
so a second run of the same game restores the first run's state -- including
a still-open transcript stream pointing at the old path.  Clear the game's
autosave directory between runs that must start clean."""

import os
import struct
import subprocess
import sys
import threading

MSG = struct.Struct("<6iQ")   # int cmd, a1..a5; size_t len

# protocol.h enum, in order
(NOREPLY, OKAY, ERROR, HELLO, PROMPTOPEN, PROMPTSAVE, NEWWIN, DELWIN, SIZWIN,
 CLRWIN, MOVETO, PRINT, UNPRINT, MAKETRANSPARENT, STYLEHINT, CLEARHINT,
 STYLEMEASURE, SETBGND, REFRESH, SETTITLE, AUTOSAVE, RESET, BANNERCOLS,
 BANNERLINES, TIMER, INITCHAR, CANCELCHAR, INITLINE, CANCELLINE, SETECHO,
 TERMINATORS, INITMOUSE, CANCELMOUSE, FILLRECT, FINDIMAGE, LOADIMAGE,
 SIZEIMAGE, DRAWIMAGE, FLOWBREAK, NEWCHAN, DELCHAN, FINDSOUND, LOADSOUND,
 SETVOLUME, PLAYSOUND, STOPSOUND, PAUSE, UNPAUSE, BEEP, SETLINK, INITLINK,
 CANCELLINK, SETZCOLOR, SETREVERSE, QUOTEBOX, SHOWERROR, CANPRINT, PURGEIMG,
 MENUITEM, NEXTEVENT, EVTARRANGE, EVTREDRAW, EVTLINE, EVTKEY, EVTMOUSE,
 EVTTIMER, EVTHYPER, EVTSOUND, EVTVOLUME, EVTPREFS, EVTQUIT,
 EVTTEST) = range(72)

STYLE_NAMES = ("Normal", "Emphasized", "Preformatted", "Header", "Subheader",
               "Alert", "Note", "BlockQuote", "Input", "User1", "User2")
HINT_NAMES = ("Indentation", "ParaIndentation", "Justification", "Size",
              "Weight", "Oblique", "Proportional", "TextColor", "BackColor",
              "ReverseColor")
WINTYPE_NAMES = {0: "all", 1: "pair", 2: "blank", 3: "buffer", 4: "grid",
                 5: "graphics"}


def name_of(names, n):
    if isinstance(names, dict):
        return names.get(n, str(n))
    return names[n] if 0 <= n < len(names) else str(n)

# The theme of a run that switches between light and dark: buffer text and
# background, grid text and background, on each side.  No two are the same,
# so a colour in a message tells which side it was read from, and where.
# Such a run also answers STYLEMEASURE for the colours, as the app does;
# without a theme the colours are black on white and cannot be measured.
THEME_LIGHT = (0x101820, 0xf4f0e8, 0x182430, 0xe4ecf4)
THEME_DARK = (0xd8d0c8, 0x202428, 0xc4ccd4, 0x2c3034)
THEME_USES = ("buffer text", "buffer background", "grid text",
              "grid background")
NO_THEME = (0x000000, 0xffffff, 0x000000, 0xffffff)


def make_settings(determinism=1, sa_delays=0, theme=None, force=0):
    theme = theme or NO_THEME
    return struct.pack(
        "<6i4f21i",
        800, 600, 0, 0, 0, 0,           # screen w/h, buffer/grid margins
        8.0, 16.0, 8.0, 16.0,           # grid cell w/h, buffer cell w/h
        theme[0], theme[1],             # buffer fg/bg
        theme[2], theme[3],             # grid fg/bg
        1,                              # do_styles
        0,                              # quote_boxes
        sa_delays,                      # sa_delays: real-time timers on
        0, 0, 0, 0, 0,                  # sa_display_style, sa_inventory,
                                        # sa_palette, slowdraw, flicker
        0, 0, 0, 0, 0,                  # zmachine*, voiceover, z6*
        determinism,                    # determinism
        0, 0, force)                    # error_handling, comprehend, force_arrange


SETTINGS = make_settings()


class Driver:
    def __init__(self, terp, game, home, script, tag="", savepath=None,
                 determinism=1, sa_delays=0, terp_args=(), theme=None,
                 cwd=None):
        env = dict(os.environ)
        env["HOME"] = home
        self.savepath = savepath
        # theme: None, "light" or "dark" (the side to start on); a script
        # that switches sides starts on the light one
        if theme is None and any(s.startswith("dark:") for s in script):
            theme = "light"
        self.theme = {None: None, "light": THEME_LIGHT,
                      "dark": THEME_DARK}[theme]
        self.stale_colours = {}         # colour -> what it was, after a switch
        self.stale = []                 # messages that carried one
        self.win_types = {}             # peer -> wintype
        self.win_bgnd = {}              # peer -> its last SETBGND colour
        self.win_zcolor = {}            # peer -> its last SETZCOLOR (fg, bg)
        self.win_empty = set()          # peers sized to nothing: not seen
        self.win_clear = set()          # peers made transparent
        self.settling = False           # a switch the terp hasn't answered
        self.stale_prints = set()       # (peer, style) noted since a switch
        self.setting_args = (determinism, sa_delays)
        self.settings = make_settings(determinism, sa_delays, self.theme)
        self.p = subprocess.Popen([terp, *terp_args, game], stdin=subprocess.PIPE,
                                  stdout=subprocess.PIPE,
                                  stderr=subprocess.PIPE, env=env, cwd=cwd)
        self.script = list(script)
        self.tag = tag
        self.arrange_pending = True
        self.line_peer = None
        self.char_peer = None
        self.link_peer = None
        self.link_peers = set()
        self.mouse_peers = set()        # windows waiting for a mouse click
        self.open_link = None           # (peer, val) of the link being printed
        self.link_texts = []            # [(peer, val, text)] in print order
        self.timer = 0
        self.next_chan = 1
        self.transcript = []            # decoded PRINT text, in order
        self.autosaves = []             # AUTOSAVE hashes seen
        self.hints = []                 # STYLEHINT / CLEARHINT, in order
        self.spans = []                 # [peer, style, text] runs
        self.zcolors = []               # (span index, peer, fg, bg) SETZCOLORs
        self.log = []
        self.hint_values = {}           # (wintype, style, hint) -> value
        self.win_hints = {}             # peer -> its type's hints at NEWWIN

    def reply(self, cmd, a1=0, a2=0, a3=0, a4=0, a5=0, payload=b""):
        self.p.stdin.write(MSG.pack(cmd, a1, a2, a3, a4, a5, len(payload)))
        if payload:
            self.p.stdin.write(payload)
        self.p.stdin.flush()

    def read_exact(self, n):
        buf = b""
        while len(buf) < n:
            got = self.p.stdout.read(n - len(buf))
            if not got:
                return None
            buf += got
        return buf

    def run(self):
        while True:
            hdr = self.read_exact(MSG.size)
            if hdr is None:
                break
            cmd, a1, a2, a3, a4, a5, ln = MSG.unpack(hdr)
            payload = self.read_exact(ln) if ln else b""
            if ln and payload is None:
                break
            self.dispatch(cmd, a1, a2, a3, a4, a5, payload)
        self.p.stdin.close()
        rc = self.p.wait()
        err = self.p.stderr.read().decode("utf-8", "replace")
        return rc, err

    def switch_theme(self, dark):
        """The theme changes sides; from here on the colours of the side it
        left are stale."""
        old = self.theme
        self.theme = THEME_DARK if dark else THEME_LIGHT
        if old and old != self.theme:
            side = "dark" if old == THEME_DARK else "light"
            self.stale_colours = {
                colour: "the %s side's %s" % (side, use)
                for colour, use in zip(old, THEME_USES)}
            self.settling = True
            self.stale_prints = set()

    def note_stale(self, text):
        self.stale.append(text)
        self.log.append("STALE " + text)

    def check_stale(self, cmd, a1, a2, a3, a4, payload):
        """Note the colours of the theme's other side in a message."""
        if cmd == STYLEHINT and a3 in (7, 8):
            sent = [("%s %s %s hint" % (name_of(WINTYPE_NAMES, a1),
                                        name_of(STYLE_NAMES, a2),
                                        name_of(HINT_NAMES, a3)), a4)]
        elif cmd == SETZCOLOR:
            sent = [("zcolor text in window %d" % a1, a2),
                    ("zcolor background in window %d" % a1, a3)]
        elif cmd == SETBGND:
            sent = [("background of window %d" % a1, a2)]
        elif cmd == FILLRECT:
            sent = [("rectangle in window %d" % a1,
                     struct.unpack_from("<I", payload, off)[0])
                    for off in range(0, len(payload) - 11, 12)]
        else:
            return
        self.note_if_stale(sent, "is")

    def note_if_stale(self, colours, verb):
        seen = set()
        for what, colour in colours:
            colour &= 0xffffffff
            if colour in self.stale_colours and (what, colour) not in seen:
                seen.add((what, colour))
                self.note_stale("%s %s %06x, %s"
                                % (what, verb, colour,
                                   self.stale_colours[colour]))

    def check_standing(self):
        """The terp has had the arrange event of a switch and asks for the
        next event: note the backgrounds it set before the switch and has
        left, where they show: not in a window of no size, nor in one made
        transparent.  (Colour hints a window was opened with are noted when
        text is printed in them, see check_print.)"""
        left = [("background of window %d" % peer, colour)
                for peer, colour in sorted(self.win_bgnd.items())
                if peer in self.win_types and peer not in self.win_empty
                and peer not in self.win_clear]
        self.note_if_stale(left, "is still")

    def check_print(self, peer, style):
        """Text printed in colours set before the switch: a zcolor, or where
        the zcolor leaves a colour at the default, the hint the window was
        opened with."""
        if (peer, style) in self.stale_prints:
            return
        fg, bg = self.win_zcolor.get(peer, (-1, -1))
        hints = self.win_hints.get(peer, {})
        used = []
        for colour, hint, which in ((fg, 7, "text"), (bg, 8, "background")):
            if colour & 0xffffffff == 0xffffffff:       # zcolor_Default
                if (style, hint) in hints:
                    used.append(("text printed in window %d: %s %s hint"
                                 % (peer, name_of(STYLE_NAMES, style),
                                    name_of(HINT_NAMES, hint)),
                                 hints[(style, hint)]))
            else:
                used.append(("text printed in window %d: zcolor %s"
                             % (peer, which), colour))
        before = len(self.stale)
        self.note_if_stale(used, "is still")
        if len(self.stale) > before:
            self.stale_prints.add((peer, style))

    def measure_colour(self, peer, style, hint):
        """What the app answers when a window's text or background colour
        is measured: its hint, or else the theme's colour."""
        hinted = self.win_hints.get(peer, {}).get((style, hint))
        if hinted is not None:
            return hinted
        wintype = self.win_types.get(peer)
        if wintype not in (3, 4):
            return None
        return self.theme[(2 if wintype == 4 else 0) + (hint == 8)]

    def dispatch(self, cmd, a1, a2, a3, a4, a5, payload):
        if self.theme:
            if cmd == SETBGND:
                self.win_bgnd[a1] = a2
            elif cmd == SETZCOLOR:
                self.win_zcolor[a1] = (a2, a3)
            elif cmd == DELWIN:
                for table in (self.win_bgnd, self.win_zcolor, self.win_hints,
                              self.win_types):
                    table.pop(a1, None)
                self.win_empty.discard(a1)
                self.win_clear.discard(a1)
            elif cmd == MAKETRANSPARENT:
                self.win_clear.add(a1)
            elif cmd == SIZWIN and len(payload) >= 16:
                x0, y0, x1, y1 = struct.unpack_from("<4i", payload)
                if x1 > x0 and y1 > y0:
                    self.win_empty.discard(a1)
                else:
                    self.win_empty.add(a1)
            elif cmd == REFRESH and a1 in self.win_types:
                # the window takes the hints in effect now
                self.win_hints[a1] = {
                    (st, h): v for (wt, st, h), v in self.hint_values.items()
                    if wt == self.win_types[a1]}
        if self.stale_colours:
            self.check_stale(cmd, a1, a2, a3, a4, payload)
            if cmd == PRINT:
                self.check_print(a1, a2)
            elif cmd == NEXTEVENT and self.settling:
                self.settling = False
                self.check_standing()
        if cmd == HELLO:
            self.reply(OKAY, 1, 1)      # graphics on, sound on
        elif cmd == NEXTEVENT:
            self.next_event(a1)
        elif cmd == PRINT:
            text = payload.decode("utf-16-le", "replace")
            self.transcript.append(text)
            if (self.spans and self.spans[-1][:2] == [a1, a2] and
                    not (self.zcolors and
                         self.zcolors[-1][0] == len(self.spans))):
                self.spans[-1][2] += text
            else:
                self.spans.append([a1, a2, text])
            if self.open_link and self.open_link[0] == a1:
                self.link_texts[-1][2] += text
        elif cmd == STYLEHINT or cmd == CLEARHINT:
            if cmd == STYLEHINT:
                self.hints.append("HINT %s %s %s %d"
                                  % (name_of(WINTYPE_NAMES, a1),
                                     name_of(STYLE_NAMES, a2),
                                     name_of(HINT_NAMES, a3), a4))
            else:
                self.hints.append("CLEAR %s %s %s"
                                  % (name_of(WINTYPE_NAMES, a1),
                                     name_of(STYLE_NAMES, a2),
                                     name_of(HINT_NAMES, a3)))
            # as the app does it: wintype_AllTypes (0) sets both kinds
            for wt in ((3, 4) if a1 == 0 else (a1,)):
                if cmd == STYLEHINT:
                    self.hint_values[(wt, a2, a3)] = a4
                else:
                    self.hint_values.pop((wt, a2, a3), None)
        elif cmd == SETZCOLOR:
            # a1 = window, a2/a3 = fg/bg; the next text starts a new span.
            self.zcolors.append((len(self.spans), a1, a2, a3))
        elif cmd == SETLINK:
            # a1 = window, a2 = link value (0 ends the linked run).
            if a2:
                self.open_link = (a1, a2)
                self.link_texts.append([a1, a2, ""])
            else:
                self.open_link = None
        elif cmd == CLRWIN:
            # The frontends rebuild a cleared pane's links from scratch.
            self.link_texts = [t for t in self.link_texts if t[0] != a1]
        elif cmd == INITLINE:
            self.line_peer = a1
        elif cmd == CANCELLINE:
            self.line_peer = None
            self.reply(OKAY)
        elif cmd == INITLINK:
            self.link_peer = a1
            self.link_peers.add(a1)
            self.log.append("INITLINK peer=%d" % a1)
        elif cmd == CANCELLINK:
            self.link_peer = None
        elif cmd == INITMOUSE:
            self.mouse_peers.add(a1)
        elif cmd == CANCELMOUSE:
            self.mouse_peers.discard(a1)
        elif cmd == INITCHAR:
            self.char_peer = a1
        elif cmd == CANCELCHAR:
            self.char_peer = None
        elif cmd == TIMER:
            self.timer = a1
            if a1:
                self.log.append("TIMER armed %d ms" % a1)
        elif cmd == SETECHO:
            # val=0 means the terp has taken over line-input echo; the
            # library must then keep its own copy out of the echo stream.
            self.log.append("SETECHO peer=%d val=%d" % (a1, a2))
        elif cmd == NEWWIN:
            self.log.append("NEWWIN type=%d peer=%d" % (a1, a2))
            # a window takes the hints in effect when it opens
            self.win_hints[a2] = {(st, h): v for (wt, st, h), v
                                  in self.hint_values.items() if wt == a1}
            self.win_types[a2] = a1
            self.reply(OKAY, a2)        # echo the expected peer
        elif cmd == DELWIN:
            self.log.append("DELWIN peer=%d" % a1)
            self.mouse_peers.discard(a1)
        elif cmd == STYLEMEASURE:
            # Justification (2) from the hints, as the app measures it, and
            # the colours (7, 8) when there is a theme; the rest are unknown
            colour = None
            if a3 in (7, 8) and self.theme:
                colour = self.measure_colour(a1, a2, a3)
            if a3 == 2:
                self.reply(OKAY, 1, self.win_hints.get(a1, {}).get((a2, 2), 0))
            elif colour is not None:
                self.reply(OKAY, 1, colour)
            else:
                self.reply(OKAY, 0, 0)
        elif cmd == UNPRINT:
            self.reply(OKAY, 0)
        elif cmd == FINDIMAGE:
            self.reply(OKAY, 0)
        elif cmd == SIZEIMAGE:
            self.reply(OKAY, 0, 0)
        elif cmd == FINDSOUND:
            self.reply(OKAY, 0)
        elif cmd == NEWCHAN:
            self.reply(OKAY, self.next_chan)
            self.next_chan += 1
        elif cmd == BANNERCOLS:
            self.reply(OKAY, 80)
        elif cmd == BANNERLINES:
            # a2 == 1 asks for the text's height in pixels; 0 = can't say
            self.reply(OKAY, 0 if a2 == 1 else 24)
        elif cmd == CANPRINT:
            self.reply(OKAY, 1)
        elif cmd in (PROMPTOPEN, PROMPTSAVE):
            if self.savepath:
                self.log.append("PROMPT%s -> %s"
                                % ("SAVE" if cmd == PROMPTSAVE else "OPEN",
                                   self.savepath))
                self.reply(OKAY, payload=self.savepath.encode("utf-8") + b"\0")
            else:
                self.reply(OKAY)        # len 0 = cancelled dialog
        elif cmd == AUTOSAVE:
            self.autosaves.append(a2)
            self.log.append("AUTOSAVE hash=%d after %d transcript chunks"
                            % (a2, len(self.transcript)))
        # everything else is one-way; ignore

    def find_link(self, text):
        """(peer, val) of the most recently printed link whose text is
        `text` (trimmed), or None."""
        for peer, val, got in reversed(self.link_texts):
            if got.strip() == text:
                return peer, val
        return None

    def click(self, peer, val):
        self.log.append("[click link %d in peer %d]" % (val, peer))
        self.link_peer = None
        self.reply(EVTHYPER, peer, val)

    def waiting_for_input(self):
        return self.line_peer is not None or self.char_peer is not None

    def next_event(self, block):
        if self.arrange_pending:
            self.arrange_pending = False
            self.reply(EVTARRANGE, payload=self.settings)
        elif (self.script and self.script[0].startswith("dark:")
              and self.waiting_for_input()):
            dark = int(self.script.pop(0)[5:])
            self.switch_theme(dark)
            self.log.append("[theme goes %s]" % ("dark" if dark else "light"))
            self.settings = make_settings(*self.setting_args,
                                          theme=self.theme, force=1)
            self.reply(EVTARRANGE, payload=self.settings)
        elif (self.script and self.script[0].startswith("tick:")
              and self.waiting_for_input()):
            # "tick:N": N timer events, one per NEXTEVENT, while input is
            # pending.  A tick with no timer armed is dropped (not held: the
            # game may have disarmed its timers on the previous one).
            spec = self.script[0][5:]
            n = int(spec)
            if not self.timer:
                self.script.pop(0)
                self.log.append("[tick:%s dropped: no timer armed]" % spec)
                self.next_event(block)
                return
            if n > 1:
                self.script[0] = "tick:%d" % (n - 1)
            else:
                self.script.pop(0)
            self.log.append("[tick]")
            self.reply(EVTTIMER)
        elif (self.script and self.script[0].startswith("link:")
              and self.link_peer is not None):
            # "link:VALUE" clicks in the last window to request links;
            # "link:PEER:VALUE" targets a specific window (the side pane).
            spec = self.script.pop(0)[5:]
            if ":" in spec:
                peer, val = (int(x) for x in spec.split(":", 1))
            else:
                peer, val = self.link_peer, int(spec)
            self.click(peer, val)
        elif (self.script and self.script[0].startswith("mouse:")
              and self.waiting_for_input()):
            spec = self.script.pop(0)
            peer, x, y = (int(v) for v in spec[6:].split(":"))
            if peer not in self.mouse_peers:
                self.log.append("[%s dropped: window %d wants no click]"
                                % (spec, peer))
                self.next_event(block)
                return
            self.mouse_peers.discard(peer)
            self.log.append("[mouse click %d,%d in peer %d]" % (x, y, peer))
            self.reply(EVTMOUSE, peer, x, y)
        elif (self.script and self.script[0].startswith("click:")
              and self.link_peer is not None):
            text = self.script.pop(0)[6:]
            hit = self.find_link(text)
            if hit is None:
                self.log.append("[click:%s: no such link on screen]" % text)
                self.next_event(block)
                return
            self.click(*hit)
        elif self.line_peer is not None and self.script:
            # A "key:" answer left over when a LINE is what is wanted means the
            # script and the terp have drifted apart; drop it noisily rather
            # than type "key:y" into the game.  A click:/link: entry left over
            # is likewise dropped: the link it names never appeared.
            while self.script and self.script[0].split(":", 1)[0] in (
                    "key", "click", "link", "tick", "mouse"):
                self.log.append("[stray %s dropped: a line was requested]"
                                % self.script.pop(0))
            if not self.script:
                self.log.append("[script done: EVTQUIT]")
                self.reply(EVTQUIT)
                return
            text = self.script.pop(0)
            self.log.append("> " + text)
            data = text.encode("utf-16-le")
            peer = self.line_peer
            self.line_peer = None
            self.reply(EVTLINE, peer, len(text), 0, payload=data)
        elif self.line_peer is not None:
            self.log.append("[script done: EVTQUIT]")
            self.reply(EVTQUIT)
        elif self.char_peer is not None and not self.script:
            self.log.append("[char request after script: EVTQUIT]")
            self.reply(EVTQUIT)
        elif self.char_peer is not None:
            # A script entry "key:X" answers this char request with X; anything
            # else is left for the next line request and the keypress defaults
            # to space, which is what a "press any key" pause wants.  Y/N
            # confirms (Scarier's hint display, quit/restart) need the real
            # letter.
            peer = self.char_peer
            self.char_peer = None
            code = 32
            if self.script and self.script[0].startswith("key:"):
                spec = self.script.pop(0)[len("key:"):]
                code = ord(spec) if len(spec) == 1 else int(spec)
                self.log.append("key> " + spec)
            self.reply(EVTKEY, peer, code)
        elif self.timer:
            self.reply(EVTTIMER)
        elif block == 0:
            self.reply(OKAY)
        else:
            # blocking wait with nothing to deliver: tick the clock
            self.reply(EVTTIMER)


def main():
    argv = sys.argv[1:]
    savepath, determinism, sa_delays, styles = None, 1, 0, False
    while argv and argv[0].startswith("--"):
        opt = argv.pop(0)
        if opt == "--transcript":
            savepath = argv.pop(0)
        elif opt == "--no-determinism":
            determinism = 0
        elif opt == "--timers":
            sa_delays = 1
        elif opt == "--styles":
            styles = True
        else:
            sys.exit("unknown option " + opt)

    terp, game, home = argv[0], argv[1], argv[2]
    script = argv[3:]
    os.makedirs(home, exist_ok=True)
    d = Driver(terp, game, home, script, savepath=savepath,
               determinism=determinism, sa_delays=sa_delays)
    timer = threading.Timer(60.0, d.p.kill)
    timer.start()
    rc, err = d.run()
    timer.cancel()
    print("=== exit %s, %d autosaves, script left: %s" %
          (rc, len(d.autosaves), d.script))
    for line in d.log:
        print("LOG " + line)
    print("=== TRANSCRIPT ===")
    print("".join(d.transcript))
    if styles:
        print("=== STYLES ===")
        for line in d.hints:
            print(line)
        for peer, style, text in d.spans:
            print("SPAN %d %s %r" % (peer, name_of(STYLE_NAMES, style), text))
    if d.theme:
        print("=== STALE ===")
        for line in d.stale:
            print(line)
    if err.strip():
        print("=== STDERR ===")
        print(err[-2000:])


if __name__ == "__main__":
    main()
