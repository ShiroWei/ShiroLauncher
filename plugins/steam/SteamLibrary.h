#pragma once

#include <string>
#include <vector>

struct SteamGame
{
    std::wstring appId;
    std::wstring name;
};

// Installed Steam games, refreshed at most once per minute.
std::vector<SteamGame> InstalledSteamGames();
