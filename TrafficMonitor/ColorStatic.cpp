// ColorStatic.cpp : 实现文件
//

#include "stdafx.h"
#include "TrafficMonitor.h"
#include "ColorStatic.h"
#include "DrawCommon.h"
#include "ModernUIHelper.h"
#include <gdiplus.h>
#include <algorithm>

// CColorStatic

IMPLEMENT_DYNAMIC(CColorStatic, CStatic)

CColorStatic::CColorStatic()
{

}

CColorStatic::~CColorStatic()
{
}

void CColorStatic::SetFillColor(COLORREF fill_color)
{
	m_colors.resize(1);
	m_colors[0] = fill_color;
	//m_fill_color = fill_color;
	Invalidate();
}

void CColorStatic::SetColorNum(int color_num)
{
	if (color_num <= 0 || color_num > 32)
		color_num = 1;
	m_colors.resize(color_num);
}

void CColorStatic::SetFillColor(int index, COLORREF fill_color)
{
	if (index >= 0 && index < static_cast<int>(m_colors.size()))
		m_colors[index] = fill_color;
}

void CColorStatic::SetLinkCursor(bool link_cursor)
{
	m_link_cursor = link_cursor;
}

void CColorStatic::EnableWindow(bool enable)
{
    CStatic::EnableWindow(enable);
    Invalidate(FALSE);
}


BEGIN_MESSAGE_MAP(CColorStatic, CStatic)
	ON_WM_PAINT()
	ON_WM_MOUSEHOVER()
	ON_WM_MOUSELEAVE()
	ON_WM_SETCURSOR()
	ON_WM_MOUSEMOVE()
	ON_WM_LBUTTONDOWN()
	ON_WM_LBUTTONDBLCLK()
	ON_WM_LBUTTONUP()
	ON_WM_CAPTURECHANGED()
END_MESSAGE_MAP()



// CColorStatic 消息处理程序




void CColorStatic::OnPaint()
{
	CPaintDC dc(this);
	CRect rect;
	GetClientRect(rect);
	rect.MoveToXY(0, 0);
	if (rect.IsRectEmpty())
		return;

	const auto& pal = ModernUI::GetPalette();
	int dpi = ModernUI::GetWindowDpi(m_hWnd);

	if (m_inside_card_cache < 0 && GetParent())
		m_inside_card_cache = ModernUI::IsChildInsideAnyGroupBox(m_hWnd) ? 1 : 0;
	COLORREF parentBg = (m_inside_card_cache == 1) ? pal.bg_card : pal.bg_window;

	CDC memDC;
	memDC.CreateCompatibleDC(&dc);
	CBitmap bmp;
	bmp.CreateCompatibleBitmap(&dc, rect.Width(), rect.Height());
	CBitmap* pOldBmp = memDC.SelectObject(&bmp);
	memDC.FillSolidRect(&rect, parentBg);

	{
		Gdiplus::Graphics g(memDC.GetSafeHdc());
		g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
		g.SetPixelOffsetMode(Gdiplus::PixelOffsetModeDefault);

		float radius = static_cast<float>(ModernUI::ScaleDPI(4, dpi));
		float w = static_cast<float>(rect.Width() - 1);
		float h = static_cast<float>(rect.Height() - 1);
		float d = (std::min)(radius * 2.0f, (std::min)(w, h));
		Gdiplus::GraphicsPath pillPath;
		if (d > 1.0f)
		{
			pillPath.AddArc(0.0f, 0.0f, d, d, 180.0f, 90.0f);
			pillPath.AddArc(w - d, 0.0f, d, d, 270.0f, 90.0f);
			pillPath.AddArc(w - d, h - d, d, d, 0.0f, 90.0f);
			pillPath.AddArc(0.0f, h - d, d, d, 90.0f, 90.0f);
			pillPath.CloseFigure();
		}
		else
		{
			pillPath.AddRectangle(Gdiplus::RectF(0.0f, 0.0f, w, h));
		}

		int color_num = static_cast<int>(m_colors.size());
		if (IsWindowEnabled() && color_num > 0)
		{
			Gdiplus::Region oldClip;
			g.GetClip(&oldClip);
			g.SetClip(&pillPath, Gdiplus::CombineModeIntersect);

			auto fillGdipRect = [&](const CRect& rc, COLORREF cr) {
				Gdiplus::SolidBrush br(Gdiplus::Color(255, GetRValue(cr), GetGValue(cr), GetBValue(cr)));
				g.FillRectangle(&br, static_cast<float>(rc.left), static_cast<float>(rc.top),
					static_cast<float>(rc.Width()), static_cast<float>(rc.Height()));
			};

			if (color_num == 1)
			{
				fillGdipRect(rect, m_colors[0]);
			}
			else if (color_num >= 4 && color_num % 4 == 0)
			{
				int group_num = color_num / 4;
				for (int i = 0; i < group_num; i++)
				{
					int group_left = rect.Width() * i / group_num;
					int group_right = rect.Width() * (i + 1) / group_num;
					int midX = (group_left + group_right) / 2;
					int midY = rect.Height() / 2;
					fillGdipRect(CRect(group_left, 0, midX, midY), m_colors[static_cast<size_t>(i) * 4]);
					fillGdipRect(CRect(midX, 0, group_right, midY), m_colors[static_cast<size_t>(i) * 4 + 1]);
					fillGdipRect(CRect(group_left, midY, midX, rect.bottom), m_colors[static_cast<size_t>(i) * 4 + 2]);
					fillGdipRect(CRect(midX, midY, group_right, rect.bottom), m_colors[static_cast<size_t>(i) * 4 + 3]);
				}
			}
			else
			{
				for (int i = 0; i < color_num; i++)
				{
					int left = rect.Width() * i / color_num;
					int right = rect.Width() * (i + 1) / color_num;
					fillGdipRect(CRect(left, 0, right, rect.Height()), m_colors[i]);
				}
			}
			g.SetClip(&oldClip);

			COLORREF borderCr = m_hover ? pal.accent : pal.border_control;
			Gdiplus::Pen borderPen(Gdiplus::Color(255, GetRValue(borderCr), GetGValue(borderCr), GetBValue(borderCr)), m_hover ? 1.5f : 1.0f);
			g.DrawPath(&borderPen, &pillPath);
		}
		else
		{
			Gdiplus::SolidBrush fill(Gdiplus::Color(255, GetRValue(pal.bg_control_disabled), GetGValue(pal.bg_control_disabled), GetBValue(pal.bg_control_disabled)));
			g.FillPath(&fill, &pillPath);
			Gdiplus::Region oldClip;
			g.GetClip(&oldClip);
			g.SetClip(&pillPath, Gdiplus::CombineModeIntersect);
			Gdiplus::Pen diagPen(Gdiplus::Color(140, GetRValue(pal.border_control), GetGValue(pal.border_control), GetBValue(pal.border_control)), 1.0f);
			int step = ModernUI::ScaleDPI(6, dpi);
			for (int x = -rect.Height(); x < rect.Width(); x += step)
				g.DrawLine(&diagPen, x, rect.Height(), x + rect.Height(), 0);
			g.SetClip(&oldClip);
			Gdiplus::Pen borderPen(Gdiplus::Color(255, GetRValue(pal.border_subtle), GetGValue(pal.border_subtle), GetBValue(pal.border_subtle)), 1.0f);
			g.DrawPath(&borderPen, &pillPath);
		}
	}

	dc.BitBlt(0, 0, rect.Width(), rect.Height(), &memDC, 0, 0, SRCCOPY);
	memDC.SelectObject(pOldBmp);
}


void CColorStatic::OnMouseHover(UINT nFlags, CPoint point)
{
	if (!m_hover)
	{
		m_hover = true;
		Invalidate(FALSE);
	}

	CStatic::OnMouseHover(nFlags, point);
}


void CColorStatic::OnMouseLeave()
{
	if (m_hover)
	{
		m_hover = false;
		Invalidate(FALSE);
	}

	CStatic::OnMouseLeave();
}


BOOL CColorStatic::OnSetCursor(CWnd* pWnd, UINT nHitTest, UINT message)
{
	if (m_link_cursor && IsWindowEnabled())
	{
		::SetCursor(::LoadCursor(NULL, MAKEINTRESOURCE(32649)));
		return TRUE;
	}

	return CStatic::OnSetCursor(pWnd, nHitTest, message);
}


void CColorStatic::PreSubclassWindow()
{
	// TODO: 在此添加专用代码和/或调用基类
	DWORD dwStyle = GetStyle();
	::SetWindowLong(GetSafeHwnd(), GWL_STYLE, dwStyle | SS_NOTIFY);
	ModifyStyleEx(WS_EX_STATICEDGE, NULL);
	m_inside_card_cache = -1;

	CStatic::PreSubclassWindow();
}


void CColorStatic::OnMouseMove(UINT nFlags, CPoint point)
{
	if (!m_hover && IsWindowEnabled())
	{
		m_hover = true;
		TRACKMOUSEEVENT tme{};
		tme.cbSize = sizeof(tme);
		tme.hwndTrack = m_hWnd;
		tme.dwFlags = TME_LEAVE;
		_TrackMouseEvent(&tme);
		Invalidate(FALSE);
	}

	CStatic::OnMouseMove(nFlags, point);
}


void CColorStatic::OnLButtonDown(UINT nFlags, CPoint point)
{
	if (IsWindowEnabled())
	{
		m_pressed = true;
		SetCapture();
		Invalidate(FALSE);
	}
	CStatic::OnLButtonDown(nFlags, point);
}


void CColorStatic::OnLButtonDblClk(UINT nFlags, CPoint point)
{
	OnLButtonDown(nFlags, point);
}


void CColorStatic::OnLButtonUp(UINT nFlags, CPoint point)
{
	bool wasPressed = m_pressed;
	m_pressed = false;
	if (GetCapture() == this)
		ReleaseCapture();
	Invalidate(FALSE);

	CRect rc;
	GetClientRect(&rc);
	if ((wasPressed || rc.PtInRect(point)) && IsWindowEnabled() && rc.PtInRect(point))
	{
		CWnd* pParent{ GetParent() };
		if (pParent != nullptr)
			pParent->SendMessage(WM_STATIC_CLICKED, (WPARAM)this);
	}

	CStatic::OnLButtonUp(nFlags, point);
}


void CColorStatic::OnCaptureChanged(CWnd* pWnd)
{
	if (m_pressed && pWnd != this)
	{
		m_pressed = false;
		Invalidate(FALSE);
	}
	CStatic::OnCaptureChanged(pWnd);
}
