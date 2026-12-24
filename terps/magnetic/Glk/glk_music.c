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

#if defined (GMS_MEMORY_RESOURCES)

#include "gi_blorb.h"

/*
 * Wonderland has six tunes.  Each is a MIDI file, made into a Glk sound
 * the first time the game asks for it.
 *
 * A tune is played once, as the MS-DOS original plays it (checked with its
 * AdLib music): it does not go round again.
 */
enum { GMS_MUSIC_CACHE = 16 };

static struct {
  struct {
    type32 length, sum;
    glui32 sound;
  } entry[GMS_MUSIC_CACHE];
  int count;
  char path[GMS_PATH_SIZE];   /* Spatterlight's file; gms_resource_append() */
  schanid_t channel;          /* for the title music too */
} gms_music;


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

      track = be32 (head + 18) + extra;
      put_be32 (head + 18, track);
    }

  return gms_resource_append (giblorb_ID_Snd,
                              gms_music.path, sizeof (gms_music.path),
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

  for (entry = 0; entry < gms_music.count; entry++)
    {
      if (gms_music.entry[entry].length == length
          && gms_music.entry[entry].sum == sum)
        return gms_music.entry[entry].sound;
    }

  sound = gms_music_make (midi_data, length, tempo);
  if (sound != 0 && gms_music.count < GMS_MUSIC_CACHE)
    {
      gms_music.entry[gms_music.count].length = length;
      gms_music.entry[gms_music.count].sum = sum;
      gms_music.entry[gms_music.count].sound = sound;
      gms_music.count++;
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

/* round is the sound of the part that goes round, or 0. */
static struct {
  char path[GMS_PATH_SIZE];
  glui32 round;
  int playing;
} gms_title_tune = { "", 0, FALSE };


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
  return gms_resource_append (giblorb_ID_Snd, gms_title_tune.path,
                              sizeof (gms_title_tune.path),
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
      gms_title_tune.playing = ms_playtune (tune->name)
                                && gms_music.channel;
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

  if (!gms_music.channel)
    gms_music.channel = glk_schannel_create (0);
  if (!gms_music.channel || (once == 0 && round == 0))
    return;
  gms_title_tune.round = round;
  gms_title_tune.playing = TRUE;
  if (once != 0)
    glk_schannel_play_ext (gms_music.channel, once, 1,
                           round != 0 ? GMS_TITLE_MUSIC_NOTIFY : 0);
  else
    glk_schannel_play_ext (gms_music.channel, round, (glui32) -1, 0);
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
  if (event->val2 == GMS_TITLE_MUSIC_NOTIFY && gms_title_tune.playing
      && gms_title_tune.round != 0)
    glk_schannel_play_ext (gms_music.channel, gms_title_tune.round,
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
  if (gms_title_tune.playing)
    glk_schannel_stop (gms_music.channel);
  gms_title_tune.playing = FALSE;
  gms_title_tune.round = 0;
  if (gms_title_tune.path[0])
    remove (gms_title_tune.path);
  gms_title_tune.path[0] = '\0';
}

#endif


/*
 * ms_playmusic()
 *
 * Play a tune, or with no tune stop the one that is playing.
 */
void ms_playmusic(type8 * midi_data, type32 length, type16 tempo)
{
#if defined (GMS_MEMORY_RESOURCES)
  glui32 sound;

  if (!glk_gestalt (gestalt_Sound, 0))
    return;

  if (!midi_data)
    {
      if (gms_music.channel)
        glk_schannel_stop (gms_music.channel);
      return;
    }

  sound = gms_music_sound (midi_data, length, tempo);
  if (sound == 0)
    return;
  if (!gms_music.channel)
    gms_music.channel = glk_schannel_create (0);
  if (gms_music.channel)
    glk_schannel_play (gms_music.channel, sound);
#else
  (void) midi_data;
  (void) length;
  (void) tempo;
#endif
}
