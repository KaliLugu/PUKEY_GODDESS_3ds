#pragma once
#include <3ds.h>

struct Input {
    u32 down = 0, held = 0; // buttons just pressed; buttons held
    bool touched = false;   // the screen was just touched
    bool touching = false;  // the stylus is down
    int x = 0, y = 0;
    float moveX = 0, moveY = 0; // circle pad, from -1 to 1
    float lookX = 0, lookY = 0; // C-stick
#ifdef AUTOTEST
    char step = 0; // step of the automatic tour
#endif
};
