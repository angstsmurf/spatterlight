/*
 * glk_music.c -- the music of the Magnetic Windows games and the Amiga
 * title music.
 *
 * See glk.c for the authors and the licence.
 */

#include "glk_internal.h"


/*---------------------------------------------------------------------*/
/*  Glk port music functions                                           */
/*---------------------------------------------------------------------*/

#if defined (SPATTERLIGHT)

/*
 * Wonderland has six tunes.  Each is a MIDI file, and Glk plays sounds
 * from files, so a tune is written, the first time the game asks for it,
 * to the end of one temporary file that is kept for the session.
 *
 * A tune is played once, as the MS-DOS original plays it (checked with its
 * AdLib music): it does not go round again.
 */
enum { GMS_MUSIC_CACHE = 16 };

static struct {
  type32 length, sum;
  glui32 sound;
} gms_music_cache[GMS_MUSIC_CACHE];
static int gms_music_count = 0;
static char gms_music_path[1024];
static schanid_t gms_music_channel = NULL;


/*
 * gms_music_write()
 *
 * Add a tune to the temporary file.  The MIDI file says nothing about how
 * fast it is to be played, so the tempo, in beats a minute, is put in as
 * the first event of the track.  Returns the place and the length of the
 * tune in the file, or FALSE.
 */
static int
gms_music_write (const type8 *midi_data, type32 length, type16 tempo,
                 glui32 *offset, glui32 *file_length)
{
  type8 header[22], event[7];
  type32 track, beat;
  size_t extra = 0;
  long start;
  FILE *stream;

  if (length < sizeof (header) || memcmp (midi_data, "MThd", 4) != 0
      || memcmp (midi_data + 14, "MTrk", 4) != 0)
    return FALSE;

  if (!gms_music_path[0])
    {
      const char *folder = getenv ("TMPDIR");
      int descriptor;

      if (!folder || !folder[0])
        folder = "/tmp";
      snprintf (gms_music_path, sizeof (gms_music_path),
                "%s%smagneticmusicXXXXXX.mid", folder,
                folder[strlen (folder) - 1] == '/' ? "" : "/");
      descriptor = mkstemps (gms_music_path, 4);
      if (descriptor < 0)
        {
          gms_music_path[0] = '\0';
          return FALSE;
        }
      close (descriptor);
    }

  memcpy (header, midi_data, sizeof (header));
  if (tempo > 0)
    {
      /* Set tempo: the length of a beat in microseconds. */
      beat = 60000000 / tempo;
      event[0] = 0x00;
      event[1] = 0xff;
      event[2] = 0x51;
      event[3] = 0x03;
      event[4] = (beat >> 16) & 0xff;
      event[5] = (beat >> 8) & 0xff;
      event[6] = beat & 0xff;
      extra = sizeof (event);

      track = ((type32) header[18] << 24 | (type32) header[19] << 16
               | (type32) header[20] << 8 | header[21]) + extra;
      header[18] = (track >> 24) & 0xff;
      header[19] = (track >> 16) & 0xff;
      header[20] = (track >> 8) & 0xff;
      header[21] = track & 0xff;
    }

  stream = fopen (gms_music_path, "ab");
  if (!stream)
    return FALSE;
  fseek (stream, 0, SEEK_END);
  start = ftell (stream);
  if (start < 0
      || fwrite (header, 1, sizeof (header), stream) != sizeof (header)
      || fwrite (event, 1, extra, stream) != extra
      || fwrite (midi_data + sizeof (header), 1, length - sizeof (header),
                 stream) != length - sizeof (header))
    {
      fclose (stream);
      return FALSE;
    }
  if (fclose (stream) != 0)
    return FALSE;

  *offset = (glui32) start;
  *file_length = length + (glui32) extra;
  return TRUE;
}


/*
 * gms_music_sound()
 *
 * Return the Glk sound for a tune, making it if this is the first time
 * the tune is asked for, or 0 if there is none to be had.
 */
static glui32
gms_music_sound (const type8 *midi_data, type32 length, type16 tempo)
{
  type32 sum = tempo, index;
  glui32 offset, file_length, sound;
  int entry;

  for (index = 0; index < length; index++)
    sum = sum * 31 + midi_data[index];

  for (entry = 0; entry < gms_music_count; entry++)
    {
      if (gms_music_cache[entry].length == length
          && gms_music_cache[entry].sum == sum)
        return gms_music_cache[entry].sound;
    }

  if (!gms_music_write (midi_data, length, tempo, &offset, &file_length))
    return 0;
  sound = gli_add_resource_from_path (giblorb_ID_Snd, gms_music_path,
                                      offset, file_length);
  if (sound != 0 && gms_music_count < GMS_MUSIC_CACHE)
    {
      gms_music_cache[gms_music_count].length = length;
      gms_music_cache[gms_music_count].sum = sum;
      gms_music_cache[gms_music_count].sound = sound;
      gms_music_count++;
    }
  return sound;
}


/*
 * The Amiga's title music: the tune that The Pawn, Jinxter, Corruption and
 * Fish! play while their title picture is up.  The loader makes a WAV file
 * of it, by running the program that played it.  The tunes have no end:
 * each plays up to some point and then goes back, not always to the start.
 * So the file is written out as two, one after the other: what comes
 * before the place the tune goes back to, played once, and the rest,
 * played round and round after it until the key is pressed.
 *
 * MS-DOS Wonderland's title music is simpler: one of its six tunes, which
 * is played as the game plays it, and stopped by the key too.
 */
enum { GMS_TITLE_MUSIC_NOTIFY = 0x7469746c, GMS_WAV_HEADER = 44 };

static char gms_title_music_path[1024];
static glui32 gms_title_music_round = 0;
static int gms_title_music_playing = FALSE;


/*
 * gms_title_music_part()
 *
 * Write a part of the sound of a WAV file as a WAV file of its own, and
 * make a Glk sound of it.
 */
static glui32
gms_title_music_part (FILE *stream, const type8 *wav, type32 from, type32 to)
{
  type8 header[GMS_WAV_HEADER];
  type32 length = to - from, riff = length + GMS_WAV_HEADER - 8;
  long start = ftell (stream);
  int index;

  memcpy (header, wav, sizeof (header));
  for (index = 0; index < 4; index++)
    {
      header[4 + index] = (type8) (riff >> (8 * index));
      header[40 + index] = (type8) (length >> (8 * index));
    }
  if (start < 0 || fwrite (header, 1, sizeof (header), stream) != sizeof (header)
      || fwrite (wav + from, 1, length, stream) != length
      || fflush (stream) != 0)
    return 0;
  return gli_add_resource_from_path (giblorb_ID_Snd, gms_title_music_path,
                                     (glui32) start,
                                     length + GMS_WAV_HEADER);
}


/*
 * gms_title_music_wanted()
 *
 * Whether there may be title music, and it can be played.
 */
int
gms_title_music_wanted (const struct ms_title_tune *tune)
{
  if (!tune || !glk_gestalt (gestalt_Sound, 0))
    return FALSE;
  return tune->name || (tune->disk && glk_gestalt (gestalt_Sound2, 0));
}


/*
 * gms_title_music_start()
 *
 * Start the title music, if there is any.  A tune of the game's music, as
 * MS-DOS Wonderland's, is played once, as any other.  Making the Amiga's
 * takes a fraction of a second, longer in a build that isn't optimised.
 */
void
gms_title_music_start (const struct ms_title_tune *tune)
{
  const char *folder = getenv ("TMPDIR");
  type32 length, repeat;
  type8 *wav;
  glui32 once = 0, round = 0;
  int descriptor;
  FILE *stream;

  if (!gms_title_music_wanted (tune))
    return;
  if (tune->name)
    {
      gms_title_music_playing = ms_playtune ((type8s *) tune->name)
                                && gms_music_channel;
      return;
    }
  wav = ms_title_music (tune, &length, &repeat);
  if (!wav)
    return;
  if (length <= GMS_WAV_HEADER || (repeat != 0 && repeat < GMS_WAV_HEADER)
      || repeat >= length)
    {
      free (wav);
      return;
    }

  if (!folder || !folder[0])
    folder = "/tmp";
  snprintf (gms_title_music_path, sizeof (gms_title_music_path),
            "%s%smagnetictitleXXXXXX.wav", folder,
            folder[strlen (folder) - 1] == '/' ? "" : "/");
  descriptor = mkstemps (gms_title_music_path, 4);
  stream = descriptor < 0 ? NULL : fdopen (descriptor, "wb");
  if (!stream)
    {
      if (descriptor >= 0)
        close (descriptor);
      gms_title_music_path[0] = '\0';
      free (wav);
      return;
    }

  if (repeat == 0)
    once = gms_title_music_part (stream, wav, GMS_WAV_HEADER, length);
  else
    {
      if (repeat > GMS_WAV_HEADER)
        once = gms_title_music_part (stream, wav, GMS_WAV_HEADER, repeat);
      round = gms_title_music_part (stream, wav, repeat, length);
    }
  fclose (stream);
  free (wav);

  if (!gms_music_channel)
    gms_music_channel = glk_schannel_create (0);
  if (!gms_music_channel || (once == 0 && round == 0))
    return;
  gms_title_music_round = round;
  gms_title_music_playing = TRUE;
  if (once != 0)
    glk_schannel_play_ext (gms_music_channel, once, 1,
                           round != 0 ? GMS_TITLE_MUSIC_NOTIFY : 0);
  else
    glk_schannel_play_ext (gms_music_channel, round, (glui32) -1, 0);
}


/*
 * gms_title_music_notify()
 *
 * A sound has ended.  If it is the first part of the title music, go on
 * with the part that goes round.
 */
void
gms_title_music_notify (const event_t *event)
{
  if (event->val2 == GMS_TITLE_MUSIC_NOTIFY && gms_title_music_playing
      && gms_title_music_round != 0)
    glk_schannel_play_ext (gms_music_channel, gms_title_music_round,
                           (glui32) -1, 0);
}


/*
 * gms_title_music_stop()
 *
 * Stop the title music and remove its file.
 */
void
gms_title_music_stop (void)
{
  if (gms_title_music_playing)
    glk_schannel_stop (gms_music_channel);
  gms_title_music_playing = FALSE;
  gms_title_music_round = 0;
  if (gms_title_music_path[0])
    remove (gms_title_music_path);
  gms_title_music_path[0] = '\0';
}

#endif


/*
 * ms_playmusic()
 *
 * Play a tune, or with no tune stop the one that is playing.
 */
void ms_playmusic(type8 * midi_data, type32 length, type16 tempo)
{
#if defined (SPATTERLIGHT)
  glui32 sound;

  if (!glk_gestalt (gestalt_Sound, 0))
    return;

  if (!midi_data)
    {
      if (gms_music_channel)
        glk_schannel_stop (gms_music_channel);
      return;
    }

  sound = gms_music_sound (midi_data, length, tempo);
  if (sound == 0)
    return;
  if (!gms_music_channel)
    gms_music_channel = glk_schannel_create (0);
  if (gms_music_channel)
    glk_schannel_play (gms_music_channel, sound);
#endif
}
