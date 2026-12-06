#ifndef SEARCH_HPP__
#define SEARCH_HPP__

#include <iostream>
#include <string>
#include <vector>
#include <set>
#include <stdio.h>
using std::string;
using std::to_string;
using std::vector;

#include "../common/display.hpp"
#include "../common/utils.hpp"
#include "../common/db_cache.hpp"
#include "../common/ConfigEmu.hpp"

#define ACTIVE_SEARCH "active_search"

const string DB_NAME = "data";
const string DB_DIR = fullpath("/mnt/SDCARD/App/Search/" + DB_NAME);
const string DB_PATH = DB_DIR + "/" + CACHE_NAME(DB_NAME);
const string DB_TMP_PATH = "/tmp/onion-search-" + CACHE_NAME(DB_NAME);
const string DB_STAGE_PATH = DB_PATH + ".new";

static SDL_Surface* search_icon = NULL;

bool execSearchSql(sqlite3 *db, const string &sql)
{
    char *error = NULL;
    int rc = sqlite3_exec(db, sql.c_str(), NULL, NULL, &error);

    if (rc != SQLITE_OK) {
        std::cerr << "Search DB SQL error: "
                  << (error ? error : sqlite3_errmsg(db)) << std::endl;
        if (error)
            sqlite3_free(error);
        return false;
    }

    return true;
}

void abortSearchDatabase(sqlite3 *db, sqlite3_stmt *insert_stmt)
{
    if (insert_stmt)
        sqlite3_finalize(insert_stmt);

    // No ROLLBACK: sqlite documents it as undefined with journal_mode=OFF.
    // Removing the file below is what actually discards the build.
    if (db)
        sqlite3_close(db);

    remove(DB_TMP_PATH.c_str());
    remove(DB_STAGE_PATH.c_str());

    // main.cpp has already stored the new keyword in `active_search`, so
    // keeping the previous database would list results for a keyword the user
    // can no longer see. Dropping it makes MainUI rebuild an empty list.
    remove(DB_PATH.c_str());
}

bool publishSearchDatabase()
{
    remove(DB_STAGE_PATH.c_str());

    FILE *src = fopen(DB_TMP_PATH.c_str(), "rb");
    if (!src) {
        std::cerr << "Couldn't open temporary search database for reading" << std::endl;
        return false;
    }

    FILE *dst = fopen(DB_STAGE_PATH.c_str(), "wb");
    if (!dst) {
        std::cerr << "Couldn't open staged search database for writing" << std::endl;
        fclose(src);
        return false;
    }

    // Static, not on the stack: 64 KiB is already more than the SD card takes
    // per write, and performSearch's frame stays small.
    static char buffer[64 * 1024];
    bool ok = true;
    size_t count;

    while ((count = fread(buffer, 1, sizeof(buffer), src)) > 0) {
        if (fwrite(buffer, 1, count, dst) != count) {
            ok = false;
            break;
        }
    }

    if (ferror(src))
        ok = false;

    if (ok && fflush(dst) != 0)
        ok = false;
    if (ok && fsync(fileno(dst)) != 0)
        ok = false;

    if (fclose(src) != 0)
        ok = false;
    if (fclose(dst) != 0)
        ok = false;

    if (!ok) {
        std::cerr << "Couldn't copy completed search database to SD" << std::endl;
        remove(DB_STAGE_PATH.c_str());
        return false;
    }

    // POSIX rename replaces the old result DB in one filesystem operation.
    if (rename(DB_STAGE_PATH.c_str(), DB_PATH.c_str()) != 0) {
        std::cerr << "Couldn't install completed search database" << std::endl;
        remove(DB_STAGE_PATH.c_str());
        return false;
    }

    remove(DB_TMP_PATH.c_str());
    return true;
}

bool finishSearchDatabase(sqlite3 *db, sqlite3_stmt *insert_stmt)
{
    sqlite3_finalize(insert_stmt);

    if (!execSearchSql(db, "COMMIT;")) {
        abortSearchDatabase(db, NULL);
        return false;
    }

    if (sqlite3_close(db) != SQLITE_OK) {
        abortSearchDatabase(NULL, NULL);
        return false;
    }

    if (!publishSearchDatabase()) {
        // Nothing was installed, so don't leave the old results behind.
        remove(DB_PATH.c_str());
        return false;
    }

    return true;
}

void updateDisplay(Display *display, string msg, string submsg = "")
{
    display->clear();

    if (search_icon)
        display->blit(search_icon, {
            320 - search_icon->w / 2,
            150 - search_icon->h / 2,
            search_icon->w,
            search_icon->h
        });

    display->centerText(msg, {320, 240}, display->fonts.display);

    if (submsg.length() > 0)
        display->centerText(submsg, {320, 310});

    display->flip();
}

void addTools(sqlite3* db)
{
    db::insertRom(db, DB_NAME, {
        .label = "~Tools",
        .path = "",
        .imgpath = "",
        .type = 1
    });

    auto addTool = [db](string label, string cmd) {
        db::insertRom(db, DB_NAME, {
            .label = label,
            .path = cmd,
            .imgpath = DB_DIR + "/Imgs/" + label + ".png",
            .type = 0,
            .ppath = "~Tools"
        });
    };

    addTool("1. Fix favorites boxart", "boxart");
    addTool("2. Sort favorites (A-Z)", "favsort");
    addTool("3. Sort favorites (by system)", "favsort2");
    addTool("4. Add tools to favorites", "favtools");
    addTool("5. Clean recent list", "recents");
    addTool("6. Install filter", "install_filter");
    addTool("7. Uninstall filter", "uninstall_filter");
}

string totalTextMessage(int total)
{
    return to_string(total) + " game" + (total == 1 ? "" : "s");
}

// MainUI lists the result folders by name, so the Expert systems are put
// at the end with a no-break space (U+00A0) in front: it is drawn like a
// space, and sorts after every letter with case-sensitive sorting or not
// ("[" alone sorts before the letters). "[Missing caches]" gets one too
// and stays last: "M" sorts after the "E" of "[Expert]".
#define LAST_PREFIX "\xc2\xa0"
static const string EXPERT_PREFIX = LAST_PREFIX "[Expert] ";

void performSearch(Display* display, string keyword)
{
    // Build the complete result database in /tmp. Keep the previous SD-card
    // database intact until the replacement has been committed and closed.
    remove(DB_TMP_PATH.c_str());
    remove(DB_STAGE_PATH.c_str());

    if (!db::create(DB_TMP_PATH, DB_NAME)) {
        std::cerr << "Couldn't create temporary search database" << std::endl;
        return;
    }

    sqlite3* db = NULL;
    sqlite3_stmt* insert_stmt = NULL;
    int total_lines = 0;

    // Open the database file
    if (!db::open(&db, DB_TMP_PATH)) {
        remove(DB_TMP_PATH.c_str());
        return;
    }

    // The build database is disposable and RAM-backed, so durability work is
    // unnecessary until the one final SD-card copy.
    if (!execSearchSql(db,
            "PRAGMA journal_mode=OFF;"
            "PRAGMA synchronous=OFF;"
            "PRAGMA temp_store=MEMORY;") ||
        !execSearchSql(db, "BEGIN TRANSACTION;") ||
        !db::prepareRomInsert(db, DB_NAME, &insert_stmt)) {
        abortSearchDatabase(db, insert_stmt);
        return;
    }

    auto insert = [db, insert_stmt](const RomEntry &entry) {
        return db::insertRomPrepared(db, insert_stmt, entry);
    };

    keyword = trim(keyword);

    if (keyword.length() == 0) {
        if (!insert({
                .label = "Enter search term...",
                .path = "search",
                .imgpath = DB_DIR + "/Imgs/Enter search term....png"
            })) {
            abortSearchDatabase(db, insert_stmt);
            return;
        }

        // addTools(db);
        total_lines += 2;
        // db::addEmptyLines(db, DB_NAME, total_lines);
        if (!finishSearchDatabase(db, insert_stmt))
            std::cerr << "Couldn't publish search database" << std::endl;
        return;
    }

    vector<ConfigEmu> configs = getEmulatorConfigs();
    int total = 0;

    int current_emu = 0;
    int total_emu = configs.size();

    vector<ConfigEmu> missing_caches;

    // ROM folders already searched. An Expert (RApp) emulator usually reads
    // the same folder, and the same cache, as one in Emu: searching it again
    // listed every game twice (or more), under a second "[Expert]" system.
    // Emu comes first, so the official emulator is the one kept; an Expert
    // system with a folder of its own is still searched.
    std::set<string> searched_rom_paths;

    string status_main = "0 games";
    string status_sub = "";

    for (auto &config : configs) {
        current_emu++;
        status_sub = "Searching: " + to_string(current_emu) + "/" + to_string(total_emu);
        updateDisplay(display, status_main, status_sub);

        string emu_path = dirname(config.path);
        string rom_path = fullpath(emu_path, config.rompath);
        string launch_cmd = fullpath(emu_path) + "/" + config.launch;
        string name = basename(rom_path);
        string cache_path = rom_path + "/" + CACHE_NAME(name);

        if (name.length() == 0 || searchSkips(config))
            continue;

        if (!searched_rom_paths.insert(rom_path).second)
            continue;

        // System name
        string label = trim(config.label);
        if (label.length() == 0)
            // Use rom folder name if no label exist
            label = basename(config.rompath);

        if (dirname(emu_path) == "/mnt/SDCARD/RApp")
            label = EXPERT_PREFIX + label;

        if (!exists(cache_path)) {
            missing_caches.push_back(config);
            continue;
        }

        vector<RomEntry> result = db::searchEntries(cache_path, keyword);
        int subtotal = result.size();
        label += " (" + to_string(subtotal) + ")";

        if (subtotal <= 0)
            continue;

        total += subtotal;

        status_main = totalTextMessage(total);
        updateDisplay(display, status_main, status_sub);

        if (!insert({
                .label = label,
                .path = rom_path,
                .imgpath = rom_path,
                .type = 1
            })) {
            abortSearchDatabase(db, insert_stmt);
            return;
        }
        total_lines++;

        for (auto &entry : result) {
            string path = launch_cmd + ":" + entry.path;
            if (!insert({
                    .label = entry.label,
                    .path = path,
                    .imgpath = entry.imgpath,
                    .type = 0,
                    .ppath = label
                })) {
                abortSearchDatabase(db, insert_stmt);
                return;
            }
        }
    }

    updateDisplay(display, totalTextMessage(total), "Done");

    string all_label = "All systems (" + to_string(total) + ")";

    if (!insert({
            .label = all_label,
            .path = "",
            .imgpath = "",
            .type = 1
        })) {
        abortSearchDatabase(db, insert_stmt);
        return;
    }
    total_lines++;

    if (total == 0) {
        if (!insert({
                .label = "No results",
                .path = "clear",
                .imgpath = "/mnt/SDCARD/.tmp_update/res/help_clear_search.png",
                .type = 0,
                .ppath = all_label
            })) {
            abortSearchDatabase(db, insert_stmt);
            return;
        }
    }
    else {
        // Copy all rows of type=0 and change ppath -> all_label. This stays
        // inside the same transaction as the prepared row inserts.
        if (!execSearchSql(db, db::sql::dupChangePpath(DB_NAME, all_label))) {
            abortSearchDatabase(db, insert_stmt);
            return;
        }
    }

    if (missing_caches.size() > 0) {
        string cache_missing_label = LAST_PREFIX "[Missing caches] (" + to_string(missing_caches.size()) + ")";

        // A path of its own: "All systems" is the other folder with an empty
        // path, and Open MainUI (1.0.10) opened "All systems" for both.
        if (!insert({
                .label = cache_missing_label,
                .path = "/mnt/SDCARD/Roms",
                .imgpath = "/mnt/SDCARD/Roms",
                .type = 1
            })) {
            abortSearchDatabase(db, insert_stmt);
            return;
        }
        total_lines++;

        for (auto &config : missing_caches) {
            string emu_path = dirname(config.path);
            string label = trim(config.label);
            if (dirname(emu_path) == "/mnt/SDCARD/RApp")
                label = EXPERT_PREFIX + label;

            if (!insert({
                    .label = label,
                    .path = "setstate:" + emu_path + ":" + config.label,
                    .imgpath = "/mnt/SDCARD/.tmp_update/res/help_unavailable.png",
                    .type = 0,
                    .ppath = cache_missing_label
                })) {
                abortSearchDatabase(db, insert_stmt);
                return;
            }
        }
    }

    // addTools(db);
    total_lines++;

    if (!insert({
            .label = "Clear search",
            .path = "clear",
            .imgpath = "/mnt/SDCARD/.tmp_update/res/help_clear_search.png"
        })) {
        abortSearchDatabase(db, insert_stmt);
        return;
    }
    total_lines++;

    if (!insert({
            .label = "Search: " + keyword,
            .path = "search",
            .imgpath = DB_DIR + "/Imgs/Enter search term....png"
        })) {
        abortSearchDatabase(db, insert_stmt);
        return;
    }
    total_lines++;

    // db::addEmptyLines(db, DB_NAME, total_lines);

    if (!finishSearchDatabase(db, insert_stmt))
        std::cerr << "Couldn't publish search database" << std::endl;
}

#endif // SEARCH_HPP__
