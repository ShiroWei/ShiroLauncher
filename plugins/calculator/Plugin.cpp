#include "PluginApi.h"
#include "Calculator.h"
#include "Strings.h"

namespace
{
void WINAPI Query(const PluginQuery* query)
{
    const auto language = static_cast<I18n::Language>(query->language);
    const auto result = Calculate(query->text);
    const auto& hint = !*query->text ? I18n::calculatorHint :
        result.error == CalculationError::Undefined ? I18n::calculatorUndefined : I18n::calculatorSyntax;
    if (result.value.empty())
        query->status(query->context, hint[language]);
    else
    {
        const PluginItem item{ result.value.c_str(), I18n::copyNumber[language], result.value.c_str(), PluginAction::Copy };
        query->emit(query->context, &item);
    }
}

const PluginDescriptor plugin{ pluginApiVersion, L"calculator",
    { L"Calculator", L"计算器", L"計算機", L"電卓", L"계산기" },
    L"1.0", L"ShiroLauncher", L"2026-12-25", L"=", 0, Query };
}

extern "C" __declspec(dllexport) const PluginDescriptor* WINAPI ShiroGetPluginV1() { return &plugin; }
