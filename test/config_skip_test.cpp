// Search leaves out consoles hidden in Tweaks > Manage consoles ("hide" 1
// or true) and lists made from the others ("externalcache": All games),
// whose games came twice (host).
#include <stdio.h>
#include <unistd.h>
#include "../src/common/ConfigEmu.hpp"

static int failures = 0;

static void check(const char *json, bool skipped)
{
    char path[] = "/tmp/config_skip_XXXXXX";
    int fd = mkstemp(path);
    if (fd < 0 || write(fd, json, strlen(json)) < 0) {
        printf("[FAIL] could not write %s\n", path);
        failures++;
        return;
    }
    close(fd);
    ConfigEmu config = ConfigEmu::load(path);
    unlink(path);
    if (searchSkips(config) != skipped) {
        printf("[FAIL] %s: %s\n", json, skipped ? "searched" : "left out");
        failures++;
    }
    else
        printf("[PASS] %s\n", json);
}

int main(void)
{
    check("{\"label\":\"GBA\",\"rompath\":\"../../Roms/GBA\"}", false);
    check("{\"label\":\"GBA\",\"rompath\":\"../../Roms/GBA\",\"hide\":0}", false);
    check("{\"label\":\"GBA\",\"rompath\":\"../../Roms/GBA\",\"hide\":false}", false);
    check("{\"label\":\"GBA\",\"rompath\":\"../../Roms/GBA\",\"hide\":1}", true);
    check("{\"label\":\"GBA\",\"rompath\":\"../../Roms/GBA\",\"hide\":true}", true);
    check("{\"label\":\"All games\",\"rompath\":\"../../App/AllGames/data\",\"externalcache\":1,\"hide\":0}", true);
    // A config.json that cannot be read (cut short by a power loss, junk,
    // empty) or has no ROM folder: Open MainUI does not show the console,
    // and Search listed it under "Missing caches" with no name.
    check("{{{ not json at all", true);
    check("{\"order\": 150, \"label\": \"GBA\", \"ico", true);
    check("", true);
    check("{\"label\":\"GBA\"}", true);
    check("{\"label\":\"GBA\",\"rompath\":\"\"}", true);
    return failures ? 1 : 0;
}
