#pragma once

#include <filesystem>
#include <stop_token>
#include <string>
#include <string_view>
#include <vector>

struct FileResult
{
    std::wstring name;
    std::filesystem::path path;
};

std::vector<FileResult> FindFiles(std::wstring_view query, std::stop_token stop);
std::vector<FileResult> FindIndexedFiles(std::wstring_view query, std::stop_token stop);

std::wstring TranslateWithDeepSeek(std::wstring_view text, std::wstring_view target,
    const std::wstring& apiKey, std::stop_token stop);
std::wstring TranslateWithMyMemory(std::wstring_view text, std::wstring_view target, std::stop_token stop);
