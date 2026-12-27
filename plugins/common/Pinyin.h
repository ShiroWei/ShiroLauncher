#pragma once

#include <windows.h>
#include <icu.h>
#include <algorithm>
#include <array>
#include <bit>
#include <memory>
#include <span>
#include <string>
#include <string_view>

// Optional ICU-backed pinyin aliases. Ordinary name matching still works when
// icu.dll is unavailable.
class PinyinIndex
{
public:
    PinyinIndex()
    {
        if (!library_)
            return;

        const auto open = Function<decltype(&utrans_openU)>("utrans_openU");
        close_ = Function<decltype(&utrans_close)>("utrans_close");
        convert_ = Function<decltype(&utrans_transUChars)>("utrans_transUChars");
        if (!open || !close_ || !convert_)
            return;

        constexpr std::u16string_view id = u"Shiro-Pinyin";
        // ICU on Windows can read 音乐 as yin le, which breaks common music app searches.
        constexpr std::u16string_view rules = u"音乐 > ' yin yue '; :: Han-Latin; :: Latin-ASCII;";
        const std::basic_string<UChar> name(id.begin(), id.end());
        const std::basic_string<UChar> conversion(rules.begin(), rules.end());
        UErrorCode status = U_ZERO_ERROR;
        transliterator_ = open(name.c_str(), -1, UTRANS_FORWARD, conversion.c_str(), -1, nullptr, &status);
        if (U_FAILURE(status) && transliterator_)
        {
            close_(transliterator_);
            transliterator_ = nullptr;
        }
    }

    PinyinIndex(const PinyinIndex&) = delete;
    PinyinIndex& operator=(const PinyinIndex&) = delete;
    ~PinyinIndex()
    {
        if (transliterator_)
            close_(transliterator_);
    }

    void AddAliases(std::wstring_view name, std::wstring& pinyin, std::wstring& initials) const
    {
        if (!transliterator_ || !std::ranges::any_of(name, [](wchar_t c) {
                return c == 0x3007 || (c >= 0x3400 && c <= 0x9FFF) ||
                    (c >= 0xD840 && c <= 0xD8FF) || (c >= 0xF900 && c <= 0xFAFF);
            }))
            return;

        // A shortcut filename is at most 255 UTF-16 units. Leave room for each syllable.
        std::array<UChar, 4096> buffer;
        if (name.size() >= buffer.size())
            return;
        std::ranges::copy(name, buffer.begin());
        int length = static_cast<int>(name.size());
        int limit = length;
        UErrorCode status = U_ZERO_ERROR;
        convert_(transliterator_, buffer.data(), &length, static_cast<int>(buffer.size()), 0, &limit, &status);
        if (U_FAILURE(status))
            return;

        bool startsToken = true;
        for (const UChar unit : std::span(buffer).first(static_cast<std::size_t>(length)))
        {
            const auto c = static_cast<wchar_t>(unit);
            if (!IsRomanLetterOrDigit(c))
            {
                startsToken = true;
                continue;
            }
            pinyin += c;
            if (startsToken)
                initials += c;
            startsToken = false;
        }
    }

private:
    static bool IsRomanLetterOrDigit(wchar_t c)
    {
        return (c >= L'a' && c <= L'z') || (c >= L'A' && c <= L'Z') ||
            (c >= L'0' && c <= L'9');
    }

    template<class T>
    T Function(const char* name) const
    {
        return std::bit_cast<T>(GetProcAddress(library_.get(), name));
    }

    // Older Windows builds may have no ICU. Ordinary name matching still works there.
    std::unique_ptr<std::remove_pointer_t<HMODULE>, decltype(&FreeLibrary)>
        library_{ LoadLibraryExW(L"icu.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32), FreeLibrary };
    decltype(&utrans_close) close_{};
    decltype(&utrans_transUChars) convert_{};
    UTransliterator* transliterator_{};
};
