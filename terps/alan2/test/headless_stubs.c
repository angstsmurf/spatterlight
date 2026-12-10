/* Stubs for the Spatterlight front-end symbols the alan2 sources reference
   when built with -DSPATTERLIGHT, in the style of
   terps/scott/test/headless_stubs.c. In the real app these live in glkimp;
   the headless CheapGlk build has no glkimp, so define them here.

   gli_enable_graphics stays on so a scripted run still exercises the
   PCX/ILBM-to-BMP conversion in glkmedia.c; the drawing itself is inert
   because CheapGlk refuses graphics windows and reports images as
   unavailable. Registration only hands out a number, and CheapGlk hands
   out no sound channels. */

#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "glk.h"

int gli_enable_graphics = 1;
int gli_enable_sound = 1;

/* Hands out numbers as glkimp would, without the app to load into. */
glui32 gli_add_resource_from_path(glui32 usage, const char *path,
                                  glui32 offset, glui32 length)
{
    static glui32 next = 0x40000000u;
    (void)usage; (void)path; (void)offset; (void)length;
    return next++;
}

/* glkimp's session temp folder, which the real one removes at glk_exit().
   The conversion runs here too, so the BMPs need the same: a folder of
   their own, emptied and removed when the process exits. */
char tempdir[1024] = "";

static void remove_tempdir(void)
{
    DIR *dir = opendir(tempdir);
    struct dirent *entry;
    char path[2048];

    if (dir) {
        while ((entry = readdir(dir)) != NULL) {
            if (entry->d_name[0] == '.')
                continue;
            snprintf(path, sizeof path, "%s/%s", tempdir, entry->d_name);
            unlink(path);
        }
        closedir(dir);
    }
    rmdir(tempdir);
}

void gettempdir(void)
{
    const char *folder;

    if (tempdir[0])
        return;
    folder = getenv("TMPDIR");
    if (folder == NULL || *folder == '\0')
        folder = "/tmp";
    snprintf(tempdir, sizeof tempdir, "%s%salan2-headless.XXXXXX", folder,
             folder[strlen(folder) - 1] == '/' ? "" : "/");
    if (mkdtemp(tempdir) == NULL)
        tempdir[0] = '\0';
    else
        atexit(remove_tempdir);
}

/* Gargoyle extensions called from glkstart.c, absent from CheapGlk */
void garglk_set_program_name(const char *name)
{
    (void)name;
}

void garglk_set_program_info(const char *info)
{
    (void)info;
}
