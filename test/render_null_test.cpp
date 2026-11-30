// Text rendering that fails (TTF_RenderUTF8_Blended returns NULL: an
// empty string, no memory, a missing font) must not crash the screens.
#include <stdio.h>
#include <string>
// the standard headers first, so only Legend sees the define
#include <chrono>
#include <functional>
#include <iostream>
#include <sstream>
#include <thread>
#include <vector>
#include "../src/common/display.hpp"
#define private public // Legend::legendText
#include "../src/common/legend.hpp"
#undef private
#include "../src/kbinput/inputfield.hpp"

extern "C" SDL_Surface *TTF_RenderUTF8_Blended(TTF_Font *, const char *, SDL_Color)
{
    return NULL;
}

int main(void)
{
    Display *display = new Display();

    printf("textWidth %d\n", display->textWidth("abc"));
    printf("textHeight %d\n", display->textHeight("abc"));
    display->text("abc", {10, 10});
    printf("Display::text\n");

    Legend legend(display, NULL);
    legend.legendText(16, "OK");
    printf("Legend::legendText\n");

    InputField selected(display, "abc"); // the whole text selected
    selected.render();
    InputField field(display, "abc");
    field.inputChar(CHAR_RIGHT, 0); // the cursor after the text
    field.render();
    printf("InputField::render\n");

    delete display;
    printf("[PASS] test-render\n");
    return 0;
}
