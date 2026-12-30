// CTabCtrlEx.cpp: 实现文件
//

#include "stdafx.h"
#include "CTabCtrlEx.h"
#include "TrafficMonitor.h"
#include "ModernUIHelper.h"
#include <gdiplus.h>
#include <algorithm>

IMPLEMENT_DYNAMIC(CTabCtrlEx, CTabCtrl)

CTabCtrlEx::CTabCtrlEx()
{
}

CTabCtrlEx::~CTabCtrlEx()
{
}

void CTabCtrlEx::AddWindow(CWnd* pWnd, LPCTSTR lable_text)
{
    if (pWnd == nullptr || pWnd->GetSafeHwnd() == NULL)
        return;

    InsertItem(static_cast<int>(m_tab_list.size()), lable_text, static_cast<int>(m_tab_list.size()));

    pWnd->SetParent(this);
    pWnd->MoveWindow(m_tab_rect);

    m_tab_list.push_back(pWnd);
    UpdateTabItemRects();
}

void CTabCtrlEx::SetCurTab(int index)
{
    int count = GetItemCount();
    if (!m_tab_list.empty())
        count = static_cast<int>(m_tab_list.size());
    if (index < 0 || index >= count)
        index = 0;
    SetCurSel(index);

    int tab_size = static_cast<int>(m_tab_list.size());
    CWnd* pActive = (index >= 0 && index < tab_size) ? m_tab_list[index] : nullptr;
    for (int i = 0; i < tab_size; i++)
    {
        if (m_tab_list[i] != nullptr && m_tab_list[i] != pActive)
            m_tab_list[i]->ShowWindow(SW_HIDE);
    }
    if (m_on_tab_changed)
        m_on_tab_changed(index, pActive);
    if (pActive != nullptr)
    {
        pActive->ShowWindow(SW_SHOW);
        if (m_sidebar_mode)
            SetFocus();
        else
            pActive->SetFocus();
    }
    if (GetSafeHwnd() != NULL)
        Invalidate(FALSE);
}

CWnd* CTabCtrlEx::GetCurrentTab()
{
    int cur_tab_index = GetCurSel();
    if (cur_tab_index >= 0 && cur_tab_index < static_cast<int>(m_tab_list.size()))
    {
        return m_tab_list[cur_tab_index];
    }
    return nullptr;
}

void CTabCtrlEx::AdjustTabWindowSize()
{
    CalSubWindowSize();
    std::vector<CWnd*> resized;
    for (size_t i{}; i < m_tab_list.size(); i++)
    {
        CWnd* pWnd = m_tab_list[i];
        if (pWnd != nullptr && std::find(resized.begin(), resized.end(), pWnd) == resized.end())
        {
            pWnd->MoveWindow(m_tab_rect);
            resized.push_back(pWnd);
        }
    }
}

void CTabCtrlEx::SetSidebarMode(bool enable)
{
    m_sidebar_mode = enable;
    CalSubWindowSize();
    AdjustTabWindowSize();
    if (GetSafeHwnd() != NULL)
        Invalidate(FALSE);
}

void CTabCtrlEx::SetSidebarHeader(LPCTSTR title, LPCTSTR subtitle, HICON hIcon)
{
    m_sidebar_title = title ? title : _T("");
    m_sidebar_subtitle = subtitle ? subtitle : _T("");
    m_sidebar_icon = hIcon;
    if (GetSafeHwnd() != NULL)
        Invalidate(FALSE);
}

void CTabCtrlEx::CalSubWindowSize()
{
    if (GetSafeHwnd() == NULL)
        return;

    int dpi = ModernUI::GetWindowDpi(m_hWnd);
    GetClientRect(m_tab_rect);

    if (m_sidebar_mode)
    {
        m_sidebar_width = ModernUI::ScaleDPI(204, dpi);
        m_page_title_height = ModernUI::ScaleDPI(86, dpi);
        m_header_height = m_page_title_height;
        UpdateTabItemRects();

        m_tab_rect.left += m_sidebar_width + ModernUI::ScaleDPI(12, dpi);
        m_tab_rect.top += m_page_title_height + ModernUI::ScaleDPI(2, dpi);
        m_tab_rect.right -= ModernUI::ScaleDPI(4, dpi);
        m_tab_rect.bottom -= ModernUI::ScaleDPI(2, dpi);
        if (m_tab_rect.bottom < m_tab_rect.top)
            m_tab_rect.bottom = m_tab_rect.top;
        if (m_tab_rect.right < m_tab_rect.left)
            m_tab_rect.right = m_tab_rect.left;
        return;
    }

    m_header_height = ModernUI::ScaleDPI(36, dpi);
    UpdateTabItemRects();

    int pad = ModernUI::ScaleDPI(2, dpi);
    m_tab_rect.top += m_header_height + ModernUI::ScaleDPI(4, dpi);
    m_tab_rect.left += pad;
    m_tab_rect.right -= pad;
    m_tab_rect.bottom -= pad;
    if (m_tab_rect.bottom < m_tab_rect.top)
        m_tab_rect.bottom = m_tab_rect.top;
    if (m_tab_rect.right < m_tab_rect.left)
        m_tab_rect.right = m_tab_rect.left;
}

void CTabCtrlEx::UpdateTabItemRects()
{
    m_item_rects.clear();
    m_hit_rects.clear();
    if (GetSafeHwnd() == NULL)
        return;

    int count = GetItemCount();
    if (count <= 0)
        return;

    int dpi = ModernUI::GetWindowDpi(m_hWnd);

    if (m_sidebar_mode)
    {
        const int startY = m_sidebar_title.IsEmpty()
            ? ModernUI::ScaleDPI(10, dpi)
            : ModernUI::ScaleDPI(68, dpi);
        const int itemH = ModernUI::ScaleDPI(36, dpi);
        const int gapY = ModernUI::ScaleDPI(4, dpi);
        const int left = ModernUI::ScaleDPI(6, dpi);
        const int right = (std::max)(left + ModernUI::ScaleDPI(60, dpi), m_sidebar_width - ModernUI::ScaleDPI(8, dpi));

        int y = startY;
        for (int i = 0; i < count; i++)
        {
            CRect rc(left, y, right, y + itemH);
            m_item_rects.push_back(rc);
            m_hit_rects.emplace_back(0, y - gapY / 2, m_sidebar_width, y + itemH + gapY / 2);
            y += itemH + gapY;
        }
        return;
    }

    CRect rcClient;
    GetClientRect(&rcClient);

    CClientDC dc(this);
    CFont* pBaseFont = GetFont();
    CFont* pOldFont = pBaseFont ? dc.SelectObject(pBaseFont) : nullptr;

    CImageList* pImgList = GetImageList();
    int imgW = 0, imgH = 0;
    if (pImgList && pImgList->GetSafeHandle())
        ImageList_GetIconSize(pImgList->GetSafeHandle(), &imgW, &imgH);

    const int padLeft = ModernUI::ScaleDPI(12, dpi);
    const int padRight = ModernUI::ScaleDPI(14, dpi);
    const int iconGap = ModernUI::ScaleDPI(6, dpi);
    const int gapBetween = ModernUI::ScaleDPI(6, dpi);

    std::vector<int> widths(count, 0);
    int totalWidth = 0;
    for (int i = 0; i < count; i++)
    {
        wchar_t text[256]{};
        TCITEMW tci{};
        tci.mask = TCIF_TEXT | TCIF_IMAGE;
        tci.pszText = text;
        tci.cchTextMax = 256;
        GetItem(i, &tci);

        CRect rcCalc(0, 0, 0, 0);
        dc.DrawTextW(text, &rcCalc, DT_LEFT | DT_SINGLELINE | DT_CALCRECT);
        int w = padLeft + padRight + rcCalc.Width() + ModernUI::ScaleDPI(4, dpi);
        if (pImgList && tci.iImage >= 0 && imgW > 0)
            w += imgW + iconGap;
        w = (std::max)(w, ModernUI::ScaleDPI(80, dpi));
        widths[i] = w;
        totalWidth += w + (i > 0 ? gapBetween : 0);
    }

    if (pOldFont)
        dc.SelectObject(pOldFont);

    int availW = (std::max)(0, rcClient.Width() - ModernUI::ScaleDPI(4, dpi));
    if (totalWidth > availW && totalWidth > 0 && count > 0)
    {
        int totalGap = gapBetween * (count - 1);
        int usableW = (std::max)(count * ModernUI::ScaleDPI(40, dpi), availW - totalGap);
        int sumWidths = totalWidth - totalGap;
        for (int i = 0; i < count; i++)
            widths[i] = (std::max)(ModernUI::ScaleDPI(40, dpi), widths[i] * usableW / (std::max)(1, sumWidths));
    }

    int x = ModernUI::ScaleDPI(2, dpi);
    int topY = ModernUI::ScaleDPI(3, dpi);
    int botY = m_header_height - ModernUI::ScaleDPI(3, dpi);
    for (int i = 0; i < count; i++)
    {
        m_item_rects.emplace_back(x, topY, x + widths[i], botY);
        x += widths[i] + gapBetween;
    }

    // Build contiguous full-height hit rects covering top/bottom padding and half of inter-tab gaps
    // so clicks anywhere around a tab pill register reliably without hitting native SysTabControl32 rects.
    const int hitBottom = m_header_height + ModernUI::ScaleDPI(4, dpi);
    for (int i = 0; i < count; i++)
    {
        int hitLeft = (i == 0) ? 0 : ((m_item_rects[i - 1].right + m_item_rects[i].left) / 2);
        int hitRight = (i == count - 1) ? (m_item_rects[i].right + gapBetween) : ((m_item_rects[i].right + m_item_rects[i + 1].left) / 2);
        m_hit_rects.emplace_back(hitLeft, 0, hitRight, hitBottom);
    }
}

int CTabCtrlEx::HitTestTab(CPoint pt) const
{
    for (size_t i = 0; i < m_hit_rects.size(); i++)
    {
        if (m_hit_rects[i].PtInRect(pt))
            return static_cast<int>(i);
    }
    return -1;
}

BEGIN_MESSAGE_MAP(CTabCtrlEx, CTabCtrl)
    ON_NOTIFY_REFLECT_EX(TCN_SELCHANGE, &CTabCtrlEx::OnTcnSelchange)
    ON_WM_SIZE()
    ON_WM_ERASEBKGND()
    ON_WM_PAINT()
    ON_WM_MOUSEMOVE()
    ON_WM_MOUSELEAVE()
    ON_WM_LBUTTONDOWN()
    ON_WM_LBUTTONDBLCLK()
    ON_WM_SETCURSOR()
    ON_WM_NCHITTEST()
    ON_WM_KEYDOWN()
END_MESSAGE_MAP()

BOOL CTabCtrlEx::OnTcnSelchange(NMHDR* pNMHDR, LRESULT* pResult)
{
    (void)pNMHDR;
    int tab_selected = GetCurSel();
    if (!m_tab_list.empty())
        SetCurTab(tab_selected);
    else
        Invalidate(FALSE);

    *pResult = 0;
    return FALSE; // allow parent dialog (e.g. CHistoryTrafficDlg) to also handle TCN_SELCHANGE
}

void CTabCtrlEx::PreSubclassWindow()
{
    ModifyStyle(0, WS_CLIPCHILDREN);
    CalSubWindowSize();
    CTabCtrl::PreSubclassWindow();
}

void CTabCtrlEx::OnSize(UINT nType, int cx, int cy)
{
    CTabCtrl::OnSize(nType, cx, cy);
    AdjustTabWindowSize();
    Invalidate(FALSE);
}

BOOL CTabCtrlEx::OnEraseBkgnd(CDC* pDC)
{
    (void)pDC;
    return TRUE;
}

void CTabCtrlEx::OnPaint()
{
    CPaintDC dc(this);
    CRect rcClient;
    GetClientRect(&rcClient);
    if (rcClient.IsRectEmpty())
        return;

    UpdateTabItemRects();

    int dpi = ModernUI::GetWindowDpi(m_hWnd);

    const auto& pal = ModernUI::GetPalette();

    auto addRounded = [](Gdiplus::GraphicsPath& path, float x, float y, float w, float h, float r) {
        float d = r * 2.0f;
        if (d > w) d = w;
        if (d > h) d = h;
        path.AddArc(x, y, d, d, 180.0f, 90.0f);
        path.AddArc(x + w - d, y, d, d, 270.0f, 90.0f);
        path.AddArc(x + w - d, y + h - d, d, d, 0.0f, 90.0f);
        path.AddArc(x, y + h - d, d, d, 90.0f, 90.0f);
        path.CloseFigure();
    };

    if (m_sidebar_mode)
    {
        auto createFont = [&](CFont& font, int ptHeight, int weight) {
            if (font.GetSafeHandle() == NULL)
            {
                LOGFONTW lf{};
                lf.lfHeight = -MulDiv(ptHeight, dpi, 72);
                lf.lfWeight = weight;
                lf.lfCharSet = DEFAULT_CHARSET;
                wcscpy_s(lf.lfFaceName, L"Segoe UI");
                font.CreateFontIndirectW(&lf);
            }
        };
        createFont(m_title_font, 18, FW_SEMIBOLD);
        createFont(m_header_font, 10, FW_SEMIBOLD);
        createFont(m_subtitle_font, 8, FW_NORMAL);

        const int curSel = GetCurSel();
        CImageList* pImgList = GetImageList();
        int imgW = 0, imgH = 0;
        if (pImgList && pImgList->GetSafeHandle())
            ImageList_GetIconSize(pImgList->GetSafeHandle(), &imgW, &imgH);

        // 1) Draw left Windows 11 Settings navigation rail
        const int sideW = (std::min)(static_cast<int>(rcClient.Width()), m_sidebar_width + ModernUI::ScaleDPI(12, dpi));
        if (sideW > 0)
        {
            CDC sideDC;
            sideDC.CreateCompatibleDC(&dc);
            CBitmap sideBmp;
            sideBmp.CreateCompatibleBitmap(&dc, sideW, rcClient.Height());
            CBitmap* pOldSide = sideDC.SelectObject(&sideBmp);
            CRect rcSide(0, 0, sideW, rcClient.Height());
            sideDC.FillSolidRect(&rcSide, pal.bg_window);

            {
                Gdiplus::Graphics g(sideDC.GetSafeHdc());
                g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
                g.SetPixelOffsetMode(Gdiplus::PixelOffsetModeDefault);

                // Top-left app identity block (centered large icon matching Windows 11 Settings header)
                if (!m_sidebar_title.IsEmpty())
                {
                    const int icoSz = ModernUI::ScaleDPI(40, dpi);
                    const int icoX = ModernUI::ScaleDPI(12, dpi);
                    const int icoY = ModernUI::ScaleDPI(12, dpi);

                    if (m_sidebar_icon != nullptr)
                    {
                        ::DrawIconEx(sideDC.GetSafeHdc(), icoX, icoY, m_sidebar_icon, icoSz, icoSz, 0, nullptr, DI_NORMAL);
                    }

                    sideDC.SetBkMode(TRANSPARENT);
                    const int textLeft = icoX + icoSz + ModernUI::ScaleDPI(10, dpi);
                    const int textMidY = icoY + icoSz / 2;
                    CRect rcAppTitle(textLeft, textMidY - ModernUI::ScaleDPI(18, dpi), m_sidebar_width - ModernUI::ScaleDPI(6, dpi), textMidY + ModernUI::ScaleDPI(1, dpi));
                    CFont* pOldF = sideDC.SelectObject(&m_header_font);
                    sideDC.SetTextColor(pal.text_primary);
                    sideDC.DrawTextW(m_sidebar_title, &rcAppTitle, DT_LEFT | DT_BOTTOM | DT_SINGLELINE | DT_END_ELLIPSIS);

                    if (!m_sidebar_subtitle.IsEmpty())
                    {
                        CRect rcSub(textLeft, textMidY + ModernUI::ScaleDPI(1, dpi), rcAppTitle.right, icoY + icoSz);
                        sideDC.SelectObject(&m_subtitle_font);
                        sideDC.SetTextColor(pal.text_secondary);
                        sideDC.DrawTextW(m_sidebar_subtitle, &rcSub, DT_LEFT | DT_TOP | DT_SINGLELINE | DT_END_ELLIPSIS);
                    }
                    sideDC.SelectObject(pOldF);
                }

                // Vertical navigation items with Win11 active pill & left accent indicator bar
                const float navRadius = static_cast<float>(ModernUI::ScaleDPI(5, dpi));
                const int padX = ModernUI::ScaleDPI(12, dpi);
                const int iconGap = ModernUI::ScaleDPI(10, dpi);
                CFont* pBaseFont = GetFont();

                for (size_t i = 0; i < m_item_rects.size(); i++)
                {
                    const CRect& rcItem = m_item_rects[i];
                    if (rcItem.IsRectEmpty())
                        continue;

                    const bool isActive = (static_cast<int>(i) == curSel);
                    const bool isHot = (static_cast<int>(i) == m_hover_tab);

                    if (isActive || isHot)
                    {
                        COLORREF fillCol = isActive ? pal.bg_tab_active : pal.bg_tab_hover;
                        Gdiplus::GraphicsPath path;
                        addRounded(path, static_cast<float>(rcItem.left), static_cast<float>(rcItem.top),
                            static_cast<float>(rcItem.Width() - 1), static_cast<float>(rcItem.Height() - 1), navRadius);
                        Gdiplus::SolidBrush fill(Gdiplus::Color(255, GetRValue(fillCol), GetGValue(fillCol), GetBValue(fillCol)));
                        g.FillPath(&fill, &path);
                    }

                    if (isActive)
                    {
                        const float barW = static_cast<float>((std::max)(3, ModernUI::ScaleDPI(3, dpi)));
                        const float barH = static_cast<float>(ModernUI::ScaleDPI(16, dpi));
                        const float barX = static_cast<float>(rcItem.left + ModernUI::ScaleDPI(1, dpi));
                        const float barY = static_cast<float>(rcItem.top) + (static_cast<float>(rcItem.Height()) - barH) * 0.5f;
                        Gdiplus::GraphicsPath barPath;
                        addRounded(barPath, barX, barY, barW, barH, barW * 0.5f);
                        Gdiplus::SolidBrush accentBrush(Gdiplus::Color(255, GetRValue(pal.accent), GetGValue(pal.accent), GetBValue(pal.accent)));
                        g.FillPath(&accentBrush, &barPath);
                    }

                    wchar_t text[256]{};
                    TCITEMW tci{};
                    tci.mask = TCIF_TEXT | TCIF_IMAGE;
                    tci.pszText = text;
                    tci.cchTextMax = 256;
                    GetItem(static_cast<int>(i), &tci);

                    int curX = rcItem.left + padX;
                    if (pImgList && tci.iImage >= 0 && imgW > 0)
                    {
                        int iy = rcItem.top + (rcItem.Height() - imgH) / 2;
                        pImgList->Draw(&sideDC, tci.iImage, CPoint(curX, iy), ILD_TRANSPARENT);
                        curX += imgW + iconGap;
                    }

                    CRect rcText = rcItem;
                    rcText.left = curX;
                    rcText.right -= ModernUI::ScaleDPI(8, dpi);

                    CFont* pOldFont = pBaseFont ? sideDC.SelectObject(pBaseFont) : nullptr;
                    sideDC.SetBkMode(TRANSPARENT);
                    sideDC.SetTextColor((isActive || isHot) ? pal.text_primary : pal.text_secondary);
                    sideDC.DrawTextW(text, &rcText, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
                    if (pOldFont)
                        sideDC.SelectObject(pOldFont);
                }
            }

            dc.BitBlt(0, 0, sideW, rcClient.Height(), &sideDC, 0, 0, SRCCOPY);
            sideDC.SelectObject(pOldSide);
        }

        // 2) Draw right pane top page title header (e.g. "Main Window Settings")
        const int rightW = rcClient.Width() - sideW;
        const int titleH = (std::min)(static_cast<int>(rcClient.Height()), m_page_title_height + ModernUI::ScaleDPI(4, dpi));
        if (rightW > 0 && titleH > 0)
        {
            CDC titleDC;
            titleDC.CreateCompatibleDC(&dc);
            CBitmap titleBmp;
            titleBmp.CreateCompatibleBitmap(&dc, rightW, titleH);
            CBitmap* pOldTitle = titleDC.SelectObject(&titleBmp);
            CRect rcTitleBg(0, 0, rightW, titleH);
            titleDC.FillSolidRect(&rcTitleBg, pal.bg_window);

            if (curSel >= 0 && curSel < GetItemCount())
            {
                wchar_t activeText[256]{};
                TCITEMW tci{};
                tci.mask = TCIF_TEXT;
                tci.pszText = activeText;
                tci.cchTextMax = 256;
                GetItem(curSel, &tci);

                CRect rcTitle(ModernUI::ScaleDPI(6, dpi), ModernUI::ScaleDPI(40, dpi), rightW - ModernUI::ScaleDPI(8, dpi), titleH - ModernUI::ScaleDPI(2, dpi));
                CFont* pOldF = titleDC.SelectObject(&m_title_font);
                titleDC.SetBkMode(TRANSPARENT);
                titleDC.SetTextColor(pal.text_primary);
                titleDC.DrawTextW(activeText, &rcTitle, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
                titleDC.SelectObject(pOldF);
            }

            dc.BitBlt(sideW, 0, rightW, titleH, &titleDC, 0, 0, SRCCOPY);
            titleDC.SelectObject(pOldTitle);
        }

        // Fill thin right/bottom margin around child page cleanly
        if (rcClient.Height() > titleH && rightW > 0)
        {
            CRect rcRightMargin(rcClient.right - ModernUI::ScaleDPI(4, dpi), titleH, rcClient.right, rcClient.bottom);
            dc.FillSolidRect(&rcRightMargin, pal.bg_window);
            CRect rcBottomMargin(sideW, rcClient.bottom - ModernUI::ScaleDPI(2, dpi), rcClient.right, rcClient.bottom);
            dc.FillSolidRect(&rcBottomMargin, pal.bg_window);
        }
        return;
    }

    int stripH = (std::min)(rcClient.Height(), m_header_height + ModernUI::ScaleDPI(4, dpi));

    // Fill outer frame around child content cleanly
    if (rcClient.Height() > stripH)
    {
        CRect rcRest = rcClient;
        rcRest.top = stripH;
        dc.FillSolidRect(&rcRest, pal.bg_window);
    }

    CDC memDC;
    memDC.CreateCompatibleDC(&dc);
    CBitmap bmp;
    bmp.CreateCompatibleBitmap(&dc, rcClient.Width(), stripH);
    CBitmap* pOldBmp = memDC.SelectObject(&bmp);
    CRect rcStrip(0, 0, rcClient.Width(), stripH);
    memDC.FillSolidRect(&rcStrip, pal.bg_window);

    CFont* pBaseFont = GetFont();
    if (pBaseFont != nullptr && m_bold_font.GetSafeHandle() == NULL)
    {
        LOGFONTW lf{};
        if (pBaseFont->GetLogFont(&lf))
        {
            lf.lfWeight = FW_SEMIBOLD;
            m_bold_font.CreateFontIndirectW(&lf);
        }
    }

    {
        Gdiplus::Graphics g(memDC.GetSafeHdc());
        g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
        g.SetPixelOffsetMode(Gdiplus::PixelOffsetModeDefault);

        // Subtle divider line below tab strip
        Gdiplus::Pen sepPen(Gdiplus::Color(255, GetRValue(pal.border_subtle), GetGValue(pal.border_subtle), GetBValue(pal.border_subtle)), 1.0f);
        g.DrawLine(&sepPen, 0, m_header_height, rcClient.Width(), m_header_height);

        const int curSel = GetCurSel();
        CImageList* pImgList = GetImageList();
        int imgW = 0, imgH = 0;
        if (pImgList && pImgList->GetSafeHandle())
            ImageList_GetIconSize(pImgList->GetSafeHandle(), &imgW, &imgH);

        const int padX = ModernUI::ScaleDPI(12, dpi);
        const int iconGap = ModernUI::ScaleDPI(6, dpi);
        const float radius = static_cast<float>(ModernUI::ScaleDPI(6, dpi));

        for (size_t i = 0; i < m_item_rects.size(); i++)
        {
            const CRect& rcItem = m_item_rects[i];
            if (rcItem.IsRectEmpty())
                continue;

            const bool isActive = (static_cast<int>(i) == curSel);
            const bool isHot = (static_cast<int>(i) == m_hover_tab);

            if (isActive)
            {
                Gdiplus::GraphicsPath path;
                addRounded(path, static_cast<float>(rcItem.left), static_cast<float>(rcItem.top),
                    static_cast<float>(rcItem.Width() - 1), static_cast<float>(rcItem.Height() - 1), radius);
                Gdiplus::SolidBrush fill(Gdiplus::Color(255, GetRValue(pal.bg_tab_active), GetGValue(pal.bg_tab_active), GetBValue(pal.bg_tab_active)));
                g.FillPath(&fill, &path);
                Gdiplus::Pen border(Gdiplus::Color(255, GetRValue(pal.border_control), GetGValue(pal.border_control), GetBValue(pal.border_control)), 1.0f);
                g.DrawPath(&border, &path);
            }
            else if (isHot)
            {
                Gdiplus::GraphicsPath path;
                addRounded(path, static_cast<float>(rcItem.left), static_cast<float>(rcItem.top),
                    static_cast<float>(rcItem.Width() - 1), static_cast<float>(rcItem.Height() - 1), radius);
                Gdiplus::SolidBrush fill(Gdiplus::Color(255, GetRValue(pal.bg_tab_hover), GetGValue(pal.bg_tab_hover), GetBValue(pal.bg_tab_hover)));
                g.FillPath(&fill, &path);
            }

            wchar_t text[256]{};
            TCITEMW tci{};
            tci.mask = TCIF_TEXT | TCIF_IMAGE;
            tci.pszText = text;
            tci.cchTextMax = 256;
            GetItem(static_cast<int>(i), &tci);

            int curX = rcItem.left + padX;
            if (pImgList && tci.iImage >= 0 && imgW > 0)
            {
                int iy = rcItem.top + (rcItem.Height() - imgH) / 2;
                pImgList->Draw(&memDC, tci.iImage, CPoint(curX, iy), ILD_TRANSPARENT);
                curX += imgW + iconGap;
            }

            CRect rcText = rcItem;
            rcText.left = curX;
            rcText.right -= ModernUI::ScaleDPI(8, dpi);

            CFont* pOldFont = pBaseFont ? memDC.SelectObject(pBaseFont) : nullptr;
            memDC.SetBkMode(TRANSPARENT);
            memDC.SetTextColor((isActive || isHot) ? pal.text_primary : pal.text_secondary);
            memDC.DrawTextW(text, &rcText, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
            if (pOldFont)
                memDC.SelectObject(pOldFont);
        }
    }

    dc.BitBlt(0, 0, rcClient.Width(), stripH, &memDC, 0, 0, SRCCOPY);
    memDC.SelectObject(pOldBmp);
}

void CTabCtrlEx::OnMouseMove(UINT nFlags, CPoint point)
{
    int hit = HitTestTab(point);
    if (hit != m_hover_tab)
    {
        m_hover_tab = hit;
        if (m_hover_tab >= 0)
        {
            TRACKMOUSEEVENT tme{ sizeof(TRACKMOUSEEVENT), TME_LEAVE, m_hWnd, 0 };
            TrackMouseEvent(&tme);
        }
        Invalidate(FALSE);
    }
    CTabCtrl::OnMouseMove(nFlags, point);
}

void CTabCtrlEx::OnMouseLeave()
{
    if (m_hover_tab != -1)
    {
        m_hover_tab = -1;
        Invalidate(FALSE);
    }
    CTabCtrl::OnMouseLeave();
}

void CTabCtrlEx::HandleTabClick(CPoint point)
{
    if (m_hit_rects.size() != static_cast<size_t>(GetItemCount()))
        UpdateTabItemRects();

    int hit = HitTestTab(point);
    if (hit >= 0)
    {
        if (hit != GetCurSel())
        {
            if (!m_tab_list.empty())
                SetCurTab(hit);
            else
                SetCurSel(hit);

            NMHDR nm{};
            nm.hwndFrom = m_hWnd;
            nm.idFrom = static_cast<UINT_PTR>(GetDlgCtrlID());
            nm.code = TCN_SELCHANGE;
            if (CWnd* pParent = GetParent())
                pParent->SendMessage(WM_NOTIFY, nm.idFrom, reinterpret_cast<LPARAM>(&nm));
            Invalidate(FALSE);
        }
        return;
    }

    int dpi = ModernUI::GetWindowDpi(m_hWnd);
    if (m_sidebar_mode)
    {
        if (point.x <= m_sidebar_width || point.y <= m_page_title_height + ModernUI::ScaleDPI(4, dpi))
            return;
    }
    else if (point.y <= m_header_height + ModernUI::ScaleDPI(4, dpi))
    {
        return; // Consume clicks in empty header strip instead of letting native SysTabControl32 mis-hit
    }
}

void CTabCtrlEx::OnLButtonDown(UINT nFlags, CPoint point)
{
    (void)nFlags;
    HandleTabClick(point);
}

void CTabCtrlEx::OnLButtonDblClk(UINT nFlags, CPoint point)
{
    (void)nFlags;
    HandleTabClick(point);
}

BOOL CTabCtrlEx::OnSetCursor(CWnd* pWnd, UINT nHitTest, UINT message)
{
    if (nHitTest == HTCLIENT)
    {
        CPoint pt;
        if (::GetCursorPos(&pt))
        {
            ScreenToClient(&pt);
            if (HitTestTab(pt) >= 0)
            {
                ::SetCursor(::LoadCursorW(nullptr, IDC_HAND));
                return TRUE;
            }
        }
    }
    return CTabCtrl::OnSetCursor(pWnd, nHitTest, message);
}

LRESULT CTabCtrlEx::OnNcHitTest(CPoint point)
{
    CPoint pt = point;
    ScreenToClient(&pt);
    if (m_hit_rects.size() != static_cast<size_t>(GetItemCount()))
        UpdateTabItemRects();
    int dpi = ModernUI::GetWindowDpi(m_hWnd);
    if (m_sidebar_mode)
    {
        if (HitTestTab(pt) >= 0 || (pt.x >= 0 && pt.x <= m_sidebar_width) || (pt.y >= 0 && pt.y <= m_page_title_height + ModernUI::ScaleDPI(4, dpi)))
            return HTCLIENT;
    }
    else if (HitTestTab(pt) >= 0 || (pt.y >= 0 && pt.y <= m_header_height + ModernUI::ScaleDPI(4, dpi)))
    {
        return HTCLIENT;
    }
    return CTabCtrl::OnNcHitTest(point);
}

void CTabCtrlEx::OnKeyDown(UINT nChar, UINT nRepCnt, UINT nFlags)
{
    int count = GetItemCount();
    const bool prevKey = m_sidebar_mode ? (nChar == VK_UP || nChar == VK_LEFT) : (nChar == VK_LEFT);
    const bool nextKey = m_sidebar_mode ? (nChar == VK_DOWN || nChar == VK_RIGHT) : (nChar == VK_RIGHT);
    if (count > 0 && (prevKey || nextKey))
    {
        int cur = GetCurSel();
        int next = prevKey ? ((cur - 1 + count) % count) : ((cur + 1) % count);
        if (next != cur)
        {
            if (!m_tab_list.empty())
                SetCurTab(next);
            else
                SetCurSel(next);

            NMHDR nm{};
            nm.hwndFrom = m_hWnd;
            nm.idFrom = static_cast<UINT_PTR>(GetDlgCtrlID());
            nm.code = TCN_SELCHANGE;
            if (CWnd* pParent = GetParent())
                pParent->SendMessage(WM_NOTIFY, nm.idFrom, reinterpret_cast<LPARAM>(&nm));
            Invalidate(FALSE);
            return;
        }
    }
    CTabCtrl::OnKeyDown(nChar, nRepCnt, nFlags);
}
