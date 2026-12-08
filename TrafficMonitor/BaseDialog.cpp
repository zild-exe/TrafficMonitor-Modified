// BaseDialog.cpp : 实现文件
//

#include "stdafx.h"
#include "BaseDialog.h"
#include "afxdialogex.h"
#include "IniHelper.h"
#include "TrafficMonitor.h"
#include "TrafficMonitorDlg.h"
#include <algorithm>

// CBaseDialog 对话框
std::map<CString, HWND> CBaseDialog::m_unique_hwnd;

IMPLEMENT_DYNAMIC(CBaseDialog, CDialog)

CBaseDialog::CBaseDialog(UINT nIDTemplate, CWnd* pParent /*=NULL*/)
    : CDialog(nIDTemplate, pParent)
{
    m_nDialogID = nIDTemplate;
    m_dpi = theApp.GetDpi();
}

CBaseDialog::~CBaseDialog()
{
}

void CBaseDialog::SetBackgroundColor(COLORREF color, BOOL bRepaint)
{
    if (m_brBkgr.GetSafeHandle() != NULL)
    {
        m_brBkgr.DeleteObject();
    }

    m_custom_bg_color = (color != (COLORREF)-1);
    if (m_custom_bg_color)
    {
        m_brBkgr.CreateSolidBrush(color);
    }
    else
    {
        m_brBkgr.CreateSolidBrush(ModernUI::GetPalette().bg_window);
    }

    if (bRepaint && GetSafeHwnd() != NULL)
    {
        Invalidate();
        UpdateWindow();
    }
}

void CBaseDialog::SetMinSize(int cx, int cy)
{
    m_min_size.cx = cx;
    m_min_size.cy = cy;
}

HWND CBaseDialog::GetUniqueHandel(LPCTSTR dlg_name)
{
    return m_unique_hwnd[dlg_name];
}

const std::map<CString, HWND>& CBaseDialog::AllUniqueHandels()
{
    return m_unique_hwnd;
}

bool CBaseDialog::IsAllDialogClosed()
{
    for (const auto& hwnd : m_unique_hwnd)
    {
        if (hwnd.second != nullptr)
            return false;
    }
    return true;
}

void CBaseDialog::LoadConfig()
{
    if (!GetDialogName().IsEmpty() && m_remember_dlg_size)
    {
        CIniHelper ini{ theApp.m_config_path };
        //载入窗口大小设置
        m_window_size.cx = ini.GetInt(_T("window_size"), GetDialogName() + _T("_width"), -1);
        m_window_size.cy = ini.GetInt(_T("window_size"), GetDialogName() + _T("_height"), -1);
    }
}

void CBaseDialog::SaveConfig() const
{
    if (!GetDialogName().IsEmpty() && m_remember_dlg_size)
    {
        CIniHelper ini{ theApp.m_config_path };
        //保存窗口大小设置
        ini.WriteInt(_T("window_size"), GetDialogName() + _T("_width"), m_window_size.cx);
        ini.WriteInt(_T("window_size"), GetDialogName() + _T("_height"), m_window_size.cy);
        ini.Save();
    }
}

void CBaseDialog::IterateControls(CWnd* pParent, std::function<void(CWnd*)> func)
{
    if (pParent == nullptr)
        return;

    // 获取第一个子控件
    CWnd* pChild = pParent->GetWindow(GW_CHILD);

    // 遍历所有子控件
    while (pChild != nullptr)
    {
        func(pChild);

        // 递归遍历子控件的子控件（处理嵌套控件）
        IterateControls(pChild, func);

        // 获取下一个兄弟控件
        pChild = pChild->GetWindow(GW_HWNDNEXT);
    }
}

void CBaseDialog::ReLoadLayoutResource()
{
    ASSERT(m_nDialogID);
    CMFCDynamicLayout* pDynamicLayout = GetDynamicLayout();
    if (pDynamicLayout)
    {
        HRSRC layoutRes = ::FindResourceW(NULL, MAKEINTRESOURCEW(m_nDialogID), RT_DIALOG_LAYOUT);
        if (layoutRes)
        {
            HGLOBAL hResData = ::LoadResource(NULL, layoutRes);
            if (hResData)
            {
                LPVOID layoutResData = ::LockResource(hResData);
                DWORD layoutResSize = ::SizeofResource(NULL, layoutRes);
                // std::wstring data(static_cast<wchar_t*>(layoutResData), layoutResSize / sizeof(wchar_t));
                pDynamicLayout->LoadResource(this, layoutResData, layoutResSize);
            }
        }
    }
}

int CBaseDialog::DPI(int pixel) const
{
    return m_dpi * pixel / 96;
}

CRect CBaseDialog::GetTextExtent(const CString& text)
{
    ASSERT(m_pDC != nullptr);   // m_pDC由OnInitDialog负责申请释放
    if (m_pDC == nullptr)
        return CRect();
    if (text.IsEmpty())
        return CRect();
    CRect text_size;
    m_pDC->DrawTextW(text, &text_size, DT_CALCRECT);    // 使用CDC::DrawTextW测量文本宽度（CDC::GetTextExtent是理论宽度，不准确）
    return text_size;
}

void CBaseDialog::RepositionTextBasedControls(const vector<CtrlTextInfo>& items, CtrlTextInfo::Width center_min_width)
{
    ASSERT(m_pDC != nullptr);   // 此方法仅在InitializeControls期间可用
    if (m_pDC == nullptr)
        return;
    int center_width = theApp.DPI(center_min_width);
    std::map<int, std::pair<int, int>> col_info;
    struct itemInfo
    {
        int col_index;
        CWnd* p;
        CRect rect;
    };
    vector<itemInfo> items_info;
    int center_left{ 0 }, center_right{ INT_MAX };

    for (const auto& item : items)
    {
        ASSERT(item.col_index != CtrlTextInfo::UN_USE);
        ASSERT(item.id != 0);
        // 获取所有列所需dx，以及左贴靠元素的右边缘center_left，右贴靠元素的左边缘center_right
        CWnd* pItem = GetDlgItem(item.id);
        if (pItem == nullptr)
            continue;
        CRect rect{};
        pItem->GetWindowRect(&rect);
        ScreenToClient(&rect);
        CString text;
        pItem->GetWindowTextW(text);
        int dx = GetTextExtent(text).Width() + theApp.DPI(item.ext_width) - rect.Width();
        if (dx < 0) dx = 0;                                     // 文字只增加控件宽度
        if (col_info[item.col_index].first < dx)                // 取此列元素中宽度增长最多的
            col_info[item.col_index].first = dx;
        if (item.col_index < 0 && center_left < rect.right)
            center_left = rect.right;
        if (item.col_index > 0 && center_right > rect.left)
            center_right = rect.left;
        if (item.col_index == 0)    // col_index为0的控件可能有多个
        {
            if (center_left < rect.left)
                center_left = rect.left;
            if (center_right > rect.right)
                center_right = rect.right;
        }
        items_info.emplace_back(itemInfo{ item.col_index, pItem, std::move(rect) });
    }

    if (center_right == INT_MAX)    // 如果控件全部都是左贴靠的那么以窗口右边缘作为剩余空间的右边缘
    {
        CRect dlg_rect{};
        GetClientRect(&dlg_rect);
        center_right = dlg_rect.Width();
    }
    // 此断言触发说明资源文件中的原始布局没有给中间控件/空闲空间留够宽度
    ASSERT(center_right - center_left >= center_width);
    int dx_sum_left{}, dx_sum_right{};
    // 因为同一col_index可以有多个控件&没有要求顺序所以控件的最终位置必须可以无状态的计算出来
    for (auto& a : col_info)
    {
        if (a.first < 0)
        {
            a.second.second = dx_sum_left;    // 存储此列之前控件的总dx，即此列控件的右移距离
            dx_sum_left += a.second.first;
        }
        else if (a.first > 0)
        {
            a.second.second = dx_sum_right;
            dx_sum_right += a.second.first;
        }
    }
    float scale{ 1.0f };
    if (center_right - center_left - dx_sum_left - dx_sum_right < center_width)
    {
        // ASSERT(false);
        // 现在加载的文本使此行的中间控件/空闲空间被挤压的太小
        // 这需要重新设计窗口控件排布以适应当前翻译长度，这里先简单的把缺少的空间分摊给各dx
        scale = static_cast<float>(center_right - center_left - center_width) / (dx_sum_left + dx_sum_right);
        dx_sum_left = static_cast<int>(dx_sum_left * scale + 0.5f);
        dx_sum_right = static_cast<int>(dx_sum_right * scale + 0.5f);
    }
    for (const auto& item : items_info)
    {
        const auto& rect = item.rect;
        int dx = static_cast<int>(col_info[item.col_index].first * scale + 0.5f);
        int sum_dx = static_cast<int>(col_info[item.col_index].second * scale + 0.5f);
        if (item.col_index < 0)
            item.p->SetWindowPos(nullptr, rect.left + sum_dx, rect.top, rect.Width() + dx, rect.Height(), SWP_NOZORDER);
        else if (item.col_index > 0)
            item.p->SetWindowPos(nullptr, rect.left + sum_dx - dx_sum_right, rect.top, rect.Width() + dx, rect.Height(), SWP_NOZORDER);
        else if (item.col_index == 0)
            item.p->SetWindowPos(nullptr, rect.left + dx_sum_left, rect.top, rect.Width() - dx_sum_left - dx_sum_right, rect.Height(), SWP_NOZORDER);
    }
}

void CBaseDialog::EnableDlgCtrl(UINT id, bool enable)
{
    CWnd* pWnd = GetDlgItem(id);
    if (pWnd != nullptr)
        pWnd->EnableWindow(enable);
}

void CBaseDialog::SetButtonIcon(UINT id, HICON hIcon)
{
    CWnd* dlgItem = GetDlgItem(id);
    CButton* btn = static_cast<CButton*>(dlgItem);
    if (btn != nullptr)
        btn->SetIcon(hIcon);
}

CRect CBaseDialog::GetControlRect(CWnd* pCtrl)
{
    if (pCtrl != nullptr)
    {
        CRect rect;
        pCtrl->GetWindowRect(rect);
        ScreenToClient(rect);
        return rect;
    }
    return CRect();
}

CRect CBaseDialog::GetControlRect(UINT id)
{
    CWnd* pCtrl = GetDlgItem(id);
    return GetControlRect(pCtrl);
}

void CBaseDialog::IterateControls(std::function<void(CWnd*)> func)
{
    func(this);
    IterateControls(this, func);
}

void CBaseDialog::RefreshCardLayout()
{
    if (m_hot_card_info_idx != -1)
    {
        m_hot_card_info_idx = -1;
        ModernUI::HideCategoryInfoTip();
    }
    if (GetSafeHwnd() != NULL)
        ModernUI::CollectVisibleGroupBoxes(m_hWnd, m_group_cards, static_cast<HFONT>(m_section_font.GetSafeHandle()));
}

void CBaseDialog::ApplyModernTheme(BOOL bRepaint)
{
    if (GetSafeHwnd() == NULL)
        return;

    const auto& pal = ModernUI::GetPalette();
    if (!m_custom_bg_color)
    {
        if (m_brBkgr.GetSafeHandle() != NULL)
            m_brBkgr.DeleteObject();
        m_brBkgr.CreateSolidBrush(pal.bg_window);
    }
    if (m_brCard.GetSafeHandle() != NULL)
        m_brCard.DeleteObject();
    m_brCard.CreateSolidBrush(pal.bg_card);

    if (m_brControl.GetSafeHandle() != NULL)
        m_brControl.DeleteObject();
    m_brControl.CreateSolidBrush(pal.bg_control);

    ModernUI::ApplyWindowTheme(m_hWnd, (GetStyle() & WS_CHILD) == 0);
    ModernUI::StyleDialogControls(m_hWnd, m_dpi);
    RefreshCardLayout();

    if (bRepaint)
    {
        RedrawWindow(nullptr, nullptr, RDW_INVALIDATE | RDW_ERASE | RDW_ALLCHILDREN | RDW_FRAME);
    }
}

static BOOL CALLBACK ThemeChildDialogsProc(HWND hChild, LPARAM)
{
    CWnd* pChild = CWnd::FromHandlePermanent(hChild);
    if (pChild != nullptr)
    {
        if (CBaseDialog* pDlg = dynamic_cast<CBaseDialog*>(pChild))
        {
            pDlg->ApplyModernTheme(TRUE);
        }
        else
        {
            wchar_t cls[64]{};
            ::GetClassNameW(hChild, cls, 64);
            if (_wcsicmp(cls, WC_TABCONTROLW) == 0)
                ::InvalidateRect(hChild, nullptr, FALSE);
        }
    }
    return TRUE;
}

void CBaseDialog::DoDataExchange(CDataExchange* pDX)
{
    CDialog::DoDataExchange(pDX);
}


BEGIN_MESSAGE_MAP(CBaseDialog, CDialog)
    ON_WM_DESTROY()
    ON_WM_GETMINMAXINFO()
    ON_WM_SIZE()
    ON_WM_SHOWWINDOW()
    ON_WM_ERASEBKGND()
    ON_WM_CTLCOLOR()
    ON_WM_DRAWITEM()
    ON_WM_MEASUREITEM()
    ON_WM_SETTINGCHANGE()
    ON_MESSAGE(WM_DWMCOLORIZATIONCOLORCHANGED, &CBaseDialog::OnDwmColorizationChanged)
    ON_WM_MOUSEMOVE()
    ON_MESSAGE(WM_MOUSELEAVE, &CBaseDialog::OnMouseLeave)
    ON_WM_ACTIVATE()
END_MESSAGE_MAP()


// CBaseDialog 消息处理程序


BOOL CBaseDialog::OnInitDialog()
{
    m_unique_hwnd[GetDialogName()] = m_hWnd;
    CDialog::OnInitDialog();

    // TODO:  在此添加额外的初始化

    //初始化字体
    CRect rect;
    GetWindowRect(rect);
    FontInfo font_info;
    font_info.name = theApp.m_str_table.GetLanguageInfo().default_font_name.c_str();
    font_info.size = 9;
    UINT dpi_x{}, dpi_y{};
    if (theApp.DPIFromRect(rect, &dpi_x, &dpi_y))
        m_dpi = dpi_x;

    font_info.Create(m_dlg_font, m_dpi);
    if (m_section_font.GetSafeHandle() != NULL)
        m_section_font.DeleteObject();
    LOGFONTW lf{};
    if (m_dlg_font.GetLogFont(&lf))
    {
        lf.lfWeight = FW_SEMIBOLD;
        m_section_font.CreateFontIndirectW(&lf);
    }

    //获取初始时窗口的大小
    if (m_min_size.cx <= 0 || m_min_size.cy <= 0)
    {
        CRect rect;
        GetWindowRect(rect);
        int base_dpi = (m_dpi > 0) ? m_dpi : theApp.GetDpi();
        m_min_size.cx = rect.Width() * 96 / base_dpi;
        m_min_size.cy = rect.Height() * 96 / base_dpi;
    }

    //载入设置
    LoadConfig();

    ModifyStyleEx(WS_EX_TOPMOST, 0);
    SetWindowPos(&wndNoTopMost, 0, 0, 0, 0, SWP_NOSIZE | SWP_NOMOVE | SWP_NOACTIVATE);       //取消置顶

    //处理对话框中的文本翻译 
    IterateControls([&](CWnd* pWnd) {
        //设置控件字体
        if (m_dlg_font.GetSafeHandle() != NULL)
            pWnd->SetFont(&m_dlg_font);
        //获取控件文本
        CString str;
        pWnd->GetWindowText(str);
        UINT id = pWnd->GetDlgCtrlID();
        if (str.Left(4) == _T("TXT_"))
        {
            ModernUI::RegisterGroupBoxTag(pWnd->GetSafeHwnd(), m_nDialogID, str.GetString());
            //设置控件文本
            const std::wstring& str_translated = theApp.m_str_table.LoadText(str.GetString());
            if (!str_translated.empty())
                pWnd->SetWindowTextW(str_translated.c_str());
        }
        //处理标准按钮
        else
        {
            if (id == IDOK)
                pWnd->SetWindowTextW(theApp.m_str_table.LoadText(TXT_OK).c_str());
            else if (id == IDCANCEL)
                pWnd->SetWindowTextW(theApp.m_str_table.LoadText(TXT_CANCEL).c_str());
            else if (id == IDCLOSE)
                pWnd->SetWindowTextW(theApp.m_str_table.LoadText(TXT_CLOSE).c_str());
        }
    });

    // 在还原窗口大小之前（当前窗口状态与资源一致），派生类执行控件文本初始化及调整控件排布
    // 与实际窗口大小相关的初始化（比如表格列宽）应在派生类的OnInitDialog进行
    m_pDC = GetDC();
    m_pDC->SelectObject(&m_dlg_font);
    bool rtn = InitializeControls();
    ReleaseDC(m_pDC);
    m_pDC = nullptr;
    // 如果更改了控件排布那么应当返回true以向布局管理器应用控件调整（重新加载动态布局设置）
    if (rtn)
        ReLoadLayoutResource();


    //初始化窗口大小
    if (m_window_size.cx > 0 && m_window_size.cy > 0)
    {
        int min_w = DPI(m_min_size.cx);
        int min_h = DPI(m_min_size.cy);
        int target_w = (m_min_size.cx > 0) ? (std::max)(static_cast<int>(m_window_size.cx), min_w) : m_window_size.cx;
        int target_h = (m_min_size.cy > 0) ? (std::max)(static_cast<int>(m_window_size.cy), min_h) : m_window_size.cy;
        SetWindowPos(nullptr, 0, 0, target_w, target_h, SWP_NOZORDER | SWP_NOMOVE);
    }

    ApplyModernTheme(FALSE);

    return TRUE;  // return TRUE unless you set the focus to a control
                  // 异常: OCX 属性页应返回 FALSE
}


void CBaseDialog::OnDestroy()
{
    if (m_hot_card_info_idx != -1)
    {
        m_hot_card_info_idx = -1;
        ModernUI::HideCategoryInfoTip();
    }
    CDialog::OnDestroy();

    // TODO: 在此处添加消息处理程序代码
    m_unique_hwnd[GetDialogName()] = NULL;
    SaveConfig();

    //当所有对话框关闭时重新设置主窗口置顶
    CTrafficMonitorDlg* pDlg = dynamic_cast<CTrafficMonitorDlg*>(theApp.m_pMainWnd);
    if (pDlg != nullptr && IsAllDialogClosed())
        pDlg->SetAlwaysOnTop();
}


void CBaseDialog::OnGetMinMaxInfo(MINMAXINFO* lpMMI)
{
    // TODO: 在此添加消息处理程序代码和/或调用默认值
    //限制窗口最小大小
    lpMMI->ptMinTrackSize.x = theApp.DPI(m_min_size.cx);		//设置最小宽度
    lpMMI->ptMinTrackSize.y = theApp.DPI(m_min_size.cy);		//设置最小高度

    CDialog::OnGetMinMaxInfo(lpMMI);
}


void CBaseDialog::OnSize(UINT nType, int cx, int cy)
{
    CDialog::OnSize(nType, cx, cy);

    // TODO: 在此处添加消息处理程序代码
    if (nType != SIZE_MAXIMIZED && nType != SIZE_MINIMIZED)
    {
        //m_window_width = cx;
        //m_window_hight = cy;
        CRect rect;
        GetWindowRect(&rect);
        m_window_size.cx = rect.Width();
        m_window_size.cy = rect.Height();
    }
    if (nType != SIZE_MINIMIZED)
    {
        RefreshCardLayout();
        if (!m_group_cards.empty())
            Invalidate(TRUE);
    }

}

void CBaseDialog::OnShowWindow(BOOL bShow, UINT nStatus)
{
    CDialog::OnShowWindow(bShow, nStatus);
    if (bShow)
    {
        RefreshCardLayout();
        Invalidate(TRUE);
    }
    else if (m_hot_card_info_idx != -1)
    {
        m_hot_card_info_idx = -1;
        ModernUI::HideCategoryInfoTip();
    }
}


INT_PTR CBaseDialog::DoModal()
{
    HWND unique_hwnd{ m_unique_hwnd[GetDialogName()] };
    if (unique_hwnd != NULL && !GetDialogName().IsEmpty())      ///如果对话框已存在，则显示已存在的对话框
    {
        ::ShowWindow(unique_hwnd, SW_RESTORE);
        ::SetForegroundWindow(unique_hwnd);
        return 0;
    }
    return CDialog::DoModal();
}


BOOL CBaseDialog::OnEraseBkgnd(CDC* pDC)
{
    ASSERT_VALID(pDC);
    CRect rectClient;
    GetClientRect(rectClient);

    if (!m_custom_bg_color)
    {
        ModernUI::PaintDialogBackground(m_hWnd, pDC, rectClient, m_group_cards,
            static_cast<HFONT>(m_section_font.GetSafeHandle()), m_dpi, m_hot_card_info_idx);
        return TRUE;
    }

    if (m_brBkgr.GetSafeHandle() != NULL)
    {
        pDC->FillRect(rectClient, &m_brBkgr);
        return TRUE;
    }
    return CDialog::OnEraseBkgnd(pDC);
}


HBRUSH CBaseDialog::OnCtlColor(CDC* pDC, CWnd* pWnd, UINT nCtlColor)
{
    if (!m_custom_bg_color && pWnd != nullptr)
    {
        const auto& pal = ModernUI::GetPalette();
        if (nCtlColor == CTLCOLOR_EDIT)
        {
            pDC->SetTextColor(pWnd->IsWindowEnabled() ? pal.text_primary : pal.text_disabled);
            pDC->SetBkColor(pal.bg_control);
            if (m_brControl.GetSafeHandle() != NULL)
                return (HBRUSH)m_brControl.GetSafeHandle();
        }
        else if (nCtlColor == CTLCOLOR_LISTBOX)
        {
            pDC->SetTextColor(pWnd->IsWindowEnabled() ? pal.text_primary : pal.text_disabled);
            pDC->SetBkColor(pal.bg_card);
            if (m_brCard.GetSafeHandle() != NULL)
                return (HBRUSH)m_brCard.GetSafeHandle();
        }
        else if (nCtlColor == CTLCOLOR_STATIC)
        {
            wchar_t szClass[64]{};
            ::GetClassNameW(pWnd->GetSafeHwnd(), szClass, 64);
            if (_wcsicmp(szClass, L"Edit") == 0)
            {
                pDC->SetTextColor(pWnd->IsWindowEnabled() ? pal.text_primary : pal.text_disabled);
                pDC->SetBkColor(pal.bg_control);
                if (m_brControl.GetSafeHandle() != NULL)
                    return (HBRUSH)m_brControl.GetSafeHandle();
            }
            else if (_wcsicmp(szClass, L"Button") == 0 ||
                     _wcsicmp(szClass, L"Static") == 0 ||
                     _wcsicmp(szClass, L"msctls_trackbar32") == 0 ||
                     _wcsicmp(szClass, L"SysLink") == 0)
            {
                bool insideCard = ModernUI::IsControlInsideCard(m_hWnd, pWnd->GetSafeHwnd(), m_group_cards);
                COLORREF bg = insideCard ? pal.bg_card : pal.bg_window;
                pDC->SetBkMode(TRANSPARENT);
                pDC->SetBkColor(bg);
                pDC->SetTextColor(pWnd->IsWindowEnabled() ? pal.text_primary : pal.text_disabled);
                if (insideCard && m_brCard.GetSafeHandle() != NULL)
                    return (HBRUSH)m_brCard.GetSafeHandle();
                if (m_brBkgr.GetSafeHandle() != NULL)
                    return (HBRUSH)m_brBkgr.GetSafeHandle();
            }
        }
    }

    // 修改窗口背景（CDialogEx）
    if (m_brBkgr.GetSafeHandle() != NULL)
    {
#define AFX_MAX_CLASS_NAME 255
#define AFX_STATIC_CLASS _T("Static")
#define AFX_BUTTON_CLASS _T("Button")
#define AFX_SLIDER_CLASS _T("msctls_trackbar32")    // 滑动条控件CSliderCtrl及其派生类
#define AFX_SYSLINK_CLASS _T("SysLink")             // 超链接控件CSysLink及其派生类

        if (nCtlColor == CTLCOLOR_STATIC)
        {
            TCHAR lpszClassName[AFX_MAX_CLASS_NAME + 1];

            ::GetClassName(pWnd->GetSafeHwnd(), lpszClassName, AFX_MAX_CLASS_NAME);
            CString strClass = lpszClassName;

            if (strClass == AFX_BUTTON_CLASS || strClass == AFX_STATIC_CLASS || strClass == AFX_SLIDER_CLASS || strClass == AFX_SYSLINK_CLASS)
            {
                pDC->SetBkMode(TRANSPARENT);

                if (m_brBkgr.GetSafeHandle() != NULL && IsAppThemed())
                {
                    return (HBRUSH)m_brBkgr.GetSafeHandle();
                }
                else
                {
                    return (HBRUSH)::GetStockObject(HOLLOW_BRUSH);
                }
            }
        }
    }

    return CDialog::OnCtlColor(pDC, pWnd, nCtlColor);
}

void CBaseDialog::OnMouseMove(UINT nFlags, CPoint point)
{
    if (!m_custom_bg_color && !m_group_cards.empty())
    {
        if (!m_tracking_mouse_leave)
        {
            TRACKMOUSEEVENT tme{};
            tme.cbSize = sizeof(tme);
            tme.dwFlags = TME_LEAVE;
            tme.hwndTrack = m_hWnd;
            if (TrackMouseEvent(&tme))
                m_tracking_mouse_leave = true;
        }

        int hitIdx = -1;
        const int hitPad = DPI(3);
        for (size_t i = 0; i < m_group_cards.size(); ++i)
        {
            if (m_group_cards[i].info_icon_rect.IsRectEmpty())
                continue;
            CRect rcHit = m_group_cards[i].info_icon_rect;
            rcHit.InflateRect(hitPad, hitPad);
            if (rcHit.PtInRect(point))
            {
                hitIdx = static_cast<int>(i);
                break;
            }
        }

        if (hitIdx != m_hot_card_info_idx)
        {
            const int prevIdx = m_hot_card_info_idx;
            m_hot_card_info_idx = hitIdx;
            if (prevIdx >= 0 && prevIdx < static_cast<int>(m_group_cards.size()))
            {
                CRect rcInv = m_group_cards[prevIdx].info_icon_rect;
                rcInv.InflateRect(2, 2);
                InvalidateRect(&rcInv, TRUE);
            }
            if (m_hot_card_info_idx >= 0)
            {
                CRect rcInv = m_group_cards[m_hot_card_info_idx].info_icon_rect;
                rcInv.InflateRect(2, 2);
                InvalidateRect(&rcInv, TRUE);
                ModernUI::ShowCategoryInfoTip(m_hWnd,
                    m_group_cards[m_hot_card_info_idx].info_icon_rect,
                    m_group_cards[m_hot_card_info_idx].info_text,
                    m_dpi);
            }
            else
            {
                ModernUI::HideCategoryInfoTip();
            }
        }
    }
    CDialog::OnMouseMove(nFlags, point);
}

LRESULT CBaseDialog::OnMouseLeave(WPARAM, LPARAM)
{
    m_tracking_mouse_leave = false;
    if (m_hot_card_info_idx != -1)
    {
        const int prevIdx = m_hot_card_info_idx;
        m_hot_card_info_idx = -1;
        if (prevIdx >= 0 && prevIdx < static_cast<int>(m_group_cards.size()))
        {
            CRect rcInv = m_group_cards[prevIdx].info_icon_rect;
            rcInv.InflateRect(2, 2);
            InvalidateRect(&rcInv, TRUE);
        }
        ModernUI::HideCategoryInfoTip();
    }
    return 0;
}

void CBaseDialog::OnActivate(UINT nState, CWnd* pWndOther, BOOL bMinimized)
{
    CDialog::OnActivate(nState, pWndOther, bMinimized);
    if (nState == WA_INACTIVE && m_hot_card_info_idx != -1)
    {
        m_hot_card_info_idx = -1;
        ModernUI::HideCategoryInfoTip();
        Invalidate(TRUE);
    }
}

void CBaseDialog::OnDrawItem(int nIDCtl, LPDRAWITEMSTRUCT lpDrawItemStruct)
{
    if (lpDrawItemStruct != nullptr && lpDrawItemStruct->CtlType == ODT_COMBOBOX)
    {
        ModernUI::DrawModernComboItem(lpDrawItemStruct);
        return;
    }
    CDialog::OnDrawItem(nIDCtl, lpDrawItemStruct);
}

void CBaseDialog::OnMeasureItem(int nIDCtl, LPMEASUREITEMSTRUCT lpMeasureItemStruct)
{
    if (lpMeasureItemStruct != nullptr && lpMeasureItemStruct->CtlType == ODT_COMBOBOX)
    {
        int dpi = (m_dpi > 0) ? m_dpi : theApp.GetDpi();
        lpMeasureItemStruct->itemHeight = ModernUI::ScaleDPI(16, dpi);
        return;
    }
    CDialog::OnMeasureItem(nIDCtl, lpMeasureItemStruct);
}

void CBaseDialog::OnSettingChange(UINT uFlags, LPCTSTR lpszSection)
{
    CDialog::OnSettingChange(uFlags, lpszSection);
    if (lpszSection != nullptr && _wcsicmp(lpszSection, L"ImmersiveColorSet") == 0)
    {
        ModernUI::RefreshThemeCache();
        ApplyModernTheme(TRUE);
        ::EnumChildWindows(m_hWnd, ThemeChildDialogsProc, 0);
    }
}

LRESULT CBaseDialog::OnDwmColorizationChanged(WPARAM, LPARAM)
{
    ModernUI::RefreshThemeCache();
    ApplyModernTheme(TRUE);
    ::EnumChildWindows(m_hWnd, ThemeChildDialogsProc, 0);
    return 0;
}
