#pragma once
#include <string>

// The player's progress, next to the assets: replacing them does not erase it.
bool readSave(std::string& out);
bool writeSave(const std::string& text);
void setAsideSave(); // keeps an unreadable save under another name
