#include "stdafx.h"
#include "CpuTemperature.h"
#include <cwctype>

namespace
{
    bool ContainsCaseInsensitive(const std::wstring& haystack, const wchar_t* needle)
    {
        if (needle == nullptr || *needle == L'\0')
            return false;
        const size_t nlen = wcslen(needle);
        if (haystack.size() < nlen)
            return false;
        for (size_t i = 0; i <= haystack.size() - nlen; ++i)
        {
            if (_wcsnicmp(haystack.c_str() + i, needle, nlen) == 0)
                return true;
        }
        return false;
    }
}

CPdhThermalZoneQuery::CPdhThermalZoneQuery(LPCTSTR counterPath, bool highPrecision)
    : CPdhQuery(counterPath)
    , m_highPrecision(highPrecision)
{
    m_isAvailable = isInitialized;
}

bool CPdhThermalZoneQuery::TryReinitialize()
{
    ULONGLONG now = GetTickCount64();
    if (m_lastRetryTick != 0 && (now - m_lastRetryTick) < 30000ULL)
        return false;
    m_lastRetryTick = now;
    m_isAvailable = Reinitialize();
    return m_isAvailable;
}

bool CPdhThermalZoneQuery::ReadTemperature(float& temperature)
{
    if (!m_isAvailable && !TryReinitialize())
        return false;

    std::vector<CounterValueItem> values;
    if (!QueryValues(values) || values.empty())
        return false;

    double preferredTemp = -1.0;
    double maxTemp = -1.0;

    for (const auto& item : values)
    {
        double celsius = m_highPrecision ? (item.value / 10.0 - 273.15) : (item.value - 273.15);
        if (celsius < 5.0 || celsius > 135.0)
            continue;

        if (ContainsCaseInsensitive(item.name, L"cpu") || ContainsCaseInsensitive(item.name, L"pkg"))
        {
            if (celsius > preferredTemp)
                preferredTemp = celsius;
        }
        if (celsius > maxTemp)
            maxTemp = celsius;
    }

    double chosen = (preferredTemp > 0.0) ? preferredTemp : maxTemp;
    if (chosen <= 0.0)
        return false;

    temperature = static_cast<float>(chosen);
    return true;
}

CPdhCpuTemperature::CPdhCpuTemperature()
    : m_highPrecQuery(_T("\\Thermal Zone Information(*)\\High Precision Temperature"), true)
    , m_stdQuery(_T("\\Thermal Zone Information(*)\\Temperature"), false)
{
}

bool CPdhCpuTemperature::GetCpuTemperature(float& temperature)
{
    if (m_highPrecQuery.ReadTemperature(temperature))
        return true;
    return m_stdQuery.ReadTemperature(temperature);
}
