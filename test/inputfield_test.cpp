// InputField editing with multi-byte UTF-8 text (host, no display).
#include <stdio.h>
#include <string>
#include "../src/kbinput/inputfield.hpp"

static int failures = 0;

// text: the initial value (selected, as kbinput shows it); keys: what is
// pressed (R right, L left, B backspace, anything else typed)
static void check(const char *name, const char *text, const char *keys, const char *expected)
{
    InputField field(NULL, text);
    for (const char *k = keys; *k; k++) {
        char c = *k == 'R' ? CHAR_RIGHT : *k == 'L' ? CHAR_LEFT : *k == 'B' ? '\b' : *k;
        field.inputChar(c, 0);
    }
    if (field.value != expected) {
        printf("[FAIL] %s: \"%s\", expected \"%s\"\n", name, field.value.c_str(), expected);
        failures++;
    }
    else
        printf("[PASS] %s\n", name);
}

int main(void)
{
    // the first R only drops the selection: the cursor is at the end
    check("backspace removes a whole 2-byte letter", "Pé", "RB", "P");
    check("backspace removes a whole 3-byte letter", "a€", "RB", "a");
    check("backspace over ASCII as before", "abc", "RBB", "a");
    check("left goes over a whole letter", "aé", "RLx", "axé");
    check("left twice over two letters", "éa", "RLLx", "xéa");
    check("right goes over a whole letter", "éa", "RLLLRx", "éxa");
    check("typing at the end of a name with é", "Pokémon", "RBBBs", "Pokés");
    check("backspace down to the start", "ée", "RBBB", "");
    return failures ? 1 : 0;
}
