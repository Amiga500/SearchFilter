// Host harness for kbinput's main(): built together with
// src/kbinput/main.cpp under AddressSanitizer. SDL_PollEvent is replaced
// so the keyboard sees MENU pressed and let go (cancel); TTF_OpenFont
// opens a host font instead of the device's paths.
#include <dlfcn.h>
#include <stdlib.h>
#include "SDL/SDL.h"
#include "SDL/SDL_ttf.h"
#include "../src/common/keymap.hpp"

extern "C" int SDL_PollEvent(SDL_Event *event)
{
    static int step = 0;
    if (step >= 2)
        return 0;
    SDL_memset(event, 0, sizeof(*event));
    event->type = step == 0 ? SDL_KEYDOWN : SDL_KEYUP;
    event->key.keysym.sym = BUTTON_MENU;
    step++;
    return 1;
}

extern "C" TTF_Font *TTF_OpenFont(const char *file, int ptsize)
{
    typedef TTF_Font *(*open_fn)(const char *, int);
    static open_fn real = (open_fn)dlsym(RTLD_NEXT, "TTF_OpenFont");
    const char *font = getenv("KB_TEST_FONT");
    return real(font ? font : file, ptsize);
}
