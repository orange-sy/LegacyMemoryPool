#pragma once
#include "graphics.h"

namespace hq {
struct PopupLine {
    const char *end;
    int width;
};
PopupLine popupLine(const char *start, int maxWidth);
void popupText(const Canvas &c, int x, int y, const char *start, const char *end, Color color,bool outline=true);
}
