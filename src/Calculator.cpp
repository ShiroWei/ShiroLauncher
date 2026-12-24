#include "Calculator.h"

#include <charconv>
#include <cmath>
#include <numbers>
#include <utility>

namespace
{
double Finite(double value)
{
    if (!std::isfinite(value))
        throw CalculationError::Undefined;
    return value;
}

class Parser
{
public:
    explicit Parser(std::string_view input) : input_(input) {}

    double Parse()
    {
        const double value = Sum();
        SkipSpace();
        if (!input_.empty())
            throw CalculationError::Syntax;
        return value;
    }

private:
    void SkipSpace()
    {
        const auto start = input_.find_first_not_of(" \t");
        input_.remove_prefix(start == input_.npos ? input_.size() : start);
    }

    bool Take(char character)
    {
        SkipSpace();
        if (!input_.starts_with(character))
            return false;
        input_.remove_prefix(1);
        return true;
    }

    void Expect(char character)
    {
        if (!Take(character))
            throw CalculationError::Syntax;
    }

    double Sum()
    {
        double value = Product();
        for (;;)
        {
            if (Take('+'))
                value = Finite(value + Product());
            else if (Take('-'))
                value = Finite(value - Product());
            else
                return value;
        }
    }

    double Product()
    {
        double value = Signed();
        for (;;)
        {
            if (Take('*'))
                value = Finite(value * Signed());
            else if (Take('/'))
            {
                const double divisor = Signed();
                if (divisor == 0)
                    throw CalculationError::Undefined;
                value = Finite(value / divisor);
            }
            else if (Take('%'))
                value = Finite(std::fmod(value, Signed()));
            else
                return value;
        }
    }

    double Signed()
    {
        if (Take('+'))
            return Signed();
        if (Take('-'))
            return -Signed();
        const double base = Primary();
        // Parsing the exponent as a signed expression makes ^ right-associative.
        return Take('^') ? Finite(std::pow(base, Signed())) : base;
    }

    static bool IsLetter(char value) { return value >= 'a' && value <= 'z'; }

    double Primary()
    {
        if (Take('('))
        {
            const double value = Sum();
            Expect(')');
            return value;
        }
        if (input_.empty())
            throw CalculationError::Syntax;
        if (IsLetter(input_.front()))
        {
            std::size_t size = 0;
            while (size < input_.size() &&
                (IsLetter(input_[size]) || (input_[size] >= '0' && input_[size] <= '9')))
                ++size;
            const auto name = input_.substr(0, size);
            input_.remove_prefix(size);
            if (name == "pi")
                return std::numbers::pi;
            if (name == "e")
                return std::numbers::e;
            return Function(name);
        }
        double value = 0;
        const auto end = input_.data() + input_.size();
        const auto parsed = std::from_chars(input_.data(), end, value);
        if (parsed.ec == std::errc::result_out_of_range)
            throw CalculationError::Undefined;
        if (parsed.ec != std::errc{})
            throw CalculationError::Syntax;
        input_.remove_prefix(static_cast<std::size_t>(parsed.ptr - input_.data()));
        return Finite(value);
    }

    double Function(std::string_view name)
    {
        using Unary = double (*)(double);
        using Binary = double (*)(double, double);
        constexpr std::pair<std::string_view, Unary> unary[]{
            { "sqrt", std::sqrt }, { "abs", std::abs }, { "ln", std::log }, { "log", std::log10 },
            { "log10", std::log10 }, { "sin", std::sin }, { "cos", std::cos }, { "tan", std::tan }
        };
        constexpr std::pair<std::string_view, Binary> binary[]{
            { "pow", std::pow }, { "min", std::fmin }, { "max", std::fmax }
        };
        for (const auto& [key, function] : unary)
            if (name == key)
            {
                Expect('(');
                const double value = Sum();
                Expect(')');
                return Finite(function(value));
            }
        for (const auto& [key, function] : binary)
            if (name == key)
            {
                Expect('(');
                const double left = Sum();
                Expect(',');
                const double right = Sum();
                Expect(')');
                return Finite(function(left, right));
            }
        throw CalculationError::Syntax;
    }

    std::string_view input_;
};
}

Calculation Calculate(std::wstring_view expression)
{
    // Bound recursion and work to the search box's maximum input length.
    if (expression.empty() || expression.size() > 256)
        return { {}, CalculationError::Syntax };
    std::string normalized;
    normalized.reserve(expression.size());
    for (auto c : expression)
    {
        if (c >= 0xFF01 && c <= 0xFF5E)
            c = static_cast<wchar_t>(c - 0xFEE0);
        if (c >= L'A' && c <= L'Z')
            c = static_cast<wchar_t>(c - L'A' + L'a');
        switch (c)
        {
        case L'\u3000': c = L' '; break;
        case L'\u2212': c = L'-'; break;
        case L'\u00D7': c = L'*'; break;
        case L'\u00F7': c = L'/'; break;
        }
        if (c > 127)
            return { {}, CalculationError::Syntax };
        normalized += static_cast<char>(c);
    }
    try
    {
        const double value = Parser(normalized).Parse();
        char buffer[64]{};
        const auto formatted = std::to_chars(buffer, buffer + sizeof(buffer), value == 0 ? 0.0 : value,
            std::chars_format::general, 15);
        if (formatted.ec != std::errc{})
            return { {}, CalculationError::Undefined };
        return { std::wstring(buffer, formatted.ptr) };
    }
    catch (CalculationError error)
    {
        return { {}, error };
    }
}
