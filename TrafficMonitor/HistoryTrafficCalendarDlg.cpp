// HistoryTrafficCalendarDlg.cpp: 实现文件
//

#include "stdafx.h"
#include "TrafficMonitor.h"
#include "HistoryTrafficCalendarDlg.h"
#include "afxdialogex.h"
#include "ModernUIHelper.h"
#include <gdiplus.h>
#include <algorithm>


// CHistoryTrafficCalendarDlg 对话框

IMPLEMENT_DYNAMIC(CHistoryTrafficCalendarDlg, CTabDlg)

CHistoryTrafficCalendarDlg::CHistoryTrafficCalendarDlg(deque<HistoryTraffic>& history_traffics, CWnd* pParent /*=nullptr*/)
    : CTabDlg(IDD_HISTORY_TRAFFIC_CALENDAR_DIALOG, pParent), m_history_traffics(history_traffics)
{

}

CHistoryTrafficCalendarDlg::~CHistoryTrafficCalendarDlg()
{
}

void CHistoryTrafficCalendarDlg::SetDayTraffic()
{
    for (int i{}; i < CALENDAR_HEIGHT; i++)
    {
        for (int j{}; j < CALENDAR_WIDTH; j++)
        {
            HistoryTraffic history_traffic;
            history_traffic.year = m_year;
            history_traffic.month = m_month;
            history_traffic.day = m_calendar[i][j].day;
            //使用二分法查找日历中每一个日期的流量
            if (history_traffic.day > 0)
            {
                if (std::binary_search(m_history_traffics.begin(), m_history_traffics.end(), history_traffic, HistoryTraffic::DateGreater))
                {
                    auto iter = std::lower_bound(m_history_traffics.begin(), m_history_traffics.end(), history_traffic, HistoryTraffic::DateGreater);
                    if (iter != m_history_traffics.end())
                    {
                        m_calendar[i][j].up_traffic = iter->up_kBytes;
                        m_calendar[i][j].down_traffic = iter->down_kBytes;
                        m_calendar[i][j].mixed = iter->mixed;

                    }
                }
            }
        }
    }
}

void CHistoryTrafficCalendarDlg::MonthSelectChanged()
{
    CCalendarHelper::GetCalendar(m_year, m_month, m_calendar, theApp.m_cfg_data.m_sunday_first);
    SetDayTraffic();
    CalculateMonthTotalTraffic();
    InvalidateRect(m_draw_rect);
}

void CHistoryTrafficCalendarDlg::CalculateMonthTotalTraffic()
{
    m_month_total_upload = 0;
    m_month_total_download = 0;
    for (int i{}; i < CALENDAR_HEIGHT; i++)
    {
        for (int j{}; j < CALENDAR_WIDTH; j++)
        {
            m_month_total_upload += m_calendar[i][j].up_traffic;
            m_month_total_download += m_calendar[i][j].down_traffic;
        }
    }
}

void CHistoryTrafficCalendarDlg::SetComboSel()
{
    int cnt{};
    int year_selected;
    for (int i{ m_year_max }; i >= m_year_min; i--)
    {
        if (i == m_year)
            year_selected = cnt;
        cnt++;
    }
    m_year_combo.SetCurSel(year_selected);
    m_month_combo.SetCurSel(m_month - 1);
}

void CHistoryTrafficCalendarDlg::DoDataExchange(CDataExchange* pDX)
{
    CTabDlg::DoDataExchange(pDX);
    DDX_Control(pDX, IDC_YEAR_COMBO, m_year_combo);
    DDX_Control(pDX, IDC_MONTH_COMBO, m_month_combo);
}


bool CHistoryTrafficCalendarDlg::IsWeekend(int index)
{
    if (theApp.m_cfg_data.m_sunday_first)
        return (index == 0 || index == 6);
    else
        return (index == 5 || index == 6);
}

CString CHistoryTrafficCalendarDlg::GetWeekdayString(int index)
{
    if (!theApp.m_cfg_data.m_sunday_first)
    {
        index++;
        if (index > 6)
            index = 0;
    }
    switch (index)
    {
    case 0:
        return CCommon::LoadText(IDS_SUNDAY);
    case 1:
        return CCommon::LoadText(IDS_MONDAY);
    case 2:
        return CCommon::LoadText(IDS_TUESDAY);
    case 3:
        return CCommon::LoadText(IDS_WEDNESDAY);
    case 4:
        return CCommon::LoadText(IDS_THURSDAY);
    case 5:
        return CCommon::LoadText(IDS_FRIDAY);
    case 6:
        return CCommon::LoadText(IDS_SATURDAY);
    }
    return CString();
}

BEGIN_MESSAGE_MAP(CHistoryTrafficCalendarDlg, CTabDlg)
    ON_WM_PAINT()
    ON_CBN_SELCHANGE(IDC_YEAR_COMBO, &CHistoryTrafficCalendarDlg::OnCbnSelchangeYearCombo)
    ON_CBN_SELCHANGE(IDC_MONTH_COMBO, &CHistoryTrafficCalendarDlg::OnCbnSelchangeMonthCombo)
    ON_WM_MOUSEMOVE()
    ON_BN_CLICKED(IDC_PREVIOUS_BUTTON, &CHistoryTrafficCalendarDlg::OnBnClickedPreviousButton)
    ON_BN_CLICKED(IDC_NEXT_BUTTON, &CHistoryTrafficCalendarDlg::OnBnClickedNextButton)
    ON_WM_MOUSEWHEEL()
    ON_BN_CLICKED(IDC_MENU_BUTTON, &CHistoryTrafficCalendarDlg::OnBnClickedMenuButton)
    ON_WM_INITMENU()
    ON_COMMAND(ID_FIRST_DAY_OF_WEEK_SUNDAY, &CHistoryTrafficCalendarDlg::OnFirstDayOfWeekSunday)
    ON_COMMAND(ID_FIRST_DAY_OF_WEEK_MONDAY, &CHistoryTrafficCalendarDlg::OnFirstDayOfWeekMonday)
    ON_COMMAND(ID_CALENDAR_JUMP_TO_TODAY, &CHistoryTrafficCalendarDlg::OnCalendarJumpToToday)
END_MESSAGE_MAP()


// CHistoryTrafficCalendarDlg 消息处理程序


BOOL CHistoryTrafficCalendarDlg::OnInitDialog()
{
    CTabDlg::OnInitDialog();

    // TODO:  在此添加额外的初始化
    m_year = m_history_traffics[0].year;
    m_month = m_history_traffics[0].month;
    CCalendarHelper::GetCalendar(m_year, m_month, m_calendar, theApp.m_cfg_data.m_sunday_first);
    SetDayTraffic();
    CalculateMonthTotalTraffic();

    //初始化Combo Box
    m_year_max = m_history_traffics[0].year;
    m_year_min = m_history_traffics.back().year;
    for (int i{ m_year_max }; i >= m_year_min; i--)
    {
        m_year_combo.AddString(CCommon::IntToString(i));
    }
    m_year_combo.SetCurSel(0);
    for (int i{ 1 }; i <= 12; i++)
    {
        m_month_combo.AddString(CCommon::IntToString(i));
    }
    m_month_combo.SetCurSel(m_month - 1);

    //初始化鼠标提示
    m_tool_tips.Create(this, TTS_ALWAYSTIP | TTS_NOPREFIX);
    m_tool_tips.SetMaxTipWidth(800);        //为鼠标提示设置一个最大宽度，以允许其换行
    m_tool_tips.AddTool(this, _T(""));

    CCommon::LoadMenuResource(m_menu, IDR_HISTORY_TRAFFIC_MENU);

    return TRUE;  // return TRUE unless you set the focus to a control
                  // 异常: OCX 属性页应返回 FALSE
}


void CHistoryTrafficCalendarDlg::OnPaint()
{
    CPaintDC dc(this);
    CRect wndRect;
    GetWindowRect(wndRect);
    const auto& pal = ModernUI::GetPalette();
    int dpi = ModernUI::GetWindowDpi(m_hWnd);

    const int width = theApp.DPI(42);
    const int height = theApp.DPI(32);
    const int gap = theApp.DPI(3);
    m_draw_rect.left = m_start_x;
    m_draw_rect.top = m_start_y;
    m_draw_rect.right = (std::max)(static_cast<int>(m_draw_rect.left + CALENDAR_WIDTH * width + theApp.DPI(150)), static_cast<int>(wndRect.Width() - m_start_x));
    m_draw_rect.bottom = m_draw_rect.top + ((CALENDAR_HEIGHT + 2) * height) + theApp.DPI(48);

    CDrawDoubleBuffer draw_double_buffer(&dc, m_draw_rect);
    CDC* pMemDC = draw_double_buffer.GetMemDC();
    CDrawCommon draw;
    draw.Create(pMemDC, this);
    pMemDC->FillSolidRect(CRect(0, 0, m_draw_rect.Width(), m_draw_rect.Height()), pal.bg_window);

    Gdiplus::Graphics g(pMemDC->GetSafeHdc());
    g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
    g.SetPixelOffsetMode(Gdiplus::PixelOffsetModeDefault);

    auto addRounded = [](Gdiplus::GraphicsPath& path, float x, float y, float w, float h, float r) {
        float d = (std::min)(r * 2.0f, (std::min)(w, h));
        if (d <= 0.5f) { path.AddRectangle(Gdiplus::RectF(x, y, w, h)); return; }
        path.AddArc(x, y, d, d, 180.0f, 90.0f);
        path.AddArc(x + w - d, y, d, d, 270.0f, 90.0f);
        path.AddArc(x + w - d, y + h - d, d, d, 0.0f, 90.0f);
        path.AddArc(x, y + h - d, d, d, 90.0f, 90.0f);
        path.CloseFigure();
    };
    auto toGdip = [](COLORREF cr, BYTE a = 255) {
        return Gdiplus::Color(a, GetRValue(cr), GetGValue(cr), GetBValue(cr));
    };

    const float dayRadius = static_cast<float>(theApp.DPI(5));
    const COLORREF weekendTint = pal.is_dark ? RGB(220, 95, 95) : RGB(196, 54, 54);
    const COLORREF weekdayHdrBg = pal.is_dark ? pal.bg_card_alt : ModernUI::BlendColor(pal.bg_card, pal.accent, 0.14);
    const COLORREF weekendHdrBg = pal.is_dark ? RGB(68, 38, 40) : RGB(253, 232, 232);

    // Weekday headers
    for (int i{}; i < CALENDAR_WIDTH; i++)
    {
        CRect hdrRect(i * width + gap / 2, 0, (i + 1) * width - gap / 2, height - theApp.DPI(4));
        Gdiplus::GraphicsPath hdrPath;
        addRounded(hdrPath, static_cast<float>(hdrRect.left), static_cast<float>(hdrRect.top),
            static_cast<float>(hdrRect.Width() - 1), static_cast<float>(hdrRect.Height() - 1), dayRadius);
        COLORREF bg = IsWeekend(i) ? weekendHdrBg : weekdayHdrBg;
        Gdiplus::SolidBrush br(toGdip(bg));
        g.FillPath(&br, &hdrPath);
        Gdiplus::Pen pen(toGdip(pal.border_subtle), 1.0f);
        g.DrawPath(&pen, &hdrPath);

        CString str = GetWeekdayString(i);
        pMemDC->SetBkMode(TRANSPARENT);
        pMemDC->SetTextColor(IsWeekend(i) ? weekendTint : pal.text_primary);
        CFont* pOldFont = pMemDC->SelectObject(GetFont());
        pMemDC->DrawTextW(str, &hdrRect, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        if (pOldFont) pMemDC->SelectObject(pOldFont);
    }

    // Calendar day tiles
    for (int i{}; i < CALENDAR_HEIGHT; i++)
    {
        for (int j{}; j < CALENDAR_WIDTH; j++)
        {
            CRect cellRect(j * width + gap / 2, height + i * height + gap / 2,
                (j + 1) * width - gap / 2, height + (i + 1) * height - gap / 2);
            m_calendar[i][j].rect = cellRect;

            const bool hasDay = (m_calendar[i][j].day != 0);
            const bool isToday = hasDay && !m_history_traffics.empty() && (m_year == m_history_traffics[0].year && m_month == m_history_traffics[0].month && m_calendar[i][j].day == m_history_traffics[0].day);
            COLORREF tileBg = !hasDay
                ? pal.bg_window
                : (IsWeekend(j) ? (pal.is_dark ? RGB(48, 38, 40) : RGB(254, 245, 245)) : pal.bg_card);

            if (hasDay)
            {
                Gdiplus::GraphicsPath tilePath;
                addRounded(tilePath, static_cast<float>(cellRect.left), static_cast<float>(cellRect.top),
                    static_cast<float>(cellRect.Width() - 1), static_cast<float>(cellRect.Height() - 1), dayRadius);
                Gdiplus::SolidBrush tileBr(toGdip(tileBg));
                g.FillPath(&tileBr, &tilePath);
                Gdiplus::Pen borderPen(toGdip(isToday ? pal.accent : pal.border_subtle), isToday ? 1.8f : 1.0f);
                g.DrawPath(&borderPen, &tilePath);

                CRect day_rect = cellRect;
                day_rect.top += theApp.DPI(2);
                day_rect.bottom = cellRect.top + cellRect.Height() / 2 + theApp.DPI(1);
                pMemDC->SetBkMode(TRANSPARENT);
                pMemDC->SetTextColor(isToday ? pal.accent : (IsWeekend(j) ? weekendTint : pal.text_primary));
                CFont* pOldFont = pMemDC->SelectObject(GetFont());
                pMemDC->DrawTextW(CCommon::IntToString(m_calendar[i][j].day), &day_rect, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
                if (pOldFont) pMemDC->SelectObject(pOldFont);
            }

            if (m_calendar[i][j].traffic() > 0)
            {
                COLORREF color;
                if (m_calendar[i][j].traffic() < 1024 * 1024)
                    color = TRAFFIC_COLOR_BLUE;
                else if (m_calendar[i][j].traffic() < 10 * 1024 * 1024)
                    color = TRAFFIC_COLOR_GREEN;
                else if (m_calendar[i][j].traffic() < 100 * 1024 * 1024)
                    color = TRAFFIC_COLOR_YELLOE;
                else if (m_calendar[i][j].traffic() < 1024 * 1024 * 1024)
                    color = TRAFFIC_COLOR_RED;
                else
                    color = TRAFFIC_COLOR_DARK_RED;

                int barW = theApp.DPI(18);
                int barH = theApp.DPI(6);
                int bx = cellRect.left + (cellRect.Width() - barW) / 2;
                int by = cellRect.bottom - barH - theApp.DPI(5);
                Gdiplus::GraphicsPath pillPath;
                addRounded(pillPath, static_cast<float>(bx), static_cast<float>(by),
                    static_cast<float>(barW), static_cast<float>(barH), static_cast<float>(barH) * 0.5f);
                Gdiplus::SolidBrush pillBr(toGdip(color));
                g.FillPath(&pillBr, &pillPath);
            }
        }
    }

    // Monthly total summary card
    CString info;
    info.Format(_T("%s %s (%s: %s, %s: %s)"), CCommon::LoadText(IDS_CURRENT_MONTH_TOTAL_TRAFFIC),
        CCommon::KBytesToString(m_month_total_upload + m_month_total_download),
        CCommon::LoadText(IDS_UPLOAD), CCommon::KBytesToString(m_month_total_upload),
        CCommon::LoadText(IDS_DOWNLOAD), CCommon::KBytesToString(m_month_total_download));
    CFont* pOldFont = pMemDC->SelectObject(GetFont());
    const int infoPadX = theApp.DPI(10);
    const int infoPadY = theApp.DPI(8);
    CRect measureRc(0, 0, (CALENDAR_WIDTH * width - gap) - infoPadX * 2, 0);
    pMemDC->DrawTextW(info, &measureRc, DT_LEFT | DT_WORDBREAK | DT_CALCRECT);
    const int infoTop = height * (CALENDAR_HEIGHT + 1) + theApp.DPI(8);
    int infoH = (std::max)(static_cast<int>(theApp.DPI(36)), static_cast<int>(measureRc.Height() + infoPadY * 2));
    const int maxBottom = m_draw_rect.Height() - theApp.DPI(4);
    if (infoTop + infoH > maxBottom && maxBottom > infoTop + theApp.DPI(24))
        infoH = maxBottom - infoTop;
    CRect info_rect(gap / 2, infoTop, CALENDAR_WIDTH * width - gap / 2, infoTop + infoH);
    {
        Gdiplus::GraphicsPath infoPath;
        addRounded(infoPath, static_cast<float>(info_rect.left), static_cast<float>(info_rect.top),
            static_cast<float>(info_rect.Width() - 1), static_cast<float>(info_rect.Height() - 1), static_cast<float>(theApp.DPI(6)));
        Gdiplus::SolidBrush infoBr(toGdip(pal.bg_card));
        g.FillPath(&infoBr, &infoPath);
        Gdiplus::Pen infoPen(toGdip(pal.border_subtle), 1.0f);
        g.DrawPath(&infoPen, &infoPath);
    }
    CRect infoTextRc = info_rect;
    infoTextRc.DeflateRect(infoPadX, infoPadY);
    if (measureRc.Height() < infoTextRc.Height())
        infoTextRc.top += (infoTextRc.Height() - measureRc.Height()) / 2;
    pMemDC->SetBkMode(TRANSPARENT);
    pMemDC->SetTextColor(pal.text_primary);
    pMemDC->DrawTextW(info, &infoTextRc, DT_LEFT | DT_WORDBREAK);

    // Legend card
    CRect rc_legend(CALENDAR_WIDTH * width + theApp.DPI(20), theApp.DPI(8), m_draw_rect.Width(), theApp.DPI(26));
    pMemDC->SetTextColor(pal.text_primary);
    pMemDC->DrawTextW(CCommon::LoadText(IDS_LEGEND, _T(":")), &rc_legend, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    rc_legend.MoveToY(rc_legend.bottom + theApp.DPI(6));
    const int box_side{ theApp.DPI(12) };
    const int line_gap{ theApp.DPI(8) };
    CRect rc_legend_box(rc_legend.left, rc_legend.top + (rc_legend.Height() - box_side) / 2, rc_legend.left + box_side, 0);
    rc_legend_box.bottom = rc_legend_box.top + box_side;
    rc_legend.left = rc_legend_box.right + theApp.DPI(6);

    auto drawLegendRow = [&](COLORREF cr, LPCTSTR label) {
        Gdiplus::GraphicsPath lp;
        addRounded(lp, static_cast<float>(rc_legend_box.left), static_cast<float>(rc_legend_box.top),
            static_cast<float>(box_side), static_cast<float>(box_side), static_cast<float>(theApp.DPI(3)));
        Gdiplus::SolidBrush lbr(toGdip(cr));
        g.FillPath(&lbr, &lp);
        pMemDC->DrawTextW(label, &rc_legend, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        rc_legend.MoveToY(rc_legend.bottom + line_gap);
        rc_legend_box.MoveToY(rc_legend.top + (rc_legend.Height() - box_side) / 2);
    };
    drawLegendRow(TRAFFIC_COLOR_BLUE, _T("0~1GB"));
    drawLegendRow(TRAFFIC_COLOR_GREEN, _T("1GB~10GB"));
    drawLegendRow(TRAFFIC_COLOR_YELLOE, _T("10GB~100GB"));
    drawLegendRow(TRAFFIC_COLOR_RED, _T("100GB~1TB"));
    drawLegendRow(TRAFFIC_COLOR_DARK_RED, _T("1TB~"));

    if (pOldFont) pMemDC->SelectObject(pOldFont);
}


void CHistoryTrafficCalendarDlg::OnCbnSelchangeYearCombo()
{
    // TODO: 在此添加控件通知处理程序代码
    int index = m_year_combo.GetCurSel();
    CString str;
    m_year_combo.GetLBText(index, str);
    m_year = _ttoi(str);
    MonthSelectChanged();
}


void CHistoryTrafficCalendarDlg::OnCbnSelchangeMonthCombo()
{
    // TODO: 在此添加控件通知处理程序代码
    m_month = m_month_combo.GetCurSel() + 1;
    MonthSelectChanged();
}


void CHistoryTrafficCalendarDlg::OnMouseMove(UINT nFlags, CPoint point)
{
    // TODO: 在此添加消息处理程序代码和/或调用默认值
    int tip_day{};      //要显示鼠标提示的日期
    DayTraffic tip_traffic{};
    static int last_tip_day{};
    //查找鼠标指针在哪个日期的矩形内
    for (int i{}; i < CALENDAR_HEIGHT; i++)
    {
        for (int j{}; j < CALENDAR_WIDTH; j++)
        {
            CRect rect{ m_calendar[i][j].rect };
            rect.OffsetRect(m_start_x, m_start_y);
            if (rect.PtInRect(point))
            {
                tip_day = m_calendar[i][j].day;
                tip_traffic = m_calendar[i][j];
            }
        }
    }
    bool show_tip = (tip_day > 0);
    if (show_tip && last_tip_day != tip_day)
    {
        CString tip_info;
        tip_info.Format(_T("%d/%d/%d\r\n"), m_year, m_month, tip_day);
        tip_info += CCommon::LoadText(IDS_TRAFFIC_USED1);
        tip_info += CCommon::KBytesToString(tip_traffic.traffic());
        if (!tip_traffic.mixed && tip_traffic.traffic() > 0)
        {
            tip_info += _T("\r\n");
            tip_info += CCommon::LoadText(IDS_UPLOAD, _T(": "));
            tip_info += CCommon::KBytesToString(tip_traffic.up_traffic);
            tip_info += _T("\r\n");
            tip_info += CCommon::LoadText(IDS_DOWNLOAD, _T(": "));
            tip_info += CCommon::KBytesToString(tip_traffic.down_traffic);
        }

        m_tool_tips.AddTool(this, tip_info);
        m_tool_tips.Pop();
        last_tip_day = tip_day;
    }
    if (!show_tip)
    {
        m_tool_tips.AddTool(this, _T(""));
        m_tool_tips.Pop();
        last_tip_day = 0;
    }

    CTabDlg::OnMouseMove(nFlags, point);
}


BOOL CHistoryTrafficCalendarDlg::PreTranslateMessage(MSG* pMsg)
{
    // TODO: 在此添加专用代码和/或调用基类
    if (m_tool_tips.GetSafeHwnd() != 0)
    {
        m_tool_tips.RelayEvent(pMsg);
    }

    if (pMsg->message == WM_KEYDOWN)
    {
        if (pMsg->wParam == VK_LEFT)
        {
            OnBnClickedPreviousButton();
            return TRUE;
        }
        if (pMsg->wParam == VK_RIGHT)
        {
            OnBnClickedNextButton();
            return TRUE;
        }
    }

    return CTabDlg::PreTranslateMessage(pMsg);
}


void CHistoryTrafficCalendarDlg::OnBnClickedPreviousButton()
{
    // TODO: 在此添加控件通知处理程序代码
    if (m_year == m_year_min && m_month == 1)
        return;
    m_month--;
    if (m_month <= 0)
    {
        m_month = 12;
        m_year--;
    }
    SetComboSel();
    MonthSelectChanged();
}


void CHistoryTrafficCalendarDlg::OnBnClickedNextButton()
{
    // TODO: 在此添加控件通知处理程序代码
    if (m_year == m_year_max && m_month == 12)
        return;
    m_month++;
    if (m_month > 12)
    {
        m_month = 1;
        m_year++;
    }
    SetComboSel();
    MonthSelectChanged();
}


BOOL CHistoryTrafficCalendarDlg::OnMouseWheel(UINT nFlags, short zDelta, CPoint pt)
{
    // TODO: 在此添加消息处理程序代码和/或调用默认值
    //通过鼠标滚轮翻页
    if (zDelta > 0)
    {
        OnBnClickedPreviousButton();
    }
    if (zDelta < 0)
    {
        OnBnClickedNextButton();
    }

    return CTabDlg::OnMouseWheel(nFlags, zDelta, pt);
}


void CHistoryTrafficCalendarDlg::OnBnClickedMenuButton()
{
    // TODO: 在此添加控件通知处理程序代码
    CWnd* pBtn = GetDlgItem(IDC_MENU_BUTTON);
    if (pBtn != nullptr)
    {
        CRect rect;
        pBtn->GetWindowRect(rect);
        CPoint point;
        point.x = rect.left;
        point.y = rect.bottom;
        CMenu* pMenu = m_menu.GetSubMenu(1);
        if (pMenu != NULL)
            pMenu->TrackPopupMenu(TPM_LEFTALIGN | TPM_RIGHTBUTTON, point.x, point.y, this);
    }
}


void CHistoryTrafficCalendarDlg::OnInitMenu(CMenu* pMenu)
{
    CTabDlg::OnInitMenu(pMenu);

    // TODO: 在此处添加消息处理程序代码
    if (theApp.m_cfg_data.m_sunday_first)
        pMenu->CheckMenuRadioItem(ID_FIRST_DAY_OF_WEEK_SUNDAY, ID_FIRST_DAY_OF_WEEK_MONDAY, ID_FIRST_DAY_OF_WEEK_SUNDAY, MF_BYCOMMAND | MF_CHECKED);
    else
        pMenu->CheckMenuRadioItem(ID_FIRST_DAY_OF_WEEK_SUNDAY, ID_FIRST_DAY_OF_WEEK_MONDAY, ID_FIRST_DAY_OF_WEEK_MONDAY, MF_BYCOMMAND | MF_CHECKED);

}


void CHistoryTrafficCalendarDlg::OnFirstDayOfWeekSunday()
{
    // TODO: 在此添加命令处理程序代码
    theApp.m_cfg_data.m_sunday_first = true;
    MonthSelectChanged();
}


void CHistoryTrafficCalendarDlg::OnFirstDayOfWeekMonday()
{
    // TODO: 在此添加命令处理程序代码
    theApp.m_cfg_data.m_sunday_first = false;
    MonthSelectChanged();
}


void CHistoryTrafficCalendarDlg::OnCalendarJumpToToday()
{
    // TODO: 在此添加命令处理程序代码
    m_year = m_history_traffics[0].year;
    m_month = m_history_traffics[0].month;
    SetComboSel();
    MonthSelectChanged();

}
