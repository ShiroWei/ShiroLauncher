#pragma once

#include <filesystem>
#include "PluginApi.h"
#include <string>
#include <string_view>
#include <vector>

struct FileResult
{
    std::wstring name;
    std::filesystem::path path;
};

std::vector<FileResult> FindFiles(std::wstring_view query, PluginStop stop);
std::vector<FileResult> FindIndexedFiles(std::wstring_view query, PluginStop stop);
