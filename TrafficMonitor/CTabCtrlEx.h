#pragma once
#include <functional>
#include <vector>

// CTabCtrlEx

class CTabCtrlEx : public CTabCtrl
{
	DECLARE_DYNAMIC(CTabCtrlEx)

public:
	CTabCtrlEx();
	virtual ~CTabCtrlEx();

	void AddWindow(CWnd* pWnd, LPCTSTR lable_text);		//向当前tab控件添加一个子窗口
	void SetCurTab(int index);
    CWnd* GetCurrentTab();
    void AdjustTabWindowSize();
    int GetHeaderHeight() const { return m_header_height; }
    void SetSidebarMode(bool enable);
    void SetSidebarHeader(LPCTSTR title, LPCTSTR subtitle, HICON hIcon = nullptr);
    bool IsSidebarMode() const { return m_sidebar_mode; }
    void SetOnTabChanged(std::function<void(int, CWnd*)> callback) { m_on_tab_changed = std::move(callback); }

protected:
    void CalSubWindowSize();
    void UpdateTabItemRects();
    int HitTestTab(CPoint pt) const;
    void HandleTabClick(CPoint point);

	DECLARE_MESSAGE_MAP()

protected:
	vector<CWnd*> m_tab_list;		//保存tab控件每个子窗口的指针
    std::vector<CRect> m_item_rects;
    std::vector<CRect> m_hit_rects;
    int m_hover_tab{ -1 };
    int m_header_height{ 36 };
    bool m_sidebar_mode{ false };
    int m_sidebar_width{ 204 };
    int m_page_title_height{ 48 };
    CString m_sidebar_title;
    CString m_sidebar_subtitle;
    HICON m_sidebar_icon{ nullptr };
    CFont m_bold_font;
    CFont m_title_font;
    CFont m_header_font;
    CFont m_subtitle_font;
    std::function<void(int, CWnd*)> m_on_tab_changed;

public:
	afx_msg BOOL OnTcnSelchange(NMHDR *pNMHDR, LRESULT *pResult);
	virtual void PreSubclassWindow();

	CRect m_tab_rect;
    afx_msg void OnSize(UINT nType, int cx, int cy);
    afx_msg BOOL OnEraseBkgnd(CDC* pDC);
    afx_msg void OnPaint();
    afx_msg void OnMouseMove(UINT nFlags, CPoint point);
    afx_msg void OnMouseLeave();
    afx_msg void OnLButtonDown(UINT nFlags, CPoint point);
    afx_msg void OnLButtonDblClk(UINT nFlags, CPoint point);
    afx_msg BOOL OnSetCursor(CWnd* pWnd, UINT nHitTest, UINT message);
    afx_msg LRESULT OnNcHitTest(CPoint point);
    afx_msg void OnKeyDown(UINT nChar, UINT nRepCnt, UINT nFlags);
};


