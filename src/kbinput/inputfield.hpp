#if !defined(HPP_INPUTFIELD)
#define HPP_INPUTFIELD

#include <string>
#include "../common/display.hpp"
#include "../common/keymap.hpp"

class InputField
{
private:
    Display* display;
    int all_selected = 0;
    int cursor_pos = 0;

public:
    std::string value = "";

    InputField(Display* _display, std::string _value) : display(_display), value(_value), cursor_pos(_value.length())
    {
        if (cursor_pos > 0)
            all_selected = 1;
    };
    InputField(void) {};
    ~InputField() {};

    void render(void);
    int inputChar(char c, int repeating);
    void selectAll(void);
};

/* The first and last rows of a rendered text that have something drawn
 * (alpha above 0): the letters' own height, not the font's line. Leaves
 * top and bottom as they are when the surface is empty. */
static void textInkRows(SDL_Surface *s, int *top, int *bottom)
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

void InputField::render(void)
{
    SDL_Surface* text_surface;

    int pad = 10;
    /* New UI: a rounded field with a red frame, under the header */
    display->fillRoundRect({12, 74, 616, 68}, 12, display->COLOR_FRAME);
    display->fillRoundRect({14, 76, 612, 64}, 10, display->COLOR_FIELD);
    Rect inner_rect = {16, 77, 606, 62};

    int cursor_x = inner_rect.x + pad;

    if (value.length() > 0) {
        int before_x = 0;
        std::string before_cursor = value.substr(0, cursor_pos);
        
        if (cursor_pos > 0) {
            text_surface = TTF_RenderUTF8_Blended(display->fonts.display, before_cursor.c_str(), display->COLOR_FG);
            before_x = text_surface->w;
            cursor_x += before_x;
            SDL_FreeSurface(text_surface);
        }

        if (cursor_x > inner_rect.w)
            cursor_x = inner_rect.w;

        int overflow_w = inner_rect.w - 2 * pad;

        text_surface = TTF_RenderUTF8_Blended(display->fonts.display, value.c_str(), display->COLOR_FG);
        int text_x = before_x - overflow_w;

        if (text_x < 0)
            text_x = 0;
        
        int text_crop_w = text_surface->w;
        if (text_crop_w > inner_rect.w - pad) {
            text_crop_w = inner_rect.w;
            if (text_x == 0)
                text_crop_w -= pad;
        }

        Rect srcrect = {text_x > 0 ? text_x - pad : 0, 0, text_crop_w + pad, 50};

        text_x = text_x == 0 ? pad : 0;
        text_x += inner_rect.x;
        int text_y = inner_rect.getCenterY() - text_surface->h / 2;
        Rect dstrect = {text_x, text_y, text_crop_w < overflow_w ? text_crop_w : inner_rect.w - pad, 50};

        if (all_selected) {
            // 10 px above and under the letters drawn (a fixed 50 px left
            // 10 above "mar" and 20 under it)
            int ink_top = 0, ink_bottom = text_surface->h - 1;
            textInkRows(text_surface, &ink_top, &ink_bottom);
            Rect selrect = dstrect;
            selrect.y = text_y + ink_top - pad;
            selrect.h = ink_bottom - ink_top + 1 + 2 * pad;
            display->fillRect(&selrect, display->COLOR_SELECTED);
        }

        display->blit(text_surface, &srcrect, &dstrect);
        SDL_FreeSurface(text_surface);
    }

    // Cursor
    if (!all_selected)
        display->fillRect({cursor_x - 1, inner_rect.y + inner_rect.h / 2 - 25, 2, 50}, display->COLOR_FG);
}

void InputField::selectAll(void)
{
    all_selected = 1;
    cursor_pos = value.length();
}

int InputField::inputChar(char c, int repeating)
{
    int changed = 0;

    switch (c)
    {
    // Backspace
    case '\b':
        if (all_selected) {
            all_selected = 0;
            cursor_pos = 0;
            value = "";
            changed = 1;
        }
        else if (cursor_pos > 0) {
            value.erase(--cursor_pos, 1);
            changed = 1;
        }
        break;
    // Cursor left
    case CHAR_LEFT:
        if (all_selected) {
            all_selected = 0;
            cursor_pos = 0;
            changed = 1;
        }
        else if (cursor_pos > 0) {
            cursor_pos--;
            changed = 1;
        }
        break;
    // Cursor right
    case CHAR_RIGHT:
        if (all_selected) {
            all_selected = 0;
            changed = 1;
        }
        else if (cursor_pos < value.length()) {
            cursor_pos++;
            changed = 1;
        }
        break;
    default:
        if (all_selected) {
            all_selected = 0;
            cursor_pos = 0;
            value = "";
        }

        value.insert(cursor_pos++, 1, c);

        changed = 1;
        break;
    }

    return changed;
}

#endif // HPP_INPUTFIELD