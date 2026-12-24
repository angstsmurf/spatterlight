/* vi: set ts=2 shiftwidth=2 expandtab:
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of version 2 of the GNU General Public License
 * as published by the Free Software Foundation.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 */

/*
 * os_glk_music.c -- AGT Master's Edition songs, for Spatterlight.
 *
 * Master's Edition games list their songs by name in songlist[], without
 * extension; MRUN.EXE plays <name>.MUC from beside the game on the PC
 * speaker, in the background, while the game goes on.  A .MUC file is a
 * list of notes, all little-endian 16-bit words:
 *
 *   count, 0, 0                      a six-byte header
 *   frequency, duration, pause       count times
 *
 * The frequency is in Hz, 0 for a rest; the note sounds for duration
 * milliseconds and is followed by pause milliseconds of silence.  (MRUN
 * is a Borland Pascal program: Sound(), Delay(), NoSound(), Delay().  In
 * Hurry! Hurry! Hurry!! PHONRING.MUC alternates 523 and 659 Hz every
 * 28 ms for two seconds, and the longest tune, HURRY.MUC, runs 123 s.)
 *
 * Each song is rendered, the first time it is played, to a square-wave
 * WAV like the one the app's beeper makes for agt_tone() (44.1 kHz,
 * 16 bits, the same amplitude), in glkimp's session temp folder, and is
 * played on one Glk sound channel.  The game's song actions map onto the
 * channel:
 *
 *   PlaySong, PlayRandom     play once, stopping any song that is playing
 *   RepeatSong               play, and play again each time it ends
 *   EndRepeatSong            let the song end when it gets to the end
 *   StopSong                 stop now
 *   SuspendSong/ResumeSong   pause and unpause
 *   SOUND OFF/ON             stop, and play nothing until SOUND ON
 *
 * MRUN also plays <game>.MUC, if there is one, on repeat from the moment
 * it starts, behind the title picture, until the game stops it: in Hurry!
 * Hurry! Hurry!! the calliope plays until the player leaves the field.
 * (Watched in DOSBox-X: MRUN's note counter runs through HURRY.MUC's 931
 * notes and starts again at 0.)  agil.c asks for it with musiccmd(MUSIC_REPEAT_OWN).
 *
 * ?SongPlaying is true from the start of a song until the channel's
 * notification that it has ended, which arrives in gagt_event_wait();
 * ?SoundIsOn is true when the player has not turned the sound off and
 * there is a channel to play on.  With no channel (sound turned off in
 * the app, or the headless CheapGlk build) both stay false, as they were
 * before songs were played at all, and nothing is rendered.
 *
 * Elsewhere (Gargoyle) musiccmd() only keeps sound_on, as before.
 */

#include "os_glk_internal.h"
#include "filename.h"

#ifdef SPATTERLIGHT

#include <stdint.h>
#include <strings.h>

#define GAGT_SND_USAGE 0x536e6420   /* giblorb_ID_Snd, 'Snd ' */

/* The app's beeper (SpectrumBeeper.m): the same sound for a song as for a
   string of Tone() notes. */
#define GAGT_SAMPLE_RATE 44100
#define GAGT_AMPLITUDE 7000

/* A whole song may not run longer than this, in milliseconds: 10 minutes,
   about 53 MB of WAV.  The longest known runs about two. */
#define GAGT_MAX_SONG_MS (10 * 60 * 1000)

/* A .MUC file: a header of three words, the first the number of notes, and
   three words for each note. */
enum { MUC_HEADER_SIZE = 6, MUC_NOTE_SIZE = 6 };

typedef struct {
  unsigned frequency;      /* Hz, 0 for a rest */
  unsigned duration;       /* Milliseconds */
  unsigned pause;          /* Milliseconds of silence after it */
} gagt_note_t;

/* The header of a WAV file with nothing but samples in it. */
enum { WAV_HEADER_SIZE = 44, WAV_RIFF_AT = 8 /* What "RIFF" counts from */ };

/* The songs looked for, found or not, by songlist[] index; one more, at
   maxsong, for the game's own song, <game>.MUC. */
typedef struct {
  glui32 resno;            /* glkimp resource, 0 if not rendered yet */
  int broken;              /* Missing or unreadable: do not try again */
} gagt_song_t;

static gagt_song_t *gagt_songs = NULL;
static int gagt_song_count = 0;

static schanid_t gagt_channel = NULL;
static int gagt_channel_tried = FALSE;

/* The song in the channel. */
static struct {
  int playing;             /* Started, and not yet ended */
  int paused;              /* SuspendSong */
  int repeat;              /* RepeatSong, not yet ended */
  glui32 resno;            /* The one playing */
  /* The notify value of the latest play, so that the end of a song that
     has since been stopped or replaced is not taken for the end of this
     one. */
  glui32 generation;
} gagt_now = { FALSE, FALSE, FALSE, 0, 0 };


/*---------------------------------------------------------------------*/
/*  Rendering                                                          */
/*---------------------------------------------------------------------*/

/* gagt_find_game_file() rank: <name>.MUC, in any case. */
static int
gagt_song_rank (const char *rest)
{
  return strcasecmp (rest, ".MUC") == 0 ? 0 : -1;
}

static gagt_note_t
gagt_song_note (const unsigned char *data, long index)
{
  const unsigned char *p = data + MUC_HEADER_SIZE + MUC_NOTE_SIZE * index;
  gagt_note_t note;

  note.frequency = gagt_get_le16 (p);
  note.duration = gagt_get_le16 (p + 2);
  note.pause = gagt_get_le16 (p + 4);
  return note;
}

/* Where in the song a time falls, in samples.  Each part's length is
   rounded where it ends, counted from the start of the song, so that no
   rounding builds up. */
static uint64_t
gagt_song_sample (long ms)
{
  return (uint64_t) ms * GAGT_SAMPLE_RATE / 1000;
}

/* The header of a mono 16-bit WAV with bytes bytes of samples. */
static void
gagt_wav_header (unsigned char *wav, uint32_t bytes)
{
  memcpy (wav, "RIFF", 4);
  gagt_put_le32 (wav + 4, WAV_HEADER_SIZE - WAV_RIFF_AT + bytes);
  memcpy (wav + 8, "WAVEfmt ", 8);
  gagt_put_le32 (wav + 16, 16);
  gagt_put_le16 (wav + 20, 1);                          /* PCM */
  gagt_put_le16 (wav + 22, 1);                          /* mono */
  gagt_put_le32 (wav + 24, GAGT_SAMPLE_RATE);
  gagt_put_le32 (wav + 28, GAGT_SAMPLE_RATE * 2);
  gagt_put_le16 (wav + 32, 2);
  gagt_put_le16 (wav + 34, 16);
  memcpy (wav + 36, "data", 4);
  gagt_put_le32 (wav + 40, bytes);
}

/*
 * The notes of a .MUC file as a mono 16-bit WAV, malloc'd, or NULL if the
 * file is not one.  Each note's square wave starts on its own first half
 * period, as the PC speaker's does when Sound() reprograms the timer.
 */
static unsigned char *
gagt_song_render (const unsigned char *data, long length, long *wavlength)
{
  long count, i, total_ms = 0;
  uint64_t samples, at = 0;
  unsigned char *wav;
  int16_t *out;

  if (length < MUC_HEADER_SIZE)
    return NULL;
  count = gagt_get_le16 (data);
  if (count == 0 || MUC_HEADER_SIZE + MUC_NOTE_SIZE * count > length)
    return NULL;

  for (i = 0; i < count; i++)
    {
      gagt_note_t note = gagt_song_note (data, i);
      total_ms += note.duration + note.pause;
    }
  if (total_ms <= 0 || total_ms > GAGT_MAX_SONG_MS)
    return NULL;

  samples = gagt_song_sample (total_ms);
  wav = malloc (WAV_HEADER_SIZE + samples * 2);
  if (!wav)
    return NULL;
  gagt_wav_header (wav, (uint32_t) (samples * 2));
  out = (int16_t *) (wav + WAV_HEADER_SIZE);

  total_ms = 0;
  for (i = 0; i < count; i++)
    {
      gagt_note_t note = gagt_song_note (data, i);
      uint64_t start = at, end;

      total_ms += note.duration;
      for (end = gagt_song_sample (total_ms); at < end; at++)
        {
          int16_t value = 0;
          if (note.frequency > 0)
            value = (((at - start) * note.frequency * 2 / GAGT_SAMPLE_RATE) & 1)
                    ? -GAGT_AMPLITUDE : GAGT_AMPLITUDE;
          out[at] = value;     /* Little-endian hosts only, as the app's */
        }

      total_ms += note.pause;
      for (end = gagt_song_sample (total_ms); at < end; at++)
        out[at] = 0;
    }

  *wavlength = (long) (WAV_HEADER_SIZE + samples * 2);
  return wav;
}

/* The songlist[] index of the game's own song, <game>.MUC, if the game
   lists it, so as not to render it twice; else maxsong. */
static int
gagt_song_own (void)
{
  int song;

  for (song = 0; song < maxsong && songlist; song++)
    if (songlist[song] && strcasecmp (songlist[song], game_base (hold_fc)) == 0)
      return song;
  return maxsong;
}

/* Render song (a songlist[] index, or maxsong for the game's own song)
   and register it; FALSE if it can't be. */
static int
gagt_song_load (int song, glui32 *resno)
{
  gagt_song_t *entry;
  char *path;
  unsigned char *data, *wav;
  long length = 0, wavlength = 0;

  if (song < 0 || song > maxsong
      || (song < maxsong && (!songlist || !songlist[song])))
    return FALSE;

  if (!gagt_songs)
    {
      gagt_songs = gagt_malloc (sizeof (*gagt_songs) * (maxsong + 1));
      memset (gagt_songs, 0, sizeof (*gagt_songs) * (maxsong + 1));
      gagt_song_count = maxsong + 1;
    }
  if (song >= gagt_song_count)
    return FALSE;
  entry = &gagt_songs[song];
  if (entry->resno)
    {
      *resno = entry->resno;
      return TRUE;
    }
  if (entry->broken)
    return FALSE;
  entry->broken = TRUE;

  path = gagt_find_game_file (song < maxsong ? songlist[song]
                                             : game_base (hold_fc),
                              gagt_song_rank, NULL);
  if (!path)
    return FALSE;
  data = gagt_read_game_file (path, 0x100000, &length);
  free (path);
  if (!data)
    return FALSE;
  wav = gagt_song_render (data, length, &wavlength);
  rfree (data);
  if (!wav)
    return FALSE;

  entry->resno = gagt_temp_resource (GAGT_SND_USAGE, "agtsong", ".wav",
                                     wav, wavlength);
  free (wav);
  if (!entry->resno)
    return FALSE;
  entry->broken = FALSE;
  *resno = entry->resno;
  return TRUE;
}


/*---------------------------------------------------------------------*/
/*  Playing                                                            */
/*---------------------------------------------------------------------*/

/* The sound channel, made the first time it is wanted; NULL if there is
   none to be had. */
static schanid_t
gagt_song_channel (void)
{
  if (!gagt_channel_tried)
    {
      gagt_channel_tried = TRUE;
      if (glk_gestalt (gestalt_Sound2, 0))
        gagt_channel = glk_schannel_create (0);
    }
  return gagt_channel;
}

/* A new notify value, so that no end of an earlier play matches. */
static void
gagt_song_new_generation (void)
{
  gagt_now.generation = (gagt_now.generation % 0xfffff) + 1;
}

static void
gagt_song_start (glui32 resno)
{
  gagt_song_new_generation ();
  gagt_now.resno = resno;
  gagt_now.paused = FALSE;
  gagt_now.playing = glk_schannel_play_ext (gagt_channel, resno, 1,
                                            gagt_now.generation) != 0;
  if (!gagt_now.playing)
    gagt_now.repeat = FALSE;
}

static void
gagt_song_stop (void)
{
  if (gagt_channel && gagt_now.playing)
    glk_schannel_stop (gagt_channel);
  gagt_now.playing = gagt_now.paused = gagt_now.repeat = FALSE;
  gagt_song_new_generation ();
}

/*
 * gagt_music_notify()
 *
 * A sound has ended: if it is the song playing now, the song is over,
 * unless it is to repeat.
 */
void
gagt_music_notify (const event_t *event)
{
  if (!gagt_now.playing || event->val2 != gagt_now.generation)
    return;
  if (gagt_now.repeat && sound_on && gagt_channel)
    gagt_song_start (gagt_now.resno);
  else
    gagt_now.playing = gagt_now.repeat = FALSE;
}

/* Stop, and forget the songs: the next game may have some too. */
void
gagt_music_reset (void)
{
  gagt_song_stop ();
  if (gagt_channel)
    glk_schannel_destroy (gagt_channel);
  gagt_channel = NULL;
  gagt_channel_tried = FALSE;
  free (gagt_songs);
  gagt_songs = NULL;
  gagt_song_count = 0;
}

int
musiccmd (int cmd, int song)
{
  glui32 resno;

  switch (cmd)
    {
    case MUSIC_PLAY:
    case MUSIC_REPEAT:
    case MUSIC_REPEAT_OWN:
      gagt_song_stop ();
      if (!sound_on || !gagt_song_channel ())
        return 0;
      gagt_output_flush ();
      if (!gagt_song_load (cmd == MUSIC_REPEAT_OWN ? gagt_song_own () : song, &resno))
        return 0;
      gagt_now.repeat = cmd != MUSIC_PLAY;
      gagt_song_start (resno);
      return 0;

    case MUSIC_END_REPEAT:
      gagt_now.repeat = FALSE;
      return 0;

    case MUSIC_STOP:
      gagt_song_stop ();
      return 0;

    case MUSIC_SUSPEND:
      if (gagt_now.playing && !gagt_now.paused)
        {
          glk_schannel_pause (gagt_channel);
          gagt_now.paused = TRUE;
        }
      return 0;

    case MUSIC_RESUME:
      if (gagt_now.playing && gagt_now.paused)
        {
          glk_schannel_unpause (gagt_channel);
          gagt_now.paused = FALSE;
        }
      return 0;

    case MUSIC_SOUND_ON:
      sound_on = 1;
      return 0;

    case MUSIC_SOUND_OFF:
      sound_on = 0;
      gagt_song_stop ();
      return 0;

    case MUSIC_IS_PLAYING:
      return gagt_now.playing ? -1 : 0;

    case MUSIC_SOUND_IS_ON:
      return sound_on && gagt_song_channel () ? -1 : 0;

    default:
      return 0;
    }
}

#else /* !SPATTERLIGHT */

void
gagt_music_notify (const event_t *event)
{
  (void) event;
}

void
gagt_music_reset (void)
{
}

int
musiccmd (int cmd, int song)
{
  (void) song;
  if (cmd == MUSIC_SOUND_ON)
    sound_on = 1;
  else if (cmd == MUSIC_SOUND_OFF)
    sound_on = 0;
  return 0;
}

#endif /* SPATTERLIGHT */
