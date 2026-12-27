#pragma once

#include <string>
#include <vector>

struct WeGameGame
{
    std::wstring gameId;
    std::wstring name;
    std::wstring executable;
    std::wstring pinyin;
    std::wstring pinyinInitials;
    std::vector<std::wstring> aliases;
};

// Installed WeGame games, refreshed at most once per minute.
std::vector<WeGameGame> InstalledWeGameGames();
