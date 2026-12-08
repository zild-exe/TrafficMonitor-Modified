#include "stdafx.h"
#include "PdhQuery.h"

CPdhQuery::CPdhQuery(LPCTSTR _fullCounterPath)
    : fullCounterPath(_fullCounterPath)
{
    Initialize();
}

CPdhQuery::~CPdhQuery()
{
    Close();
}

void CPdhQuery::Close()
{
    if (query != nullptr)
    {
        PdhCloseQuery(query);
        query = nullptr;
    }
    counter = nullptr;
    isInitialized = false;
}

bool CPdhQuery::Reinitialize()
{
    Close();
    m_array_buffer.clear();
    return Initialize();
}

bool CPdhQuery::Initialize()
{
    if (isInitialized)
        return true;

    PDH_STATUS status;
    //打开查询
    status = PdhOpenQuery(NULL, NULL, &query);
    if (status != ERROR_SUCCESS)
        return false;

    //添加计数器
    status = PdhAddCounter(query, fullCounterPath.GetString(), NULL, &counter);
    //先调用PdhAddCounter，如果失败使用PdhAddEnglishCounter再试一次
    if (status != ERROR_SUCCESS)
    {
        status = PdhAddEnglishCounter(query, fullCounterPath.GetString(), NULL, &counter);
        if (status != ERROR_SUCCESS)
        {
            PdhCloseQuery(query);
            query = nullptr;
            return false;
        }
    }

    //初始化计数器
    PdhCollectQueryData(query);
    isInitialized = true;
    return true;
}

bool CPdhQuery::QueryValue(double& value)
{
    if (!isInitialized)
        return false;

    //更新数据
    if (PdhCollectQueryData(query) != ERROR_SUCCESS)
        return false;
    PDH_FMT_COUNTERVALUE pdhValue;
    DWORD dwValue;
    PDH_STATUS status = PdhGetFormattedCounterValue(counter, PDH_FMT_DOUBLE, &dwValue, &pdhValue);
    if (status != ERROR_SUCCESS ||
        (pdhValue.CStatus != PDH_CSTATUS_VALID_DATA && pdhValue.CStatus != PDH_CSTATUS_NEW_DATA))
    {
        return false;
    }
    value = pdhValue.doubleValue;
    return true;
}

bool CPdhQuery::QueryValues(std::vector<CounterValueItem>& values)
{
    values.clear();
    if (!isInitialized)
        return false;

    //更新数据
    if (PdhCollectQueryData(query) != ERROR_SUCCESS)
        return false;
    DWORD dwBufferSize = static_cast<DWORD>(m_array_buffer.size());
    DWORD dwItemCount = 0;
    PDH_FMT_COUNTERVALUE_ITEM* pItems = m_array_buffer.empty()
        ? nullptr
        : reinterpret_cast<PDH_FMT_COUNTERVALUE_ITEM*>(m_array_buffer.data());

    PDH_STATUS status = PdhGetFormattedCounterArray(counter, PDH_FMT_DOUBLE, &dwBufferSize, &dwItemCount, pItems);
    if (status == PDH_MORE_DATA)
    {
        m_array_buffer.resize(dwBufferSize);
        pItems = reinterpret_cast<PDH_FMT_COUNTERVALUE_ITEM*>(m_array_buffer.data());
        status = PdhGetFormattedCounterArray(counter, PDH_FMT_DOUBLE, &dwBufferSize, &dwItemCount, pItems);
    }

    if (status != ERROR_SUCCESS || pItems == nullptr)
        return false;

    values.reserve(dwItemCount);
    for (DWORD i = 0; i < dwItemCount; i++)
    {
        if (pItems[i].szName == nullptr)
            continue;
        if (pItems[i].FmtValue.CStatus != PDH_CSTATUS_VALID_DATA &&
            pItems[i].FmtValue.CStatus != PDH_CSTATUS_NEW_DATA)
            continue;
        CounterValueItem value_item;
        value_item.name = pItems[i].szName;
        value_item.value = pItems[i].FmtValue.doubleValue;
        values.push_back(std::move(value_item));
    }

    return !values.empty();
}
