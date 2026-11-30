#if !defined(HPP_DISPLAY)
#define HPP_DISPLAY

#include <chrono>
#include <functional>
#include <iostream>
#include <string>
#include <thread>
#include <math.h>

#include "SDL/SDL.h"
#include "SDL/SDL_image.h"
#include "SDL/SDL_ttf.h"

#include "accent_rgb.h"
#include "round_aa.h"

/* The first and last rows of a rendered text that have something drawn
 * (alpha above 0): the letters' own height, not the font's line. Leaves
 * top and bottom as they are when the surface is empty. */
static inline void textInkRows(SDL_Surface *s, int *top, int *bottom)
{
    if (s == NULL || s->format->BytesPerPixel != 4 || s->format->Amask == 0)
        return;
    if (SDL_MUSTLOCK(s) && SDL_LockSurface(s) != 0)
        return;
    int first = -1, last = -1;
    for (int y = 0; y < s->h; y++) {
        Uint32 *row = (Uint32 *)((Uint8 *)s->pixels + y * s->pitch);
        for (int x = 0; x < s->w; x++)
            if (row[x] & s->format->Amask) {
                if (first < 0)
                    first = y;
                last = y;
                break;
            }
    }
    if (SDL_MUSTLOCK(s))
        SDL_UnlockSurface(s);
    if (first >= 0) {
        *top = first;
        *bottom = last;
    }
}

/* The same for the columns: the first and last with something drawn. */
static inline void textInkCols(SDL_Surface *s, int *left, int *right)
{
    if (s == NULL || s->format->BytesPerPixel != 4 || s->format->Amask == 0)
        return;
    if (SDL_MUSTLOCK(s) && SDL_LockSurface(s) != 0)
        return;
    int first = -1, last = -1;
    for (int y = 0; y < s->h; y++) {
        Uint32 *row = (Uint32 *)((Uint8 *)s->pixels + y * s->pitch);
        for (int x = 0; x < s->w; x++)
            if (row[x] & s->format->Amask) {
                if (first < 0 || x < first)
                    first = x;
                if (x > last)
                    last = x;
            }
    }
    if (SDL_MUSTLOCK(s))
        SDL_UnlockSurface(s);
    if (first >= 0) {
        *left = first;
        *right = last;
    }
}

#define FRAMES_PER_SECOND 60
#define KEY_REPEAT_DELAY 300
#define KEY_REPEAT_SPEED 30

#define MAIN_FONT "res/Exo-Bold.otf"
#define LABEL_FONT "/mnt/SDCARD/miyoo/app/Helvetica-Neue-2.ttf"

#define CENTER_NONE 0
#define CENTER_BOTH 1
#define CENTER_H 2
#define CENTER_V 3

#define SCREEN_CENTER \
    {                 \
        320, 240      \
    }

struct Rect {
    int x = 0;
    int y = 0;
    int w = 0;
    int h = 0;
    SDL_Rect to_sdl(void);
    Rect addPadding(int padding);
    int getCenterX(void);
    int getCenterY(void);
};

SDL_Rect Rect::to_sdl(void)
{
    return {(int16_t)(x), (int16_t)(y), (uint16_t)(w), (uint16_t)(h)};
}

Rect Rect::addPadding(int padding)
{
    return {x + padding, y + padding, w - 2 * padding, h - 2 * padding};
}

int Rect::getCenterX(void)
{
    return x + w / 2;
}

int Rect::getCenterY(void)
{
    return y + h / 2;
}

struct DisplayFonts {
    TTF_Font *display;
    TTF_Font *regular;
    TTF_Font *label;
    TTF_Font *title; // New UI: the header's title (Exo 2 bold italic)
    TTF_Font *hint;  // and the footer's words
};

/* New UI (RedOnion): the shared look, as in the other apps */
#define TITLE_FONT "/customer/app/Exo-2-Bold-Italic.ttf"
#define UI_ICONS "/mnt/SDCARD/.tmp_update/res/icons/ui/"

class Display {
  private:
    Uint32 last_ticks = SDL_GetTicks(),
           acc_ticks = 0;
    SDLKey quit_key = SDLK_FIRST;
    bool request_quit = false;
    int repeat_timer = 0;
    int repeat_ticks = 0;

  public:
    SDL_Color COLOR_BG = {28, 28, 30};
    SDL_Color COLOR_FG = {244, 244, 245};
    SDL_Color COLOR_LABEL = {244, 244, 245};
    SDL_Color COLOR_FRAME = {158, 44, 69};
    SDL_Color COLOR_FACE = {46, 46, 49};
    SDL_Color COLOR_SELECTED = {158, 44, 69};
    SDL_Color COLOR_BAR = {30, 30, 30};
    SDL_Color COLOR_FIELD = {38, 38, 41};
    SDL_Color COLOR_GREY = {163, 163, 168};

    float time_step = 1000.f / FRAMES_PER_SECOND;
    SDL_Surface *video = NULL;
    SDL_Surface *screen = NULL;
    DisplayFonts fonts;
    Uint8 keystate[320] = {};
    SDLKey key_repeat = SDLK_FIRST;

    Display()
    {
        SDL_Init(SDL_INIT_VIDEO);
        SDL_ShowCursor(SDL_DISABLE);
        SDL_EnableKeyRepeat(300, 50);
        TTF_Init();

        // The accent chosen in RedOnion's Tweaks (red without it)
        unsigned int accent = accent_rgb_load(ACCENT_RGB_FILE);
        COLOR_FRAME = COLOR_SELECTED = {(Uint8)(accent >> 16), (Uint8)(accent >> 8), (Uint8)accent};

        video = SDL_SetVideoMode(640, 480, 32, SDL_HWSURFACE);
        screen = SDL_CreateRGBSurface(SDL_HWSURFACE, 640, 480, 32, 0, 0, 0, 0);

        fonts = {
            .display = TTF_OpenFont(MAIN_FONT, 40),
            .regular = TTF_OpenFont(MAIN_FONT, 24),
            .label = TTF_OpenFont(LABEL_FONT, 30),
            .title = TTF_OpenFont(TITLE_FONT, 25),
            .hint = TTF_OpenFont(TITLE_FONT, 20)};
        if (!fonts.title)
            fonts.title = TTF_OpenFont(MAIN_FONT, 25);
        if (!fonts.hint)
            fonts.hint = TTF_OpenFont(MAIN_FONT, 20);

        // std::cerr << "DISPLAY UP" << std::endl;
    }

    ~Display()
    {
        TTF_CloseFont(fonts.display);
        TTF_CloseFont(fonts.regular);
        TTF_CloseFont(fonts.label);
        TTF_CloseFont(fonts.title);
        TTF_CloseFont(fonts.hint);
        SDL_FreeSurface(screen);
        SDL_Quit();
        // std::cerr << "DISPLAY DOWN" << std::endl;
    }

    bool onInputEvent(std::function<bool(SDLKey, Uint8, int)> input_handler);
    bool requestFrame(std::function<bool(void)> update_handler);
    void fillRect(Rect rect, SDL_Color color);
    void fillRect(Rect *rect, SDL_Color color);
    void fillRoundRectSmooth(Rect rect, int r, SDL_Color color);
    void fillRoundRect(Rect rect, int radius, SDL_Color color);
    void header(std::string title, std::string icon);
    int hint(int x, int cy, std::string button, std::string label);
    void blit(SDL_Surface *src, Rect *srcrect, Rect *dstrect);
    void blit(SDL_Surface *src, Rect *dstrect);
    void blit(SDL_Surface *src, Rect dstrect);
    void blit(SDL_Surface *src, Rect *srcrect, Rect dstrect);
    void blit(SDL_Surface *src, Rect srcrect, Rect *dstrect);
    void blit(SDL_Surface *src, Rect srcrect, Rect dstrect);
    Rect text(std::string value, Rect *dstrect, TTF_Font *font = NULL, SDL_Color *color = NULL, int center = CENTER_NONE);
    Rect text(std::string value, Rect dstrect, TTF_Font *font = NULL, SDL_Color *color = NULL, int center = CENTER_NONE);
    Rect text(std::string value, Rect dstrect, TTF_Font *font, SDL_Color color, int center = CENTER_NONE);
    Rect centerText(std::string value, Rect *dstrect, TTF_Font *font = NULL, SDL_Color *color = NULL);
    Rect centerText(std::string value, Rect dstrect, TTF_Font *font = NULL, SDL_Color *color = NULL);
    Rect centerText(std::string value, Rect dstrect, TTF_Font *font, SDL_Color color);
    void flipText(std::string value);
    int textWidth(std::string value, TTF_Font *font = NULL);
    int textHeight(std::string value, TTF_Font *font = NULL);
    void clear(void);
    void flip(void);
};

bool Display::onInputEvent(std::function<bool(SDLKey, Uint8, int)> input_handler)
{
    bool quit = false;
    SDL_Event event;

    // Poll for events
    while (SDL_PollEvent(&event)) {
        SDLKey key = event.key.keysym.sym;

        switch (event.type) {
        // Keyboard event
        case SDL_KEYDOWN:
            if (keystate[key])
                break;
            keystate[key] = 1;
            key_repeat = key;
            repeat_timer = SDL_GetTicks();
            if (request_quit)
                break;
            request_quit = input_handler(key, event.type, 0);
            if (request_quit && quit_key == SDLK_FIRST)
                quit_key = key;
            break;
        case SDL_KEYUP:
            if (!keystate[key])
                break;
            keystate[key] = 0;
            if (request_quit)
                break;
            request_quit = input_handler(key, event.type, 0);
            break;
        case SDL_QUIT:
            quit = true;
            break;
        default:
            break;
        }
    }

    int ticks = SDL_GetTicks();
    int delta = ticks - repeat_timer;

    if (keystate[key_repeat] && delta > KEY_REPEAT_DELAY && ticks - repeat_ticks > KEY_REPEAT_SPEED) {
        repeat_ticks = ticks;
        if (!request_quit)
            input_handler(key_repeat, SDL_KEYDOWN, 1);
    }

    if (request_quit && !keystate[quit_key])
        quit = true;

    if (quit) {
        quit_key = SDLK_FIRST;
        request_quit = false;
    }

    return quit;
}

bool Display::requestFrame(std::function<bool(void)> update_handler)
{
    bool quit = false;

    Uint32 ticks = SDL_GetTicks();
    acc_ticks += ticks - last_ticks;
    last_ticks = ticks;

    while (!quit && acc_ticks >= time_step) {
        quit = update_handler();
        acc_ticks -= time_step;
        std::this_thread::sleep_for(std::chrono::milliseconds(15));
    }

    return quit;
}

void Display::fillRect(Rect rect, SDL_Color color)
{
    fillRect(&rect, color);
}

void Display::fillRect(Rect *_rect, SDL_Color color)
{
    SDL_Rect rect = _rect->to_sdl();
    Uint32 color_int = SDL_MapRGB(screen->format, color.r, color.g, color.b);
    SDL_FillRect(screen, &rect, color_int);
}

void Display::blit(SDL_Surface *src, Rect *_srcrect, Rect *_dstrect)
{
    SDL_Rect srcrect = _srcrect->to_sdl();
    SDL_Rect dstrect = _dstrect->to_sdl();
    SDL_BlitSurface(src, &srcrect, screen, &dstrect);
}
void Display::blit(SDL_Surface *src, Rect *_dstrect)
{
    SDL_Rect dstrect = _dstrect->to_sdl();
    SDL_BlitSurface(src, NULL, screen, &dstrect);
}
void Display::blit(SDL_Surface *src, Rect dstrect) { blit(src, &dstrect); }
void Display::blit(SDL_Surface *src, Rect *srcrect, Rect dstrect) { blit(src, srcrect, &dstrect); }
void Display::blit(SDL_Surface *src, Rect srcrect, Rect *dstrect) { blit(src, &srcrect, dstrect); }
void Display::blit(SDL_Surface *src, Rect srcrect, Rect dstrect) { blit(src, &srcrect, &dstrect); }

Rect Display::text(std::string value, Rect *dstrect, TTF_Font *font, SDL_Color *color, int center)
{
    SDL_Surface *text = TTF_RenderUTF8_Blended(
        !font ? fonts.regular : font,
        value.c_str(),
        !color ? COLOR_FG : *color);
    if (!text)
        return {dstrect->x, dstrect->y, 0, 0};
    Rect srcrect = {dstrect->x, dstrect->y, text->w, text->h};

    int x = center == CENTER_BOTH || center == CENTER_H ? dstrect->x - text->w / 2 : dstrect->x;
    int y = center == CENTER_BOTH || center == CENTER_V ? dstrect->y - text->h / 2 : dstrect->y;

    blit(text, {x, y});
    SDL_FreeSurface(text);

    return srcrect;
}
Rect Display::text(std::string value, Rect dstrect, TTF_Font *font, SDL_Color *color, int center) { return text(value, &dstrect, font, color, center); }
Rect Display::text(std::string value, Rect dstrect, TTF_Font *font, SDL_Color color, int center) { return text(value, &dstrect, font, &color, center); }
Rect Display::centerText(std::string value, Rect *dstrect, TTF_Font *font, SDL_Color *color) { return text(value, dstrect, font, color, CENTER_BOTH); }
Rect Display::centerText(std::string value, Rect dstrect, TTF_Font *font, SDL_Color *color) { return text(value, &dstrect, font, color, CENTER_BOTH); }
Rect Display::centerText(std::string value, Rect dstrect, TTF_Font *font, SDL_Color color) { return text(value, &dstrect, font, &color, CENTER_BOTH); }

void Display::flipText(std::string value)
{
    clear();
    centerText(value, SCREEN_CENTER, fonts.display);
    flip();
}

int Display::textWidth(std::string value, TTF_Font *font)
{
    SDL_Surface *text = TTF_RenderUTF8_Blended(!font ? fonts.regular : font, value.c_str(), COLOR_FG);
    if (!text)
        return 0;
    int text_width = text->w;
    SDL_FreeSurface(text);
    return text_width;
}

int Display::textHeight(std::string value, TTF_Font *font)
{
    SDL_Surface *text = TTF_RenderUTF8_Blended(!font ? fonts.regular : font, value.c_str(), COLOR_FG);
    if (!text)
        return 0;
    int text_height = text->h;
    SDL_FreeSurface(text);
    return text_height;
}

void Display::clear(void)
{
    fillRect({0, 0, 640, 480}, COLOR_BG);
}

/* A box with round corners (no smoothing: 1 px steps at these sizes) */
void Display::fillRoundRect(Rect rect, int r, SDL_Color color)
{
    if (r * 2 > rect.h)
        r = rect.h / 2;
    if (r * 2 > rect.w)
        r = rect.w / 2;
    for (int y = 0; y < rect.h; y++) {
        int inset = 0;
        int dy = y < r ? r - y - 1 : (y >= rect.h - r ? y - (rect.h - r) : -1);
        if (dy >= 0) {
            float dx = (float)r - sqrtf((float)(r * r) - (dy + 0.5f) * (dy + 0.5f));
            inset = (int)(dx + 0.5f);
        }
        fillRect({rect.x + inset, rect.y + y, rect.w - 2 * inset, 1}, color);
    }
}

/* A box with round corners, their edge pixels blended with what is under
 * them (as the selection in RedOnion's menus) */
void Display::fillRoundRectSmooth(Rect rect, int r, SDL_Color color)
{
    if (r * 2 > rect.h)
        r = rect.h / 2;
    if (r * 2 > rect.w)
        r = rect.w / 2;
    if (r <= 0 || screen->format->BytesPerPixel != 4) {
        fillRoundRect(rect, r, color);
        return;
    }
    // the middle band and the sides between the corners: whole
    fillRect({rect.x, rect.y + r, rect.w, rect.h - 2 * r}, color);
    fillRect({rect.x + r, rect.y, rect.w - 2 * r, r}, color);
    fillRect({rect.x + r, rect.y + rect.h - r, rect.w - 2 * r, r}, color);
    if (SDL_MUSTLOCK(screen) && SDL_LockSurface(screen) != 0)
        return;
    for (int y = 0; y < rect.h; y++) {
        if (y >= r && y < rect.h - r)
            continue;
        int sy = rect.y + y;
        if (sy < 0 || sy >= screen->h)
            continue;
        Uint32 *row = (Uint32 *)((Uint8 *)screen->pixels + sy * screen->pitch);
        for (int x = 0; x < rect.w; x++) {
            if (x >= r && x < rect.w - r)
                continue;
            int sx = rect.x + x;
            if (sx < 0 || sx >= screen->w)
                continue;
            int c = roundAA_coverage(rect.w, rect.h, r, x, y);
            if (c == 0)
                continue;
            Uint8 br, bg, bb;
            SDL_GetRGB(row[sx], screen->format, &br, &bg, &bb);
            row[sx] = SDL_MapRGB(screen->format,
                                 (Uint8)((color.r * c + br * (ROUND_AA_SAMPLES - c)) / ROUND_AA_SAMPLES),
                                 (Uint8)((color.g * c + bg * (ROUND_AA_SAMPLES - c)) / ROUND_AA_SAMPLES),
                                 (Uint8)((color.b * c + bb * (ROUND_AA_SAMPLES - c)) / ROUND_AA_SAMPLES));
        }
    }
    if (SDL_MUSTLOCK(screen))
        SDL_UnlockSurface(screen);
}

/* The header: the app's icon in a red badge, the title, on the dark bar */
void Display::header(std::string title, std::string icon)
{
    fillRect({0, 0, 640, 60}, COLOR_BAR);
    fillRoundRectSmooth({16, 14, 32, 32}, 8, COLOR_SELECTED);
    SDL_Surface *ic = IMG_Load((UI_ICONS + icon + ".png").c_str());
    if (ic) {
        blit(ic, {32 - ic->w / 2, 30 - ic->h / 2, ic->w, ic->h});
        SDL_FreeSurface(ic);
    }
    if (title.length() > 0)
        text(title, {60, 30}, fonts.title, COLOR_FG, CENTER_V);
}

/* One footer hint: a round red button with its letter (a pill for longer
 * names), then the word. Returns the width with the gap after it. */
int Display::hint(int x, int cy, std::string button, std::string label)
{
    int w = 28;
    if (button.length() > 1) {
        w = textWidth(button, fonts.hint) + 18;
        fillRoundRectSmooth({x, cy - 12, w, 24}, 12, COLOR_SELECTED);
    }
    else
        fillRoundRectSmooth({x, cy - 14, 28, 28}, 14, COLOR_SELECTED);
    // the letter itself in the middle (the font's line has room under it)
    SDL_Surface *b = TTF_RenderUTF8_Blended(fonts.hint, button.c_str(), COLOR_FG);
    if (b) {
        int t = 0, bt = b->h - 1, l = 0, r = b->w - 1;
        textInkRows(b, &t, &bt);
        textInkCols(b, &l, &r);
        blit(b, {x + w / 2 - (l + r + 1) / 2, cy - (t + bt + 1) / 2});
        SDL_FreeSurface(b);
    }
    Rect r = text(label, {x + w + 8, cy}, fonts.hint, COLOR_FG, CENTER_V);
    return w + 8 + r.w + 22;
}

void Display::flip(void)
{
    SDL_BlitSurface(screen, NULL, video, NULL);
    SDL_Flip(video);
}

#endif // HPP_DISPLAY
