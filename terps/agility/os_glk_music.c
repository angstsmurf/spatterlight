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
 * notes and starts again at 0.)  agil.c asks for it with musiccmd(10).
 *
 * ?SongPlaying is true from the start of a song until the channel's
 * notification that it has ended, which arrives in gagt_event_wait_2();
 * ?SoundIsOn is true when the player has not turned the sound off and
 * there is a channel to play on.  With no channel (sound turned off in
 * the app, or the headless CheapGlk build) both stay false, as they were
 * before songs were played at all, and nothing is rendered.
 *
 * Elsewhere (Gargoyle) musiccmd() only keeps sound_on, as before.
 */

#include "os_glk_internal.h"

#ifdef SPATTERLIGHT

#include <stdint.h>
#include <strings.h>
#include <dirent.h>
#include <unistd.h>

#define GAGT_SND_USAGE 0x536e6420   /* giblorb_ID_Snd, 'Snd ' */

/* The app's beeper (SpectrumBeeper.m): the same sound for a song as for a
   string of Tone() notes. */
#define GAGT_SAMPLE_RATE 44100
#define GAGT_AMPLITUDE 7000

/* A whole song may not run longer than this, in milliseconds: 10 minutes,
   about 53 MB of WAV.  The longest known runs about two. */
#define GAGT_MAX_SONG_MS (10 * 60 * 1000)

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

static int gagt_song_playing = FALSE;     /* Started, and not yet ended */
static int gagt_song_paused = FALSE;      /* SuspendSong */
static int gagt_song_repeat = FALSE;      /* RepeatSong, not yet ended */
static glui32 gagt_song_resno = 0;        /* The one playing */

/* The notify value of the latest play, so that the end of a song that has
   since been stopped or replaced is not taken for the end of this one. */
static glui32 gagt_song_generation = 0;


/*---------------------------------------------------------------------*/
/*  Rendering                                                          */
/*---------------------------------------------------------------------*/

/* <name>.MUC in the game's folder, in any case; a malloc'd path or NULL. */
static char *
gagt_song_find (const char *name)
{
  char folder[1024];
  DIR *dir;
  struct dirent *entry;
  size_t n, namelen = strlen (name);
  char *path = NULL;

  snprintf (folder, sizeof folder, "%s", game_folder (hold_fc));
  n = strlen (folder);
  if (n == 0)
    snprintf (folder, sizeof folder, ".");
  else if (n > 1 && folder[n - 1] == '/')
    folder[n - 1] = '\0';

  dir = opendir (folder);
  if (!dir)
    return NULL;
  while ((entry = readdir (dir)) != NULL)
    {
      const char *leaf = entry->d_name;

      if (strncasecmp (leaf, name, namelen) == 0
          && strcasecmp (leaf + namelen, ".MUC") == 0)
        {
          n = strlen (folder) + strlen (leaf) + 2;
          path = gagt_malloc (n);
          snprintf (path, n, "%s/%s", folder, leaf);
          break;
        }
    }
  closedir (dir);
  return path;
}

static void
gagt_put_le32 (unsigned char *p, uint32_t value)
{
  p[0] = value & 0xff;
  p[1] = (value >> 8) & 0xff;
  p[2] = (value >> 16) & 0xff;
  p[3] = (value >> 24) & 0xff;
}

static void
gagt_put_le16 (unsigned char *p, unsigned value)
{
  p[0] = value & 0xff;
  p[1] = (value >> 8) & 0xff;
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
  uint64_t samples = 0, at = 0;
  unsigned char *wav;
  int16_t *out;

  if (length < 6)
    return NULL;
  count = data[0] | (data[1] << 8);
  if (count == 0 || 6 + 6 * count > length)
    return NULL;

  for (i = 0; i < count; i++)
    {
      const unsigned char *note = data + 6 + 6 * i;
      total_ms += (note[2] | (note[3] << 8)) + (note[4] | (note[5] << 8));
    }
  if (total_ms <= 0 || total_ms > GAGT_MAX_SONG_MS)
    return NULL;

  /* Each part's length in samples is rounded where it ends, counted from
     the start of the song, so that no rounding builds up. */
  samples = (uint64_t) total_ms * GAGT_SAMPLE_RATE / 1000;
  wav = malloc (44 + samples * 2);
  if (!wav)
    return NULL;

  memcpy (wav, "RIFF", 4);
  gagt_put_le32 (wav + 4, (uint32_t) (36 + samples * 2));
  memcpy (wav + 8, "WAVEfmt ", 8);
  gagt_put_le32 (wav + 16, 16);
  gagt_put_le16 (wav + 20, 1);                          /* PCM */
  gagt_put_le16 (wav + 22, 1);                          /* mono */
  gagt_put_le32 (wav + 24, GAGT_SAMPLE_RATE);
  gagt_put_le32 (wav + 28, GAGT_SAMPLE_RATE * 2);
  gagt_put_le16 (wav + 32, 2);
  gagt_put_le16 (wav + 34, 16);
  memcpy (wav + 36, "data", 4);
  gagt_put_le32 (wav + 40, (uint32_t) (samples * 2));
  out = (int16_t *) (wav + 44);

  total_ms = 0;
  for (i = 0; i < count; i++)
    {
      const unsigned char *note = data + 6 + 6 * i;
      unsigned frequency = note[0] | (note[1] << 8);
      unsigned duration = note[2] | (note[3] << 8);
      unsigned pause = note[4] | (note[5] << 8);
      uint64_t start = at, end, k;

      total_ms += duration;
      end = (uint64_t) total_ms * GAGT_SAMPLE_RATE / 1000;
      for (k = start; k < end; k++)
        {
          int16_t value = 0;
          if (frequency > 0)
            value = (((k - start) * frequency * 2 / GAGT_SAMPLE_RATE) & 1)
                    ? -GAGT_AMPLITUDE : GAGT_AMPLITUDE;
          out[k] = value;     /* Little-endian hosts only, as the app's */
        }
      at = end;

      total_ms += pause;
      end = (uint64_t) total_ms * GAGT_SAMPLE_RATE / 1000;
      for (k = at; k < end; k++)
        out[k] = 0;
      at = end;
    }

  *wavlength = (long) (44 + samples * 2);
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
  FILE *file;
  unsigned char *data, *wav;
  long length = 0, wavlength = 0;
  const char *folder;
  char wavpath[1024];
  int fd, written;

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

  path = gagt_song_find (song < maxsong ? songlist[song]
                                        : game_base (hold_fc));
  if (!path)
    return FALSE;
  file = fopen (path, "rb");
  free (path);
  if (!file)
    return FALSE;
  data = (unsigned char *) read_whole_file (file, 0x100000, &length);
  fclose (file);
  if (!data)
    return FALSE;
  wav = gagt_song_render (data, length, &wavlength);
  rfree (data);
  if (!wav)
    return FALSE;

  /* glkimp's session folder, which goes when the interpreter exits */
  gettempdir ();
  folder = tempdir;
  if (!*folder)
    folder = getenv ("TMPDIR");
  if (!folder || !*folder)
    folder = "/tmp";
  snprintf (wavpath, sizeof wavpath, "%s%sagtsongXXXXXX.wav", folder,
            folder[strlen (folder) - 1] == '/' ? "" : "/");
  fd = mkstemps (wavpath, 4);
  if (fd == -1)
    {
      free (wav);
      return FALSE;
    }
  written = write (fd, wav, (size_t) wavlength) == wavlength;
  free (wav);
  if (close (fd) != 0 || !written)
    {
      unlink (wavpath);
      return FALSE;
    }

  entry->resno = gli_add_resource_from_path (GAGT_SND_USAGE, wavpath,
                                             0, (glui32) wavlength);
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

static void
gagt_song_start (glui32 resno)
{
  gagt_song_generation = (gagt_song_generation % 0xfffff) + 1;
  gagt_song_resno = resno;
  gagt_song_paused = FALSE;
  gagt_song_playing = glk_schannel_play_ext (gagt_channel, resno, 1,
                                             gagt_song_generation) != 0;
  if (!gagt_song_playing)
    gagt_song_repeat = FALSE;
}

static void
gagt_song_stop (void)
{
  if (gagt_channel && gagt_song_playing)
    glk_schannel_stop (gagt_channel);
  gagt_song_playing = gagt_song_paused = gagt_song_repeat = FALSE;
  gagt_song_generation = (gagt_song_generation % 0xfffff) + 1;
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
  if (!gagt_song_playing || event->val2 != gagt_song_generation)
    return;
  if (gagt_song_repeat && sound_on && gagt_channel)
    gagt_song_start (gagt_song_resno);
  else
    gagt_song_playing = gagt_song_repeat = FALSE;
}

int
musiccmd (int cmd, int song)
{
  glui32 resno;

  switch (cmd)
    {
    case 1:     /* Play */
    case 2:     /* Repeat */
    case 10:    /* Repeat the game's own song, <game>.MUC */
      gagt_song_stop ();
      if (!sound_on || !gagt_song_channel ())
        return 0;
      gagt_output_flush ();
      if (!gagt_song_load (cmd == 10 ? gagt_song_own () : song, &resno))
        return 0;
      gagt_song_repeat = cmd != 1;
      gagt_song_start (resno);
      return 0;

    case 3:     /* End repeat: the song ends when it gets to the end */
      gagt_song_repeat = FALSE;
      return 0;

    case 4:     /* Stop */
      gagt_song_stop ();
      return 0;

    case 5:     /* Suspend */
      if (gagt_song_playing && !gagt_song_paused)
        {
          glk_schannel_pause (gagt_channel);
          gagt_song_paused = TRUE;
        }
      return 0;

    case 6:     /* Resume */
      if (gagt_song_playing && gagt_song_paused)
        {
          glk_schannel_unpause (gagt_channel);
          gagt_song_paused = FALSE;
        }
      return 0;

    case 7:     /* Clean up */
      gagt_song_stop ();
      if (gagt_channel)
        glk_schannel_destroy (gagt_channel);
      gagt_channel = NULL;
      free (gagt_songs);
      gagt_songs = NULL;
      gagt_song_count = 0;
      return 0;

    case 8:     /* SOUND ON */
      sound_on = 1;
      return 0;

    case 9:     /* SOUND OFF */
      sound_on = 0;
      gagt_song_stop ();
      return 0;

    case -1:    /* Is a song playing? */
      return gagt_song_playing ? -1 : 0;

    case -2:    /* Is the sound on? */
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

int
musiccmd (int cmd, int song)
{
  (void) song;
  if (cmd == 8)
    sound_on = 1;
  else if (cmd == 9)
    sound_on = 0;
  return 0;
}

#endif /* SPATTERLIGHT */
