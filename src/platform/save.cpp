#include "save.hpp"

#include <cstdio>

#ifdef AUTOTEST
#define NAME "sdmc:/3ds/pukey-3ds/autotest-save"
#else
#define NAME "sdmc:/3ds/pukey-3ds/save"
#endif

static bool readAll(const char* path, std::string& out) {
    FILE* f = std::fopen(path, "rb");
    if (!f) return false;
    out.clear();
    char chunk[512];
    size_t n;
    while (out.size() < 65536 && (n = std::fread(chunk, 1, sizeof chunk, f)) > 0) out.append(chunk, n);
    std::fclose(f);
    return true;
}

// The complete .tmp exists alone if the console was turned off between deleting and renaming.
bool readSave(std::string& out) {
    if (readAll(NAME ".txt", out) || readAll(NAME ".tmp", out)) return true;
#ifndef AUTOTEST
    // Name used before the project was translated. Left in place: the next save goes to the new name.
    if (readAll("sdmc:/3ds/pukey-3ds/sauvegarde.txt", out) || readAll("sdmc:/3ds/pukey-3ds/sauvegarde.tmp", out)) return true;
#endif
    return false;
}

bool writeSave(const std::string& text) {
    FILE* f = std::fopen(NAME ".tmp", "wb");
    if (!f) return false;
    const bool written = std::fwrite(text.data(), 1, text.size(), f) == text.size();
    if (std::fclose(f) != 0 || !written) return false;
    std::remove(NAME ".txt"); // the SD card does not replace an existing file
    return std::rename(NAME ".tmp", NAME ".txt") == 0;
}

void setAsideSave() {
    std::remove(NAME "-unreadable.txt");
    std::rename(NAME ".txt", NAME "-unreadable.txt");
    std::remove(NAME ".tmp");
}
