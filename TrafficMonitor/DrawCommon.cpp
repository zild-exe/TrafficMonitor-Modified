#include "stdafx.h"
#include "DrawCommon.h"
#include "TrafficMonitor.h"
#include <dwrite.h>
#include <dwrite_1.h>
#include <wrl/client.h>
#include <cmath>

CDrawCommon::CDrawCommon()
{
}

CDrawCommon::~CDrawCommon()
{
}

void CDrawCommon::Create(CDC* pDC, CWnd* pMainWnd)
{
    m_pDC = pDC;
    m_pMainWnd = pMainWnd;
    if (pMainWnd != nullptr)
        m_pfont = m_pMainWnd->GetFont();
}

void CDrawCommon::SetFont(CFont* pfont)
{
    m_pfont = pfont;
    m_pDC->SelectObject(m_pfont);
}

void CDrawCommon::SetDC(CDC* pDC)
{
    m_pDC = pDC;
}

void CDrawCommon::DrawWindowText(CRect rect, LPCTSTR lpszString, COLORREF color, Alignment align, bool draw_back_ground, bool multi_line, BYTE alpha)
{
    m_pDC->SetTextColor(color);
    if (!draw_back_ground)
        m_pDC->SetBkMode(TRANSPARENT);
    m_pDC->SelectObject(m_pfont);
    CSize text_size = m_pDC->GetTextExtent(lpszString);

    auto format = DrawCommonHelper::ProccessTextFormat(rect, text_size, align, multi_line);

    if (draw_back_ground)
        m_pDC->FillSolidRect(rect, m_back_color);
    m_pDC->DrawText(lpszString, rect, format);
}

void CDrawCommon::SetDrawRect(CRect rect)
{
    CRgn rgn;
    rgn.CreateRectRgnIndirect(rect);
    m_pDC->SelectClipRgn(&rgn);
}

void CDrawCommon::SetDrawRect(CDC* pDC, CRect rect)
{
    CRgn rgn;
    rgn.CreateRectRgnIndirect(rect);
    pDC->SelectClipRgn(&rgn);
}

void CDrawCommon::DrawBitmap(CBitmap& bitmap, CPoint start_point, CSize size, StretchMode stretch_mode)
{
    CDC memDC;

    //获取图像实际大小
    BITMAP bm;
    GetObject(bitmap, sizeof(BITMAP), &bm);

    memDC.CreateCompatibleDC(m_pDC);
    memDC.SelectObject(&bitmap);
    // 以下两行避免图片失真
    m_pDC->SetStretchBltMode(HALFTONE);
    m_pDC->SetBrushOrg(0, 0);

    DrawCommonHelper::ImageDrawAreaConvert(CSize(bm.bmWidth, bm.bmHeight), start_point, size, stretch_mode);

    m_pDC->StretchBlt(start_point.x, start_point.y, size.cx, size.cy, &memDC, 0, 0, bm.bmWidth, bm.bmHeight, SRCCOPY);
    memDC.DeleteDC();
}

void CDrawCommon::DrawBitmap(UINT bitmap_id, CPoint start_point, CSize size, StretchMode stretch_mode)
{
    CBitmap bitmap;
    bitmap.LoadBitmap(bitmap_id);
    DrawBitmap(bitmap, start_point, size, stretch_mode);
}

void CDrawCommon::DrawBitmap(HBITMAP hbitmap, CPoint start_point, CSize size, StretchMode stretch_mode, BYTE)
{
    CBitmap bitmap;
    if (!bitmap.Attach(hbitmap))
        return;
    DrawBitmap(bitmap, start_point, size, stretch_mode);
    bitmap.Detach();
}

void CDrawCommon::DrawIcon(HICON hIcon, CPoint start_point, CSize size)
{
    if (m_pDC->GetSafeHdc() == NULL)
        return;
    if (size.cx == 0 || size.cy == 0)
        ::DrawIconEx(m_pDC->GetSafeHdc(), start_point.x, start_point.y, hIcon, 0, 0, 0, NULL, DI_NORMAL | DI_DEFAULTSIZE);
    else
        ::DrawIconEx(m_pDC->GetSafeHdc(), start_point.x, start_point.y, hIcon, size.cx, size.cy, 0, NULL, DI_NORMAL);
}

void CDrawCommon::BitmapStretch(CImage* pImage, CImage* ResultImage, CSize size)
{
    if (pImage->IsDIBSection())
    {
        // 取得 pImage 的 DC
        CDC* pImageDC1 = CDC::FromHandle(pImage->GetDC()); // Image 因為有自己的 DC, 所以必須使用 FromHandle 取得對應的 DC

        CBitmap* bitmap1 = pImageDC1->GetCurrentBitmap();
        BITMAP bmpInfo;
        bitmap1->GetBitmap(&bmpInfo);

        // 建立新的 CImage
        ResultImage->Create(size.cx, size.cy, bmpInfo.bmBitsPixel);
        CDC* ResultImageDC = CDC::FromHandle(ResultImage->GetDC());

        // 當 Destination 比較小的時候, 會根據 Destination DC 上的 Stretch Blt mode 決定是否要保留被刪除點的資訊
        ResultImageDC->SetStretchBltMode(HALFTONE);        // 使用最高品質的方式
        ::SetBrushOrgEx(ResultImageDC->m_hDC, 0, 0, NULL); // 調整 Brush 的起點

        // 把 pImage 畫到 ResultImage 上面
        StretchBlt(*ResultImageDC, 0, 0, size.cx, size.cy, *pImageDC1, 0, 0, pImage->GetWidth(), pImage->GetHeight(), SRCCOPY);
        // pImage->Draw(*ResultImageDC,0,0,StretchWidth,StretchHeight,0,0,pImage->GetWidth(),pImage->GetHeight());

        pImage->ReleaseDC();
        ResultImage->ReleaseDC();
    }
}

void CDrawCommon::FillRect(CRect rect, COLORREF color, BYTE alpha)
{
    m_pDC->FillSolidRect(rect, color);
}

void CDrawCommon::FillRectWithBackColor(CRect rect)
{
    m_pDC->FillSolidRect(rect, m_back_color);
}

void CDrawCommon::DrawRectOutLine(CRect rect, COLORREF color, int width, bool dot_line, BYTE alpha)
{
    CPen aPen, *pOldPen;
    aPen.CreatePen((dot_line ? PS_DOT : PS_SOLID), width, color);
    pOldPen = m_pDC->SelectObject(&aPen);
    CBrush* pOldBrush{dynamic_cast<CBrush*>(m_pDC->SelectStockObject(NULL_BRUSH))};

    rect.DeflateRect(width / 2, width / 2);
    m_pDC->Rectangle(rect);
    m_pDC->SelectObject(pOldPen);
    m_pDC->SelectObject(pOldBrush); // Restore the old brush
    aPen.DeleteObject();
}

void CDrawCommon::GetRegionFromImage(CRgn& rgn, CBitmap& cBitmap, int threshold)
{
    BITMAP bit{};
    if (!cBitmap.GetBitmap(&bit) || bit.bmWidth <= 0 || bit.bmHeight <= 0)
    {
        rgn.CreateRectRgn(0, 0, 0, 0);
        return;
    }

    BITMAPINFO bmi{};
    bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bmi.bmiHeader.biWidth = bit.bmWidth;
    bmi.bmiHeader.biHeight = -bit.bmHeight; // top-down scan
    bmi.bmiHeader.biPlanes = 1;
    bmi.bmiHeader.biBitCount = 32;
    bmi.bmiHeader.biCompression = BI_RGB;

    HDC hdc = ::CreateCompatibleDC(NULL);
    std::vector<RGBQUAD> pixels(static_cast<size_t>(bit.bmWidth) * static_cast<size_t>(bit.bmHeight));
    ::GetDIBits(hdc, static_cast<HBITMAP>(cBitmap.GetSafeHandle()), 0, bit.bmHeight, pixels.data(), &bmi, DIB_RGB_COLORS);
    ::DeleteDC(hdc);

    std::vector<RECT> rects;
    rects.reserve(static_cast<size_t>(bit.bmHeight) * 2);
    for (int y = 0; y < bit.bmHeight; y++)
    {
        const RGBQUAD* row = pixels.data() + static_cast<size_t>(y) * bit.bmWidth;
        int iX = 0;
        while (iX < bit.bmWidth)
        {
            while (iX < bit.bmWidth && ((row[iX].rgbRed + row[iX].rgbGreen + row[iX].rgbBlue) / 3) <= threshold)
                iX++;
            int iLeftX = iX;
            while (iX < bit.bmWidth && ((row[iX].rgbRed + row[iX].rgbGreen + row[iX].rgbBlue) / 3) > threshold)
                iX++;
            if (iX > iLeftX)
                rects.push_back(RECT{ iLeftX, y, iX, y + 1 });
        }
    }

    if (rects.empty())
    {
        rgn.CreateRectRgn(0, 0, 0, 0);
        return;
    }

    const size_t dataSize = sizeof(RGNDATAHEADER) + rects.size() * sizeof(RECT);
    std::vector<BYTE> rgnBuf(dataSize);
    RGNDATA* pRgnData = reinterpret_cast<RGNDATA*>(rgnBuf.data());
    pRgnData->rdh.dwSize = sizeof(RGNDATAHEADER);
    pRgnData->rdh.iType = RDH_RECTANGLES;
    pRgnData->rdh.nCount = static_cast<DWORD>(rects.size());
    pRgnData->rdh.nRgnSize = static_cast<DWORD>(rects.size() * sizeof(RECT));
    pRgnData->rdh.rcBound = RECT{ 0, 0, bit.bmWidth, bit.bmHeight };
    std::memcpy(pRgnData->Buffer, rects.data(), rects.size() * sizeof(RECT));

    HRGN hRgn = ::ExtCreateRegion(nullptr, static_cast<DWORD>(dataSize), pRgnData);
    if (hRgn != nullptr)
        rgn.Attach(hRgn);
    else
        rgn.CreateRectRgn(0, 0, 0, 0);
}

int CDrawCommon::GetColorBritness(COLORREF color)
{
    return (GetRValue(color) + GetGValue(color) + GetBValue(color)) / 3;
}

void CDrawCommon::DrawLine(CPoint start_point, int height, COLORREF color, BYTE alpha)
{
    CPen aPen, *pOldPen;
    aPen.CreatePen(PS_SOLID, 1, color);
    pOldPen = m_pDC->SelectObject(&aPen);
    CBrush* pOldBrush{dynamic_cast<CBrush*>(m_pDC->SelectStockObject(NULL_BRUSH))};

    m_pDC->MoveTo(start_point); //移动到起始点，默认是从下向上画
    m_pDC->LineTo(CPoint(start_point.x, start_point.y - height));
    m_pDC->SelectObject(pOldPen);
    m_pDC->SelectObject(pOldBrush); // Restore the old brush
    aPen.DeleteObject();
}

int CDrawCommon::GetTextWidth(LPCTSTR lpszString)
{
    return m_pDC->GetTextExtent(lpszString).cx;
}

UINT DrawCommonHelper::ProccessTextFormat(CRect rect, CSize text_length, IDrawCommon::Alignment align, bool multi_line) noexcept
{
    UINT result; // CDC::DrawText()函数的文本格式
    if (multi_line)
        result = DT_EDITCONTROL | DT_WORDBREAK | DT_NOPREFIX;
    else
        result = DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX;

    if (text_length.cx > rect.Width()) //如果文本宽度超过了矩形区域的宽度，设置了居中时左对齐
    {
        if (align == IDrawCommon::Alignment::RIGHT)
            result |= DT_RIGHT;
    }
    else
    {
        switch (align)
        {
        case IDrawCommon::Alignment::RIGHT:
            result |= DT_RIGHT;
            break;
        case IDrawCommon::Alignment::CENTER:
            result |= DT_CENTER;
            break;
        }
    }
    return result;
}

void DrawCommonHelper::ImageDrawAreaConvert(CSize image_size, CPoint& start_point, CSize& size, IDrawCommon::StretchMode stretch_mode)
{
    if (size.cx == 0 || size.cy == 0)       //如果指定的size为0，则使用位图的实际大小绘制
    {
        size = CSize(image_size.cx, image_size.cy);
    }
    else
    {
        if (stretch_mode == IDrawCommon::StretchMode::FILL)
        {
            float w_h_ratio, w_h_ratio_draw;        //图像的宽高比、绘制大小的宽高比
            w_h_ratio = static_cast<float>(image_size.cx) / image_size.cy;
            w_h_ratio_draw = static_cast<float>(size.cx) / size.cy;
            if (w_h_ratio > w_h_ratio_draw)     //如果图像的宽高比大于绘制区域的宽高比，则需要裁剪两边的图像
            {
                int image_width;        //按比例缩放后的宽度
                image_width = image_size.cx * size.cy / image_size.cy;
                start_point.x -= ((image_width - size.cx) / 2);
                size.cx = image_width;
            }
            else
            {
                int image_height;       //按比例缩放后的高度
                image_height = image_size.cy * size.cx / image_size.cx;
                start_point.y -= ((image_height - size.cy) / 2);
                size.cy = image_height;
            }
        }
        else if (stretch_mode == IDrawCommon::StretchMode::FIT)
        {
            CSize draw_size = image_size;
            float w_h_ratio, w_h_ratio_draw;        //图像的宽高比、绘制大小的宽高比
            w_h_ratio = static_cast<float>(image_size.cx) / image_size.cy;
            w_h_ratio_draw = static_cast<float>(size.cx) / size.cy;
            if (w_h_ratio > w_h_ratio_draw)     //如果图像的宽高比大于绘制区域的宽高比
            {
                draw_size.cy = draw_size.cy * size.cx / draw_size.cx;
                draw_size.cx = size.cx;
                start_point.y += ((size.cy - draw_size.cy) / 2);
            }
            else
            {
                draw_size.cx = draw_size.cx * size.cy / draw_size.cy;
                draw_size.cy = size.cy;
                start_point.x += ((size.cx - draw_size.cx) / 2);
            }
            size = draw_size;
        }
    }
}

void DrawCommonHelper::GetBitmapAlphaPixel(HBITMAP hBitmap, std::set<Point>& points)
{
    points.clear();
    BITMAP bm{};
    if (!GetObject(hBitmap, sizeof(BITMAP), &bm) || bm.bmWidth <= 0 || bm.bmHeight <= 0)
        return;

    int width = bm.bmWidth;
    int height = bm.bmHeight;

    BITMAPINFO bmpInfo = { 0 };
    bmpInfo.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bmpInfo.bmiHeader.biWidth = width;
    bmpInfo.bmiHeader.biHeight = -height; // top-down DIB
    bmpInfo.bmiHeader.biPlanes = 1;
    bmpInfo.bmiHeader.biBitCount = 32;
    bmpInfo.bmiHeader.biCompression = BI_RGB;

    HDC hdc = CreateCompatibleDC(NULL);
    std::vector<RGBQUAD> pixels(static_cast<size_t>(width) * static_cast<size_t>(height));
    GetDIBits(hdc, hBitmap, 0, height, pixels.data(), &bmpInfo, DIB_RGB_COLORS);
    DeleteDC(hdc);

    for (int y = 0; y < height; ++y)
    {
        const size_t rowBase = static_cast<size_t>(y) * width;
        for (int x = 0; x < width; ++x)
        {
            if (pixels[rowBase + x].rgbReserved == 0)
                points.emplace_hint(points.end(), x, y);
        }
    }
}

void DrawCommonHelper::FixBitmapTextAlpha(HBITMAP hBitmap, BYTE alpha, const std::set<Point>& alpha_points)
{
    BITMAP bm{};
    if (!GetObject(hBitmap, sizeof(BITMAP), &bm) || bm.bmWidth <= 0 || bm.bmHeight <= 0)
        return;

    int width = bm.bmWidth;
    int height = bm.bmHeight;

    BITMAPINFO bmpInfo = { 0 };
    bmpInfo.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bmpInfo.bmiHeader.biWidth = width;
    bmpInfo.bmiHeader.biHeight = -height; // top-down DIB
    bmpInfo.bmiHeader.biPlanes = 1;
    bmpInfo.bmiHeader.biBitCount = 32;
    bmpInfo.bmiHeader.biCompression = BI_RGB;

    HDC hdc = CreateCompatibleDC(NULL);
    std::vector<RGBQUAD> pixels(static_cast<size_t>(width) * static_cast<size_t>(height));
    GetDIBits(hdc, hBitmap, 0, height, pixels.data(), &bmpInfo, DIB_RGB_COLORS);

    for (int y = 0; y < height; ++y)
    {
        const size_t rowBase = static_cast<size_t>(y) * width;
        for (int x = 0; x < width; ++x)
        {
            RGBQUAD& px = pixels[rowBase + x];
            if (px.rgbReserved == 0 && !alpha_points.contains(Point(x, y)))
                px.rgbReserved = alpha;
        }
    }

    SetDIBits(hdc, hBitmap, 0, height, pixels.data(), &bmpInfo, DIB_RGB_COLORS);
    DeleteDC(hdc);
}

namespace
{
    inline uint32_t PremultiplyBGRA(BYTE r, BYTE g, BYTE b, BYTE a)
    {
        uint32_t pb = (static_cast<uint32_t>(b) * a + 127) / 255;
        uint32_t pg = (static_cast<uint32_t>(g) * a + 127) / 255;
        uint32_t pr = (static_cast<uint32_t>(r) * a + 127) / 255;
        return pb | (pg << 8) | (pr << 16) | (static_cast<uint32_t>(a) << 24);
    }

    inline uint32_t SrcOverBGRA(uint32_t dst, BYTE sr, BYTE sg, BYTE sb, BYTE sa)
    {
        if (sa == 0)
            return dst;
        if (sa == 255)
            return PremultiplyBGRA(sr, sg, sb, 255);
        uint32_t db = dst & 0xFF;
        uint32_t dg = (dst >> 8) & 0xFF;
        uint32_t dr = (dst >> 16) & 0xFF;
        uint32_t da = (dst >> 24) & 0xFF;
        uint32_t inv = 255 - sa;
        uint32_t ob = (static_cast<uint32_t>(sb) * sa + db * inv + 127) / 255;
        uint32_t og = (static_cast<uint32_t>(sg) * sa + dg * inv + 127) / 255;
        uint32_t or_ = (static_cast<uint32_t>(sr) * sa + dr * inv + 127) / 255;
        uint32_t oa = sa + (da * inv + 127) / 255;
        if (oa > 255) oa = 255;
        return ob | (og << 8) | (or_ << 16) | (oa << 24);
    }

    struct DWriteState
    {
        HMODULE hModule{};
        Microsoft::WRL::ComPtr<IDWriteFactory> factory;
        Microsoft::WRL::ComPtr<IDWriteGdiInterop> gdiInterop;
        Microsoft::WRL::ComPtr<IDWriteBitmapRenderTarget> target;
        int targetW{};
        int targetH{};
        HDC readDC{};
        HBITMAP readDib{};
        HGDIOBJ readOldBmp{};
        uint32_t* readBits{};
        int readW{};
        int readH{};
        bool triedLoad{ false };

        ~DWriteState()
        {
            if (readDC)
            {
                if (readOldBmp) ::SelectObject(readDC, readOldBmp);
                ::DeleteDC(readDC);
            }
            if (readDib)
                ::DeleteObject(readDib);
        }

        bool EnsureReadBuffer(HDC refDC, int w, int h)
        {
            if (w <= 0 || h <= 0)
                return false;
            if (readDC && readDib && readBits && readW >= w && readH >= h)
                return true;
            if (readDC)
            {
                if (readOldBmp) ::SelectObject(readDC, readOldBmp);
                ::DeleteDC(readDC);
                readDC = nullptr;
                readOldBmp = nullptr;
            }
            if (readDib) { ::DeleteObject(readDib); readDib = nullptr; readBits = nullptr; }
            int newW = (std::max)(w, readW);
            int newH = (std::max)(h, readH);
            readDC = ::CreateCompatibleDC(refDC);
            if (!readDC)
                return false;
            BITMAPINFO bmi{};
            bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
            bmi.bmiHeader.biWidth = newW;
            bmi.bmiHeader.biHeight = -newH; // Always top-down
            bmi.bmiHeader.biPlanes = 1;
            bmi.bmiHeader.biBitCount = 32;
            bmi.bmiHeader.biCompression = BI_RGB;
            void* pBits = nullptr;
            readDib = ::CreateDIBSection(readDC, &bmi, DIB_RGB_COLORS, &pBits, nullptr, 0);
            if (!readDib || !pBits)
            {
                if (readDib) { ::DeleteObject(readDib); readDib = nullptr; }
                ::DeleteDC(readDC);
                readDC = nullptr;
                return false;
            }
            readOldBmp = ::SelectObject(readDC, readDib);
            readBits = static_cast<uint32_t*>(pBits);
            readW = newW;
            readH = newH;
            return true;
        }

        Microsoft::WRL::ComPtr<IDWriteTextFormat> cachedFormat;
        std::wstring cachedFace;
        float cachedSize{};
        int cachedWeight{};
        bool cachedItalic{};

        bool EnsureReady()
        {
            if (factory && gdiInterop)
                return true;
            if (triedLoad)
                return false;
            triedLoad = true;
            hModule = ::LoadLibraryW(L"dwrite.dll");
            if (!hModule)
                return false;
            using PfnDWriteCreateFactory = HRESULT(WINAPI*)(DWRITE_FACTORY_TYPE, REFIID, IUnknown**);
            auto pCreate = reinterpret_cast<PfnDWriteCreateFactory>(::GetProcAddress(hModule, "DWriteCreateFactory"));
            if (!pCreate)
                return false;
            IUnknown* pUnk = nullptr;
            if (FAILED(pCreate(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory), &pUnk)) || !pUnk)
                return false;
            pUnk->QueryInterface(IID_PPV_ARGS(&factory));
            pUnk->Release();
            if (!factory)
                return false;
            if (FAILED(factory->GetGdiInterop(&gdiInterop)) || !gdiInterop)
                return false;
            return true;
        }

        IDWriteTextFormat* GetTextFormat(const LOGFONTW& lf)
        {
            if (!EnsureReady())
                return nullptr;
            std::wstring face = lf.lfFaceName[0] ? lf.lfFaceName : L"Segoe UI";
            float sz = static_cast<float>(lf.lfHeight < 0 ? -lf.lfHeight : (lf.lfHeight > 0 ? lf.lfHeight : 12));
            int weight = (lf.lfWeight > 0) ? lf.lfWeight : FW_NORMAL;
            bool italic = (lf.lfItalic != 0);
            if (cachedFormat && cachedFace == face && cachedSize == sz && cachedWeight == weight && cachedItalic == italic)
                return cachedFormat.Get();

            cachedFormat.Reset();
            DWRITE_FONT_WEIGHT dwWeight = static_cast<DWRITE_FONT_WEIGHT>(weight);
            DWRITE_FONT_STYLE dwStyle = italic ? DWRITE_FONT_STYLE_ITALIC : DWRITE_FONT_STYLE_NORMAL;
            if (FAILED(factory->CreateTextFormat(face.c_str(), nullptr, dwWeight, dwStyle, DWRITE_FONT_STRETCH_NORMAL, sz, L"", &cachedFormat)))
                return nullptr;
            cachedFace = face;
            cachedSize = sz;
            cachedWeight = weight;
            cachedItalic = italic;
            return cachedFormat.Get();
        }

        IDWriteBitmapRenderTarget* GetRenderTarget(HDC refDC, int w, int h)
        {
            if (!EnsureReady() || w <= 0 || h <= 0)
                return nullptr;
            if (!target || targetW < w || targetH < h)
            {
                int newW = (std::max)(w, targetW);
                int newH = (std::max)(h, targetH);
                target.Reset();
                if (FAILED(gdiInterop->CreateBitmapRenderTarget(refDC, newW, newH, &target)) || !target)
                    return nullptr;
                targetW = newW;
                targetH = newH;
                target->SetPixelsPerDip(1.0f);
                Microsoft::WRL::ComPtr<IDWriteBitmapRenderTarget1> target1;
                if (SUCCEEDED(target.As(&target1)) && target1)
                    target1->SetTextAntialiasMode(DWRITE_TEXT_ANTIALIAS_MODE_GRAYSCALE);
            }
            return target.Get();
        }
    };

    DWriteState& GetDWriteState()
    {
        static DWriteState state;
        return state;
    }

    class CAlphaGlyphRenderer final : public IDWriteTextRenderer
    {
    public:
        CAlphaGlyphRenderer(IDWriteBitmapRenderTarget* target, IDWriteRenderingParams* params)
            : m_target(target), m_params(params) {}

        ULONG STDMETHODCALLTYPE AddRef() override { return 1; }
        ULONG STDMETHODCALLTYPE Release() override { return 1; }
        HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void** ppvObject) override
        {
            if (riid == __uuidof(IDWriteTextRenderer) || riid == __uuidof(IDWritePixelSnapping) || riid == __uuidof(IUnknown))
            {
                *ppvObject = this;
                return S_OK;
            }
            *ppvObject = nullptr;
            return E_NOINTERFACE;
        }
        HRESULT STDMETHODCALLTYPE IsPixelSnappingDisabled(void*, BOOL* isDisabled) override
        {
            *isDisabled = FALSE;
            return S_OK;
        }
        HRESULT STDMETHODCALLTYPE GetCurrentTransform(void*, DWRITE_MATRIX* transform) override
        {
            *transform = { 1.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f };
            return S_OK;
        }
        HRESULT STDMETHODCALLTYPE GetPixelsPerDip(void*, FLOAT* pixelsPerDip) override
        {
            *pixelsPerDip = 1.0f;
            return S_OK;
        }
        HRESULT STDMETHODCALLTYPE DrawGlyphRun(void*, FLOAT baselineOriginX, FLOAT baselineOriginY,
            DWRITE_MEASURING_MODE measuringMode, DWRITE_GLYPH_RUN const* glyphRun,
            DWRITE_GLYPH_RUN_DESCRIPTION const*, IUnknown*) override
        {
            return m_target->DrawGlyphRun(baselineOriginX, baselineOriginY, measuringMode, glyphRun, m_params, RGB(255, 255, 255), nullptr);
        }
        HRESULT STDMETHODCALLTYPE DrawUnderline(void*, FLOAT, FLOAT, DWRITE_UNDERLINE const*, IUnknown*) override { return S_OK; }
        HRESULT STDMETHODCALLTYPE DrawStrikethrough(void*, FLOAT, FLOAT, DWRITE_STRIKETHROUGH const*, IUnknown*) override { return S_OK; }
        HRESULT STDMETHODCALLTYPE DrawInlineObject(void*, FLOAT, FLOAT, IDWriteInlineObject*, BOOL, BOOL, IUnknown*) override { return S_OK; }

    private:
        IDWriteBitmapRenderTarget* m_target;
        IDWriteRenderingParams* m_params;
    };
}

CTaskBarAlphaDrawBuffer::CTaskBarAlphaDrawBuffer(HWND hwnd, CSize size)
    : m_hwnd(hwnd), m_width(size.cx), m_height(size.cy)
{
    if (m_width <= 0 || m_height <= 0)
        return;

    m_memDC = ::CreateCompatibleDC(nullptr);
    if (!m_memDC)
        return;

    BITMAPINFO bmi{};
    bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bmi.bmiHeader.biWidth = m_width;
    bmi.bmiHeader.biHeight = -m_height;
    bmi.bmiHeader.biPlanes = 1;
    bmi.bmiHeader.biBitCount = 32;
    bmi.bmiHeader.biCompression = BI_RGB;

    void* pBits = nullptr;
    m_dib = ::CreateDIBSection(m_memDC, &bmi, DIB_RGB_COLORS, &pBits, nullptr, 0);
    if (!m_dib || !pBits)
    {
        if (m_dib) { ::DeleteObject(m_dib); m_dib = nullptr; }
        ::DeleteDC(m_memDC);
        m_memDC = nullptr;
        return;
    }
    m_bits = static_cast<uint32_t*>(pBits);
    m_oldBmp = ::SelectObject(m_memDC, m_dib);

    // Initialize to alpha=1 black so transparent pixels still receive taskbar mouse clicks.
    const size_t total = static_cast<size_t>(m_width) * static_cast<size_t>(m_height);
    for (size_t i = 0; i < total; ++i)
        m_bits[i] = 0x01000000u;
}

CTaskBarAlphaDrawBuffer::~CTaskBarAlphaDrawBuffer()
{
    if (m_memDC && m_dib && m_hwnd && ::IsWindow(m_hwnd))
    {
        HDC hdcScreen = ::GetDC(nullptr);
        if (hdcScreen)
        {
            SIZE sz{ m_width, m_height };
            POINT ptSrc{ 0, 0 };
            BLENDFUNCTION bf{ AC_SRC_OVER, 0, 255, AC_SRC_ALPHA };
            ::UpdateLayeredWindow(m_hwnd, hdcScreen, nullptr, &sz, m_memDC, &ptSrc, 0, &bf, ULW_ALPHA);
            ::ReleaseDC(nullptr, hdcScreen);
        }
    }
    if (m_memDC)
    {
        if (m_oldBmp) ::SelectObject(m_memDC, m_oldBmp);
        ::DeleteDC(m_memDC);
    }
    if (m_dib)
        ::DeleteObject(m_dib);
}

void CTaskBarAlphaDrawCommon::Create(CTaskBarAlphaDrawBuffer& buffer, bool use_dwrite)
{
    m_memDC = buffer.GetMemDC();
    m_bits = buffer.GetBits();
    m_width = buffer.GetWidth();
    m_height = buffer.GetHeight();
    m_clip_rect = CRect(0, 0, m_width, m_height);
    m_use_dwrite = use_dwrite;
}

void CTaskBarAlphaDrawCommon::SetFont(CFont* pfont)
{
    m_font = pfont ? static_cast<HFONT>(pfont->GetSafeHandle()) : nullptr;
    m_has_logfont = false;
    if (m_font)
    {
        if (m_memDC)
            ::SelectObject(m_memDC, m_font);
        if (::GetObjectW(m_font, sizeof(LOGFONTW), &m_logfont) == sizeof(LOGFONTW))
            m_has_logfont = true;
    }
}

void CTaskBarAlphaDrawCommon::SetDrawRect(CRect rect)
{
    CRect bounds(0, 0, m_width, m_height);
    m_clip_rect.IntersectRect(bounds, rect);
}

void CTaskBarAlphaDrawCommon::BlendPixel(int x, int y, BYTE r, BYTE g, BYTE b, BYTE a)
{
    if (!m_bits || a == 0)
        return;
    if (x < m_clip_rect.left || x >= m_clip_rect.right || y < m_clip_rect.top || y >= m_clip_rect.bottom)
        return;
    uint32_t& dst = m_bits[static_cast<size_t>(y) * m_width + x];
    dst = SrcOverBGRA(dst, r, g, b, a);
}

void CTaskBarAlphaDrawCommon::FillRect(CRect rect, COLORREF color, BYTE alpha)
{
    if (!m_bits)
        return;
    CRect r;
    if (!r.IntersectRect(rect, m_clip_rect))
        return;
    BYTE cr = GetRValue(color), cg = GetGValue(color), cb = GetBValue(color);
    for (int y = r.top; y < r.bottom; ++y)
    {
        uint32_t* row = m_bits + static_cast<size_t>(y) * m_width;
        for (int x = r.left; x < r.right; ++x)
            row[x] = SrcOverBGRA(row[x], cr, cg, cb, alpha);
    }
}

void CTaskBarAlphaDrawCommon::DrawRectOutLine(CRect rect, COLORREF color, int width, bool dot_line, BYTE alpha)
{
    if (!m_bits || rect.IsRectEmpty() || width <= 0)
        return;
    BYTE cr = GetRValue(color), cg = GetGValue(color), cb = GetBValue(color);
    for (int i = 0; i < width; ++i)
    {
        int l = rect.left + i, r = rect.right - 1 - i;
        int t = rect.top + i, b = rect.bottom - 1 - i;
        if (l > r || t > b) break;
        for (int x = l; x <= r; ++x)
        {
            if (!dot_line || ((x - l) % 4 < 2))
            {
                BlendPixel(x, t, cr, cg, cb, alpha);
                BlendPixel(x, b, cr, cg, cb, alpha);
            }
        }
        for (int y = t; y <= b; ++y)
        {
            if (!dot_line || ((y - t) % 4 < 2))
            {
                BlendPixel(l, y, cr, cg, cb, alpha);
                BlendPixel(r, y, cr, cg, cb, alpha);
            }
        }
    }
}

void CTaskBarAlphaDrawCommon::DrawLine(CPoint start_point, int height, COLORREF color, BYTE alpha)
{
    if (!m_bits || height <= 0)
        return;
    BYTE cr = GetRValue(color), cg = GetGValue(color), cb = GetBValue(color);
    for (int y = start_point.y; y < start_point.y + height; ++y)
        BlendPixel(start_point.x, y, cr, cg, cb, alpha);
}

void CTaskBarAlphaDrawCommon::DrawBitmap(HBITMAP hbitmap, CPoint start_point, CSize size, StretchMode, BYTE alpha)
{
    if (!m_bits || !hbitmap || size.cx <= 0 || size.cy <= 0)
        return;
    BITMAP bm{};
    if (!::GetObjectW(hbitmap, sizeof(bm), &bm) || bm.bmWidth <= 0 || bm.bmHeight <= 0)
        return;

    HDC srcDC = ::CreateCompatibleDC(m_memDC);
    HDC tmpDC = ::CreateCompatibleDC(m_memDC);
    if (!srcDC || !tmpDC)
    {
        if (srcDC) ::DeleteDC(srcDC);
        if (tmpDC) ::DeleteDC(tmpDC);
        return;
    }

    BITMAPINFO bmi{};
    bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bmi.bmiHeader.biWidth = size.cx;
    bmi.bmiHeader.biHeight = -size.cy;
    bmi.bmiHeader.biPlanes = 1;
    bmi.bmiHeader.biBitCount = 32;
    bmi.bmiHeader.biCompression = BI_RGB;
    void* pBits = nullptr;
    HBITMAP tmpDib = ::CreateDIBSection(tmpDC, &bmi, DIB_RGB_COLORS, &pBits, nullptr, 0);
    if (tmpDib && pBits)
    {
        HGDIOBJ oldSrc = ::SelectObject(srcDC, hbitmap);
        HGDIOBJ oldTmp = ::SelectObject(tmpDC, tmpDib);
        ::SetStretchBltMode(tmpDC, HALFTONE);
        ::StretchBlt(tmpDC, 0, 0, size.cx, size.cy, srcDC, 0, 0, bm.bmWidth, bm.bmHeight, SRCCOPY);
        uint32_t* px = static_cast<uint32_t*>(pBits);
        for (int y = 0; y < size.cy; ++y)
        {
            for (int x = 0; x < size.cx; ++x)
            {
                uint32_t c = px[static_cast<size_t>(y) * size.cx + x];
                BYTE sb = static_cast<BYTE>(c & 0xFF);
                BYTE sg = static_cast<BYTE>((c >> 8) & 0xFF);
                BYTE sr = static_cast<BYTE>((c >> 16) & 0xFF);
                BlendPixel(start_point.x + x, start_point.y + y, sr, sg, sb, alpha);
            }
        }
        ::SelectObject(tmpDC, oldTmp);
        ::SelectObject(srcDC, oldSrc);
        ::DeleteObject(tmpDib);
    }
    ::DeleteDC(tmpDC);
    ::DeleteDC(srcDC);
}

void CTaskBarAlphaDrawCommon::DrawTextGdiAlpha(const CRect& rect, LPCTSTR text, COLORREF color, Alignment align, bool multi_line, BYTE alpha)
{
    int w = rect.Width(), h = rect.Height();
    if (!m_bits || w <= 0 || h <= 0 || !text || !*text)
        return;

    HDC tmpDC = ::CreateCompatibleDC(m_memDC);
    if (!tmpDC)
        return;
    BITMAPINFO bmi{};
    bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bmi.bmiHeader.biWidth = w;
    bmi.bmiHeader.biHeight = -h;
    bmi.bmiHeader.biPlanes = 1;
    bmi.bmiHeader.biBitCount = 32;
    bmi.bmiHeader.biCompression = BI_RGB;
    void* pBits = nullptr;
    HBITMAP dib = ::CreateDIBSection(tmpDC, &bmi, DIB_RGB_COLORS, &pBits, nullptr, 0);
    if (dib && pBits)
    {
        HGDIOBJ oldBmp = ::SelectObject(tmpDC, dib);
        HFONT aaFont = nullptr;
        HGDIOBJ oldFont = nullptr;
        if (m_has_logfont)
        {
            LOGFONTW lf = m_logfont;
            lf.lfQuality = ANTIALIASED_QUALITY;
            aaFont = ::CreateFontIndirectW(&lf);
            oldFont = ::SelectObject(tmpDC, aaFont ? aaFont : m_font);
        }
        else if (m_font)
        {
            oldFont = ::SelectObject(tmpDC, m_font);
        }

        ::SetBkMode(tmpDC, OPAQUE);
        ::SetBkColor(tmpDC, RGB(0, 0, 0));
        ::SetTextColor(tmpDC, RGB(255, 255, 255));

        CRect rcLocal(0, 0, w, h);
        UINT fmt = DT_NOPREFIX | DT_VCENTER;
        if (!multi_line) fmt |= DT_SINGLELINE;
        if (align == Alignment::RIGHT) fmt |= DT_RIGHT;
        else if (align == Alignment::CENTER) fmt |= DT_CENTER;
        else fmt |= DT_LEFT;
        ::DrawTextW(tmpDC, text, -1, &rcLocal, fmt);
        ::GdiFlush();

        const uint32_t* src = static_cast<const uint32_t*>(pBits);
        BYTE cr = GetRValue(color), cg = GetGValue(color), cb = GetBValue(color);
        for (int y = 0; y < h; ++y)
        {
            for (int x = 0; x < w; ++x)
            {
                uint32_t px = src[static_cast<size_t>(y) * w + x];
                BYTE cov = static_cast<BYTE>((std::max)({ px & 0xFFu, (px >> 8) & 0xFFu, (px >> 16) & 0xFFu }));
                if (cov == 0)
                    continue;
                BYTE sa = static_cast<BYTE>((static_cast<uint32_t>(cov) * alpha + 127) / 255);
                BlendPixel(rect.left + x, rect.top + y, cr, cg, cb, sa);
            }
        }
        if (oldFont) ::SelectObject(tmpDC, oldFont);
        if (aaFont) ::DeleteObject(aaFont);
        ::SelectObject(tmpDC, oldBmp);
        ::DeleteObject(dib);
    }
    ::DeleteDC(tmpDC);
}

bool CTaskBarAlphaDrawCommon::DrawTextDirectWrite(const CRect& rect, LPCTSTR text, COLORREF color, Alignment align, bool multi_line, BYTE alpha)
{
    int w = rect.Width(), h = rect.Height();
    if (!m_bits || w <= 0 || h <= 0 || !text || !*text || !m_has_logfont)
        return false;

    DWriteState& dw = GetDWriteState();
    IDWriteTextFormat* fmt = dw.GetTextFormat(m_logfont);
    IDWriteBitmapRenderTarget* rt = dw.GetRenderTarget(m_memDC, w, h);
    if (!fmt || !rt)
        return false;

    fmt->SetWordWrapping(multi_line ? DWRITE_WORD_WRAPPING_WRAP : DWRITE_WORD_WRAPPING_NO_WRAP);
    fmt->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
    if (align == Alignment::RIGHT)
        fmt->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_TRAILING);
    else if (align == Alignment::CENTER)
        fmt->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
    else
        fmt->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);

    UINT32 textLen = static_cast<UINT32>(wcslen(text));
    Microsoft::WRL::ComPtr<IDWriteTextLayout> layout;
    if (FAILED(dw.factory->CreateTextLayout(text, textLen, fmt, static_cast<float>(w), static_cast<float>(h), &layout)) || !layout)
        return false;

    Microsoft::WRL::ComPtr<IDWriteRenderingParams> params;
    dw.factory->CreateRenderingParams(&params);

    HDC rtDC = rt->GetMemoryDC();
    if (!rtDC || !dw.EnsureReadBuffer(m_memDC, w, h))
        return false;

    // Clear only the active region to black before drawing white glyphs.
    RECT clearRc{ 0, 0, w, h };
    ::FillRect(rtDC, &clearRc, static_cast<HBRUSH>(::GetStockObject(BLACK_BRUSH)));

    CAlphaGlyphRenderer renderer(rt, params.Get());
    if (FAILED(layout->Draw(nullptr, &renderer, 0.0f, 0.0f)))
        return false;

    // BitBlt into our own guaranteed top-down DIB so glyph orientation never depends on rtDC's internal layout.
    if (!::BitBlt(dw.readDC, 0, 0, w, h, rtDC, 0, 0, SRCCOPY))
        return false;
    ::GdiFlush();

    BYTE cr = GetRValue(color), cg = GetGValue(color), cb = GetBValue(color);
    for (int y = 0; y < h; ++y)
    {
        const uint32_t* row = dw.readBits + static_cast<size_t>(y) * dw.readW;
        for (int x = 0; x < w; ++x)
        {
            uint32_t px = row[x];
            uint32_t b = px & 0xFFu;
            uint32_t g = (px >> 8) & 0xFFu;
            uint32_t r = (px >> 16) & 0xFFu;
            BYTE cov = static_cast<BYTE>((r + g * 2u + b) >> 2);
            if (cov == 0)
                continue;
            BYTE sa = static_cast<BYTE>((static_cast<uint32_t>(cov) * alpha + 127) / 255);
            BlendPixel(rect.left + x, rect.top + y, cr, cg, cb, sa);
        }
    }
    return true;
}

void CTaskBarAlphaDrawCommon::DrawWindowText(CRect rect, LPCTSTR lpszString, COLORREF color, Alignment align, bool draw_back_ground, bool multi_line, BYTE alpha)
{
    if (draw_back_ground)
        FillRect(rect, m_back_color, m_back_alpha);
    if (m_use_dwrite && DrawTextDirectWrite(rect, lpszString, color, align, multi_line, alpha))
        return;
    DrawTextGdiAlpha(rect, lpszString, color, align, multi_line, alpha);
}

int CTaskBarAlphaDrawCommon::GetTextWidth(LPCTSTR lpszString)
{
    if (!lpszString || !*lpszString)
        return 0;
    if (m_use_dwrite && m_has_logfont)
    {
        DWriteState& dw = GetDWriteState();
        if (IDWriteTextFormat* fmt = dw.GetTextFormat(m_logfont))
        {
            fmt->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
            Microsoft::WRL::ComPtr<IDWriteTextLayout> layout;
            if (SUCCEEDED(dw.factory->CreateTextLayout(lpszString, static_cast<UINT32>(wcslen(lpszString)), fmt, 4096.0f, 128.0f, &layout)) && layout)
            {
                DWRITE_TEXT_METRICS metrics{};
                if (SUCCEEDED(layout->GetMetrics(&metrics)))
                    return static_cast<int>(std::ceil(metrics.widthIncludingTrailingWhitespace));
            }
        }
    }
    if (!m_memDC)
        return 0;
    SIZE sz{};
    if (m_font) ::SelectObject(m_memDC, m_font);
    ::GetTextExtentPoint32W(m_memDC, lpszString, static_cast<int>(wcslen(lpszString)), &sz);
    return sz.cx;
}
