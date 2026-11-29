#ifndef ACCENT_RGB_H__
#define ACCENT_RGB_H__

/* RedOnion's accent colour (Tweaks > Look and feel > Accent colour): its
 * script/accent_color.sh writes the colour in use to
 * config/display/accentRGB as "accent light dark" (RRGGBB). The first one
 * is the one the other apps draw their selection, badge and buttons with.
 * Red (#9E2C45, the Silky RedOnion theme's own) when the file is missing
 * or unreadable; the script writes red too when another theme is active.
 * Plain C, so RedOnion's host tests can run it. */

#include <stdio.h>

#define ACCENT_RGB_FILE "/mnt/SDCARD/.tmp_update/config/display/accentRGB"
#define ACCENT_RGB_RED 0x9E2C45

/* The first colour of an accentRGB file as 0xRRGGBB, or red. */
static inline unsigned int accent_rgb_load(const char *path)
{
    unsigned int c = ACCENT_RGB_RED, a;
    char hex[8];
    int n = 0;
    FILE *f = path ? fopen(path, "r") : NULL;
    if (!f)
        return c;
    /* exactly six hex digits, then a space or the end of the line */
    if (fscanf(f, " %7[0-9A-Fa-f]%n", hex, &n) == 1 && n > 0) {
        int len = 0;
        while (hex[len])
            len++;
        int next = fgetc(f);
        if (len == 6 && (next == EOF || next == ' ' || next == '\n' || next == '\r' || next == '\t') &&
            sscanf(hex, "%x", &a) == 1)
            c = a;
    }
    fclose(f);
    return c;
}

#endif
