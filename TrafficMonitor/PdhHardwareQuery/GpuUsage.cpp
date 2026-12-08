#include "stdafx.h"
#include "GpuUsage.h"
#include <string_view>
#include <vector>
#include <utility>

///////////////////////////////////////////////////////////////////////////////////////////
// CPdhGPUUsage 实现
///////////////////////////////////////////////////////////////////////////////////////////
CPdhGPUUsage::CPdhGPUUsage()
: CPdhQuery(_T("\\GPU Engine(*)\\Utilization Percentage"))
{
}

CPdhGPUUsage::~CPdhGPUUsage()
{
}

bool CPdhGPUUsage::GetGpuUsage(int& usage)
{
    if (isInitialized)
    {
        std::vector<CounterValueItem> valueItems;
        if (QueryValues(valueItems))
        {
            if (!valueItems.empty())
            {
                //获取所有类型的利用率 (flat aggregation via wstring_view avoids per-tick std::map<wstring> heap churn)
                std::vector<std::pair<std::wstring_view, double>> gpu_usages;
                gpu_usages.reserve(8);
                for (const auto& item : valueItems)
                {
                    std::wstring_view item_name(item.name);
                    size_t index = item_name.rfind(L'_');
                    if (index != std::wstring_view::npos)
                        item_name.remove_prefix(index + 1);
                    bool found = false;
                    for (auto& entry : gpu_usages)
                    {
                        if (entry.first == item_name)
                        {
                            entry.second += item.value;
                            found = true;
                            break;
                        }
                    }
                    if (!found)
                        gpu_usages.emplace_back(item_name, item.value);
                }
                //查找所有类型中最大的值作为总利用率（同Windows任务管理器的处理）
                double max_value = 0;
                for (const auto& item : gpu_usages)
                {
                    if (item.second > max_value)
                        max_value = item.second;
                }

                usage = static_cast<int>(max_value + 0.5);  // 四舍五入
                usage = min(max(usage, 0), 100);        // 限制在0-100范围
                return true;
            }
        }
    }

    return false;
}
