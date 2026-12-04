#pragma once

struct moveRecord {
    bool black = true;
    bool pass = false;
    bool resign = false;
    int x = -1;
    int y = -1;
    bool operator == (const moveRecord&) const = default;
};