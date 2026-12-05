#if !defined(HPP_INPUTFIELD)
#define HPP_INPUTFIELD

#include <string>
#include "../common/display.hpp"
#include "../common/keymap.hpp"

// The letters in the field's middle: the band from the capitals' top to
// the baseline is centred, whatever the word. Centring the font's whole
// box, which also holds the room under the baseline for g, p, q, left
// "zelda" high: its selection 2 px from the frame above, 8 px below.
static inline int fieldTextTop(TTF_Font *font, int center_y, int surface_h)
{
    int cap = 0;
    if (font == NULL || TTF_GlyphMetrics(font, 'H', NULL, NULL, NULL, &cap, NULL) != 0 || cap <= 0)
        return center_y - surface_h / 2;
    return center_y - TTF_FontAscent(font) + cap / 2;
}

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
    // Start of the UTF-8 letter before / after the byte position pos
    int prevLetter(int pos);
    int nextLetter(int pos);
    void selectAll(void);
};

void InputField::render(void)
{
    SDL_Surface* text_surface;

    int pad = 10;
    /* New UI: a rounded field with a red frame, under the header */
    display->fillRoundRectSmooth({12, 74, 616, 68}, 12, display->COLOR_FRAME);
    display->fillRoundRectSmooth({14, 76, 612, 64}, 10, display->COLOR_FIELD);
    Rect inner_rect = {16, 77, 606, 62};

    int cursor_x = inner_rect.x + pad;

    if (value.length() > 0) {
        int before_x = 0;
        std::string before_cursor = value.substr(0, cursor_pos);
        
        if (cursor_pos > 0) {
            text_surface = TTF_RenderUTF8_Blended(display->fonts.display, before_cursor.c_str(), display->COLOR_FG);
            if (text_surface) {
                before_x = text_surface->w;
                cursor_x += before_x;
                SDL_FreeSurface(text_surface);
            }
        }

        if (cursor_x > inner_rect.w)
            cursor_x = inner_rect.w;

        int overflow_w = inner_rect.w - 2 * pad;

        text_surface = TTF_RenderUTF8_Blended(display->fonts.display, value.c_str(), display->COLOR_FG);
        if (!text_surface)
            goto cursor; // the text can't be drawn: the cursor still is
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
        int text_y = fieldTextTop(display->fonts.display, inner_rect.getCenterY(), text_surface->h);
        Rect dstrect = {text_x, text_y, text_crop_w < overflow_w ? text_crop_w : inner_rect.w - pad, 50};

        if (all_selected) {
            // 10 px above and under the letters drawn (a fixed 50 px left
            // 10 above "mar" and 20 under it)
            int ink_top = 0, ink_bottom = text_surface->h - 1;
            textInkRows(text_surface, &ink_top, &ink_bottom);
            Rect selrect = dstrect;
            selrect.y = text_y + ink_top - pad;
            selrect.h = ink_bottom - ink_top + 1 + 2 * pad;
            // and 8 px left and right of them, inside the field
            int ink_left = 0, ink_right = text_surface->w - 1;
            textInkCols(text_surface, &ink_left, &ink_right);
            int sel_l = dstrect.x + ink_left - srcrect.x - 8;
            int sel_r = dstrect.x + ink_right - srcrect.x + 1 + 8;
            if (sel_l < inner_rect.x)
                sel_l = inner_rect.x;
            if (sel_r > inner_rect.x + inner_rect.w)
                sel_r = inner_rect.x + inner_rect.w;
            selrect.x = sel_l;
            selrect.w = sel_r - sel_l;
            display->fillRoundRectSmooth(selrect, 10, display->COLOR_SELECTED);
        }

        display->blit(text_surface, &srcrect, &dstrect);
        SDL_FreeSurface(text_surface);
    }

cursor:
    // Cursor
    if (!all_selected)
        display->fillRect({cursor_x - 1, inner_rect.y + inner_rect.h / 2 - 25, 2, 50}, display->COLOR_FG);
}

void InputField::selectAll(void)
{
    all_selected = 1;
    cursor_pos = value.length();
}

// UTF-8 continuation bytes are 10xxxxxx: a letter starts on any other
int InputField::prevLetter(int pos)
{
    do
        pos--;
    while (pos > 0 && ((unsigned char)value[pos] & 0xC0) == 0x80);
    return pos;
}

int InputField::nextLetter(int pos)
{
    int len = value.length();
    do
        pos++;
    while (pos < len && ((unsigned char)value[pos] & 0xC0) == 0x80);
    return pos;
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
            int start = prevLetter(cursor_pos);
            value.erase(start, cursor_pos - start);
            cursor_pos = start;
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
            cursor_pos = prevLetter(cursor_pos);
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
            cursor_pos = nextLetter(cursor_pos);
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