#pragma once
#include "MainWndSettingsDlg.h"
#include "TaskBarSettingsDlg.h"
#include "GeneralSettingsDlg.h"
#include "afxcmn.h"
#include "CTabCtrlEx.h"
#include "BaseDialog.h"

// COptionsDlg 对话框

#define OPTION_DLG_NAME _T("OptionsDlg")

struct SettingSearchEntry
{
    CString label;
    CString label_lower;
    int tab_index{ 0 };
    CTabDlg* dlg{};
    HWND ctrl_hwnd{};
};

class COptionsDlg;

class CSearchResultListBox : public CListBox
{
public:
    COptionsDlg* m_owner{};
    int m_hover_idx{ -1 };

    virtual void DrawItem(LPDRAWITEMSTRUCT lpDIS) override;
    virtual void MeasureItem(LPMEASUREITEMSTRUCT lpMIS) override;

protected:
    DECLARE_MESSAGE_MAP()
    afx_msg BOOL OnEraseBkgnd(CDC* pDC);
    afx_msg void OnMouseMove(UINT nFlags, CPoint point);
    afx_msg void OnLButtonUp(UINT nFlags, CPoint point);
};

class COptionsDlg : public CBaseDialog
{
    DECLARE_DYNAMIC(COptionsDlg)

public:
    COptionsDlg(int tab = 0, CWnd* pParent = NULL);   // 标准构造函数
    virtual ~COptionsDlg();

    // 对话框数据
#ifdef AFX_DESIGN_TIME
    enum { IDD = IDD_OPTIONS_DIALOG };
#endif

    CMainWndSettingsDlg m_tab1_dlg{ this };
    CTaskBarSettingsDlg m_tab2_dlg{ this };
    CGeneralSettingsDlg m_tab3_dlg{ this };

protected:
    CTabCtrlEx m_tab;
    int m_tab_selected;
    struct TabPageEntry
    {
        CTabDlg* dlg{};
        int page{ 0 };
    };
    std::vector<CTabDlg*> m_tab_vect;
    std::vector<TabPageEntry> m_tab_pages;
    std::vector<CString> m_tab_names;
    std::vector<int> m_tab_height;
    HICON m_sidebar_icon{ nullptr };

    CEdit m_search_edit;
    CSearchResultListBox m_search_list;
    std::vector<SettingSearchEntry> m_search_index;
    std::vector<int> m_search_matches;
    bool m_search_indexed{ false };
    bool m_updating_search{ false };

    void InitSearchControls();
    void BuildSearchIndex();
    void UpdateSearchResults();
    void HideSearchResults();
    void NavigateToSearchResult(int listIdx);
    friend class CSearchResultListBox;

    virtual CString GetDialogName() const override;
    virtual void DoDataExchange(CDataExchange* pDX);    // DDX/DDV 支持

    DECLARE_MESSAGE_MAP()
public:
    virtual BOOL OnInitDialog();
    virtual BOOL PreTranslateMessage(MSG* pMsg) override;
    virtual void OnOK();
    afx_msg void OnSize(UINT nType, int cx, int cy);
    virtual void OnCancel();
    afx_msg void OnBnClickedApplyButton();
    afx_msg void OnEnChangeSearchEdit();
    afx_msg void OnEnSetFocusSearchEdit();
    afx_msg void OnEnKillFocusSearchEdit();
};
