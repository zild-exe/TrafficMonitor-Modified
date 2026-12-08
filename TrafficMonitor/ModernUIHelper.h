#pragma once
#include <vector>

namespace ModernUI
{
    struct ThemePalette
    {
        bool is_dark{ false };
        COLORREF bg_window{};
        COLORREF bg_card{};
        COLORREF bg_card_alt{};
        COLORREF bg_control{};
        COLORREF bg_control_hover{};
        COLORREF bg_control_pressed{};
        COLORREF bg_control_disabled{};
        COLORREF bg_tab_hover{};
        COLORREF bg_tab_active{};
        COLORREF border_subtle{};
        COLORREF border_control{};
        COLORREF text_primary{};
        COLORREF text_secondary{};
        COLORREF text_disabled{};
        COLORREF accent{};
        COLORREF accent_hover{};
        COLORREF accent_pressed{};
        COLORREF accent_text{};
        COLORREF link_color{};
        COLORREF list_selected_bg{};
        COLORREF card_header_bg{};
        COLORREF card_header_border{};
        COLORREF card_header_text{};
    };

    struct GroupCardInfo
    {
        CRect rect;
        CString title;
        bool enabled{ true };
        int header_bottom{ 0 };
        CRect info_icon_rect;
        CString info_text;
    };

    // Initializes app-level dark mode menu/scrollbar support cleanly on Win10 1903+/Win11.
    void EnableDarkModeForApp();

    // Refreshes cached theme & accent palette from system settings.
    void RefreshThemeCache();

    // Returns the cached theme palette (light or dark based on Windows AppsUseLightTheme).
    const ThemePalette& GetPalette();

    bool IsDarkMode();
    int ScaleDPI(int value, int dpi);
    int GetWindowDpi(HWND hWnd);
    COLORREF BlendColor(COLORREF c1, COLORREF c2, double alpha_c2);

    // Applies DWM dark mode, rounded corners (Win11), and seamless caption color.
    void ApplyWindowTheme(HWND hWnd, bool is_top_level);

    // Subclasses standard Win32 controls in a dialog for Fluent Light/Dark rendering.
    void StyleDialogControls(HWND hDlg, int dpi);

    // Records original resource tag (e.g. "TXT_DISPLAY_SETTINGS") on a BS_GROUPBOX before translation.
    void RegisterGroupBoxTag(HWND hGroupBox, UINT dlgId, LPCTSTR rawTag);

    // Collects visible BS_GROUPBOX rects in parent client coordinates and computes crisp info badge rects.
    void CollectVisibleGroupBoxes(HWND hDlg, std::vector<GroupCardInfo>& out_cards, HFONT section_font = nullptr);

    // Returns true if hCtrl's center falls inside any visible GroupBox card.
    bool IsControlInsideCard(HWND hDlg, HWND hCtrl, const std::vector<GroupCardInfo>& cards);

    // Fast check whether a child control sits inside any sibling BS_GROUPBOX in its parent.
    bool IsChildInsideAnyGroupBox(HWND hChild);

    // Applies Fluent Light/Dark theme, crisp outlines, and background brushes to non-CBaseDialog popups (e.g. CMFCColorDialog).
    void ThemeExternalDialog(HWND hDlg, bool is_top_level);

    // Draws an owner-draw button (e.g. CMFCButton inside CMFCColorDialog) using Fluent Light/Dark styling.
    void DrawOwnerDrawModernButton(HWND hWnd, HDC hdcTarget, bool is_pressed, bool is_hot, bool is_disabled, bool is_focused, bool draw_eyedropper);

    // Draws an owner-draw ComboBox dropdown item (and edit face fallback) using Fluent Light/Dark styling.
    void DrawModernComboItem(LPDRAWITEMSTRUCT lpDIS);

    // Paints double-buffered dialog background, rounded section cards, and crisp circular (i) category badges.
    void PaintDialogBackground(HWND hDlg, CDC* pDC, const CRect& client_rect, const std::vector<GroupCardInfo>& cards, HFONT section_font, int dpi, int hot_info_idx = -1);

    // Shows or hides a compact fluent hover popup explaining the hovered category.
    void ShowCategoryInfoTip(HWND hOwnerDlg, const CRect& iconRectClient, const CString& text, int dpi);
    void HideCategoryInfoTip();
}

// Reusable modern CheckListBox matching Light/Dark Fluent styling (used for SetItemOrder/SelectConnections).
class CModernCheckListBox : public CCheckListBox
{
    DECLARE_DYNAMIC(CModernCheckListBox)
public:
    virtual BOOL OnChildNotify(UINT message, WPARAM wParam, LPARAM lParam, LRESULT* pResult) override;
    virtual void DrawItem(LPDRAWITEMSTRUCT lpDrawItemStruct) override;
    virtual void MeasureItem(LPMEASUREITEMSTRUCT lpMeasureItemStruct) override;
protected:
    virtual void PreSubclassWindow() override;
    DECLARE_MESSAGE_MAP()
    afx_msg BOOL OnEraseBkgnd(CDC* pDC);
    afx_msg void OnLButtonDown(UINT nFlags, CPoint point);
};
