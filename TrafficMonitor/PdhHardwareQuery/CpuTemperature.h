#pragma once
#include "PdhQuery.h"

class CPdhThermalZoneQuery : public CPdhQuery
{
public:
    CPdhThermalZoneQuery(LPCTSTR counterPath, bool highPrecision);

    bool ReadTemperature(float& temperature);
    bool IsAvailable() const { return m_isAvailable; }
    bool TryReinitialize();

private:
    bool m_isAvailable{ false };
    bool m_highPrecision{ false };
    ULONGLONG m_lastRetryTick{ 0 };
};

class CPdhCpuTemperature
{
public:
    CPdhCpuTemperature();

    bool GetCpuTemperature(float& temperature);

private:
    CPdhThermalZoneQuery m_highPrecQuery;
    CPdhThermalZoneQuery m_stdQuery;
};
