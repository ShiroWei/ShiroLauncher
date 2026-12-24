#pragma once

#include <string>
#include <string_view>

enum class CalculationError { None, Syntax, Undefined };

struct Calculation
{
    std::wstring value;
    CalculationError error = CalculationError::None;
};

Calculation Calculate(std::wstring_view expression);
