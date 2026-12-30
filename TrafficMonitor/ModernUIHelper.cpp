#include "stdafx.h"
#include "ModernUIHelper.h"
#include "TrafficMonitor.h"
#include "WinVersionHelper.h"
#include <commctrl.h>
#include <dwmapi.h>
#include <uxtheme.h>
#include <gdiplus.h>
#include <algorithm>
#include <cmath>
#include <map>
#include <mutex>

#pragma comment(lib, "comctl32.lib")

#ifndef DWMWA_USE_IMMERSIVE_DARK_MODE
#define DWMWA_USE_IMMERSIVE_DARK_MODE 20
#endif
#ifndef DWMWA_WINDOW_CORNER_PREFERENCE
#define DWMWA_WINDOW_CORNER_PREFERENCE 33
#endif
#ifndef DWMWCP_ROUND
#define DWMWCP_ROUND 2
#endif
#ifndef DWMWA_BORDER_COLOR
#define DWMWA_BORDER_COLOR 34
#endif
#ifndef DWMWA_CAPTION_COLOR
#define DWMWA_CAPTION_COLOR 35
#endif
#ifndef DWMWA_TEXT_COLOR
#define DWMWA_TEXT_COLOR 36
#endif

namespace
{
    constexpr UINT_PTR kButtonSubclassId = 0x544D4231;   // 'TMB1'
    constexpr UINT_PTR kGroupBoxSubclassId = 0x544D4731; // 'TMG1'
    constexpr UINT_PTR kEditSubclassId = 0x544D4531;     // 'TME1'
    constexpr UINT_PTR kHeaderSubclassId = 0x544D4831;   // 'TMH1'
    constexpr UINT_PTR kSpinSubclassId = 0x544D5331;     // 'TMS1'
    constexpr UINT_PTR kListSubclassId = 0x544D4C31;     // 'TML1'
    constexpr UINT_PTR kComboSubclassId = 0x544D4331;    // 'TMC1'
    constexpr UINT_PTR kPopupDlgSubclassId = 0x544D5031; // 'TMP1'
    constexpr UINT_PTR kPopupTabSubclassId = 0x544D5431; // 'TMT1'

    enum PreferredAppMode
    {
        Default = 0,
        AllowDark = 1,
        ForceDark = 2,
        ForceLight = 3,
        Max = 4
    };

    using FnSetPreferredAppMode = PreferredAppMode(WINAPI*)(PreferredAppMode appMode);
    using FnAllowDarkModeForWindow = BOOL(WINAPI*)(HWND hWnd, BOOL allow);
    using FnFlushMenuThemes = void(WINAPI*)();
    using FnSetWindowTheme = HRESULT(WINAPI*)(HWND, LPCWSTR, LPCWSTR);

    struct UxThemeApi
    {
        HMODULE module{ nullptr };
        FnSetPreferredAppMode set_preferred_app_mode{ nullptr };
        FnAllowDarkModeForWindow allow_dark_mode_for_window{ nullptr };
        FnFlushMenuThemes flush_menu_themes{ nullptr };
        FnSetWindowTheme set_window_theme{ nullptr };
        bool initialized{ false };

        void EnsureLoaded()
        {
            if (initialized)
                return;
            initialized = true;
            module = GetModuleHandleW(L"uxtheme.dll");
            if (!module)
                module = LoadLibraryW(L"uxtheme.dll");
            if (!module)
                return;

            set_window_theme = reinterpret_cast<FnSetWindowTheme>(GetProcAddress(module, "SetWindowTheme"));
            if (theApp.m_win_version.IsWindows10OrLater())
            {
                set_preferred_app_mode = reinterpret_cast<FnSetPreferredAppMode>(GetProcAddress(module, MAKEINTRESOURCEA(135)));
                allow_dark_mode_for_window = reinterpret_cast<FnAllowDarkModeForWindow>(GetProcAddress(module, MAKEINTRESOURCEA(133)));
                flush_menu_themes = reinterpret_cast<FnFlushMenuThemes>(GetProcAddress(module, MAKEINTRESOURCEA(136)));
            }
        }
    };

    UxThemeApi& GetUxThemeApi()
    {
        static UxThemeApi api;
        return api;
    }

    std::mutex& GetPaletteMutex()
    {
        static std::mutex mtx;
        return mtx;
    }

    ModernUI::ThemePalette& MutablePalette()
    {
        static ModernUI::ThemePalette palette;
        return palette;
    }

    COLORREF QuerySystemAccentColor()
    {
        DWORD colorization = 0;
        BOOL opaque = FALSE;
        if (SUCCEEDED(DwmGetColorizationColor(&colorization, &opaque)))
        {
            BYTE r = static_cast<BYTE>((colorization >> 16) & 0xFF);
            BYTE g = static_cast<BYTE>((colorization >> 8) & 0xFF);
            BYTE b = static_cast<BYTE>(colorization & 0xFF);
            return RGB(r, g, b);
        }
        return RGB(0, 120, 212);
    }

    double GetLuminance(COLORREF c)
    {
        return (0.299 * GetRValue(c) + 0.587 * GetGValue(c) + 0.114 * GetBValue(c)) / 255.0;
    }

    COLORREF EnsureReadableAccent(COLORREF raw_accent, bool is_dark)
    {
        double lum = GetLuminance(raw_accent);
        if (is_dark)
        {
            if (lum < 0.42)
                return ModernUI::BlendColor(raw_accent, RGB(255, 255, 255), 0.35);
            return raw_accent;
        }
        else
        {
            if (lum > 0.68)
                return ModernUI::BlendColor(raw_accent, RGB(0, 45, 95), 0.35);
            if (lum < 0.12)
                return RGB(0, 103, 192);
            return raw_accent;
        }
    }

    ModernUI::ThemePalette BuildPalette()
    {
        ModernUI::ThemePalette p;
        p.is_dark = theApp.m_general_data.ui_dark_mode;
        COLORREF raw_accent = QuerySystemAccentColor();
        p.accent = EnsureReadableAccent(raw_accent, p.is_dark);

        if (p.is_dark)
        {
            p.bg_window = RGB(28, 28, 28);
            p.bg_card = RGB(43, 43, 43);
            p.bg_card_alt = RGB(48, 48, 48);
            p.bg_control = RGB(55, 55, 55);
            p.bg_control_hover = RGB(64, 64, 64);
            p.bg_control_pressed = RGB(45, 45, 45);
            p.bg_control_disabled = RGB(36, 36, 36);
            p.bg_tab_hover = RGB(40, 40, 40);
            p.bg_tab_active = RGB(45, 45, 45);
            p.border_subtle = RGB(54, 54, 54);
            p.border_control = RGB(74, 74, 74);
            p.text_primary = RGB(245, 245, 245);
            p.text_secondary = RGB(184, 184, 184);
            p.text_disabled = RGB(115, 115, 115);
            p.accent_hover = ModernUI::BlendColor(p.accent, RGB(255, 255, 255), 0.12);
            p.accent_pressed = ModernUI::BlendColor(p.accent, RGB(0, 0, 0), 0.16);
            p.accent_text = (GetLuminance(p.accent) > 0.62) ? RGB(16, 16, 16) : RGB(255, 255, 255);
            p.link_color = ModernUI::BlendColor(p.accent, RGB(140, 220, 255), 0.50);
            p.list_selected_bg = ModernUI::BlendColor(p.bg_card, p.accent, 0.28);
            p.card_header_bg = RGB(49, 49, 49);
            p.card_header_border = RGB(58, 58, 58);
            p.card_header_text = RGB(240, 240, 240);
        }
        else
        {
            p.bg_window = RGB(243, 243, 243);
            p.bg_card = RGB(255, 255, 255);
            p.bg_card_alt = RGB(249, 249, 249);
            p.bg_control = RGB(255, 255, 255);
            p.bg_control_hover = RGB(245, 246, 248);
            p.bg_control_pressed = RGB(235, 237, 240);
            p.bg_control_disabled = RGB(245, 245, 245);
            p.bg_tab_hover = RGB(238, 238, 238);
            p.bg_tab_active = RGB(233, 233, 233);
            p.border_subtle = RGB(226, 226, 226);
            p.border_control = RGB(180, 184, 190);
            p.text_primary = RGB(26, 26, 26);
            p.text_secondary = RGB(96, 98, 102);
            p.text_disabled = RGB(158, 160, 166);
            p.accent_hover = ModernUI::BlendColor(p.accent, RGB(255, 255, 255), 0.10);
            p.accent_pressed = ModernUI::BlendColor(p.accent, RGB(0, 0, 0), 0.15);
            p.accent_text = (GetLuminance(p.accent) > 0.65) ? RGB(20, 20, 20) : RGB(255, 255, 255);
            p.link_color = p.accent;
            p.list_selected_bg = ModernUI::BlendColor(p.bg_card, p.accent, 0.16);
            p.card_header_bg = RGB(248, 248, 248);
            p.card_header_border = RGB(229, 229, 229);
            p.card_header_text = RGB(26, 26, 26);
        }
        return p;
    }

    Gdiplus::Color ToGdip(COLORREF cr, BYTE alpha = 255)
    {
        return Gdiplus::Color(alpha, GetRValue(cr), GetGValue(cr), GetBValue(cr));
    }

    void BuildRoundedRect(Gdiplus::GraphicsPath& path, float x, float y, float w, float h, float r)
    {
        if (w <= 0.0f || h <= 0.0f)
            return;
        float max_r = 0.5f * (std::min)(w, h);
        if (r > max_r)
            r = max_r;
        if (r <= 0.5f)
        {
            path.AddRectangle(Gdiplus::RectF(x, y, w, h));
            return;
        }
        float d = r * 2.0f;
        path.AddArc(x, y, d, d, 180.0f, 90.0f);
        path.AddArc(x + w - d, y, d, d, 270.0f, 90.0f);
        path.AddArc(x + w - d, y + h - d, d, d, 0.0f, 90.0f);
        path.AddArc(x, y + h - d, d, d, 90.0f, 90.0f);
        path.CloseFigure();
    }

    int GetWindowDpi(HWND hWnd)
    {
        return ModernUI::GetWindowDpi(hWnd);
    }

    bool IsChildInsideAnyGroupBox(HWND hChild)
    {
        HWND hParent = GetParent(hChild);
        if (!hParent)
            return false;
        CRect rcChild;
        GetWindowRect(hChild, &rcChild);
        CPoint ptCenter = rcChild.CenterPoint();

        for (HWND hSib = GetWindow(hParent, GW_CHILD); hSib != nullptr; hSib = GetWindow(hSib, GW_HWNDNEXT))
        {
            if (hSib == hChild || (GetWindowLongPtrW(hSib, GWL_STYLE) & WS_VISIBLE) == 0)
                continue;
            wchar_t cls[32]{};
            GetClassNameW(hSib, cls, 32);
            if (_wcsicmp(cls, L"Button") == 0)
            {
                LONG_PTR style = GetWindowLongPtrW(hSib, GWL_STYLE);
                if ((style & BS_TYPEMASK) == BS_GROUPBOX)
                {
                    CRect rcGroup;
                    GetWindowRect(hSib, &rcGroup);
                    if (rcGroup.PtInRect(ptCenter))
                        return true;
                }
            }
        }
        return false;
    }

    struct ButtonState
    {
        bool hot{ false };
        bool pressed{ false };
    };

    void PaintModernButton(HWND hWnd, HDC hdcTarget, const ButtonState& state)
    {
        CRect rcClient;
        GetClientRect(hWnd, &rcClient);
        if (rcClient.IsRectEmpty())
            return;

        const auto& pal = ModernUI::GetPalette();
        const int dpi = GetWindowDpi(hWnd);
        const LONG_PTR style = GetWindowLongPtrW(hWnd, GWL_STYLE);
        const LONG_PTR btnType = style & BS_TYPEMASK;
        const bool isEnabled = IsWindowEnabled(hWnd) != FALSE;
        const bool isFocused = (GetFocus() == hWnd);
        const UINT uiState = static_cast<UINT>(SendMessageW(hWnd, WM_QUERYUISTATE, 0, 0));
        const bool hideAccel = (uiState & UISF_HIDEACCEL) != 0;
        const bool hideFocus = (uiState & UISF_HIDEFOCUS) != 0;
        const COLORREF parentBg = IsChildInsideAnyGroupBox(hWnd) ? pal.bg_card : pal.bg_window;

        int len = GetWindowTextLengthW(hWnd);
        CString text;
        if (len > 0)
        {
            GetWindowTextW(hWnd, text.GetBuffer(len + 1), len + 1);
            text.ReleaseBuffer();
        }

        HFONT hFont = reinterpret_cast<HFONT>(SendMessageW(hWnd, WM_GETFONT, 0, 0));
        if (!hFont)
            hFont = static_cast<HFONT>(GetStockObject(DEFAULT_GUI_FONT));

        // Double buffer cleanly onto memory DC
        CDC dcTarget;
        dcTarget.Attach(hdcTarget);
        CDC memDC;
        memDC.CreateCompatibleDC(&dcTarget);
        CBitmap bmp;
        bmp.CreateCompatibleBitmap(&dcTarget, rcClient.Width(), rcClient.Height());
        CBitmap* pOldBmp = memDC.SelectObject(&bmp);
        memDC.FillSolidRect(&rcClient, parentBg);

        {
            Gdiplus::Graphics g(memDC.GetSafeHdc());
            g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
            g.SetPixelOffsetMode(Gdiplus::PixelOffsetModeDefault);

            if (btnType == BS_PUSHBUTTON || btnType == BS_DEFPUSHBUTTON)
            {
                const int ctrlId = GetDlgCtrlID(hWnd);
                const bool isPrimary = (ctrlId == IDOK);
                COLORREF fill = pal.bg_control;
                COLORREF border = pal.border_control;
                COLORREF txtColor = pal.text_primary;

                if (!isEnabled)
                {
                    fill = pal.bg_control_disabled;
                    border = pal.border_subtle;
                    txtColor = pal.text_disabled;
                }
                else if (isPrimary)
                {
                    if (state.pressed)
                        fill = pal.accent_pressed;
                    else if (state.hot)
                        fill = pal.accent_hover;
                    else
                        fill = pal.accent;
                    border = fill;
                    txtColor = pal.accent_text;
                }
                else
                {
                    if (state.pressed)
                    {
                        fill = pal.bg_control_pressed;
                        border = pal.border_control;
                    }
                    else if (state.hot)
                    {
                        fill = pal.bg_control_hover;
                        border = ModernUI::BlendColor(pal.border_control, pal.accent, 0.35);
                    }
                }

                float margin = 0.0f;
                float w = static_cast<float>(rcClient.Width() - 1);
                float h = static_cast<float>(rcClient.Height() - 1);
                float radius = static_cast<float>(ModernUI::ScaleDPI(5, dpi));

                Gdiplus::GraphicsPath path;
                BuildRoundedRect(path, margin, margin, w, h, radius);
                Gdiplus::SolidBrush fillBrush(ToGdip(fill));
                g.FillPath(&fillBrush, &path);

                Gdiplus::Pen borderPen(ToGdip(border), 1.0f);
                g.DrawPath(&borderPen, &path);

                if (isFocused && isEnabled && !hideFocus)
                {
                    Gdiplus::GraphicsPath focusPath;
                    float inset = 2.0f;
                    BuildRoundedRect(focusPath, inset, inset, static_cast<float>(rcClient.Width()) - 5.0f,
                        static_cast<float>(rcClient.Height()) - 5.0f, (std::max)(2.0f, radius - 2.0f));
                    Gdiplus::Pen focusPen(ToGdip(isPrimary ? pal.accent_text : pal.accent, 210), 1.0f);
                    g.DrawPath(&focusPen, &focusPath);
                }

                // Optional button icon
                HICON hIcon = reinterpret_cast<HICON>(SendMessageW(hWnd, BM_GETIMAGE, IMAGE_ICON, 0));
                CRect rcText = rcClient;
                rcText.DeflateRect(ModernUI::ScaleDPI(6, dpi), ModernUI::ScaleDPI(2, dpi));
                if (hIcon != nullptr)
                {
                    int iconSz = ModernUI::ScaleDPI(16, dpi);
                    int ix = rcText.left + (text.IsEmpty() ? (rcText.Width() - iconSz) / 2 : ModernUI::ScaleDPI(2, dpi));
                    int iy = (rcClient.Height() - iconSz) / 2;
                    DrawIconEx(memDC.GetSafeHdc(), ix, iy, hIcon, iconSz, iconSz, 0, nullptr, DI_NORMAL);
                    rcText.left = ix + iconSz + ModernUI::ScaleDPI(4, dpi);
                }

                if (!text.IsEmpty())
                {
                    HFONT hOldFont = static_cast<HFONT>(memDC.SelectObject(hFont));
                    memDC.SetBkMode(TRANSPARENT);
                    memDC.SetTextColor(txtColor);
                    UINT dtFlags = DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS;
                    if (hideAccel)
                        dtFlags |= DT_HIDEPREFIX;
                    memDC.DrawTextW(text, &rcText, dtFlags);
                    memDC.SelectObject(hOldFont);
                }
            }
            else if (btnType == BS_AUTOCHECKBOX || btnType == BS_CHECKBOX || btnType == BS_AUTO3STATE || btnType == BS_3STATE)
            {
                const LRESULT checkState = SendMessageW(hWnd, BM_GETCHECK, 0, 0);
                const bool isChecked = (checkState == BST_CHECKED);
                const bool isIndet = (checkState == BST_INDETERMINATE);
                const bool multiline = (style & BS_MULTILINE) != 0;
                const bool rightBtn = (style & BS_RIGHTBUTTON) != 0;

                const int boxSz = (std::min)(ModernUI::ScaleDPI(13, dpi), (std::max)(8, rcClient.Height() - 3));
                const int gap = ModernUI::ScaleDPI(6, dpi);
                const int boxX = rightBtn ? (rcClient.right - boxSz - 1) : 1;

                HFONT hOldFont = static_cast<HFONT>(memDC.SelectObject(hFont));
                TEXTMETRICW tm{};
                memDC.GetTextMetricsW(&tm);
                int boxY = multiline
                    ? (std::max)(1, static_cast<int>((tm.tmHeight - boxSz) / 2 + 1))
                    : (std::max)(1, (rcClient.Height() - boxSz) / 2);

                COLORREF boxFill = (isChecked || isIndet)
                    ? (!isEnabled ? pal.border_control : (state.pressed ? pal.accent_pressed : (state.hot ? pal.accent_hover : pal.accent)))
                    : (!isEnabled ? pal.bg_control_disabled : (state.pressed ? pal.bg_control_pressed : (state.hot ? pal.bg_control_hover : pal.bg_control)));
                COLORREF boxBorder = (isChecked || isIndet)
                    ? boxFill
                    : (!isEnabled ? pal.border_subtle : (state.hot ? pal.accent : pal.border_control));

                Gdiplus::GraphicsPath boxPath;
                BuildRoundedRect(boxPath, static_cast<float>(boxX), static_cast<float>(boxY),
                    static_cast<float>(boxSz - 1), static_cast<float>(boxSz - 1), static_cast<float>(ModernUI::ScaleDPI(3, dpi)));
                Gdiplus::SolidBrush brush(ToGdip(boxFill));
                g.FillPath(&brush, &boxPath);
                Gdiplus::Pen pen(ToGdip(boxBorder), 1.0f);
                g.DrawPath(&pen, &boxPath);

                if (isChecked)
                {
                    COLORREF markColor = isEnabled ? pal.accent_text : pal.text_disabled;
                    Gdiplus::Pen checkPen(ToGdip(markColor), (std::max)(1.6f, static_cast<float>(boxSz) * 0.12f));
                    checkPen.SetStartCap(Gdiplus::LineCapRound);
                    checkPen.SetEndCap(Gdiplus::LineCapRound);
                    checkPen.SetLineJoin(Gdiplus::LineJoinRound);
                    Gdiplus::PointF pts[3] = {
                        Gdiplus::PointF(boxX + boxSz * 0.22f, boxY + boxSz * 0.52f),
                        Gdiplus::PointF(boxX + boxSz * 0.43f, boxY + boxSz * 0.73f),
                        Gdiplus::PointF(boxX + boxSz * 0.78f, boxY + boxSz * 0.29f)
                    };
                    g.DrawLines(&checkPen, pts, 3);
                }
                else if (isIndet)
                {
                    COLORREF markColor = isEnabled ? pal.accent_text : pal.text_disabled;
                    Gdiplus::Pen dashPen(ToGdip(markColor), 1.8f);
                    dashPen.SetStartCap(Gdiplus::LineCapRound);
                    dashPen.SetEndCap(Gdiplus::LineCapRound);
                    g.DrawLine(&dashPen, boxX + boxSz * 0.25f, boxY + boxSz * 0.5f,
                        boxX + boxSz * 0.75f, boxY + boxSz * 0.5f);
                }

                CRect rcText = rcClient;
                if (rightBtn)
                    rcText.right = boxX - gap;
                else
                    rcText.left = boxX + boxSz + gap;

                memDC.SetBkMode(TRANSPARENT);
                memDC.SetTextColor(isEnabled ? pal.text_primary : pal.text_disabled);
                UINT dtFlags = DT_LEFT | (multiline ? (DT_WORDBREAK | DT_TOP) : (DT_VCENTER | DT_SINGLELINE));
                if (hideAccel)
                    dtFlags |= DT_HIDEPREFIX;
                memDC.DrawTextW(text, &rcText, dtFlags);
                memDC.SelectObject(hOldFont);

                if (isFocused && isEnabled && !hideFocus)
                {
                    CRect rcFocus = rcText;
                    rcFocus.DeflateRect(0, 1);
                    memDC.DrawFocusRect(&rcFocus);
                }
            }
            else if (btnType == BS_AUTORADIOBUTTON || btnType == BS_RADIOBUTTON)
            {
                const bool isChecked = (SendMessageW(hWnd, BM_GETCHECK, 0, 0) == BST_CHECKED);
                const bool multiline = (style & BS_MULTILINE) != 0;
                const int circleSz = (std::min)(ModernUI::ScaleDPI(14, dpi), (std::max)(9, rcClient.Height() - 3));
                const int gap = ModernUI::ScaleDPI(6, dpi);
                const int circleX = 1;

                HFONT hOldFont = static_cast<HFONT>(memDC.SelectObject(hFont));
                TEXTMETRICW tm{};
                memDC.GetTextMetricsW(&tm);
                int circleY = multiline
                    ? (std::max)(1, static_cast<int>((tm.tmHeight - circleSz) / 2 + 1))
                    : (std::max)(1, (rcClient.Height() - circleSz) / 2);

                COLORREF ringFill = isChecked
                    ? (!isEnabled ? pal.border_control : (state.pressed ? pal.accent_pressed : (state.hot ? pal.accent_hover : pal.accent)))
                    : (!isEnabled ? pal.bg_control_disabled : (state.pressed ? pal.bg_control_pressed : (state.hot ? pal.bg_control_hover : pal.bg_control)));
                COLORREF ringBorder = isChecked
                    ? ringFill
                    : (!isEnabled ? pal.border_subtle : (state.hot ? pal.accent : pal.border_control));

                Gdiplus::SolidBrush outerBrush(ToGdip(ringFill));
                g.FillEllipse(&outerBrush, static_cast<float>(circleX), static_cast<float>(circleY),
                    static_cast<float>(circleSz - 1), static_cast<float>(circleSz - 1));

                Gdiplus::Pen outerPen(ToGdip(ringBorder), 1.0f);
                g.DrawEllipse(&outerPen, static_cast<float>(circleX), static_cast<float>(circleY),
                    static_cast<float>(circleSz - 1), static_cast<float>(circleSz - 1));

                if (isChecked)
                {
                    float dotInset = static_cast<float>(circleSz - 1) * 0.28f;
                    float dotSz = static_cast<float>(circleSz - 1) - dotInset * 2.0f;
                    Gdiplus::SolidBrush dotBrush(ToGdip(isEnabled ? pal.accent_text : pal.text_disabled));
                    g.FillEllipse(&dotBrush, circleX + dotInset, circleY + dotInset, dotSz, dotSz);
                }

                CRect rcText = rcClient;
                rcText.left = circleX + circleSz + gap;
                memDC.SetBkMode(TRANSPARENT);
                memDC.SetTextColor(isEnabled ? pal.text_primary : pal.text_disabled);
                UINT dtFlags = DT_LEFT | (multiline ? (DT_WORDBREAK | DT_TOP) : (DT_VCENTER | DT_SINGLELINE));
                if (hideAccel)
                    dtFlags |= DT_HIDEPREFIX;
                memDC.DrawTextW(text, &rcText, dtFlags);
                memDC.SelectObject(hOldFont);

                if (isFocused && isEnabled && !hideFocus)
                {
                    CRect rcFocus = rcText;
                    rcFocus.DeflateRect(0, 1);
                    memDC.DrawFocusRect(&rcFocus);
                }
            }
        }

        dcTarget.BitBlt(0, 0, rcClient.Width(), rcClient.Height(), &memDC, 0, 0, SRCCOPY);
        memDC.SelectObject(pOldBmp);
        dcTarget.Detach();
    }

    LRESULT CALLBACK ModernButtonProc(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam, UINT_PTR uIdSubclass, DWORD_PTR dwRefData)
    {
        auto* pState = reinterpret_cast<ButtonState*>(dwRefData);
        switch (uMsg)
        {
        case WM_ERASEBKGND:
            return 1;
        case WM_PAINT:
        {
            PAINTSTRUCT ps{};
            HDC hdc = BeginPaint(hWnd, &ps);
            if (pState)
                PaintModernButton(hWnd, hdc, *pState);
            EndPaint(hWnd, &ps);
            return 0;
        }
        case WM_PRINTCLIENT:
            if (pState && wParam)
                PaintModernButton(hWnd, reinterpret_cast<HDC>(wParam), *pState);
            return 0;
        case WM_MOUSEMOVE:
            if (pState && !pState->hot)
            {
                pState->hot = true;
                TRACKMOUSEEVENT tme{ sizeof(TRACKMOUSEEVENT), TME_LEAVE, hWnd, 0 };
                TrackMouseEvent(&tme);
                InvalidateRect(hWnd, nullptr, FALSE);
            }
            break;
        case WM_MOUSELEAVE:
            if (pState && (pState->hot || pState->pressed))
            {
                pState->hot = false;
                pState->pressed = false;
                InvalidateRect(hWnd, nullptr, FALSE);
            }
            break;
        case WM_LBUTTONDOWN:
        case WM_LBUTTONDBLCLK:
            if (pState)
            {
                pState->pressed = true;
                InvalidateRect(hWnd, nullptr, FALSE);
            }
            break;
        case WM_LBUTTONUP:
        case WM_CAPTURECHANGED:
        case WM_CANCELMODE:
            if (pState && pState->pressed)
            {
                pState->pressed = false;
                InvalidateRect(hWnd, nullptr, FALSE);
            }
            break;
        case WM_KILLFOCUS:
            if (pState)
                pState->pressed = false;
            {
                LRESULT res = DefSubclassProc(hWnd, uMsg, wParam, lParam);
                InvalidateRect(hWnd, nullptr, FALSE);
                return res;
            }
        case WM_ENABLE:
            if (pState && !wParam)
            {
                pState->hot = false;
                pState->pressed = false;
            }
            {
                LRESULT res = DefSubclassProc(hWnd, uMsg, wParam, lParam);
                InvalidateRect(hWnd, nullptr, FALSE);
                return res;
            }
        case WM_SETFOCUS:
        case WM_SETTEXT:
        case BM_SETCHECK:
        case BM_SETSTATE:
        case BM_SETSTYLE:
        case WM_UPDATEUISTATE:
        {
            LRESULT res = DefSubclassProc(hWnd, uMsg, wParam, lParam);
            InvalidateRect(hWnd, nullptr, FALSE);
            return res;
        }
        case WM_NCDESTROY:
            RemoveWindowSubclass(hWnd, ModernButtonProc, uIdSubclass);
            delete pState;
            return DefSubclassProc(hWnd, uMsg, wParam, lParam);
        }
        return DefSubclassProc(hWnd, uMsg, wParam, lParam);
    }

    struct GroupTagEntry
    {
        UINT dlgId{ 0 };
        std::wstring rawTag;
    };

    std::mutex g_groupTagMutex;
    std::map<HWND, GroupTagEntry> g_groupTagMap;

    const wchar_t* LookupCategoryDescription(UINT dlgId, const std::wstring& tag)
    {
        struct Entry
        {
            UINT dlgId;
            const wchar_t* tag;
            const wchar_t* desc;
        };
        static constexpr Entry kEntries[] = {
            { IDD_MAIN_WND_SETTINGS_DIALOG, L"TXT_COLOR_AND_FONT", L"Controls the font family, size, and text colors on the floating window. Enable per-item colors to style each stat separately." },
            { IDD_MAIN_WND_SETTINGS_DIALOG, L"TXT_DISPLAY_TEXT", L"Controls how stat labels, spacing, and memory values appear on the floating window (for example, percentage vs. used or available RAM)." },
            { IDD_MAIN_WND_SETTINGS_DIALOG, L"TXT_UNIT_SETTINGS", L"Determines whether network speeds use Byte (B/s) or bit (b/s), fixed or automatic scaling, and whether unit or % symbols are hidden." },
            { IDD_MAIN_WND_SETTINGS_DIALOG, L"TXT_BEHAVIOR_AND_INTERACTION", L"Controls how the floating window behaves on screen (always on top, click-through, lock position, fullscreen auto-hide), hover tooltips, and double-click action." },

            { IDD_TASKBAR_SETTINGS_DIALOG, L"TXT_COLOR_AND_FONT", L"Controls the taskbar font, text and background colors, transparency, and color presets." },
            { IDD_TASKBAR_SETTINGS_DIALOG, L"TXT_DISPLAY_SETTINGS", L"Chooses which stats appear on the taskbar, their labels, display order, alignment, spacing, and memory display format." },
            { IDD_TASKBAR_SETTINGS_DIALOG, L"TXT_UNIT_SETTINGS", L"Determines whether taskbar network speeds use Byte (B/s) or bit (b/s), fixed or automatic scaling, and whether unit or % symbols are hidden." },
            { IDD_TASKBAR_SETTINGS_DIALOG, L"TXT_TASKBAR_WINDOW", L"Controls where the taskbar widget sits, which monitor displays it, Windows 11 taskbar alignment, and double-click action." },
            { IDD_TASKBAR_SETTINGS_DIALOG, L"TXT_RESOURCE_USAGE_GRAPH", L"Turns on mini usage bars and network speed graphs on the taskbar and controls their scale, color, and bar/plot style." },
            { IDD_TASKBAR_SETTINGS_DIALOG, L"TXT_RENDERING_SETTINGS", L"Determines how smoothly taskbar text is rendered versus how much memory it uses. Smoother modes look sharper on transparent taskbars." },

            { IDD_GENERAL_SETTINGS_DIALOG, L"TXT_APPLICATION_SETTINGS", L"Controls whether TrafficMonitor starts with Windows, checks for updates automatically, which update server it uses, and the UI language." },
            { IDD_GENERAL_SETTINGS_DIALOG, L"TXT_CONFIGURATION_AND_DATA_FILES", L"Chooses whether settings and traffic history are saved in AppData or next to the program (portable mode), and opens that folder." },
            { IDD_GENERAL_SETTINGS_DIALOG, L"TXT_DISPLAY", L"Controls system tray icon visibility and switches the Option Settings interface between Light and Dark mode." },
            { IDD_GENERAL_SETTINGS_DIALOG, L"TXT_PLUGINS", L"Opens the plugin manager to enable, disable, inspect, or check updates for installed TrafficMonitor plugins (.dll files in the plugins folder)." },
            { IDD_GENERAL_SETTINGS_DIALOG, L"TXT_NOTIFICATION_MESSAGE", L"Triggers popup alerts when daily data usage, RAM usage, or hardware temperatures exceed your chosen limits." },
            { IDD_GENERAL_SETTINGS_DIALOG, L"TXT_HARDWARE_MONITORING", L"Turns temperature sensors on or off (CPU, GPU, disk, motherboard) and selects which drive or CPU core sensor to monitor. Disabled in Lite builds." },
            { IDD_GENERAL_SETTINGS_DIALOG, L"TXT_ADVANCED", L"Chooses which network adapters to track, how CPU usage is measured, and how often readings refresh (in milliseconds)." },

            { IDD_SKIN_DIALOG, L"TXT_PREVIEW_GROUP_STATIC", L"Preview how the selected skin looks with its background and text layout." },
            { IDD_ICON_SELECT_DIALOG, L"TXT_PREVIEW", L"Preview how the selected tray icon looks on dark and light taskbars." }
        };
        for (const auto& entry : kEntries)
        {
            if (entry.dlgId == dlgId && tag == entry.tag)
                return entry.desc;
        }
        return nullptr;
    }

    int GetInfoIconSize(int dpi)
    {
        // Odd width at 100-125% DPI (1px stem) and even width at 150%+ DPI (2px stem) keep the 'i' pixel-centered cleanly.
        if (dpi >= 144)
            return ModernUI::ScaleDPI(14, dpi) & ~1;
        return ModernUI::ScaleDPI(13, dpi) | 1;
    }

    HWND g_categoryTipHwnd = nullptr;
    CString g_categoryTipText;
    int g_categoryTipDpi = 96;
    constexpr wchar_t kCategoryTipClass[] = L"TrafficMonitorCategoryTip";

    LRESULT CALLBACK CategoryTipWndProc(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam)
    {
        if (uMsg == WM_ERASEBKGND)
            return 1;
        if (uMsg == WM_PAINT)
        {
            PAINTSTRUCT ps{};
            HDC hdc = BeginPaint(hWnd, &ps);
            CRect rc;
            GetClientRect(hWnd, &rc);
            if (!rc.IsRectEmpty())
            {
                const auto& pal = ModernUI::GetPalette();
                const COLORREF bg = pal.is_dark ? RGB(43, 43, 46) : RGB(255, 255, 255);
                const COLORREF border = pal.is_dark ? RGB(78, 78, 84) : RGB(194, 200, 208);

                HBRUSH hBg = CreateSolidBrush(bg);
                FillRect(hdc, &rc, hBg);
                DeleteObject(hBg);

                HBRUSH hBorder = CreateSolidBrush(border);
                FrameRect(hdc, &rc, hBorder);
                DeleteObject(hBorder);

                NONCLIENTMETRICSW ncm{};
                ncm.cbSize = sizeof(ncm);
                HFONT hFont = nullptr;
                if (SystemParametersInfoForDpi(SPI_GETNONCLIENTMETRICS, sizeof(ncm), &ncm, 0, g_categoryTipDpi))
                {
                    ncm.lfMessageFont.lfHeight = -MulDiv(9, g_categoryTipDpi, 72);
                    ncm.lfMessageFont.lfWeight = FW_NORMAL;
                    hFont = CreateFontIndirectW(&ncm.lfMessageFont);
                }
                HFONT hOldFont = hFont ? static_cast<HFONT>(SelectObject(hdc, hFont)) : nullptr;
                SetBkMode(hdc, TRANSPARENT);
                SetTextColor(hdc, pal.text_primary);

                const int padX = ModernUI::ScaleDPI(9, g_categoryTipDpi);
                const int padY = ModernUI::ScaleDPI(6, g_categoryTipDpi);
                CRect rcText(rc.left + padX + 1, rc.top + padY + 1, rc.right - padX - 1, rc.bottom - padY - 1);
                DrawTextW(hdc, g_categoryTipText.GetString(), -1, &rcText, DT_LEFT | DT_WORDBREAK | DT_NOPREFIX);

                if (hOldFont)
                    SelectObject(hdc, hOldFont);
                if (hFont)
                    DeleteObject(hFont);
            }
            EndPaint(hWnd, &ps);
            return 0;
        }
        return DefWindowProcW(hWnd, uMsg, wParam, lParam);
    }

    LRESULT CALLBACK ModernGroupBoxProc(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam, UINT_PTR uIdSubclass, DWORD_PTR)
    {
        switch (uMsg)
        {
        case WM_NCHITTEST:
            return HTTRANSPARENT;
        case WM_ERASEBKGND:
            return 1;
        case WM_PAINT:
        {
            // Card fill and section title are rendered cleanly by the parent dialog background pass
            // so sibling child controls inside the card are never clipped or overdrawn.
            PAINTSTRUCT ps{};
            BeginPaint(hWnd, &ps);
            EndPaint(hWnd, &ps);
            return 0;
        }
        case WM_SETTEXT:
        case WM_SHOWWINDOW:
        case WM_ENABLE:
        {
            LRESULT res = DefSubclassProc(hWnd, uMsg, wParam, lParam);
            HWND hParent = GetParent(hWnd);
            if (hParent)
            {
                CRect rc;
                GetWindowRect(hWnd, &rc);
                MapWindowPoints(nullptr, hParent, reinterpret_cast<LPPOINT>(&rc), 2);
                rc.InflateRect(2, 4);
                InvalidateRect(hParent, &rc, TRUE);
            }
            return res;
        }
        case WM_NCDESTROY:
        {
            {
                std::lock_guard<std::mutex> lock(g_groupTagMutex);
                g_groupTagMap.erase(hWnd);
            }
            RemoveWindowSubclass(hWnd, ModernGroupBoxProc, uIdSubclass);
            return DefSubclassProc(hWnd, uMsg, wParam, lParam);
        }
        }
        return DefSubclassProc(hWnd, uMsg, wParam, lParam);
    }

    void ComputeSingleLineEditPadding(HWND hWnd, int winW, int winH, int& padLeft, int& padTop, int& padRight, int& padBot)
    {
        padLeft = 1; padTop = 1; padRight = 1; padBot = 1;
        const LONG_PTR style = GetWindowLongPtrW(hWnd, GWL_STYLE);
        if ((style & ES_MULTILINE) != 0)
            return;

        TEXTMETRICW tm{};
        HDC hdc = GetDC(hWnd);
        if (hdc)
        {
            HFONT hFont = reinterpret_cast<HFONT>(SendMessageW(hWnd, WM_GETFONT, 0, 0));
            if (!hFont)
                hFont = static_cast<HFONT>(GetStockObject(DEFAULT_GUI_FONT));
            HFONT hOld = static_cast<HFONT>(SelectObject(hdc, hFont));
            GetTextMetricsW(hdc, &tm);
            SelectObject(hdc, hOld);
            ReleaseDC(hWnd, hdc);
        }

        const int textH = (tm.tmHeight > 0) ? static_cast<int>(tm.tmHeight) : 14;
        const int innerH = (std::max)(1, winH - 2);
        const int extraY = (std::max)(0, innerH - textH);
        padTop = 1 + extraY / 2;
        padBot = 1 + (extraY - extraY / 2);
        if (padTop + padBot >= winH - 2)
        {
            padTop = 1;
            padBot = 1;
        }

        const int dpi = GetWindowDpi(hWnd);
        const bool hasSpinChild = (GetWindow(hWnd, GW_CHILD) != nullptr);
        padLeft = ModernUI::ScaleDPI(6, dpi);
        padRight = hasSpinChild ? 1 : ModernUI::ScaleDPI(5, dpi);
        if (padLeft + padRight >= winW - 4)
        {
            padLeft = 2;
            padRight = hasSpinChild ? 1 : 2;
        }
    }

    LRESULT CALLBACK ModernEditProc(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam, UINT_PTR uIdSubclass, DWORD_PTR)
    {
        switch (uMsg)
        {
        case WM_NCCALCSIZE:
        {
            const LONG_PTR style = GetWindowLongPtrW(hWnd, GWL_STYLE);
            if ((style & ES_MULTILINE) == 0)
            {
                RECT* pRc = wParam
                    ? &reinterpret_cast<NCCALCSIZE_PARAMS*>(lParam)->rgrc[0]
                    : reinterpret_cast<RECT*>(lParam);
                if (pRc)
                {
                    int padL{}, padT{}, padR{}, padB{};
                    ComputeSingleLineEditPadding(hWnd, pRc->right - pRc->left, pRc->bottom - pRc->top, padL, padT, padR, padB);
                    pRc->left += padL;
                    pRc->top += padT;
                    pRc->right -= padR;
                    pRc->bottom -= padB;
                    return 0;
                }
            }
            break;
        }
        case WM_NCPAINT:
        {
            const LONG_PTR style = GetWindowLongPtrW(hWnd, GWL_STYLE);
            if ((style & ES_MULTILINE) != 0)
                DefSubclassProc(hWnd, uMsg, wParam, lParam);

            const auto& pal = ModernUI::GetPalette();
            HDC hdc = GetWindowDC(hWnd);
            if (hdc)
            {
                CRect rcWin;
                GetWindowRect(hWnd, &rcWin);
                rcWin.OffsetRect(-rcWin.left, -rcWin.top);

                // Exclude client area so padding fill never overdraws text or embedded spin control
                CRect rcClient;
                GetClientRect(hWnd, &rcClient);
                MapWindowPoints(hWnd, nullptr, reinterpret_cast<LPPOINT>(&rcClient), 2);
                CRect rcWinAbs;
                GetWindowRect(hWnd, &rcWinAbs);
                rcClient.OffsetRect(-rcWinAbs.left, -rcWinAbs.top);

                int save = SaveDC(hdc);
                ExcludeClipRect(hdc, rcClient.left, rcClient.top, rcClient.right, rcClient.bottom);

                const bool isReadOnly = (style & ES_READONLY) != 0;
                const bool isFocused = (GetFocus() == hWnd) && !isReadOnly;
                const bool isEnabled = IsWindowEnabled(hWnd) != FALSE;
                COLORREF bgFill = isEnabled ? pal.bg_control : pal.bg_control_disabled;
                HBRUSH hBg = CreateSolidBrush(bgFill);
                FillRect(hdc, &rcWin, hBg);
                DeleteObject(hBg);

                COLORREF border = !isEnabled ? pal.border_subtle : (isFocused ? pal.accent : pal.border_control);
                HBRUSH hBr = CreateSolidBrush(border);
                FrameRect(hdc, &rcWin, hBr);
                DeleteObject(hBr);

                if (isFocused && isEnabled && rcWin.Height() > 4)
                {
                    CRect rcBottom(rcWin.left + 1, rcWin.bottom - 2, rcWin.right - 1, rcWin.bottom - 1);
                    HBRUSH hAcc = CreateSolidBrush(pal.accent);
                    FillRect(hdc, &rcBottom, hAcc);
                    DeleteObject(hAcc);
                }
                RestoreDC(hdc, save);
                ReleaseDC(hWnd, hdc);
            }
            return 0;
        }
        case WM_SETFONT:
        {
            LRESULT res = DefSubclassProc(hWnd, uMsg, wParam, lParam);
            SetWindowPos(hWnd, nullptr, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);
            return res;
        }
        case WM_SETFOCUS:
        case WM_KILLFOCUS:
        case WM_ENABLE:
        {
            LRESULT res = DefSubclassProc(hWnd, uMsg, wParam, lParam);
            RedrawWindow(hWnd, nullptr, nullptr, RDW_FRAME | RDW_INVALIDATE);
            return res;
        }
        case WM_NCDESTROY:
            RemoveWindowSubclass(hWnd, ModernEditProc, uIdSubclass);
            return DefSubclassProc(hWnd, uMsg, wParam, lParam);
        }
        return DefSubclassProc(hWnd, uMsg, wParam, lParam);
    }

    HBRUSH GetCachedSolidBrush(COLORREF color, HBRUSH& hBrushCache, COLORREF& cachedColor)
    {
        if (hBrushCache == nullptr || cachedColor != color)
        {
            if (hBrushCache != nullptr)
                DeleteObject(hBrushCache);
            hBrushCache = CreateSolidBrush(color);
            cachedColor = color;
        }
        return hBrushCache;
    }

    LRESULT CALLBACK ModernPopupTabProc(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam, UINT_PTR uIdSubclass, DWORD_PTR)
    {
        switch (uMsg)
        {
        case WM_ERASEBKGND:
            return 1;
        case WM_PAINT:
        {
            PAINTSTRUCT ps{};
            HDC hdc = BeginPaint(hWnd, &ps);
            CRect rcClient;
            GetClientRect(hWnd, &rcClient);
            if (!rcClient.IsRectEmpty())
            {
                const auto& pal = ModernUI::GetPalette();
                const int dpi = GetWindowDpi(hWnd);

                CDC dcTarget;
                dcTarget.Attach(hdc);
                CDC memDC;
                memDC.CreateCompatibleDC(&dcTarget);
                CBitmap bmp;
                bmp.CreateCompatibleBitmap(&dcTarget, rcClient.Width(), rcClient.Height());
                CBitmap* pOldBmp = memDC.SelectObject(&bmp);
                memDC.FillSolidRect(&rcClient, pal.bg_window);

                HFONT hFont = reinterpret_cast<HFONT>(SendMessageW(hWnd, WM_GETFONT, 0, 0));
                if (!hFont)
                    hFont = static_cast<HFONT>(GetStockObject(DEFAULT_GUI_FONT));
                HFONT hOldFont = static_cast<HFONT>(memDC.SelectObject(hFont));

                const int count = TabCtrl_GetItemCount(hWnd);
                const int curSel = TabCtrl_GetCurSel(hWnd);
                const float radius = static_cast<float>(ModernUI::ScaleDPI(4, dpi));
                int maxBottom = 0;

                {
                    Gdiplus::Graphics g(memDC.GetSafeHdc());
                    g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
                    g.SetPixelOffsetMode(Gdiplus::PixelOffsetModeDefault);

                    for (int i = 0; i < count; i++)
                    {
                        CRect rcTab;
                        if (!TabCtrl_GetItemRect(hWnd, i, &rcTab))
                            continue;
                        if (rcTab.bottom > maxBottom)
                            maxBottom = rcTab.bottom;
                    }
                    if (maxBottom > 0 && rcClient.Height() > maxBottom + 4)
                    {
                        Gdiplus::GraphicsPath bodyPath;
                        BuildRoundedRect(bodyPath, 0.0f, static_cast<float>(maxBottom),
                            static_cast<float>(rcClient.Width() - 1),
                            static_cast<float>(rcClient.Height() - maxBottom - 1),
                            static_cast<float>(ModernUI::ScaleDPI(5, dpi)));
                        Gdiplus::Pen bodyPen(ToGdip(pal.border_subtle), 1.0f);
                        g.DrawPath(&bodyPen, &bodyPath);
                    }

                    for (int i = 0; i < count; i++)
                    {
                        CRect rcTab;
                        if (!TabCtrl_GetItemRect(hWnd, i, &rcTab))
                            continue;
                        rcTab.DeflateRect(ModernUI::ScaleDPI(2, dpi), ModernUI::ScaleDPI(1, dpi));
                        const bool active = (i == curSel);
                        if (active)
                        {
                            Gdiplus::GraphicsPath p;
                            BuildRoundedRect(p, static_cast<float>(rcTab.left), static_cast<float>(rcTab.top),
                                static_cast<float>((std::max)(2, rcTab.Width() - 1)),
                                static_cast<float>((std::max)(2, rcTab.Height() - 1)), radius);
                            Gdiplus::SolidBrush fill(ToGdip(pal.bg_tab_active));
                            g.FillPath(&fill, &p);
                            Gdiplus::Pen pen(ToGdip(pal.border_control), 1.0f);
                            g.DrawPath(&pen, &p);
                        }

                        wchar_t text[128]{};
                        TCITEMW tci{};
                        tci.mask = TCIF_TEXT;
                        tci.pszText = text;
                        tci.cchTextMax = 128;
                        TabCtrl_GetItem(hWnd, i, &tci);
                        memDC.SetBkMode(TRANSPARENT);
                        memDC.SetTextColor(active ? pal.text_primary : pal.text_secondary);
                        memDC.DrawTextW(text, &rcTab, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
                    }
                }

                memDC.SelectObject(hOldFont);
                dcTarget.BitBlt(0, 0, rcClient.Width(), rcClient.Height(), &memDC, 0, 0, SRCCOPY);
                memDC.SelectObject(pOldBmp);
                dcTarget.Detach();
            }
            EndPaint(hWnd, &ps);
            return 0;
        }
        case WM_NCDESTROY:
            RemoveWindowSubclass(hWnd, ModernPopupTabProc, uIdSubclass);
            return DefSubclassProc(hWnd, uMsg, wParam, lParam);
        }
        return DefSubclassProc(hWnd, uMsg, wParam, lParam);
    }

    LRESULT CALLBACK ModernPopupDlgProc(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam, UINT_PTR uIdSubclass, DWORD_PTR)
    {
        static HBRUSH s_bgBrush = nullptr;
        static COLORREF s_bgColor = CLR_INVALID;
        static HBRUSH s_ctrlBrush = nullptr;
        static COLORREF s_ctrlColor = CLR_INVALID;

        switch (uMsg)
        {
        case WM_ERASEBKGND:
        {
            HDC hdc = reinterpret_cast<HDC>(wParam);
            CRect rc;
            GetClientRect(hWnd, &rc);
            if (hdc && !rc.IsRectEmpty())
            {
                HBRUSH br = GetCachedSolidBrush(ModernUI::GetPalette().bg_window, s_bgBrush, s_bgColor);
                FillRect(hdc, &rc, br);
            }
            return 1;
        }
        case WM_CTLCOLORDLG:
        case WM_CTLCOLORSTATIC:
        case WM_CTLCOLORBTN:
        {
            HDC hdc = reinterpret_cast<HDC>(wParam);
            const auto& pal = ModernUI::GetPalette();
            if (hdc)
            {
                SetBkMode(hdc, TRANSPARENT);
                SetBkColor(hdc, pal.bg_window);
                SetTextColor(hdc, IsWindowEnabled(reinterpret_cast<HWND>(lParam)) ? pal.text_primary : pal.text_disabled);
            }
            return reinterpret_cast<LRESULT>(GetCachedSolidBrush(pal.bg_window, s_bgBrush, s_bgColor));
        }
        case WM_CTLCOLOREDIT:
        case WM_CTLCOLORLISTBOX:
        {
            HDC hdc = reinterpret_cast<HDC>(wParam);
            const auto& pal = ModernUI::GetPalette();
            if (hdc)
            {
                SetBkColor(hdc, pal.bg_control);
                SetTextColor(hdc, IsWindowEnabled(reinterpret_cast<HWND>(lParam)) ? pal.text_primary : pal.text_disabled);
            }
            return reinterpret_cast<LRESULT>(GetCachedSolidBrush(pal.bg_control, s_ctrlBrush, s_ctrlColor));
        }
        case WM_PARENTNOTIFY:
            if (LOWORD(wParam) == WM_CREATE && lParam != 0)
            {
                HWND hChild = reinterpret_cast<HWND>(lParam);
                wchar_t cls[32]{};
                GetClassNameW(hChild, cls, 32);
                if (_wcsicmp(cls, L"#32770") == 0)
                    ModernUI::ThemeExternalDialog(hChild, false);
                else
                    ModernUI::StyleDialogControls(hWnd, GetWindowDpi(hWnd));
            }
            break;
        case WM_SHOWWINDOW:
            if (wParam)
                ModernUI::StyleDialogControls(hWnd, GetWindowDpi(hWnd));
            break;
        case WM_NCDESTROY:
            RemoveWindowSubclass(hWnd, ModernPopupDlgProc, uIdSubclass);
            return DefSubclassProc(hWnd, uMsg, wParam, lParam);
        }
        return DefSubclassProc(hWnd, uMsg, wParam, lParam);
    }

    LRESULT CALLBACK ModernListFrameProc(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam, UINT_PTR uIdSubclass, DWORD_PTR)
    {
        switch (uMsg)
        {
        case WM_NCPAINT:
        {
            LRESULT res = DefSubclassProc(hWnd, uMsg, wParam, lParam);
            if ((GetWindowLongPtrW(hWnd, GWL_STYLE) & WS_BORDER) != 0)
            {
                HDC hdc = GetWindowDC(hWnd);
                if (hdc)
                {
                    CRect rcWin;
                    GetWindowRect(hWnd, &rcWin);
                    rcWin.OffsetRect(-rcWin.left, -rcWin.top);
                    const auto& pal = ModernUI::GetPalette();
                    HBRUSH hBr = CreateSolidBrush(pal.border_subtle);
                    FrameRect(hdc, &rcWin, hBr);
                    DeleteObject(hBr);
                    ReleaseDC(hWnd, hdc);
                }
            }
            return res;
        }
        case WM_NCDESTROY:
            RemoveWindowSubclass(hWnd, ModernListFrameProc, uIdSubclass);
            return DefSubclassProc(hWnd, uMsg, wParam, lParam);
        }
        return DefSubclassProc(hWnd, uMsg, wParam, lParam);
    }

    struct HeaderState
    {
        int hot_item{ -1 };
    };

    LRESULT CALLBACK ModernHeaderProc(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam, UINT_PTR uIdSubclass, DWORD_PTR dwRefData)
    {
        auto* pState = reinterpret_cast<HeaderState*>(dwRefData);
        switch (uMsg)
        {
        case WM_ERASEBKGND:
            return 1;
        case WM_PAINT:
        {
            PAINTSTRUCT ps{};
            HDC hdc = BeginPaint(hWnd, &ps);
            CRect rcClient;
            GetClientRect(hWnd, &rcClient);
            if (!rcClient.IsRectEmpty())
            {
                const auto& pal = ModernUI::GetPalette();
                const int dpi = GetWindowDpi(hWnd);

                CDC dcTarget;
                dcTarget.Attach(hdc);
                CDC memDC;
                memDC.CreateCompatibleDC(&dcTarget);
                CBitmap bmp;
                bmp.CreateCompatibleBitmap(&dcTarget, rcClient.Width(), rcClient.Height());
                CBitmap* pOldBmp = memDC.SelectObject(&bmp);
                memDC.FillSolidRect(&rcClient, pal.bg_card_alt);

                HFONT hFont = reinterpret_cast<HFONT>(SendMessageW(hWnd, WM_GETFONT, 0, 0));
                if (!hFont)
                    hFont = static_cast<HFONT>(GetStockObject(DEFAULT_GUI_FONT));
                HFONT hOldFont = static_cast<HFONT>(memDC.SelectObject(hFont));
                memDC.SetBkMode(TRANSPARENT);
                memDC.SetTextColor(pal.text_primary);

                const int count = Header_GetItemCount(hWnd);
                const int padX = ModernUI::ScaleDPI(8, dpi);
                CPen divPen(PS_SOLID, 1, pal.border_subtle);
                CPen* pOldPen = memDC.SelectObject(&divPen);

                for (int i = 0; i < count; i++)
                {
                    CRect rcItem;
                    if (!Header_GetItemRect(hWnd, i, &rcItem))
                        continue;
                    if (pState && pState->hot_item == i)
                        memDC.FillSolidRect(&rcItem, pal.bg_control_hover);

                    wchar_t text[256]{};
                    HDITEMW hdi{};
                    hdi.mask = HDI_TEXT | HDI_FORMAT;
                    hdi.pszText = text;
                    hdi.cchTextMax = 256;
                    Header_GetItem(hWnd, i, &hdi);

                    UINT align = DT_LEFT;
                    if ((hdi.fmt & HDF_JUSTIFYMASK) == HDF_RIGHT)
                        align = DT_RIGHT;
                    else if ((hdi.fmt & HDF_JUSTIFYMASK) == HDF_CENTER)
                        align = DT_CENTER;

                    CRect rcText = rcItem;
                    rcText.DeflateRect(padX, 0);
                    memDC.DrawTextW(text, &rcText, align | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);

                    // Subtle column separator between columns (avoid redundant trailing divider)
                    if (i + 1 < count)
                    {
                        memDC.MoveTo(rcItem.right - 1, rcItem.top + ModernUI::ScaleDPI(4, dpi));
                        memDC.LineTo(rcItem.right - 1, rcItem.bottom - ModernUI::ScaleDPI(4, dpi));
                    }
                }

                // Bottom separator line
                memDC.MoveTo(0, rcClient.bottom - 1);
                memDC.LineTo(rcClient.right, rcClient.bottom - 1);
                memDC.SelectObject(pOldPen);
                memDC.SelectObject(hOldFont);

                dcTarget.BitBlt(0, 0, rcClient.Width(), rcClient.Height(), &memDC, 0, 0, SRCCOPY);
                memDC.SelectObject(pOldBmp);
                dcTarget.Detach();
            }
            EndPaint(hWnd, &ps);
            return 0;
        }
        case WM_MOUSEMOVE:
            if (pState)
            {
                HDHITTESTINFO hti{};
                hti.pt.x = static_cast<short>(LOWORD(lParam));
                hti.pt.y = static_cast<short>(HIWORD(lParam));
                int hit = static_cast<int>(SendMessageW(hWnd, HDM_HITTEST, 0, reinterpret_cast<LPARAM>(&hti)));
                if (hit != pState->hot_item)
                {
                    pState->hot_item = hit;
                    TRACKMOUSEEVENT tme{ sizeof(TRACKMOUSEEVENT), TME_LEAVE, hWnd, 0 };
                    TrackMouseEvent(&tme);
                    InvalidateRect(hWnd, nullptr, FALSE);
                }
            }
            break;
        case WM_MOUSELEAVE:
            if (pState && pState->hot_item != -1)
            {
                pState->hot_item = -1;
                InvalidateRect(hWnd, nullptr, FALSE);
            }
            break;
        case WM_NCDESTROY:
            RemoveWindowSubclass(hWnd, ModernHeaderProc, uIdSubclass);
            delete pState;
            return DefSubclassProc(hWnd, uMsg, wParam, lParam);
        }
        return DefSubclassProc(hWnd, uMsg, wParam, lParam);
    }

    struct SpinState
    {
        int hot_half{ 0 };     // 0=none, 1=up, 2=down
        int pressed_half{ 0 };
    };

    LRESULT CALLBACK ModernSpinProc(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam, UINT_PTR uIdSubclass, DWORD_PTR dwRefData)
    {
        auto* pState = reinterpret_cast<SpinState*>(dwRefData);
        switch (uMsg)
        {
        case WM_ERASEBKGND:
            return 1;
        case WM_PAINT:
        {
            PAINTSTRUCT ps{};
            HDC hdc = BeginPaint(hWnd, &ps);
            CRect rcClient;
            GetClientRect(hWnd, &rcClient);
            if (!rcClient.IsRectEmpty())
            {
                const auto& pal = ModernUI::GetPalette();
                const int dpi = GetWindowDpi(hWnd);
                const bool isEnabled = IsWindowEnabled(hWnd) != FALSE;

                CDC dcTarget;
                dcTarget.Attach(hdc);
                CDC memDC;
                memDC.CreateCompatibleDC(&dcTarget);
                CBitmap bmp;
                bmp.CreateCompatibleBitmap(&dcTarget, rcClient.Width(), rcClient.Height());
                CBitmap* pOldBmp = memDC.SelectObject(&bmp);

                const int midY = rcClient.Height() / 2;
                CRect rcUp(0, 0, rcClient.Width(), midY);
                CRect rcDown(0, midY, rcClient.Width(), rcClient.Height());

                auto halfBg = [&](int half) -> COLORREF {
                    if (!isEnabled)
                        return pal.bg_control_disabled;
                    if (pState && pState->pressed_half == half)
                        return pal.bg_control_pressed;
                    if (pState && pState->hot_half == half)
                        return pal.bg_control_hover;
                    return pal.bg_control;
                };

                memDC.FillSolidRect(&rcUp, halfBg(1));
                memDC.FillSolidRect(&rcDown, halfBg(2));

                // Draw crisp left separator (if embedded in Edit) or outer frame + middle divider
                bool parentIsEdit = false;
                if (HWND hPar = GetParent(hWnd))
                {
                    wchar_t pCls[32]{};
                    GetClassNameW(hPar, pCls, 32);
                    parentIsEdit = (_wcsicmp(pCls, L"Edit") == 0);
                }
                if (parentIsEdit)
                {
                    memDC.FillSolidRect(0, 0, 1, rcClient.Height(), pal.border_subtle);
                    memDC.FillSolidRect(1, midY, (std::max)(0, rcClient.Width() - 1), 1, pal.border_subtle);
                }
                else
                {
                    CBrush borderBr(isEnabled ? pal.border_control : pal.border_subtle);
                    memDC.FrameRect(&rcClient, &borderBr);
                    memDC.FillSolidRect(1, midY, (std::max)(0, rcClient.Width() - 2), 1, pal.border_subtle);
                }

                {
                    Gdiplus::Graphics g(memDC.GetSafeHdc());
                    g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
                    g.SetPixelOffsetMode(Gdiplus::PixelOffsetModeDefault);
                    COLORREF arrowCr = isEnabled ? pal.text_primary : pal.text_disabled;
                    Gdiplus::Pen arrowPen(ToGdip(arrowCr), (std::max)(1.2f, static_cast<float>(ModernUI::ScaleDPI(1, dpi))));
                    arrowPen.SetStartCap(Gdiplus::LineCapRound);
                    arrowPen.SetEndCap(Gdiplus::LineCapRound);
                    arrowPen.SetLineJoin(Gdiplus::LineJoinRound);

                    float cx = rcClient.Width() * 0.5f;
                    float dx = (std::max)(2.5f, rcClient.Width() * 0.22f);
                    float dy = (std::max)(1.8f, midY * 0.24f);

                    float upCy = rcUp.top + rcUp.Height() * 0.52f;
                    Gdiplus::PointF upPts[3] = {
                        Gdiplus::PointF(cx - dx, upCy + dy * 0.5f),
                        Gdiplus::PointF(cx, upCy - dy * 0.6f),
                        Gdiplus::PointF(cx + dx, upCy + dy * 0.5f)
                    };
                    g.DrawLines(&arrowPen, upPts, 3);

                    float dnCy = rcDown.top + rcDown.Height() * 0.48f;
                    Gdiplus::PointF dnPts[3] = {
                        Gdiplus::PointF(cx - dx, dnCy - dy * 0.5f),
                        Gdiplus::PointF(cx, dnCy + dy * 0.6f),
                        Gdiplus::PointF(cx + dx, dnCy - dy * 0.5f)
                    };
                    g.DrawLines(&arrowPen, dnPts, 3);
                }

                dcTarget.BitBlt(0, 0, rcClient.Width(), rcClient.Height(), &memDC, 0, 0, SRCCOPY);
                memDC.SelectObject(pOldBmp);
                dcTarget.Detach();
            }
            EndPaint(hWnd, &ps);
            return 0;
        }
        case WM_MOUSEMOVE:
            if (pState)
            {
                CRect rcClient;
                GetClientRect(hWnd, &rcClient);
                int y = static_cast<short>(HIWORD(lParam));
                int half = (y < rcClient.Height() / 2) ? 1 : 2;
                if (half != pState->hot_half)
                {
                    pState->hot_half = half;
                    TRACKMOUSEEVENT tme{ sizeof(TRACKMOUSEEVENT), TME_LEAVE, hWnd, 0 };
                    TrackMouseEvent(&tme);
                    InvalidateRect(hWnd, nullptr, FALSE);
                }
            }
            break;
        case WM_MOUSELEAVE:
            if (pState && (pState->hot_half != 0 || pState->pressed_half != 0))
            {
                pState->hot_half = 0;
                pState->pressed_half = 0;
                InvalidateRect(hWnd, nullptr, FALSE);
            }
            break;
        case WM_LBUTTONDOWN:
            if (pState)
            {
                CRect rcClient;
                GetClientRect(hWnd, &rcClient);
                int y = static_cast<short>(HIWORD(lParam));
                pState->pressed_half = (y < rcClient.Height() / 2) ? 1 : 2;
                InvalidateRect(hWnd, nullptr, FALSE);
            }
            break;
        case WM_LBUTTONUP:
        case WM_CAPTURECHANGED:
            if (pState && pState->pressed_half != 0)
            {
                pState->pressed_half = 0;
                InvalidateRect(hWnd, nullptr, FALSE);
            }
            break;
        case WM_ENABLE:
        {
            LRESULT res = DefSubclassProc(hWnd, uMsg, wParam, lParam);
            InvalidateRect(hWnd, nullptr, FALSE);
            return res;
        }
        case WM_NCDESTROY:
            RemoveWindowSubclass(hWnd, ModernSpinProc, uIdSubclass);
            delete pState;
            return DefSubclassProc(hWnd, uMsg, wParam, lParam);
        }
        return DefSubclassProc(hWnd, uMsg, wParam, lParam);
    }

    struct ComboState
    {
        bool hot{ false };
    };

    LRESULT CALLBACK ModernComboBoxProc(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam, UINT_PTR uIdSubclass, DWORD_PTR dwRefData)
    {
        static HBRUSH s_listBrush = nullptr;
        static COLORREF s_listColor = CLR_INVALID;
        auto* pState = reinterpret_cast<ComboState*>(dwRefData);

        switch (uMsg)
        {
        case WM_ERASEBKGND:
            return 1;
        case WM_CTLCOLORLISTBOX:
        {
            HDC hdc = reinterpret_cast<HDC>(wParam);
            const auto& pal = ModernUI::GetPalette();
            if (hdc)
            {
                SetBkColor(hdc, pal.bg_card);
                SetTextColor(hdc, pal.text_primary);
            }
            return reinterpret_cast<LRESULT>(GetCachedSolidBrush(pal.bg_card, s_listBrush, s_listColor));
        }
        case WM_PAINT:
        {
            PAINTSTRUCT ps{};
            HDC hdc = BeginPaint(hWnd, &ps);
            CRect rcClient;
            GetClientRect(hWnd, &rcClient);
            if (!rcClient.IsRectEmpty())
            {
                const auto& pal = ModernUI::GetPalette();
                const int dpi = GetWindowDpi(hWnd);
                const bool isEnabled = IsWindowEnabled(hWnd) != FALSE;
                const bool isFocused = (GetFocus() == hWnd);
                const bool isDropped = (SendMessageW(hWnd, CB_GETDROPPEDSTATE, 0, 0) != 0);
                const COLORREF parentBg = IsChildInsideAnyGroupBox(hWnd) ? pal.bg_card : pal.bg_window;

                COLORREF fill = pal.bg_control;
                COLORREF border = pal.border_control;
                COLORREF txtColor = pal.text_primary;
                COLORREF arrowColor = pal.text_secondary;
                if (!isEnabled)
                {
                    fill = pal.bg_control_disabled;
                    border = pal.border_subtle;
                    txtColor = pal.text_disabled;
                    arrowColor = pal.text_disabled;
                }
                else if (isDropped)
                {
                    fill = pal.bg_control_pressed;
                    border = pal.accent;
                }
                else if (isFocused)
                {
                    if (pState && pState->hot)
                        fill = pal.bg_control_hover;
                    border = pal.accent;
                }
                else if (pState && pState->hot)
                {
                    fill = pal.bg_control_hover;
                    border = ModernUI::BlendColor(pal.border_control, pal.accent, 0.35);
                }

                CDC dcTarget;
                dcTarget.Attach(hdc);
                CDC memDC;
                memDC.CreateCompatibleDC(&dcTarget);
                CBitmap bmp;
                bmp.CreateCompatibleBitmap(&dcTarget, rcClient.Width(), rcClient.Height());
                CBitmap* pOldBmp = memDC.SelectObject(&bmp);
                memDC.FillSolidRect(&rcClient, parentBg);

                {
                    Gdiplus::Graphics g(memDC.GetSafeHdc());
                    g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
                    g.SetPixelOffsetMode(Gdiplus::PixelOffsetModeDefault);

                    float radius = static_cast<float>(ModernUI::ScaleDPI(5, dpi));
                    Gdiplus::GraphicsPath path;
                    BuildRoundedRect(path, 0.0f, 0.0f,
                        static_cast<float>(rcClient.Width() - 1),
                        static_cast<float>(rcClient.Height() - 1),
                        radius);
                    Gdiplus::SolidBrush fillBrush(ToGdip(fill));
                    g.FillPath(&fillBrush, &path);
                    Gdiplus::Pen borderPen(ToGdip(border), 1.0f);
                    g.DrawPath(&borderPen, &path);

                    // Chevron arrow on the right
                    const float cx = static_cast<float>(rcClient.Width() - ModernUI::ScaleDPI(12, dpi));
                    const float cy = static_cast<float>(rcClient.Height()) * 0.5f;
                    const float dx = static_cast<float>((std::max)(3, ModernUI::ScaleDPI(3, dpi)));
                    const float dy = static_cast<float>((std::max)(2, ModernUI::ScaleDPI(2, dpi)));
                    Gdiplus::Pen arrowPen(ToGdip(arrowColor), (std::max)(1.3f, static_cast<float>(ModernUI::ScaleDPI(1, dpi))));
                    arrowPen.SetStartCap(Gdiplus::LineCapRound);
                    arrowPen.SetEndCap(Gdiplus::LineCapRound);
                    arrowPen.SetLineJoin(Gdiplus::LineJoinRound);
                    Gdiplus::PointF pts[3] = {
                        Gdiplus::PointF(cx - dx, cy - dy * 0.5f),
                        Gdiplus::PointF(cx, cy + dy * 0.6f),
                        Gdiplus::PointF(cx + dx, cy - dy * 0.5f)
                    };
                    g.DrawLines(&arrowPen, pts, 3);
                }

                int curSel = static_cast<int>(SendMessageW(hWnd, CB_GETCURSEL, 0, 0));
                if (curSel >= 0)
                {
                    int len = static_cast<int>(SendMessageW(hWnd, CB_GETLBTEXTLEN, static_cast<WPARAM>(curSel), 0));
                    if (len > 0 && len != CB_ERR)
                    {
                        CString text;
                        SendMessageW(hWnd, CB_GETLBTEXT, static_cast<WPARAM>(curSel), reinterpret_cast<LPARAM>(text.GetBuffer(len + 1)));
                        text.ReleaseBuffer();

                        HFONT hFont = reinterpret_cast<HFONT>(SendMessageW(hWnd, WM_GETFONT, 0, 0));
                        if (!hFont)
                            hFont = static_cast<HFONT>(GetStockObject(DEFAULT_GUI_FONT));
                        HFONT hOldFont = static_cast<HFONT>(memDC.SelectObject(hFont));
                        CRect rcText = rcClient;
                        rcText.left += ModernUI::ScaleDPI(8, dpi);
                        rcText.right -= ModernUI::ScaleDPI(22, dpi);
                        memDC.SetBkMode(TRANSPARENT);
                        memDC.SetTextColor(txtColor);
                        memDC.DrawTextW(text, &rcText, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
                        memDC.SelectObject(hOldFont);
                    }
                }

                dcTarget.BitBlt(0, 0, rcClient.Width(), rcClient.Height(), &memDC, 0, 0, SRCCOPY);
                memDC.SelectObject(pOldBmp);
                dcTarget.Detach();
            }
            EndPaint(hWnd, &ps);
            return 0;
        }
        case WM_MOUSEMOVE:
            if (pState && !pState->hot)
            {
                pState->hot = true;
                TRACKMOUSEEVENT tme{ sizeof(TRACKMOUSEEVENT), TME_LEAVE, hWnd, 0 };
                TrackMouseEvent(&tme);
                InvalidateRect(hWnd, nullptr, FALSE);
            }
            break;
        case WM_MOUSELEAVE:
            if (pState && pState->hot)
            {
                pState->hot = false;
                InvalidateRect(hWnd, nullptr, FALSE);
            }
            break;
        case WM_LBUTTONDOWN:
        case WM_LBUTTONDBLCLK:
        case WM_SETFOCUS:
        case WM_KILLFOCUS:
        case WM_ENABLE:
        case CB_SETCURSEL:
        case WM_SETTEXT:
        {
            LRESULT res = DefSubclassProc(hWnd, uMsg, wParam, lParam);
            InvalidateRect(hWnd, nullptr, FALSE);
            return res;
        }
        case WM_NCDESTROY:
            RemoveWindowSubclass(hWnd, ModernComboBoxProc, uIdSubclass);
            delete pState;
            return DefSubclassProc(hWnd, uMsg, wParam, lParam);
        }
        return DefSubclassProc(hWnd, uMsg, wParam, lParam);
    }
}

namespace ModernUI
{
    void EnableDarkModeForApp()
    {
        RefreshThemeCache();
        auto& api = GetUxThemeApi();
        api.EnsureLoaded();
        if (api.set_preferred_app_mode)
            api.set_preferred_app_mode(theApp.m_general_data.ui_dark_mode ? ForceDark : ForceLight);
        if (api.flush_menu_themes)
            api.flush_menu_themes();
    }

    void RefreshThemeCache()
    {
        ThemePalette fresh = BuildPalette();
        std::lock_guard<std::mutex> lock(GetPaletteMutex());
        MutablePalette() = fresh;
    }

    const ThemePalette& GetPalette()
    {
        static bool s_initialized = []() {
            RefreshThemeCache();
            return true;
        }();
        (void)s_initialized;
        return MutablePalette();
    }

    bool IsDarkMode()
    {
        return GetPalette().is_dark;
    }

    int ScaleDPI(int value, int dpi)
    {
        return MulDiv(value, dpi > 0 ? dpi : 96, 96);
    }

    int GetWindowDpi(HWND hWnd)
    {
        if (IsWindow(hWnd))
        {
            CRect rc;
            GetWindowRect(hWnd, &rc);
            UINT dx = 0, dy = 0;
            if (theApp.DPIFromRect(rc, &dx, &dy) && dx > 0)
                return static_cast<int>(dx);
        }
        int appDpi = theApp.GetDpi();
        return appDpi > 0 ? appDpi : 96;
    }

    COLORREF BlendColor(COLORREF c1, COLORREF c2, double alpha_c2)
    {
        alpha_c2 = (std::max)(0.0, (std::min)(1.0, alpha_c2));
        double alpha_c1 = 1.0 - alpha_c2;
        BYTE r = static_cast<BYTE>(GetRValue(c1) * alpha_c1 + GetRValue(c2) * alpha_c2 + 0.5);
        BYTE g = static_cast<BYTE>(GetGValue(c1) * alpha_c1 + GetGValue(c2) * alpha_c2 + 0.5);
        BYTE b = static_cast<BYTE>(GetBValue(c1) * alpha_c1 + GetBValue(c2) * alpha_c2 + 0.5);
        return RGB(r, g, b);
    }

    void ApplyWindowTheme(HWND hWnd, bool is_top_level)
    {
        if (!IsWindow(hWnd))
            return;
        theApp.EnsureGdiplusInitialized();
        const auto& pal = GetPalette();
        auto& api = GetUxThemeApi();
        api.EnsureLoaded();

        if (api.allow_dark_mode_for_window)
            api.allow_dark_mode_for_window(hWnd, pal.is_dark ? TRUE : FALSE);

        if (is_top_level && theApp.m_win_version.IsWindows10OrLater())
        {
            BOOL dark = pal.is_dark ? TRUE : FALSE;
            if (FAILED(DwmSetWindowAttribute(hWnd, DWMWA_USE_IMMERSIVE_DARK_MODE, &dark, sizeof(dark))))
            {
                DwmSetWindowAttribute(hWnd, 19, &dark, sizeof(dark));
            }
            if (theApp.m_win_version.IsWindows11OrLater())
            {
                DWORD cornerPref = DWMWCP_ROUND;
                DwmSetWindowAttribute(hWnd, DWMWA_WINDOW_CORNER_PREFERENCE, &cornerPref, sizeof(cornerPref));
                COLORREF captionColor = pal.bg_window;
                COLORREF textColor = pal.text_primary;
                DwmSetWindowAttribute(hWnd, DWMWA_CAPTION_COLOR, &captionColor, sizeof(captionColor));
                DwmSetWindowAttribute(hWnd, DWMWA_TEXT_COLOR, &textColor, sizeof(textColor));
            }
        }
    }

    void StyleDialogControls(HWND hDlg, int dpi)
    {
        (void)dpi;
        if (!IsWindow(hDlg))
            return;
        const auto& pal = GetPalette();
        auto& api = GetUxThemeApi();
        api.EnsureLoaded();

        if (api.set_window_theme)
            api.set_window_theme(hDlg, pal.is_dark ? L"DarkMode_Explorer" : L"Explorer", nullptr);

        auto stripClientEdgeAndBorder = [](HWND h) {
            LONG_PTR ex = GetWindowLongPtrW(h, GWL_EXSTYLE);
            if (ex & WS_EX_CLIENTEDGE)
                SetWindowLongPtrW(h, GWL_EXSTYLE, ex & ~WS_EX_CLIENTEDGE);
            LONG_PTR st = GetWindowLongPtrW(h, GWL_STYLE);
            if ((st & WS_BORDER) == 0)
                SetWindowLongPtrW(h, GWL_STYLE, st | WS_BORDER);
        };

        for (HWND hChild = GetWindow(hDlg, GW_CHILD); hChild != nullptr; hChild = GetWindow(hChild, GW_HWNDNEXT))
        {
            if (api.allow_dark_mode_for_window)
                api.allow_dark_mode_for_window(hChild, pal.is_dark ? TRUE : FALSE);

            wchar_t cls[64]{};
            GetClassNameW(hChild, cls, 64);

            if (_wcsicmp(cls, L"Button") == 0)
            {
                LONG_PTR style = GetWindowLongPtrW(hChild, GWL_STYLE);
                LONG_PTR btnType = style & BS_TYPEMASK;
                if (btnType == BS_GROUPBOX)
                {
                    DWORD_PTR ref = 0;
                    if (!GetWindowSubclass(hChild, ModernGroupBoxProc, kGroupBoxSubclassId, &ref))
                        SetWindowSubclass(hChild, ModernGroupBoxProc, kGroupBoxSubclassId, 0);
                }
                else if (btnType == BS_PUSHBUTTON || btnType == BS_DEFPUSHBUTTON ||
                         btnType == BS_AUTOCHECKBOX || btnType == BS_CHECKBOX ||
                         btnType == BS_AUTO3STATE || btnType == BS_3STATE ||
                         btnType == BS_AUTORADIOBUTTON || btnType == BS_RADIOBUTTON)
                {
                    DWORD_PTR ref = 0;
                    if (!GetWindowSubclass(hChild, ModernButtonProc, kButtonSubclassId, &ref))
                        SetWindowSubclass(hChild, ModernButtonProc, kButtonSubclassId, reinterpret_cast<DWORD_PTR>(new ButtonState{}));
                    InvalidateRect(hChild, nullptr, FALSE);
                }
            }
            else if (_wcsicmp(cls, L"Edit") == 0)
            {
                if (api.set_window_theme)
                    api.set_window_theme(hChild, pal.is_dark ? L"DarkMode_CFD" : L"Explorer", nullptr);
                DWORD_PTR ref = 0;
                if (!GetWindowSubclass(hChild, ModernEditProc, kEditSubclassId, &ref))
                    SetWindowSubclass(hChild, ModernEditProc, kEditSubclassId, 0);
                // Recalculate single-line vertical centering immediately after subclassing
                SetWindowPos(hChild, nullptr, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);
                // Theme embedded spin controls (e.g. CSpinEdit's child CSpinButtonCtrl)
                for (HWND hSpin = GetWindow(hChild, GW_CHILD); hSpin != nullptr; hSpin = GetWindow(hSpin, GW_HWNDNEXT))
                {
                    if (api.allow_dark_mode_for_window)
                        api.allow_dark_mode_for_window(hSpin, pal.is_dark ? TRUE : FALSE);
                    if (api.set_window_theme)
                        api.set_window_theme(hSpin, pal.is_dark ? L"DarkMode_Explorer" : L"Explorer", nullptr);
                    DWORD_PTR spinRef = 0;
                    if (!GetWindowSubclass(hSpin, ModernSpinProc, kSpinSubclassId, &spinRef))
                        SetWindowSubclass(hSpin, ModernSpinProc, kSpinSubclassId, reinterpret_cast<DWORD_PTR>(new SpinState{}));
                    InvalidateRect(hSpin, nullptr, FALSE);
                }
                RedrawWindow(hChild, nullptr, nullptr, RDW_FRAME | RDW_INVALIDATE);
            }
            else if (_wcsicmp(cls, L"ComboBox") == 0)
            {
                if (api.set_window_theme)
                    api.set_window_theme(hChild, pal.is_dark ? L"DarkMode_CFD" : L"Explorer", nullptr);
                SendMessageW(hChild, CB_SETITEMHEIGHT, static_cast<WPARAM>(-1), ScaleDPI(16, dpi));
                SendMessageW(hChild, CB_SETITEMHEIGHT, 0, ScaleDPI(24, dpi));
                DWORD_PTR cmbRef = 0;
                if (!GetWindowSubclass(hChild, ModernComboBoxProc, kComboSubclassId, &cmbRef))
                    SetWindowSubclass(hChild, ModernComboBoxProc, kComboSubclassId, reinterpret_cast<DWORD_PTR>(new ComboState{}));
                InvalidateRect(hChild, nullptr, FALSE);
                COMBOBOXINFO cbi{};
                cbi.cbSize = sizeof(cbi);
                if (GetComboBoxInfo(hChild, &cbi))
                {
                    if (cbi.hwndList)
                    {
                        if (api.allow_dark_mode_for_window)
                            api.allow_dark_mode_for_window(cbi.hwndList, pal.is_dark ? TRUE : FALSE);
                        if (api.set_window_theme)
                            api.set_window_theme(cbi.hwndList, pal.is_dark ? L"DarkMode_Explorer" : L"Explorer", nullptr);
                        stripClientEdgeAndBorder(cbi.hwndList);
                        DWORD_PTR dropRef = 0;
                        if (!GetWindowSubclass(cbi.hwndList, ModernListFrameProc, kListSubclassId, &dropRef))
                            SetWindowSubclass(cbi.hwndList, ModernListFrameProc, kListSubclassId, 0);
                        SetWindowPos(cbi.hwndList, nullptr, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);
                    }
                    if (cbi.hwndItem)
                    {
                        if (api.allow_dark_mode_for_window)
                            api.allow_dark_mode_for_window(cbi.hwndItem, pal.is_dark ? TRUE : FALSE);
                        if (api.set_window_theme)
                            api.set_window_theme(cbi.hwndItem, pal.is_dark ? L"DarkMode_CFD" : L"Explorer", nullptr);
                    }
                }
            }
            else if (_wcsicmp(cls, L"ListBox") == 0)
            {
                if (api.set_window_theme)
                    api.set_window_theme(hChild, pal.is_dark ? L"DarkMode_Explorer" : L"Explorer", nullptr);
                stripClientEdgeAndBorder(hChild);
                DWORD_PTR listRef = 0;
                if (!GetWindowSubclass(hChild, ModernListFrameProc, kListSubclassId, &listRef))
                    SetWindowSubclass(hChild, ModernListFrameProc, kListSubclassId, 0);
                SetWindowPos(hChild, nullptr, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);
            }
            else if (_wcsicmp(cls, L"SysListView32") == 0)
            {
                if (api.set_window_theme)
                    api.set_window_theme(hChild, pal.is_dark ? L"DarkMode_Explorer" : L"Explorer", nullptr);
                ListView_SetExtendedListViewStyleEx(hChild, LVS_EX_DOUBLEBUFFER, LVS_EX_DOUBLEBUFFER);
                ListView_SetBkColor(hChild, pal.bg_card);
                ListView_SetTextBkColor(hChild, pal.bg_card);
                ListView_SetTextColor(hChild, pal.text_primary);
                stripClientEdgeAndBorder(hChild);
                DWORD_PTR listRef = 0;
                if (!GetWindowSubclass(hChild, ModernListFrameProc, kListSubclassId, &listRef))
                    SetWindowSubclass(hChild, ModernListFrameProc, kListSubclassId, 0);
                SetWindowPos(hChild, nullptr, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);
                HWND hHeader = ListView_GetHeader(hChild);
                if (hHeader)
                {
                    if (api.allow_dark_mode_for_window)
                        api.allow_dark_mode_for_window(hHeader, pal.is_dark ? TRUE : FALSE);
                    if (api.set_window_theme)
                        api.set_window_theme(hHeader, pal.is_dark ? L"DarkMode_ItemsView" : L"ItemsView", nullptr);
                    DWORD_PTR hdrRef = 0;
                    if (!GetWindowSubclass(hHeader, ModernHeaderProc, kHeaderSubclassId, &hdrRef))
                        SetWindowSubclass(hHeader, ModernHeaderProc, kHeaderSubclassId, reinterpret_cast<DWORD_PTR>(new HeaderState{}));
                    InvalidateRect(hHeader, nullptr, FALSE);
                }
                for (HWND hSub = GetWindow(hChild, GW_CHILD); hSub != nullptr; hSub = GetWindow(hSub, GW_HWNDNEXT))
                {
                    wchar_t subCls[32]{};
                    GetClassNameW(hSub, subCls, 32);
                    if (_wcsicmp(subCls, L"Edit") == 0)
                    {
                        if (api.allow_dark_mode_for_window)
                            api.allow_dark_mode_for_window(hSub, pal.is_dark ? TRUE : FALSE);
                        if (api.set_window_theme)
                            api.set_window_theme(hSub, pal.is_dark ? L"DarkMode_CFD" : L"Explorer", nullptr);
                        DWORD_PTR edRef = 0;
                        if (!GetWindowSubclass(hSub, ModernEditProc, kEditSubclassId, &edRef))
                            SetWindowSubclass(hSub, ModernEditProc, kEditSubclassId, 0);
                        SetWindowPos(hSub, nullptr, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);
                    }
                }
            }
            else if (_wcsicmp(cls, L"msctls_updown32") == 0)
            {
                if (api.set_window_theme)
                    api.set_window_theme(hChild, pal.is_dark ? L"DarkMode_Explorer" : L"Explorer", nullptr);
                DWORD_PTR spinRef = 0;
                if (!GetWindowSubclass(hChild, ModernSpinProc, kSpinSubclassId, &spinRef))
                    SetWindowSubclass(hChild, ModernSpinProc, kSpinSubclassId, reinterpret_cast<DWORD_PTR>(new SpinState{}));
                InvalidateRect(hChild, nullptr, FALSE);
            }
            else if (_wcsicmp(cls, L"msctls_trackbar32") == 0 ||
                     _wcsicmp(cls, L"ScrollBar") == 0)
            {
                if (api.set_window_theme)
                    api.set_window_theme(hChild, pal.is_dark ? L"DarkMode_Explorer" : L"Explorer", nullptr);
            }
        }
    }

    void RegisterGroupBoxTag(HWND hGroupBox, UINT dlgId, LPCTSTR rawTag)
    {
        if (!IsWindow(hGroupBox) || rawTag == nullptr || *rawTag == L'\0')
            return;
        wchar_t cls[32]{};
        GetClassNameW(hGroupBox, cls, 32);
        if (_wcsicmp(cls, L"Button") != 0)
            return;
        LONG_PTR style = GetWindowLongPtrW(hGroupBox, GWL_STYLE);
        if ((style & BS_TYPEMASK) != BS_GROUPBOX)
            return;
        std::lock_guard<std::mutex> lock(g_groupTagMutex);
        g_groupTagMap[hGroupBox] = { dlgId, rawTag };
    }

    void CollectVisibleGroupBoxes(HWND hDlg, std::vector<GroupCardInfo>& out_cards, HFONT section_font)
    {
        out_cards.clear();
        if (!IsWindow(hDlg))
            return;

        const int dpi = GetWindowDpi(hDlg);
        const int idealHeaderH = ScaleDPI(28, dpi);
        const int minHeaderH = ScaleDPI(18, dpi);
        const int titlePadX = ScaleDPI(10, dpi);
        const int iconGap = ScaleDPI(6, dpi);
        const int iconSize = GetInfoIconSize(dpi);
        HDC hMeasureDC = GetDC(hDlg);
        HFONT hUseFont = section_font ? section_font : static_cast<HFONT>(GetStockObject(DEFAULT_GUI_FONT));
        HFONT hOldFont = hMeasureDC ? static_cast<HFONT>(SelectObject(hMeasureDC, hUseFont)) : nullptr;

        for (HWND hChild = GetWindow(hDlg, GW_CHILD); hChild != nullptr; hChild = GetWindow(hChild, GW_HWNDNEXT))
        {
            if ((GetWindowLongPtrW(hChild, GWL_STYLE) & WS_VISIBLE) == 0)
                continue;
            wchar_t cls[32]{};
            GetClassNameW(hChild, cls, 32);
            if (_wcsicmp(cls, L"Button") == 0)
            {
                LONG_PTR style = GetWindowLongPtrW(hChild, GWL_STYLE);
                if ((style & BS_TYPEMASK) == BS_GROUPBOX)
                {
                    GroupCardInfo info;
                    GetWindowRect(hChild, &info.rect);
                    MapWindowPoints(nullptr, hDlg, reinterpret_cast<LPPOINT>(&info.rect), 2);
                    int len = GetWindowTextLengthW(hChild);
                    if (len > 0)
                    {
                        GetWindowTextW(hChild, info.title.GetBuffer(len + 1), len + 1);
                        info.title.ReleaseBuffer();
                    }
                    info.enabled = IsWindowEnabled(hChild) != FALSE;

                    int minChildTop = info.rect.bottom;
                    bool hasChildInside = false;
                    for (HWND hOther = GetWindow(hDlg, GW_CHILD); hOther != nullptr; hOther = GetWindow(hOther, GW_HWNDNEXT))
                    {
                        if (hOther == hChild || (GetWindowLongPtrW(hOther, GWL_STYLE) & WS_VISIBLE) == 0)
                            continue;
                        wchar_t oCls[32]{};
                        GetClassNameW(hOther, oCls, 32);
                        if (_wcsicmp(oCls, L"Button") == 0 && ((GetWindowLongPtrW(hOther, GWL_STYLE) & BS_TYPEMASK) == BS_GROUPBOX))
                            continue;
                        CRect rcOther;
                        GetWindowRect(hOther, &rcOther);
                        MapWindowPoints(nullptr, hDlg, reinterpret_cast<LPPOINT>(&rcOther), 2);
                        if (info.rect.PtInRect(rcOther.CenterPoint()))
                        {
                            if (rcOther.top < minChildTop)
                                minChildTop = rcOther.top;
                            hasChildInside = true;
                        }
                    }

                    int headerH = idealHeaderH;
                    if (hasChildInside)
                    {
                        int maxSafeH = minChildTop - info.rect.top - ScaleDPI(4, dpi);
                        headerH = (std::max)(minHeaderH, (std::min)(idealHeaderH, maxSafeH));
                    }
                    info.header_bottom = (std::min)(info.rect.bottom, info.rect.top + headerH);

                    {
                        std::lock_guard<std::mutex> lock(g_groupTagMutex);
                        auto it = g_groupTagMap.find(hChild);
                        if (it != g_groupTagMap.end())
                        {
                            const wchar_t* desc = LookupCategoryDescription(it->second.dlgId, it->second.rawTag);
                            if (desc != nullptr)
                                info.info_text = desc;
                        }
                    }
                    if (!info.title.IsEmpty() && !info.info_text.IsEmpty() && hMeasureDC != nullptr)
                    {
                        CRect rcCalc(0, 0, 0, 0);
                        DrawTextW(hMeasureDC, info.title.GetString(), -1, &rcCalc, DT_CALCRECT | DT_SINGLELINE | DT_NOPREFIX);
                        const int titleW = rcCalc.Width();
                        const int maxRight = info.rect.right - titlePadX;
                        const int iconLeft = (std::min)(maxRight - iconSize, static_cast<int>(info.rect.left) + titlePadX + titleW + iconGap);
                        const int iconTop = info.rect.top + (info.header_bottom - info.rect.top - iconSize) / 2;
                        if (iconLeft > info.rect.left + titlePadX + ScaleDPI(12, dpi))
                            info.info_icon_rect = CRect(iconLeft, iconTop, iconLeft + iconSize, iconTop + iconSize);
                    }

                    out_cards.push_back(std::move(info));
                }
            }
        }

        if (hMeasureDC != nullptr)
        {
            if (hOldFont != nullptr)
                SelectObject(hMeasureDC, hOldFont);
            ReleaseDC(hDlg, hMeasureDC);
        }
    }

    bool IsControlInsideCard(HWND hDlg, HWND hCtrl, const std::vector<GroupCardInfo>& cards)
    {
        if (cards.empty() || !IsWindow(hCtrl))
            return false;

        wchar_t cls[32]{};
        GetClassNameW(hCtrl, cls, 32);
        if (_wcsicmp(cls, L"Button") == 0)
        {
            LONG_PTR style = GetWindowLongPtrW(hCtrl, GWL_STYLE);
            if ((style & BS_TYPEMASK) == BS_GROUPBOX)
                return false;
        }

        CRect rcCtrl;
        GetWindowRect(hCtrl, &rcCtrl);
        MapWindowPoints(nullptr, hDlg, reinterpret_cast<LPPOINT>(&rcCtrl), 2);
        CPoint ptCenter = rcCtrl.CenterPoint();
        for (const auto& card : cards)
        {
            if (card.rect.PtInRect(ptCenter))
                return true;
        }
        return false;
    }

    bool IsChildInsideAnyGroupBox(HWND hChild)
    {
        return ::IsChildInsideAnyGroupBox(hChild);
    }

    void ThemeExternalDialog(HWND hDlg, bool is_top_level)
    {
        if (!IsWindow(hDlg))
            return;
        ApplyWindowTheme(hDlg, is_top_level);
        int dpi = GetWindowDpi(hDlg);
        StyleDialogControls(hDlg, dpi);

        DWORD_PTR dlgRef = 0;
        if (!GetWindowSubclass(hDlg, ModernPopupDlgProc, kPopupDlgSubclassId, &dlgRef))
            SetWindowSubclass(hDlg, ModernPopupDlgProc, kPopupDlgSubclassId, 0);

        for (HWND hChild = GetWindow(hDlg, GW_CHILD); hChild != nullptr; hChild = GetWindow(hChild, GW_HWNDNEXT))
        {
            wchar_t cls[64]{};
            GetClassNameW(hChild, cls, 64);
            if (_wcsicmp(cls, L"#32770") == 0)
            {
                ThemeExternalDialog(hChild, false);
            }
            else if (_wcsicmp(cls, L"SysTabControl32") == 0)
            {
                DWORD_PTR tabRef = 0;
                if (!GetWindowSubclass(hChild, ModernPopupTabProc, kPopupTabSubclassId, &tabRef))
                    SetWindowSubclass(hChild, ModernPopupTabProc, kPopupTabSubclassId, 0);
                InvalidateRect(hChild, nullptr, FALSE);
            }
            else if (_wcsicmp(cls, L"AfxWnd140su") == 0 || wcsncmp(cls, L"AfxWnd", 6) == 0)
            {
                // CMFCPropertySheet host container inside CMFCColorDialog
                ThemeExternalDialog(hChild, false);
            }
        }
        InvalidateRect(hDlg, nullptr, TRUE);
    }

    void DrawOwnerDrawModernButton(HWND hWnd, HDC hdcTarget, bool is_pressed, bool is_hot, bool is_disabled, bool is_focused, bool draw_eyedropper)
    {
        if (!IsWindow(hWnd) || !hdcTarget)
            return;
        CRect rcClient;
        GetClientRect(hWnd, &rcClient);
        if (rcClient.IsRectEmpty())
            return;

        const auto& pal = GetPalette();
        const int dpi = GetWindowDpi(hWnd);
        const UINT uiState = static_cast<UINT>(SendMessageW(hWnd, WM_QUERYUISTATE, 0, 0));
        const bool hideAccel = (uiState & UISF_HIDEACCEL) != 0;
        const bool hideFocus = (uiState & UISF_HIDEFOCUS) != 0;

        COLORREF fill = pal.bg_control;
        COLORREF border = pal.border_control;
        COLORREF txtColor = pal.text_primary;
        if (is_disabled)
        {
            fill = pal.bg_control_disabled;
            border = pal.border_subtle;
            txtColor = pal.text_disabled;
        }
        else if (is_pressed)
        {
            fill = pal.bg_control_pressed;
        }
        else if (is_hot)
        {
            fill = pal.bg_control_hover;
            border = BlendColor(pal.border_control, pal.accent, 0.35);
        }

        int len = GetWindowTextLengthW(hWnd);
        CString text;
        if (len > 0)
        {
            GetWindowTextW(hWnd, text.GetBuffer(len + 1), len + 1);
            text.ReleaseBuffer();
        }
        HFONT hFont = reinterpret_cast<HFONT>(SendMessageW(hWnd, WM_GETFONT, 0, 0));
        if (!hFont)
            hFont = static_cast<HFONT>(GetStockObject(DEFAULT_GUI_FONT));

        CDC dcTarget;
        dcTarget.Attach(hdcTarget);
        CDC memDC;
        memDC.CreateCompatibleDC(&dcTarget);
        CBitmap bmp;
        bmp.CreateCompatibleBitmap(&dcTarget, rcClient.Width(), rcClient.Height());
        CBitmap* pOldBmp = memDC.SelectObject(&bmp);
        memDC.FillSolidRect(&rcClient, pal.bg_window);

        {
            Gdiplus::Graphics g(memDC.GetSafeHdc());
            g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
            g.SetPixelOffsetMode(Gdiplus::PixelOffsetModeDefault);

            float radius = static_cast<float>(ScaleDPI(5, dpi));
            Gdiplus::GraphicsPath path;
            BuildRoundedRect(path, 0.0f, 0.0f, static_cast<float>(rcClient.Width() - 1),
                static_cast<float>(rcClient.Height() - 1), radius);
            Gdiplus::SolidBrush fillBrush(ToGdip(fill));
            g.FillPath(&fillBrush, &path);
            Gdiplus::Pen borderPen(ToGdip(border), 1.0f);
            g.DrawPath(&borderPen, &path);

            if (is_focused && !is_disabled && !hideFocus)
            {
                Gdiplus::GraphicsPath focusPath;
                BuildRoundedRect(focusPath, 2.0f, 2.0f, static_cast<float>(rcClient.Width()) - 5.0f,
                    static_cast<float>(rcClient.Height()) - 5.0f, (std::max)(2.0f, radius - 2.0f));
                Gdiplus::Pen focusPen(ToGdip(pal.accent, 210), 1.0f);
                g.DrawPath(&focusPen, &focusPath);
            }

            if (draw_eyedropper)
            {
                const float iconSz = static_cast<float>(ScaleDPI(12, dpi));
                const float ox = static_cast<float>(ScaleDPI(10, dpi));
                const float oy = (static_cast<float>(rcClient.Height()) - iconSz) * 0.5f;
                Gdiplus::Pen iconPen(ToGdip(txtColor), 1.35f);
                iconPen.SetLineCap(Gdiplus::LineCapRound, Gdiplus::LineCapRound, Gdiplus::DashCapFlat);
                iconPen.SetLineJoin(Gdiplus::LineJoinRound);
                g.DrawLine(&iconPen, ox + 1.0f, oy + iconSz - 1.0f, ox + iconSz * 0.62f, oy + iconSz * 0.38f);
                g.DrawLine(&iconPen, ox + iconSz * 0.45f, oy + iconSz * 0.25f, ox + iconSz * 0.75f, oy + iconSz * 0.55f);
                Gdiplus::SolidBrush bulbBrush(ToGdip(txtColor));
                g.FillEllipse(&bulbBrush, ox + iconSz * 0.58f, oy, iconSz * 0.40f, iconSz * 0.40f);
            }
        }

        CRect rcText = rcClient;
        if (draw_eyedropper)
            rcText.left += ScaleDPI(20, dpi);
        if (!text.IsEmpty())
        {
            HFONT hOldFont = static_cast<HFONT>(memDC.SelectObject(hFont));
            memDC.SetBkMode(TRANSPARENT);
            memDC.SetTextColor(txtColor);
            UINT dtFlags = DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS;
            if (hideAccel)
                dtFlags |= DT_HIDEPREFIX;
            memDC.DrawTextW(text, &rcText, dtFlags);
            memDC.SelectObject(hOldFont);
        }

        dcTarget.BitBlt(0, 0, rcClient.Width(), rcClient.Height(), &memDC, 0, 0, SRCCOPY);
        memDC.SelectObject(pOldBmp);
        dcTarget.Detach();
    }

    void DrawModernComboItem(LPDRAWITEMSTRUCT lpDIS)
    {
        if (!lpDIS || !lpDIS->hDC)
            return;

        const auto& pal = GetPalette();
        const int dpi = GetWindowDpi(lpDIS->hwndItem);
        CRect rcItem = lpDIS->rcItem;
        const bool isEditFace = (lpDIS->itemState & ODS_COMBOBOXEDIT) != 0;
        const bool selected = (lpDIS->itemState & ODS_SELECTED) != 0;
        const bool disabled = (lpDIS->itemState & ODS_DISABLED) != 0;

        CDC dc;
        dc.Attach(lpDIS->hDC);

        COLORREF bg = isEditFace
            ? (disabled ? pal.bg_control_disabled : pal.bg_control)
            : (selected && !disabled ? pal.list_selected_bg : pal.bg_card);
        dc.FillSolidRect(&rcItem, bg);

        if (!isEditFace && selected && !disabled && rcItem.Height() > 6)
        {
            Gdiplus::Graphics g(dc.GetSafeHdc());
            g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
            g.SetPixelOffsetMode(Gdiplus::PixelOffsetModeDefault);
            float indW = static_cast<float>((std::max)(2, ScaleDPI(3, dpi)));
            float indH = static_cast<float>(rcItem.Height()) * 0.56f;
            float indX = static_cast<float>(rcItem.left + ScaleDPI(3, dpi));
            float indY = static_cast<float>(rcItem.top) + (static_cast<float>(rcItem.Height()) - indH) * 0.5f;
            Gdiplus::GraphicsPath indPath;
            BuildRoundedRect(indPath, indX, indY, indW, indH, indW * 0.5f);
            Gdiplus::SolidBrush indBrush(ToGdip(pal.accent));
            g.FillPath(&indBrush, &indPath);
        }

        if (lpDIS->itemID != static_cast<UINT>(-1) && IsWindow(lpDIS->hwndItem))
        {
            int len = static_cast<int>(SendMessageW(lpDIS->hwndItem, CB_GETLBTEXTLEN, static_cast<WPARAM>(lpDIS->itemID), 0));
            if (len > 0 && len != CB_ERR)
            {
                CString text;
                SendMessageW(lpDIS->hwndItem, CB_GETLBTEXT, static_cast<WPARAM>(lpDIS->itemID), reinterpret_cast<LPARAM>(text.GetBuffer(len + 1)));
                text.ReleaseBuffer();

                CRect rcText = rcItem;
                rcText.left += isEditFace ? ScaleDPI(6, dpi) : ScaleDPI(11, dpi);
                rcText.right -= ScaleDPI(8, dpi);
                dc.SetBkMode(TRANSPARENT);
                dc.SetTextColor(disabled ? pal.text_disabled : pal.text_primary);
                dc.DrawTextW(text, &rcText, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
            }
        }

        dc.Detach();
    }

    void PaintDialogBackground(HWND hDlg, CDC* pDC, const CRect& client_rect, const std::vector<GroupCardInfo>& cards, HFONT section_font, int dpi, int hot_info_idx)
    {
        if (!pDC || client_rect.IsRectEmpty())
            return;

        const auto& pal = GetPalette();
        if (cards.empty())
        {
            pDC->FillSolidRect(&client_rect, pal.bg_window);
            return;
        }

        CDC memDC;
        memDC.CreateCompatibleDC(pDC);
        CBitmap bmp;
        bmp.CreateCompatibleBitmap(pDC, client_rect.Width(), client_rect.Height());
        CBitmap* pOldBmp = memDC.SelectObject(&bmp);
        memDC.FillSolidRect(&client_rect, pal.bg_window);

        const int titlePadX = ScaleDPI(10, dpi);
        const int defaultHeaderH = ScaleDPI(22, dpi);
        const int iconGap = ScaleDPI(6, dpi);
        HFONT hUseFont = section_font ? section_font : static_cast<HFONT>(GetStockObject(DEFAULT_GUI_FONT));

        for (size_t idx = 0; idx < cards.size(); ++idx)
        {
            const auto& card = cards[idx];
            if (card.rect.IsRectEmpty())
                continue;

            const int cardTop = card.rect.top;
            const int headerBottom = (card.header_bottom > cardTop)
                ? card.header_bottom
                : (std::min)(static_cast<int>(card.rect.bottom), static_cast<int>(cardTop + defaultHeaderH));
            const bool isInfoHot = (static_cast<int>(idx) == hot_info_idx);

            {
                Gdiplus::Graphics g(memDC.GetSafeHdc());
                g.SetSmoothingMode(Gdiplus::SmoothingModeHighQuality);
                g.SetPixelOffsetMode(Gdiplus::PixelOffsetModeDefault);

                const float radius = static_cast<float>(ScaleDPI(7, dpi));
                Gdiplus::GraphicsPath cardPath;
                BuildRoundedRect(cardPath,
                    static_cast<float>(card.rect.left),
                    static_cast<float>(cardTop),
                    static_cast<float>(card.rect.Width() - 1),
                    static_cast<float>((std::max)(2, static_cast<int>(card.rect.bottom - cardTop - 1))),
                    radius);

                Gdiplus::SolidBrush fillBrush(ToGdip(pal.bg_card));
                g.FillPath(&fillBrush, &cardPath);

                // Tinted blue header strip clipped cleanly to the top rounded corners of the card
                if (headerBottom > cardTop + 2)
                {
                    g.SetClip(&cardPath);
                    Gdiplus::SolidBrush hdrBrush(ToGdip(pal.card_header_bg));
                    g.FillRectangle(&hdrBrush,
                        static_cast<float>(card.rect.left),
                        static_cast<float>(cardTop),
                        static_cast<float>(card.rect.Width()),
                        static_cast<float>(headerBottom - cardTop));
                    Gdiplus::Pen hdrDivPen(ToGdip(pal.card_header_border), 1.0f);
                    g.DrawLine(&hdrDivPen,
                        static_cast<float>(card.rect.left),
                        static_cast<float>(headerBottom),
                        static_cast<float>(card.rect.right - 1),
                        static_cast<float>(headerBottom));
                    g.ResetClip();
                }

                Gdiplus::Pen borderPen(ToGdip(pal.border_subtle), 1.0f);
                g.DrawPath(&borderPen, &cardPath);

                if (!card.info_icon_rect.IsRectEmpty())
                {
                    const CRect& ir = card.info_icon_rect;
                    const float diameter = static_cast<float>(ir.Width() - 2);
                    const COLORREF ringColor = isInfoHot
                        ? pal.accent
                        : BlendColor(pal.card_header_text, pal.card_header_bg, 0.32);
                    const COLORREF badgeFill = isInfoHot
                        ? pal.accent
                        : BlendColor(pal.card_header_bg, pal.card_header_text, 0.08);
                    const float strokeW = (dpi >= 144) ? 1.25f : 1.0f;

                    g.SetPixelOffsetMode(Gdiplus::PixelOffsetModeHalf);
                    Gdiplus::SolidBrush badgeBrush(ToGdip(badgeFill));
                    g.FillEllipse(&badgeBrush,
                        static_cast<float>(ir.left) + 0.5f,
                        static_cast<float>(ir.top) + 0.5f,
                        diameter, diameter);
                    Gdiplus::Pen ringPen(ToGdip(ringColor), strokeW);
                    g.DrawEllipse(&ringPen,
                        static_cast<float>(ir.left) + 0.5f,
                        static_cast<float>(ir.top) + 0.5f,
                        diameter, diameter);
                }
            }

            if (!card.title.IsEmpty())
            {
                const int titleRight = card.info_icon_rect.IsRectEmpty()
                    ? (card.rect.right - titlePadX)
                    : (std::max)(card.rect.left + titlePadX, card.info_icon_rect.left - iconGap);
                CRect rcTitle(card.rect.left + titlePadX, cardTop, titleRight, headerBottom);
                HFONT hOldFont = static_cast<HFONT>(memDC.SelectObject(hUseFont));
                memDC.SetBkMode(TRANSPARENT);
                memDC.SetTextColor(card.enabled ? pal.card_header_text : pal.text_disabled);
                memDC.DrawTextW(card.title, &rcTitle, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
                memDC.SelectObject(hOldFont);
            }

            // Draw pixel-aligned geometric 'i' glyph inside the circle so it never blurs at any DPI
            if (!card.info_icon_rect.IsRectEmpty())
            {
                const CRect& ir = card.info_icon_rect;
                const int iconSize = ir.Width();
                const int cx = ir.left + iconSize / 2;
                const int cy = ir.top + iconSize / 2;
                const int w = (dpi >= 144) ? 2 : 1;
                const int stemX = (w == 2) ? (cx - 1) : cx;
                const COLORREF fg = isInfoHot ? pal.accent_text : card.enabled ? pal.card_header_text : pal.text_disabled;

                const int dotTop = cy - ScaleDPI(3, dpi);
                const int stemTop = cy - ScaleDPI(1, dpi);
                const int stemBottom = cy + ScaleDPI(4, dpi);
                memDC.FillSolidRect(stemX, dotTop, w, w, fg);
                memDC.FillSolidRect(stemX, stemTop, w, (std::max)(w + 1, stemBottom - stemTop), fg);
            }
        }

        int savedDC = pDC->SaveDC();
        if (IsWindow(hDlg))
        {
            for (HWND hChild = GetWindow(hDlg, GW_CHILD); hChild != nullptr; hChild = GetWindow(hChild, GW_HWNDNEXT))
            {
                if ((GetWindowLongPtrW(hChild, GWL_STYLE) & WS_VISIBLE) == 0)
                    continue;
                wchar_t cls[32]{};
                GetClassNameW(hChild, cls, 32);
                bool exclude = false;
                if (_wcsicmp(cls, L"Button") == 0)
                {
                    LONG_PTR btnType = GetWindowLongPtrW(hChild, GWL_STYLE) & BS_TYPEMASK;
                    exclude = (btnType != BS_GROUPBOX);
                }
                else if (_wcsicmp(cls, L"Edit") == 0 ||
                         _wcsicmp(cls, L"ComboBox") == 0 ||
                         _wcsicmp(cls, L"ListBox") == 0 ||
                         _wcsicmp(cls, L"SysListView32") == 0 ||
                         _wcsicmp(cls, L"SysTabControl32") == 0 ||
                         _wcsicmp(cls, L"msctls_updown32") == 0 ||
                         _wcsicmp(cls, L"msctls_trackbar32") == 0)
                {
                    exclude = true;
                }
                if (exclude)
                {
                    CRect rcChild;
                    GetWindowRect(hChild, &rcChild);
                    MapWindowPoints(nullptr, hDlg, reinterpret_cast<LPPOINT>(&rcChild), 2);
                    pDC->ExcludeClipRect(&rcChild);
                }
            }
        }
        pDC->BitBlt(0, 0, client_rect.Width(), client_rect.Height(), &memDC, 0, 0, SRCCOPY);
        pDC->RestoreDC(savedDC);
        memDC.SelectObject(pOldBmp);
    }

    void ShowCategoryInfoTip(HWND hOwnerDlg, const CRect& iconRectClient, const CString& text, int dpi)
    {
        if (!IsWindow(hOwnerDlg) || text.IsEmpty())
        {
            HideCategoryInfoTip();
            return;
        }

        static bool classRegistered = false;
        if (!classRegistered)
        {
            WNDCLASSEXW wc{};
            wc.cbSize = sizeof(wc);
            wc.style = CS_HREDRAW | CS_VREDRAW | CS_DROPSHADOW;
            wc.lpfnWndProc = CategoryTipWndProc;
            wc.hInstance = GetModuleHandleW(nullptr);
            wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
            wc.lpszClassName = kCategoryTipClass;
            RegisterClassExW(&wc);
            classRegistered = true;
        }

        HWND hRootOwner = GetAncestor(hOwnerDlg, GA_ROOT);
        if (!IsWindow(hRootOwner))
            hRootOwner = hOwnerDlg;

        if (!IsWindow(g_categoryTipHwnd))
        {
            g_categoryTipHwnd = CreateWindowExW(
                WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE,
                kCategoryTipClass,
                L"",
                WS_POPUP,
                0, 0, 0, 0,
                hRootOwner,
                nullptr,
                GetModuleHandleW(nullptr),
                nullptr);
        }
        else if (GetWindow(g_categoryTipHwnd, GW_OWNER) != hRootOwner)
        {
            SetWindowLongPtrW(g_categoryTipHwnd, GWLP_HWNDPARENT, reinterpret_cast<LONG_PTR>(hRootOwner));
        }
        if (!IsWindow(g_categoryTipHwnd))
            return;

        if (theApp.m_win_version.IsWindows11OrLater())
        {
            DWORD pref = 3; // DWMWCP_ROUNDSMALL
            DwmSetWindowAttribute(g_categoryTipHwnd, DWMWA_WINDOW_CORNER_PREFERENCE, &pref, sizeof(pref));
        }

        g_categoryTipText = text;
        g_categoryTipDpi = dpi;

        const int padX = ScaleDPI(9, dpi);
        const int padY = ScaleDPI(6, dpi);
        const int maxTextW = ScaleDPI(215, dpi);

        CRect rcMeasure(0, 0, maxTextW, 0);
        HDC hdc = GetDC(g_categoryTipHwnd);
        if (hdc)
        {
            NONCLIENTMETRICSW ncm{};
            ncm.cbSize = sizeof(ncm);
            HFONT hFont = nullptr;
            if (SystemParametersInfoForDpi(SPI_GETNONCLIENTMETRICS, sizeof(ncm), &ncm, 0, dpi))
            {
                ncm.lfMessageFont.lfHeight = -MulDiv(9, dpi, 72);
                ncm.lfMessageFont.lfWeight = FW_NORMAL;
                hFont = CreateFontIndirectW(&ncm.lfMessageFont);
            }
            HFONT hOldFont = hFont ? static_cast<HFONT>(SelectObject(hdc, hFont)) : nullptr;
            DrawTextW(hdc, g_categoryTipText.GetString(), -1, &rcMeasure, DT_LEFT | DT_WORDBREAK | DT_CALCRECT | DT_NOPREFIX);
            if (hOldFont)
                SelectObject(hdc, hOldFont);
            if (hFont)
                DeleteObject(hFont);
            ReleaseDC(g_categoryTipHwnd, hdc);
        }

        const int tipW = rcMeasure.Width() + padX * 2 + 2;
        const int tipH = rcMeasure.Height() + padY * 2 + 2;

        CRect rcIconScreen = iconRectClient;
        MapWindowPoints(hOwnerDlg, nullptr, reinterpret_cast<LPPOINT>(&rcIconScreen), 2);

        const int gap = ScaleDPI(5, dpi);
        int x = rcIconScreen.left - ScaleDPI(4, dpi);
        int y = rcIconScreen.bottom + gap;

        HMONITOR hMon = MonitorFromRect(&rcIconScreen, MONITOR_DEFAULTTONEAREST);
        MONITORINFO mi{};
        mi.cbSize = sizeof(mi);
        if (GetMonitorInfoW(hMon, &mi))
        {
            const RECT& work = mi.rcWork;
            if (x + tipW > work.right - 4)
                x = (std::max)(static_cast<int>(work.left) + 4, static_cast<int>(work.right) - 4 - tipW);
            if (x < work.left + 4)
                x = work.left + 4;
            if (y + tipH > work.bottom - 4)
                y = (std::max)(static_cast<int>(work.top) + 4, static_cast<int>(rcIconScreen.top) - gap - tipH);
        }

        SetWindowPos(g_categoryTipHwnd, HWND_TOP, x, y, tipW, tipH, SWP_NOACTIVATE | SWP_SHOWWINDOW);
        InvalidateRect(g_categoryTipHwnd, nullptr, FALSE);
        UpdateWindow(g_categoryTipHwnd);
    }

    void HideCategoryInfoTip()
    {
        if (IsWindow(g_categoryTipHwnd) && IsWindowVisible(g_categoryTipHwnd))
            ShowWindow(g_categoryTipHwnd, SW_HIDE);
    }
}

IMPLEMENT_DYNAMIC(CModernCheckListBox, CCheckListBox)

BEGIN_MESSAGE_MAP(CModernCheckListBox, CCheckListBox)
    ON_WM_ERASEBKGND()
    ON_WM_LBUTTONDOWN()
END_MESSAGE_MAP()

void CModernCheckListBox::PreSubclassWindow()
{
    CCheckListBox::PreSubclassWindow();
    ModifyStyleEx(WS_EX_CLIENTEDGE, 0);
    ModifyStyle(0, WS_BORDER);
    int dpi = ModernUI::GetWindowDpi(m_hWnd);
    SetItemHeight(0, ModernUI::ScaleDPI(26, dpi));
}

BOOL CModernCheckListBox::OnChildNotify(UINT message, WPARAM wParam, LPARAM lParam, LRESULT* pResult)
{
    // Bypass CCheckListBox::PreDrawItem so MFC does not draw a duplicate native checkbox on the left.
    if (message == WM_DRAWITEM)
    {
        DrawItem(reinterpret_cast<LPDRAWITEMSTRUCT>(lParam));
        return TRUE;
    }
    if (message == WM_MEASUREITEM)
    {
        MeasureItem(reinterpret_cast<LPMEASUREITEMSTRUCT>(lParam));
        return TRUE;
    }
    return CCheckListBox::OnChildNotify(message, wParam, lParam, pResult);
}

void CModernCheckListBox::OnLButtonDown(UINT nFlags, CPoint point)
{
    int dpi = ModernUI::GetWindowDpi(m_hWnd);
    int padX = ModernUI::ScaleDPI(8, dpi);
    int boxSz = ModernUI::ScaleDPI(14, dpi);
    CPoint ptForward = point;
    if (point.x >= padX - 4 && point.x <= padX + boxSz + 6)
        ptForward.x = 2;
    else
        ptForward.x = 1000;
    CCheckListBox::OnLButtonDown(nFlags, ptForward);
}

BOOL CModernCheckListBox::OnEraseBkgnd(CDC* pDC)
{
    CRect rc;
    GetClientRect(&rc);
    pDC->FillSolidRect(&rc, ModernUI::GetPalette().bg_card);
    return TRUE;
}

void CModernCheckListBox::MeasureItem(LPMEASUREITEMSTRUCT lpMeasureItemStruct)
{
    int dpi = ModernUI::GetWindowDpi(m_hWnd);
    lpMeasureItemStruct->itemHeight = ModernUI::ScaleDPI(26, dpi);
}

void CModernCheckListBox::DrawItem(LPDRAWITEMSTRUCT lpDrawItemStruct)
{
    if (lpDrawItemStruct->itemID == static_cast<UINT>(-1))
        return;

    CDC dc;
    dc.Attach(lpDrawItemStruct->hDC);

    const auto& pal = ModernUI::GetPalette();
    int dpi = ModernUI::GetWindowDpi(m_hWnd);

    CRect rcItem = lpDrawItemStruct->rcItem;
    const bool selected = (lpDrawItemStruct->itemState & ODS_SELECTED) != 0;
    const bool disabled = (lpDrawItemStruct->itemState & ODS_DISABLED) != 0;
    const bool checked = (GetCheck(static_cast<int>(lpDrawItemStruct->itemID)) == BST_CHECKED);

    COLORREF bg = selected ? pal.list_selected_bg : pal.bg_card;
    dc.FillSolidRect(&rcItem, bg);

    // Draw a single crisp Fluent checkbox at the far-left edge with generous breathing room
    const int boxSz = ModernUI::ScaleDPI(14, dpi);
    const int padX = ModernUI::ScaleDPI(8, dpi);
    const int boxY = rcItem.top + (rcItem.Height() - boxSz) / 2;

    {
        Gdiplus::Graphics g(dc.GetSafeHdc());
        g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
        g.SetPixelOffsetMode(Gdiplus::PixelOffsetModeDefault);

        Gdiplus::GraphicsPath path;
        BuildRoundedRect(path, static_cast<float>(rcItem.left + padX), static_cast<float>(boxY),
            static_cast<float>(boxSz - 1), static_cast<float>(boxSz - 1), static_cast<float>(ModernUI::ScaleDPI(3, dpi)));

        COLORREF boxFill = checked ? (disabled ? pal.border_control : pal.accent) : pal.bg_control;
        COLORREF boxBorder = checked ? boxFill : (disabled ? pal.border_subtle : pal.border_control);
        Gdiplus::SolidBrush fillBrush(ToGdip(boxFill));
        g.FillPath(&fillBrush, &path);
        Gdiplus::Pen borderPen(ToGdip(boxBorder), 1.0f);
        g.DrawPath(&borderPen, &path);

        if (checked)
        {
            Gdiplus::Pen checkPen(ToGdip(disabled ? pal.text_disabled : pal.accent_text), 1.7f);
            checkPen.SetStartCap(Gdiplus::LineCapRound);
            checkPen.SetEndCap(Gdiplus::LineCapRound);
            checkPen.SetLineJoin(Gdiplus::LineJoinRound);
            Gdiplus::PointF pts[3] = {
                Gdiplus::PointF(rcItem.left + padX + boxSz * 0.22f, boxY + boxSz * 0.52f),
                Gdiplus::PointF(rcItem.left + padX + boxSz * 0.43f, boxY + boxSz * 0.73f),
                Gdiplus::PointF(rcItem.left + padX + boxSz * 0.78f, boxY + boxSz * 0.29f)
            };
            g.DrawLines(&checkPen, pts, 3);
        }
    }

    CString text;
    GetText(static_cast<int>(lpDrawItemStruct->itemID), text);
    CRect rcText = rcItem;
    rcText.left += padX + boxSz + ModernUI::ScaleDPI(10, dpi);
    rcText.right -= ModernUI::ScaleDPI(8, dpi);
    dc.SetBkMode(TRANSPARENT);
    dc.SetTextColor(disabled ? pal.text_disabled : pal.text_primary);
    dc.DrawTextW(text, &rcText, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);

    dc.Detach();
}
