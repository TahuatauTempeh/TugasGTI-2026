#pragma once

#include <vector>

#include "world/map_theme.h"

// stores the ordered catalog of liminal map themes available in the game
class ThemeRegistry {
private:
    // list of all configured map themes
    std::vector<MapTheme> themes;

    // private initialization helper
    void registerDefaultThemes();

public:
    // constructor
    ThemeRegistry();

    // query methods
    int getThemeCount() const;
    const MapTheme &getTheme(int index) const;
};
