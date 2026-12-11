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

#if defined (GMS_MUSIC)

#include "gi_blorb.h"

/*
 * gms_sound_register()
 *
 * Make a Glk sound of a MIDI or WAV file in memory, given as its head and
 * the rest, and return it, or 0.  Spatterlight plays sounds from files, so
 * there the two go to the end of the temporary file at path, which is
 * made, from the pattern, the first time; nothing is copied, as a title
 * tune runs to megabytes.  Gargoyle takes the file from memory, in one
 * piece.
 */
#if defined (SPATTERLIGHT)

static glui32
gms_sound_register (char *path, size_t path_size, const char *pattern,
                    const type8 *head, glui32 head_length,
                    const type8 *rest, glui32 rest_length)
{
  long start;
  int written;
  FILE *stream;

  if (!path[0])
    {
      const char *folder;
      int descriptor;

      /* glkimp's session folder, which goes when the interpreter exits */
      gettempdir ();
      folder = tempdir;
      if (!folder[0])
        folder = getenv ("TMPDIR");
      if (!folder || !folder[0])
        folder = "/tmp";
      snprintf (path, path_size, "%s%s%s", folder,
                folder[strlen (folder) - 1] == '/' ? "" : "/", pattern);
      descriptor = mkstemps (path, 4);
      if (descriptor < 0)
        {
          path[0] = '\0';
          return 0;
        }
      close (descriptor);
    }

  stream = fopen (path, "ab");
  if (!stream)
    return 0;
  fseek (stream, 0, SEEK_END);
  start = ftell (stream);
  written = start >= 0
            && fwrite (head, 1, head_length, stream) == head_length
            && fwrite (rest, 1, rest_length, stream) == rest_length;
  if (fclose (stream) != 0 || !written)
    return 0;
  return gli_add_resource_from_path (giblorb_ID_Snd, path, (glui32) start,
                                     head_length + rest_length);
}

#else

static glui32
gms_sound_register (char *path, size_t path_size, const char *pattern,
                    const type8 *head, glui32 head_length,
                    const type8 *rest, glui32 rest_length)
{
  type8 *data = malloc (head_length + rest_length);
  glui32 sound;

  (void) path;
  (void) path_size;
  (void) pattern;
  if (!data)
    return 0;
  memcpy (data, head, head_length);
  memcpy (data + head_length, rest, rest_length);
  sound = garglk_add_resource_from_memory (giblorb_ID_Snd, data,
                                           head_length + rest_length);
  free (data);
  return sound;
}

#endif


/*
 * Wonderland has six tunes.  Each is a MIDI file, made into a Glk sound
 * the first time the game asks for it.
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
 * gms_music_make()
 *
 * Make a tune into a Glk sound.  The MIDI file says nothing about how fast
 * it is to be played, so the tempo, in beats a minute, is put in as the
 * first event of the track.  Returns the sound, or 0.
 */
static glui32
gms_music_make (const type8 *midi_data, type32 length, type16 tempo)
{
  enum { HEADER = 22 };
  type8 head[HEADER + 7];
  type32 track, beat;
  glui32 extra = 0;

  if (length < HEADER || memcmp (midi_data, "MThd", 4) != 0
      || memcmp (midi_data + 14, "MTrk", 4) != 0)
    return 0;

  memcpy (head, midi_data, HEADER);
  if (tempo > 0)
    {
      /* Set tempo: the length of a beat in microseconds. */
      beat = 60000000 / tempo;
      head[HEADER] = 0x00;
      head[HEADER + 1] = 0xff;
      head[HEADER + 2] = 0x51;
      head[HEADER + 3] = 0x03;
      head[HEADER + 4] = (beat >> 16) & 0xff;
      head[HEADER + 5] = (beat >> 8) & 0xff;
      head[HEADER + 6] = beat & 0xff;
      extra = 7;

      track = ((type32) head[18] << 24 | (type32) head[19] << 16
               | (type32) head[20] << 8 | head[21]) + extra;
      head[18] = (track >> 24) & 0xff;
      head[19] = (track >> 16) & 0xff;
      head[20] = (track >> 8) & 0xff;
      head[21] = track & 0xff;
    }

  return gms_sound_register (gms_music_path, sizeof (gms_music_path),
                             "magneticmusicXXXXXX.mid", head, HEADER + extra,
                             midi_data + HEADER, length - HEADER);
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
  glui32 sound;
  int entry;

  for (index = 0; index < length; index++)
    sum = sum * 31 + midi_data[index];

  for (entry = 0; entry < gms_music_count; entry++)
    {
      if (gms_music_cache[entry].length == length
          && gms_music_cache[entry].sum == sum)
        return gms_music_cache[entry].sound;
    }

  sound = gms_music_make (midi_data, length, tempo);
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
 * Make a part of the sound of a WAV file into a WAV file of its own, and
 * that into a Glk sound.
 */
static glui32
gms_title_music_part (const type8 *wav, type32 from, type32 to)
{
  type8 header[GMS_WAV_HEADER];
  type32 length = to - from, riff = length + GMS_WAV_HEADER - 8;
  int index;

  memcpy (header, wav, sizeof (header));
  for (index = 0; index < 4; index++)
    {
      header[4 + index] = (type8) (riff >> (8 * index));
      header[40 + index] = (type8) (length >> (8 * index));
    }
  return gms_sound_register (gms_title_music_path,
                             sizeof (gms_title_music_path),
                             "magnetictitleXXXXXX.wav", header,
                             sizeof (header), wav + from, length);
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
  type32 length, repeat;
  type8 *wav;
  glui32 once = 0, round = 0;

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

  if (repeat == 0)
    once = gms_title_music_part (wav, GMS_WAV_HEADER, length);
  else
    {
      if (repeat > GMS_WAV_HEADER)
        once = gms_title_music_part (wav, GMS_WAV_HEADER, repeat);
      round = gms_title_music_part (wav, repeat, length);
    }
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
 * Stop the title music, and in Spatterlight remove its file.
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
#if defined (GMS_MUSIC)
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
#else
  (void) midi_data;
  (void) length;
  (void) tempo;
#endif
}
