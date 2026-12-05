// The search field's selected text centred in the field (host, SDL_ttf):
// the highlight (the letters' rows, 10 px above and under) as far from the
// field's top as from its bottom. "zelda" was 2 px from the top, 8 from
// the bottom (Mini Plus, 5/12).
#include <stdio.h>
#include <stdlib.h>
#include "../src/kbinput/inputfield.hpp"

static int failures = 0;

static void check(TTF_Font *font, const char *word)
{
    const int field_top = 76, field_bottom = 139; // the field's fill
    const int center_y = 77 + 62 / 2;              // inner_rect's centre
    SDL_Surface *s = TTF_RenderUTF8_Blended(font, word, {255, 255, 255});
    if (s == NULL) {
        printf("[FAIL] %s: not rendered\n", word);
        failures++;
        return;
    }
    int top = 0, bottom = s->h - 1;
    textInkRows(s, &top, &bottom);
    int y = fieldTextTop(font, center_y, s->h);
    int above = y + top - 10 - field_top;
    int below = field_bottom - (y + bottom + 10);
    if (abs(above - below) > 2) {
        printf("[FAIL] %s: %d px above the highlight, %d under it\n", word, above, below);
        failures++;
    }
    else
        printf("[PASS] %s: %d above, %d under\n", word, above, below);
    SDL_FreeSurface(s);
}

int main(void)
{
    const char *path = getenv("KB_TEST_FONT");
    if (TTF_Init() != 0 || path == NULL) {
        printf("[FAIL] no font\n");
        return 1;
    }
    TTF_Font *font = TTF_OpenFont(path, 40); // fonts.display
    if (font == NULL) {
        printf("[FAIL] font %s\n", path);
        return 1;
    }
    check(font, "zelda");
    check(font, "Mario");
    check(font, "SONIC");
    TTF_CloseFont(font);
    TTF_Quit();
    return failures ? 1 : 0;
}
