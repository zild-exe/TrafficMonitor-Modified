#include "stdafx.h"
#include "ColorSettingListCtrl.h"
#include "ModernUIHelper.h"
#include "TrafficMonitor.h"
#include <gdiplus.h>

IMPLEMENT_DYNAMIC(CColorSettingListCtrl, CListCtrl)

CColorSettingListCtrl::CColorSettingListCtrl()
{
}


CColorSettingListCtrl::~CColorSettingListCtrl()
{
}

void CColorSettingListCtrl::SetItemColor(int row, int col, COLORREF color)
{
    m_colors[row][col] = color;
}


COLORREF CColorSettingListCtrl::GetItemColor(int row, int col)
{
    return m_colors[row][col];
}

BEGIN_MESSAGE_MAP(CColorSettingListCtrl, CListCtrl)
	ON_NOTIFY_REFLECT(NM_CUSTOMDRAW, &CColorSettingListCtrl::OnNMCustomdraw)
END_MESSAGE_MAP()


void CColorSettingListCtrl::OnNMCustomdraw(NMHDR *pNMHDR, LRESULT *pResult)
{
	*pResult = CDRF_DODEFAULT;
	LPNMLVCUSTOMDRAW lplvdr = reinterpret_cast<LPNMLVCUSTOMDRAW>(pNMHDR);
	NMCUSTOMDRAW& nmcd = lplvdr->nmcd;
	const auto& pal = ModernUI::GetPalette();
	switch (lplvdr->nmcd.dwDrawStage)
	{
	case CDDS_PREPAINT:
		*pResult = CDRF_NOTIFYITEMDRAW;
		break;
	case CDDS_ITEMPREPAINT:
		*pResult = CDRF_NOTIFYSUBITEMDRAW;
		break;
	case CDDS_ITEMPREPAINT | CDDS_SUBITEM:
		if (nmcd.dwItemSpec < static_cast<DWORD_PTR>(GetItemCount()))
		{
			const int row = static_cast<int>(nmcd.dwItemSpec);
			const int col = lplvdr->iSubItem;
			const bool selected = (GetItemState(row, LVIS_SELECTED) & LVIS_SELECTED) != 0;
			lplvdr->clrText = pal.text_primary;
			lplvdr->clrTextBk = selected ? pal.list_selected_bg : pal.bg_card;

			auto rowIt = m_colors.find(row);
			if (rowIt != m_colors.end())
			{
				auto colIt = rowIt->second.find(col);
				if (colIt != rowIt->second.end())
				{
					CDC* pDC = CDC::FromHandle(nmcd.hdc);
					CRect item_rect;
					GetSubItemRect(row, col, LVIR_BOUNDS, item_rect);
					if (!item_rect.IsRectEmpty())
					{
						int savedDC = pDC->SaveDC();
						pDC->IntersectClipRect(&item_rect);
						{
							CDrawDoubleBuffer draw_double_buffer(pDC, item_rect);
							int dpi = ModernUI::GetWindowDpi(m_hWnd);

							item_rect.MoveToXY(0, 0);
							draw_double_buffer.GetMemDC()->FillSolidRect(item_rect, selected ? pal.list_selected_bg : pal.bg_card);

							int padH = (std::max)(static_cast<int>(m_margin), ModernUI::ScaleDPI(6, dpi));
							int padV = ModernUI::ScaleDPI(3, dpi);
							if (item_rect.Height() > padV * 2 + 4)
								item_rect.DeflateRect(padH, padV);
							else
								item_rect.DeflateRect(m_margin, m_margin);

							if (item_rect.Width() > 2 && item_rect.Height() > 2)
							{
								Gdiplus::Graphics g(draw_double_buffer.GetMemDC()->GetSafeHdc());
								g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
								g.SetPixelOffsetMode(Gdiplus::PixelOffsetModeDefault);
								float radius = static_cast<float>(ModernUI::ScaleDPI(4, dpi));
								float w = static_cast<float>(item_rect.Width() - 1);
								float h = static_cast<float>(item_rect.Height() - 1);
								float d = (std::min)(radius * 2.0f, (std::min)(w, h));
								Gdiplus::GraphicsPath path;
								path.AddArc(static_cast<float>(item_rect.left), static_cast<float>(item_rect.top), d, d, 180.0f, 90.0f);
								path.AddArc(static_cast<float>(item_rect.left) + w - d, static_cast<float>(item_rect.top), d, d, 270.0f, 90.0f);
								path.AddArc(static_cast<float>(item_rect.left) + w - d, static_cast<float>(item_rect.top) + h - d, d, d, 0.0f, 90.0f);
								path.AddArc(static_cast<float>(item_rect.left), static_cast<float>(item_rect.top) + h - d, d, d, 90.0f, 90.0f);
								path.CloseFigure();
								Gdiplus::SolidBrush fill(Gdiplus::Color(255, GetRValue(colIt->second), GetGValue(colIt->second), GetBValue(colIt->second)));
								g.FillPath(&fill, &path);
								Gdiplus::Pen border(Gdiplus::Color(255, GetRValue(pal.border_control), GetGValue(pal.border_control), GetBValue(pal.border_control)), 1.0f);
								g.DrawPath(&border, &path);
							}
						}
						pDC->RestoreDC(savedDC);
						*pResult = CDRF_SKIPDEFAULT;
					}
				}
			}
		}
		break;
	}
}
