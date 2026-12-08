#pragma once
#include <Pdh.h>
#include <PdhMsg.h>
#include <vector>

class CPdhQuery
{
public:
    CPdhQuery(LPCTSTR _fullCounterPath);
    virtual ~CPdhQuery();

protected:
    bool Initialize();
    void Close();
    bool Reinitialize();
    bool QueryValue(double& value);
    struct CounterValueItem
    {
        std::wstring name;
        double value{};
    };
    bool QueryValues(std::vector<CounterValueItem>& values);

protected:
    HQUERY query = nullptr;
    HCOUNTER counter = nullptr;
    bool isInitialized = false;
    CString fullCounterPath;
    std::vector<BYTE> m_array_buffer;
};
