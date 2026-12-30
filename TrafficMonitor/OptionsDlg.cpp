// OptionsDlg.cpp : 实现文件
//

#include "stdafx.h"
#include "TrafficMonitor.h"
#include "OptionsDlg.h"
#include "afxdialogex.h"
#include <algorithm>
#include <set>

static constexpr UINT IDC_OPTIONS_SEARCH_EDIT = 5001;
static constexpr UINT IDC_OPTIONS_SEARCH_LIST = 5002;
static constexpr int kMaxSearchResults = 10;

static CString CleanSearchLabel(const CString& raw)
{
    CString out;
    const int len = raw.GetLength();
    out.Preallocate(len);
    for (int i = 0; i < len; i++)
    {
        wchar_t ch = raw[i];
        if (ch == L'&')
        {
            if (i + 1 < len && raw[i + 1] == L'&')
            {
                out += L'&';
                i++;
            }
            continue;
        }
        if (ch == L'\r' || ch == L'\n')
            ch = L' ';
        out += ch;
    }
    out.Trim();
    while (out.GetLength() > 0 && (out[out.GetLength() - 1] == L':' || out[out.GetLength() - 1] == L'.'))
        out.Delete(out.GetLength() - 1);
    out.Trim();
    return out;
}

BEGIN_MESSAGE_MAP(CSearchResultListBox, CListBox)
    ON_WM_ERASEBKGND()
    ON_WM_MOUSEMOVE()
    ON_WM_LBUTTONUP()
END_MESSAGE_MAP()

BOOL CSearchResultListBox::OnEraseBkgnd(CDC* pDC)
{
    CRect rc;
    GetClientRect(&rc);
    pDC->FillSolidRect(&rc, ModernUI::GetPalette().bg_card);
    return TRUE;
}

void CSearchResultListBox::MeasureItem(LPMEASUREITEMSTRUCT lpMIS)
{
    if (lpMIS != nullptr)
        lpMIS->itemHeight = theApp.DPI(42);
}

void CSearchResultListBox::DrawItem(LPDRAWITEMSTRUCT lpDIS)
{
    if (lpDIS == nullptr || lpDIS->itemID == static_cast<UINT>(-1) || m_owner == nullptr)
        return;
    const int idx = static_cast<int>(lpDIS->itemID);
    if (idx < 0 || idx >= static_cast<int>(m_owner->m_search_matches.size()))
        return;

    const auto& entry = m_owner->m_search_index[m_owner->m_search_matches[idx]];
    const CString& tabName = m_owner->m_tab_names[entry.tab_index];
    const auto& pal = ModernUI::GetPalette();
    const int dpi = ModernUI::GetWindowDpi(m_hWnd);

    CDC dc;
    dc.Attach(lpDIS->hDC);
    CRect rc(lpDIS->rcItem);
    const bool selected = (lpDIS->itemState & ODS_SELECTED) != 0;
    const bool hot = (idx == m_hover_idx);
    dc.FillSolidRect(&rc, (selected || hot) ? pal.bg_tab_active : pal.bg_card);

    if (selected)
    {
        CRect rcBar(rc.left + ModernUI::ScaleDPI(2, dpi), rc.top + ModernUI::ScaleDPI(9, dpi),
            rc.left + ModernUI::ScaleDPI(5, dpi), rc.bottom - ModernUI::ScaleDPI(9, dpi));
        dc.FillSolidRect(&rcBar, pal.accent);
    }

    dc.SetBkMode(TRANSPARENT);
    CFont* pBase = m_owner->GetFont();
    CFont* pOld = pBase ? dc.SelectObject(pBase) : nullptr;
    const int padX = ModernUI::ScaleDPI(12, dpi);

    CRect rcTop(rc.left + padX, rc.top + ModernUI::ScaleDPI(4, dpi), rc.right - ModernUI::ScaleDPI(8, dpi), rc.top + rc.Height() / 2 + ModernUI::ScaleDPI(2, dpi));
    dc.SetTextColor(pal.text_primary);
    dc.DrawTextW(entry.label, &rcTop, DT_LEFT | DT_BOTTOM | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);

    CRect rcSub(rc.left + padX, rc.top + rc.Height() / 2 + ModernUI::ScaleDPI(2, dpi), rc.right - ModernUI::ScaleDPI(8, dpi), rc.bottom - ModernUI::ScaleDPI(3, dpi));
    dc.SetTextColor(pal.text_secondary);
    dc.DrawTextW(tabName, &rcSub, DT_LEFT | DT_TOP | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);

    if (pOld)
        dc.SelectObject(pOld);
    dc.Detach();
}

void CSearchResultListBox::OnMouseMove(UINT nFlags, CPoint point)
{
    BOOL outside = FALSE;
    UINT item = ItemFromPoint(point, outside);
    int newIdx = outside ? -1 : static_cast<int>(item);
    if (newIdx != m_hover_idx)
    {
        m_hover_idx = newIdx;
        if (newIdx >= 0)
            SetCurSel(newIdx);
        Invalidate(FALSE);
    }
    CListBox::OnMouseMove(nFlags, point);
}

void CSearchResultListBox::OnLButtonUp(UINT nFlags, CPoint point)
{
    BOOL outside = FALSE;
    UINT item = ItemFromPoint(point, outside);
    CListBox::OnLButtonUp(nFlags, point);
    if (!outside && m_owner != nullptr)
        m_owner->NavigateToSearchResult(static_cast<int>(item));
}

// COptionsDlg 对话框

IMPLEMENT_DYNAMIC(COptionsDlg, CBaseDialog)

COptionsDlg::COptionsDlg(int tab, CWnd* pParent /*=NULL*/)
    : CBaseDialog(IDD_OPTIONS_DIALOG, pParent), m_tab_selected{ tab }
{
    SetRememberDlgSize(false);
}

COptionsDlg::~COptionsDlg()
{
    if (m_sidebar_icon != nullptr)
    {
        ::DestroyIcon(m_sidebar_icon);
        m_sidebar_icon = nullptr;
    }
}

CString COptionsDlg::GetDialogName() const
{
    return OPTION_DLG_NAME;
}

void COptionsDlg::DoDataExchange(CDataExchange* pDX)
{
    CBaseDialog::DoDataExchange(pDX);
    DDX_Control(pDX, IDC_TAB1, m_tab);
}


BEGIN_MESSAGE_MAP(COptionsDlg, CBaseDialog)
    ON_WM_SIZE()
    ON_BN_CLICKED(IDC_APPLY_BUTTON, &COptionsDlg::OnBnClickedApplyButton)
    ON_EN_CHANGE(IDC_OPTIONS_SEARCH_EDIT, &COptionsDlg::OnEnChangeSearchEdit)
    ON_EN_SETFOCUS(IDC_OPTIONS_SEARCH_EDIT, &COptionsDlg::OnEnSetFocusSearchEdit)
    ON_EN_KILLFOCUS(IDC_OPTIONS_SEARCH_EDIT, &COptionsDlg::OnEnKillFocusSearchEdit)
END_MESSAGE_MAP()


// COptionsDlg 消息处理程序


BOOL COptionsDlg::OnInitDialog()
{
    CBaseDialog::OnInitDialog();

    // TODO:  在此添加额外的初始化
    SetIcon(theApp.GetMenuIcon(IDI_SETTINGS), FALSE);       // 设置小图标

    // Enable Windows 11 Settings style left sidebar navigation
    m_tab.SetSidebarMode(true);
    const int logoSz = theApp.DPI(40);
    m_sidebar_icon = static_cast<HICON>(::LoadImageW(AfxGetInstanceHandle(), MAKEINTRESOURCEW(IDR_MAINFRAME), IMAGE_ICON, logoSz, logoSz, LR_DEFAULTCOLOR));
    m_tab.SetSidebarHeader(APP_NAME, CString(L"v") + VERSION, m_sidebar_icon);

    // Lock Option Settings window to a fixed non-resizable size
    ModifyStyle(WS_THICKFRAME | WS_MAXIMIZEBOX, 0, SWP_FRAMECHANGED);

    // Ensure dialog is wide enough for sidebar + pane and tall enough for top search bar + page title
    CRect rcWnd;
    GetWindowRect(&rcWnd);
    const int minSidebarDlgW = theApp.DPI(940);
    const int newW = (rcWnd.Width() < minSidebarDlgW) ? minSidebarDlgW : rcWnd.Width();
    int newH = rcWnd.Height() + theApp.DPI(42);
    int newX = rcWnd.left - (newW - rcWnd.Width()) / 2;
    int newY = rcWnd.top - theApp.DPI(21);
    MONITORINFO mi{ sizeof(mi) };
    if (::GetMonitorInfoW(::MonitorFromWindow(m_hWnd, MONITOR_DEFAULTTONEAREST), &mi))
    {
        if (newH > mi.rcWork.bottom - mi.rcWork.top)
            newH = mi.rcWork.bottom - mi.rcWork.top;
        if (newX + newW > mi.rcWork.right)
            newX = mi.rcWork.right - newW;
        if (newX < mi.rcWork.left)
            newX = mi.rcWork.left;
        if (newY + newH > mi.rcWork.bottom)
            newY = mi.rcWork.bottom - newH;
        if (newY < mi.rcWork.top)
            newY = mi.rcWork.top;
    }
    SetWindowPos(nullptr, newX, newY, newW, newH, SWP_NOZORDER | SWP_NOACTIVATE);

    //创建子对话框
    m_tab1_dlg.Create(IDD_MAIN_WND_SETTINGS_DIALOG, &m_tab);
    m_tab2_dlg.Create(IDD_TASKBAR_SETTINGS_DIALOG, &m_tab);
    m_tab3_dlg.Create(IDD_GENERAL_SETTINGS_DIALOG, &m_tab);

    //保存唯一子对话框（用于 OnSettingsApplied / OnOK / OnCancel）
    m_tab_vect.push_back(&m_tab1_dlg);
    m_tab_vect.push_back(&m_tab2_dlg);
    m_tab_vect.push_back(&m_tab3_dlg);

    // 6-tab Windows 11 Settings mapping backed by the 3 existing dialogs
    m_tab_pages = {
        { &m_tab1_dlg, 0 }, // Floating Window
        { &m_tab2_dlg, 0 }, // Taskbar
        { &m_tab2_dlg, 1 }, // Graphs & Rendering
        { &m_tab3_dlg, 0 }, // Monitoring
        { &m_tab3_dlg, 1 }, // Alerts
        { &m_tab3_dlg, 2 }  // General
    };
    m_tab_height.assign(m_tab_pages.size(), 0);

    //添加对话框标签
    m_tab_names = {
        L"Floating Window",
        L"Taskbar",
        L"Graphs & Rendering",
        L"Monitoring",
        L"Alerts",
        L"General"
    };
    for (size_t i = 0; i < m_tab_names.size(); i++)
        m_tab.AddWindow(m_tab_pages[i].dlg, m_tab_names[i]);

    //为每个标签添加图标
    CImageList ImageList;
    ImageList.Create(theApp.DPI(16), theApp.DPI(16), ILC_COLOR32 | ILC_MASK, 6, 2);
    ImageList.Add(theApp.GetMenuIcon(IDI_MAIN_WINDOW));
    ImageList.Add(theApp.GetMenuIcon(IDI_TASKBAR_WINDOW));
    ImageList.Add(theApp.GetMenuIcon(IDI_STATISTICS));
    ImageList.Add(theApp.GetMenuIcon(IDI_TASK_MANAGER));
    ImageList.Add(theApp.GetMenuIcon(IDI_NOTIFY));
    ImageList.Add(theApp.GetMenuIcon(IDI_SETTINGS));
    m_tab.SetImageList(&ImageList);
    ImageList.Detach();

    m_tab.AdjustTabWindowSize();

    // Capture layout snapshots AFTER dialogs reach their final fixed width,
    // and disable CMFCDynamicLayout so page switches never double-scale controls.
    m_tab1_dlg.InitPageLayout();
    m_tab2_dlg.InitPageLayout();
    m_tab3_dlg.InitPageLayout();

    m_tab.SetOnTabChanged([this](int tabIndex, CWnd*) {
        if (tabIndex >= 0 && tabIndex < static_cast<int>(m_tab_pages.size()))
        {
            auto& entry = m_tab_pages[tabIndex];
            int h = entry.dlg->ShowPage(entry.page);
            m_tab_height[tabIndex] = h;
            entry.dlg->SetScrollbarInfo(m_tab.m_tab_rect.Height(), h);
        }
    });

    //设置默认选中的标签
    if (m_tab_selected < 0 || m_tab_selected >= m_tab.GetItemCount())
        m_tab_selected = 0;
    m_tab.SetCurTab(m_tab_selected);

    InitSearchControls();

    // Keep focus on sidebar rail so first input/checkbox isn't auto-highlighted on open.
    return FALSE;  // return TRUE unless you set the focus to a control
                  // 异常: OCX 属性页应返回 FALSE
}


void COptionsDlg::OnOK()
{
    // TODO: 在此添加专用代码和/或调用基类
    m_tab1_dlg.OnOK();
    m_tab2_dlg.OnOK();
    m_tab3_dlg.OnOK();

    CBaseDialog::OnOK();
}


void COptionsDlg::OnSize(UINT nType, int cx, int cy)
{
    CBaseDialog::OnSize(nType, cx, cy);

    // TODO: 在此处添加消息处理程序代码
    if (nType != SIZE_MINIMIZED)
    {
        int cur = m_tab.GetCurSel();
        if (cur >= 0 && cur < static_cast<int>(m_tab_pages.size()))
        {
            auto& entry = m_tab_pages[cur];
            entry.dlg->SetScrollbarInfo(m_tab.m_tab_rect.Height(), m_tab_height[cur]);
        }
    }
}


void COptionsDlg::OnCancel()
{
    // TODO: 在此添加专用代码和/或调用基类
    m_tab3_dlg.OnCancel();

    CBaseDialog::OnCancel();
}


void COptionsDlg::OnBnClickedApplyButton()
{
    m_tab2_dlg.SaveColorSettingToDefaultStyle();
    ::SendMessage(theApp.m_pMainWnd->GetSafeHwnd(), WM_SETTINGS_APPLIED, (WPARAM)this, 0);
    for (size_t i = 0; i < m_tab_vect.size(); i++)
    {
        m_tab_vect[i]->OnSettingsApplied();
    }
}

void COptionsDlg::InitSearchControls()
{
    m_tab.ModifyStyle(0, WS_CLIPSIBLINGS);

    CRect rcTab;
    m_tab.GetWindowRect(&rcTab);
    ScreenToClient(&rcTab);

    const int searchLeft = rcTab.left + theApp.DPI(204) + theApp.DPI(18);
    const int maxSearchW = (std::max)(theApp.DPI(180), static_cast<int>(rcTab.right - searchLeft - theApp.DPI(16)));
    const int searchW = (std::min)(theApp.DPI(360), maxSearchW);
    const int searchH = theApp.DPI(26);
    const int searchRight = searchLeft + searchW;
    const int searchTop = rcTab.top + theApp.DPI(10);

    m_search_edit.Create(WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS | ES_AUTOHSCROLL,
        CRect(searchLeft, searchTop, searchRight, searchTop + searchH), this, IDC_OPTIONS_SEARCH_EDIT);
    m_search_edit.SetFont(GetFont());
    m_search_edit.SendMessage(EM_SETCUEBANNER, TRUE, reinterpret_cast<LPARAM>(L"Find a setting"));
    m_search_edit.SendMessage(EM_SETMARGINS, EC_LEFTMARGIN | EC_RIGHTMARGIN, MAKELPARAM(theApp.DPI(8), theApp.DPI(8)));
    m_search_edit.SetWindowPos(&wndTop, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);

    m_search_list.m_owner = this;
    m_search_list.Create(WS_CHILD | WS_BORDER | WS_VSCROLL | WS_CLIPSIBLINGS | LBS_OWNERDRAWFIXED | LBS_HASSTRINGS | LBS_NOTIFY | LBS_NOINTEGRALHEIGHT,
        CRect(searchLeft, searchTop + searchH + theApp.DPI(4), searchLeft + searchW, searchTop + searchH + theApp.DPI(200)),
        this, IDC_OPTIONS_SEARCH_LIST);
    m_search_list.SetFont(GetFont());
    m_search_list.SetItemHeight(0, theApp.DPI(42));
    m_search_list.SetWindowPos(&wndTop, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);

    ModernUI::StyleDialogControls(m_hWnd, ModernUI::GetWindowDpi(m_hWnd));
    m_tab.SetFocus();
}

void COptionsDlg::BuildSearchIndex()
{
    if (m_search_indexed)
        return;
    m_search_indexed = true;
    m_search_index.clear();

    std::set<std::pair<int, std::wstring>> seen;
    std::vector<HWND> ctrls;
    for (int tabIdx = 0; tabIdx < static_cast<int>(m_tab_pages.size()); tabIdx++)
    {
        auto& entry = m_tab_pages[tabIdx];
        ctrls.clear();
        entry.dlg->GetPageControls(entry.page, ctrls);

        for (HWND hCtrl : ctrls)
        {
            if (!::IsWindow(hCtrl))
                continue;
            wchar_t cls[32]{};
            ::GetClassNameW(hCtrl, cls, 32);
            if (_wcsicmp(cls, L"Button") != 0 && _wcsicmp(cls, L"Static") != 0)
                continue;

            int len = ::GetWindowTextLengthW(hCtrl);
            if (len < 2 || len > 160)
                continue;
            CString raw;
            ::GetWindowTextW(hCtrl, raw.GetBuffer(len + 1), len + 1);
            raw.ReleaseBuffer();

            CString label = CleanSearchLabel(raw);
            if (label.GetLength() < 2)
                continue;

            // Skip generic short unit suffixes or placeholder symbols
            CString lower = label;
            lower.MakeLower();
            if (lower == L"pixels" || lower == L"characters" || lower == L"ms")
                continue;

            auto key = std::make_pair(tabIdx, std::wstring(lower.GetString()));
            if (!seen.insert(key).second)
                continue;

            m_search_index.push_back({ label, lower, tabIdx, entry.dlg, hCtrl });
        }
    }
}

void COptionsDlg::UpdateSearchResults()
{
    if (m_updating_search)
        return;

    CString query;
    m_search_edit.GetWindowTextW(query);
    query.Trim();
    if (query.IsEmpty())
    {
        HideSearchResults();
        return;
    }

    BuildSearchIndex();
    query.MakeLower();

    m_search_matches.clear();
    for (int i = 0; i < static_cast<int>(m_search_index.size()) && static_cast<int>(m_search_matches.size()) < kMaxSearchResults; i++)
    {
        const auto& item = m_search_index[i];
        CString tabLower = m_tab_names[item.tab_index];
        tabLower.MakeLower();
        if (item.label_lower.Find(query) >= 0 || tabLower.Find(query) >= 0)
            m_search_matches.push_back(i);
    }

    m_search_list.SetRedraw(FALSE);
    m_search_list.ResetContent();
    m_search_list.m_hover_idx = -1;
    for (int matchIdx : m_search_matches)
        m_search_list.AddString(m_search_index[matchIdx].label);
    m_search_list.SetRedraw(TRUE);

    if (m_search_matches.empty())
    {
        m_search_list.ShowWindow(SW_HIDE);
        return;
    }

    m_search_list.SetCurSel(0);
    CRect rcEdit;
    m_search_edit.GetWindowRect(&rcEdit);
    ScreenToClient(&rcEdit);
    const int listW = (std::max)(static_cast<int>(rcEdit.Width()), theApp.DPI(360));
    const int visRows = (std::min)(static_cast<int>(m_search_matches.size()), 7);
    const int listH = visRows * theApp.DPI(42) + 2;
    m_search_list.SetWindowPos(&wndTop, rcEdit.left, rcEdit.bottom + theApp.DPI(4), listW, listH, SWP_SHOWWINDOW | SWP_NOACTIVATE);
    m_search_list.Invalidate(TRUE);
}

void COptionsDlg::HideSearchResults()
{
    if (m_search_list.GetSafeHwnd() != NULL && m_search_list.IsWindowVisible())
        m_search_list.ShowWindow(SW_HIDE);
}

void COptionsDlg::NavigateToSearchResult(int listIdx)
{
    if (listIdx < 0 || listIdx >= static_cast<int>(m_search_matches.size()))
        return;

    const auto entry = m_search_index[m_search_matches[listIdx]];
    m_updating_search = true;
    m_search_edit.SetWindowTextW(L"");
    m_updating_search = false;
    HideSearchResults();

    m_tab.SetCurTab(entry.tab_index);
    if (entry.dlg != nullptr && ::IsWindow(entry.ctrl_hwnd))
    {
        entry.dlg->ScrollControlIntoView(entry.ctrl_hwnd);
        wchar_t cls[32]{};
        ::GetClassNameW(entry.ctrl_hwnd, cls, 32);
        const bool isGroup = (_wcsicmp(cls, L"Button") == 0) && ((::GetWindowLongPtrW(entry.ctrl_hwnd, GWL_STYLE) & BS_TYPEMASK) == BS_GROUPBOX);
        if (!isGroup && _wcsicmp(cls, L"Static") != 0 && ::IsWindowEnabled(entry.ctrl_hwnd))
            ::SetFocus(entry.ctrl_hwnd);
    }
}

void COptionsDlg::OnEnChangeSearchEdit()
{
    UpdateSearchResults();
}

void COptionsDlg::OnEnSetFocusSearchEdit()
{
    BuildSearchIndex();
    UpdateSearchResults();
}

void COptionsDlg::OnEnKillFocusSearchEdit()
{
    if (m_search_list.GetSafeHwnd() == NULL || !m_search_list.IsWindowVisible())
        return;
    CPoint pt;
    if (::GetCursorPos(&pt))
    {
        CRect rcList;
        m_search_list.GetWindowRect(&rcList);
        if (rcList.PtInRect(pt))
            return;
    }
    HideSearchResults();
}

BOOL COptionsDlg::PreTranslateMessage(MSG* pMsg)
{
    if (pMsg->message == WM_KEYDOWN)
    {
        if (pMsg->wParam == 'F' && (::GetKeyState(VK_CONTROL) & 0x8000) != 0)
        {
            if (m_search_edit.GetSafeHwnd() != NULL)
            {
                m_search_edit.SetFocus();
                m_search_edit.SetSel(0, -1);
                return TRUE;
            }
        }
        if (::GetFocus() == m_search_edit.GetSafeHwnd())
        {
            const bool listVis = (m_search_list.GetSafeHwnd() != NULL && m_search_list.IsWindowVisible());
            if (pMsg->wParam == VK_ESCAPE)
            {
                CString txt;
                m_search_edit.GetWindowTextW(txt);
                if (listVis || !txt.IsEmpty())
                {
                    m_updating_search = true;
                    m_search_edit.SetWindowTextW(L"");
                    m_updating_search = false;
                    HideSearchResults();
                    m_tab.SetFocus();
                    return TRUE;
                }
            }
            if (listVis && !m_search_matches.empty())
            {
                int cur = m_search_list.GetCurSel();
                if (cur < 0) cur = 0;
                if (pMsg->wParam == VK_DOWN)
                {
                    cur = (cur + 1) % static_cast<int>(m_search_matches.size());
                    m_search_list.SetCurSel(cur);
                    return TRUE;
                }
                if (pMsg->wParam == VK_UP)
                {
                    cur = (cur - 1 + static_cast<int>(m_search_matches.size())) % static_cast<int>(m_search_matches.size());
                    m_search_list.SetCurSel(cur);
                    return TRUE;
                }
                if (pMsg->wParam == VK_RETURN)
                {
                    NavigateToSearchResult(cur);
                    return TRUE;
                }
            }
        }
    }
    return CBaseDialog::PreTranslateMessage(pMsg);
}
