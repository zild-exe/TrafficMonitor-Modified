#include "stdafx.h"
#include "HistoryTrafficListCtrl.h"
#include "ModernUIHelper.h"
#include "TrafficMonitor.h"
#include <gdiplus.h>

IMPLEMENT_DYNAMIC(CHistoryTrafficListCtrl, CListCtrl)

CHistoryTrafficListCtrl::CHistoryTrafficListCtrl()
{
}


CHistoryTrafficListCtrl::~CHistoryTrafficListCtrl()
{
}
void CHistoryTrafficListCtrl::SetDrawItemRangeData(int item, double range, COLORREF color)
{
	if (item < 0) return;
	if (item >= static_cast<int>(m_item_rage_data.size()))
		m_item_rage_data.resize(item + 1);
	m_item_rage_data[item].data_value = range;
	m_item_rage_data[item].color = color;
}

void CHistoryTrafficListCtrl::SetDrawItemRangInLogScale(bool log_scale)
{
	m_use_log_scale = log_scale;
	Invalidate();
}

BEGIN_MESSAGE_MAP(CHistoryTrafficListCtrl, CListCtrl)
	ON_NOTIFY_REFLECT(NM_CUSTOMDRAW, &CHistoryTrafficListCtrl::OnNMCustomdraw)
END_MESSAGE_MAP()


void CHistoryTrafficListCtrl::OnNMCustomdraw(NMHDR *pNMHDR, LRESULT *pResult)
{
	if (m_draw_item_range)
	{
		*pResult = CDRF_DODEFAULT;
		LPNMLVCUSTOMDRAW lplvdr = reinterpret_cast<LPNMLVCUSTOMDRAW>(pNMHDR);
		NMCUSTOMDRAW& nmcd = lplvdr->nmcd;
		switch (lplvdr->nmcd.dwDrawStage)	//判断状态   
		{
		case CDDS_PREPAINT:
			*pResult = CDRF_NOTIFYITEMDRAW;
			break;
		case CDDS_ITEMPREPAINT:			//如果为画ITEM之前就要进行颜色的改变
			if (nmcd.dwItemSpec >= 0 && nmcd.dwItemSpec < m_item_rage_data.size())
			{
				double range = m_item_rage_data[nmcd.dwItemSpec].data_value;
				CDC* pDC = CDC::FromHandle(nmcd.hdc);		//获取绘图DC
				CRect item_rect, draw_rect;
				GetSubItemRect(nmcd.dwItemSpec,m_draw_item_range_row, LVIR_BOUNDS, item_rect);	//获取绘图单元格的矩形区域
				CDrawCommon::SetDrawRect(pDC, item_rect);		//设置绘图区域为当前列
                //使用双缓冲绘图
                {
                    CDrawDoubleBuffer draw_double_buffer(pDC, item_rect);
                    const auto& pal = ModernUI::GetPalette();
                    int dpi = ModernUI::GetWindowDpi(m_hWnd);
                    bool selected = (GetItemState(static_cast<int>(nmcd.dwItemSpec), LVIS_SELECTED) & LVIS_SELECTED) != 0;

                    //填充背景
                    draw_rect = item_rect;
                    draw_rect.MoveToXY(0, 0);
                    draw_double_buffer.GetMemDC()->FillSolidRect(draw_rect, selected ? pal.list_selected_bg : pal.bg_card);
                    if (draw_rect.Height() > 2 * m_margin)
                    {
                        draw_rect.top += m_margin;
                        draw_rect.bottom -= m_margin;
                    }
                    int width;
                    if (m_use_log_scale)	//使用对数比例（y=ln(x+1)）
                    {
                        range = std::log(range + 1);
                        width = static_cast<int>(range*draw_rect.Width() / std::log(1000 + 1));
                    }
                    else		//使用线性比例（y=x）
                    {
                        width = static_cast<int>(range*draw_rect.Width() / 1000);
                    }
                    Gdiplus::Graphics g(draw_double_buffer.GetMemDC()->GetSafeHdc());
                    g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
                    g.SetPixelOffsetMode(Gdiplus::PixelOffsetModeDefault);
                    auto drawRoundedBar = [&](const CRect& rc, COLORREF cr) {
                        if (rc.Width() <= 0 || rc.Height() <= 0) return;
                        float r = (std::min)(static_cast<float>(ModernUI::ScaleDPI(4, dpi)), 0.5f * (std::min)(static_cast<float>(rc.Width()), static_cast<float>(rc.Height())));
                        float w = static_cast<float>(rc.Width());
                        float h = static_cast<float>(rc.Height());
                        float d = r * 2.0f;
                        Gdiplus::GraphicsPath path;
                        if (d > 1.0f)
                        {
                            path.AddArc(static_cast<float>(rc.left), static_cast<float>(rc.top), d, d, 180.0f, 90.0f);
                            path.AddArc(static_cast<float>(rc.left) + w - d, static_cast<float>(rc.top), d, d, 270.0f, 90.0f);
                            path.AddArc(static_cast<float>(rc.left) + w - d, static_cast<float>(rc.top) + h - d, d, d, 0.0f, 90.0f);
                            path.AddArc(static_cast<float>(rc.left), static_cast<float>(rc.top) + h - d, d, d, 90.0f, 90.0f);
                            path.CloseFigure();
                        }
                        else
                        {
                            path.AddRectangle(Gdiplus::RectF(static_cast<float>(rc.left), static_cast<float>(rc.top), w, h));
                        }
                        Gdiplus::SolidBrush br(Gdiplus::Color(255, GetRValue(cr), GetGValue(cr), GetBValue(cr)));
                        g.FillPath(&br, &path);
                    };
                    CRect track_rect = draw_rect;
                    track_rect.DeflateRect(ModernUI::ScaleDPI(2, dpi), 0);
                    drawRoundedBar(track_rect, pal.bg_control_hover);
                    CRect fill_rect = track_rect;
                    fill_rect.right = (std::min)(track_rect.right, track_rect.left + width);
                    if (fill_rect.Width() > 0)
                        drawRoundedBar(fill_rect, m_item_rage_data[nmcd.dwItemSpec].color);
                }

				//当前列绘制完成后将绘图区域设置为左边的区域，防止当前列的区域被覆盖
				CRect rect1{ item_rect };
				rect1.left = 0;
				rect1.right = item_rect.left;
				CDrawCommon::SetDrawRect(pDC, rect1);
			}
			*pResult = CDRF_DODEFAULT;
			break;
		}
	}
}
