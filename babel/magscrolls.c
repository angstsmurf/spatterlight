/* magscrolls.c  Treaty of Babel module for Magnetic Scrolls files
 * 2006 By L. Ross Raszewski
 *
 * This file depends on treaty_builder.h
 *
 * This file is public domain, but note that any changes to this file
 * may render it noncompliant with the Treaty of Babel
 */

#define FORMAT magscrolls
#define HOME_PAGE "http://www.if-legends.org/~msmemorial/memorial.htm"
#define FORMAT_EXT ".mag,.adf,.st,.msa,.ipf,.stx,.dsk,.img,.image,.woz,.d64"
#define NO_COVER
#define NO_METADATA

#include "treaty_builder.h"
#include <ctype.h>
#include <stdio.h>
#include "md5.h"
#include "loaders.h"

struct maginfo
{
    int gv;
    char header[21];
    char *title;
    int bafn;
    int year;
    char *ifid;
    char *author;
    char *meta;
};


static struct maginfo manifest[] = {
    { 0, "\000\000\000\000\000\000\000\000\000\000\000\000\000\000\000\000\000\000\000\000",
        "The Pawn",
        0,
        1985,
        "MAGNETIC-1",
        "Rob Steggles",
    },
    { 1, "\000\004\000\001\007\370\000\000\340\000\000\000\041\064\000\000\040\160\000\000",
        "Guild of Thieves",
        0,
        1987,
        "MAGNETIC-2",
        "Rob Steggles",
    },
    { 2, "\000\000\000\000\000\000\000\000\000\000\000\000\000\000\000\000\000\000\000\000",
        "Jinxter",
        0,
        1987,
        "MAGNETIC-3",
        "Georgina Sinclair and Michael Bywater",
    },
    { 4, "\000\004\000\001\045\140\000\001\000\000\000\000\161\017\000\000\035\210\000\001",
        "Corruption",
        0,
        1988,
        "MAGNETIC-4",
        "Rob Steggles and Hugh Steers",
    },
    { 4, "\000\004\000\001\044\304\000\001\000\000\000\000\134\137\000\000\040\230\000\001",
        "Fish!",
        0,
        1988,
        "MAGNETIC-5",
        "John Molloy, Pete Kemp, Phil South, Rob Steggles",
    },
    { 4, "\000\003\000\000\377\000\000\000\340\000\000\000\221\000\000\000\036\000\000\001",
        "Corruption",
        0,
        1988,
        "MAGNETIC-4",
        "Rob Steggles and Hugh Steers",
    },
    { 4, "\000\003\000\001\000\000\000\000\340\000\000\000\175\000\000\000\037\000\000\001",
        "Fish!",
        0,
        1988,
        "MAGNETIC-5",
        "John Molloy, Pete Kemp, Phil South, Rob Steggles",
    },
    { 4, "\000\003\000\000\335\000\000\000\140\000\000\000\064\000\000\000\023\000\000\000",
        "Myth",
        0,
        1989,
        "MAGNETIC-6",
        "Paul Findley",
    },
    { 4, "\000\004\000\001\122\074\000\001\000\000\000\000\114\146\000\000\057\240\000\001",
        "Wonderland",
        0,
        1990,
        "MAGNETIC-7",
        "David Bishop",
    },
    { 0, "0", NULL, 0, 0, NULL, NULL }
};

/* A disk image that holds a whole game by itself, as the original releases
 * for most machines do, is recognised by reading the game off it, which
 * takes a few milliseconds. Babel claims a file again for every selector
 * it is asked, so the last answer is kept, for the file whose MD5 it was,
 * in each thread, as Spatterlight identifies files on more than one. */
#if defined(__STDC_VERSION__) && __STDC_VERSION__ >= 201112L
#define MAG_THREAD_LOCAL _Thread_local
#else
#define MAG_THREAD_LOCAL __thread
#endif

static MAG_THREAD_LOCAL struct {
    int valid;
    int32 extent;
    md5_byte_t digest[16];
    const char *ifid;
} image_last;

static const char *image_ifid(const void *story_file, int32 extent)
{
    md5_state_t state;
    md5_byte_t digest[16];
    const char *ifid, *title;

    md5_init(&state);
    md5_append(&state, story_file, extent);
    md5_finish(&state, digest);
    if (image_last.valid && image_last.extent == extent &&
        !memcmp(image_last.digest, digest, 16))
        return image_last.ifid;
    image_last.ifid = ms_identify_image(story_file, (size_t)extent, &ifid,
        &title) ? ifid : NULL;
    image_last.extent = extent;
    memcpy(image_last.digest, digest, 16);
    image_last.valid = 1;
    return image_last.ifid;
}

static int32 get_story_file_IFID(void *story_file, int32 extent, char *output, int32 output_extent)
{
    int i;
    unsigned char *sf=(unsigned char *)story_file;
    if (extent < 42) return INVALID_STORY_FILE_RV;

    if (memcmp(story_file,"MaSc",4))
    {
        const char *ifid = image_ifid(story_file, extent);
        if (!ifid) return INVALID_STORY_FILE_RV;
        ASSERT_OUTPUT_SIZE(((int32) strlen(ifid)+1));
        memcpy(output, ifid, strlen(ifid) + 1);
        return 1;
    }
    
    for(i=0;manifest[i].title;i++)
        if ((sf[13]<3 && manifest[i].gv==sf[13]) || memcmp(manifest[i].header,sf+12,20)==0)
        {
            ASSERT_OUTPUT_SIZE(((int32) strlen(manifest[i].ifid)+1));
            memcpy(output, manifest[i].ifid, strlen(manifest[i].ifid) + 1);
            return 1;
        }
    ASSERT_OUTPUT_SIZE(10);
    strncpy(output, "MAGNETIC-", sizeof("MAGNETIC-"));
    return INCOMPLETE_REPLY_RV;
}

static int32 claim_story_file(void *story_file, int32 extent)
{
    if (extent<42) return INVALID_STORY_FILE_RV;
    if (!memcmp(story_file,"MaSc",4) || image_ifid(story_file, extent))
        return VALID_STORY_FILE_RV;
    return INVALID_STORY_FILE_RV;
}

