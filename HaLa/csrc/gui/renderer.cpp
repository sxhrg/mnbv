#include "renderer.hpp"
#include <stdexcept>

namespace hala {
namespace gui {

// SolidBrush implementation
SolidBrush::SolidBrush(ID2D1RenderTarget* target, const Color& color)
    : brush_(nullptr) {
    target->CreateSolidColorBrush(color.toD2D(), &brush_);
}

SolidBrush::~SolidBrush() {
    if (brush_) brush_->Release();
}

void SolidBrush::setColor(const Color& color) {
    if (brush_) {
        brush_->SetColor(color.toD2D());
    }
}

// GradientBrush implementation
GradientBrush::GradientBrush(ID2D1RenderTarget* target, const Point& start,
                             const Point& end, const std::vector<GradientStop>& stops)
    : brush_(nullptr) {
    std::vector<D2D1_GRADIENT_STOP> d2dStops;
    for (const auto& stop : stops) {
        D2D1_GRADIENT_STOP d2dStop;
        d2dStop.position = stop.position;
        d2dStop.color = stop.color.toD2D();
        d2dStops.push_back(d2dStop);
    }

    ID2D1GradientStopCollection* stopCollection = nullptr;
    target->CreateGradientStopCollection(d2dStops.data(), d2dStops.size(), &stopCollection);

    if (stopCollection) {
        target->CreateLinearGradientBrush(
            D2D1::LinearGradientBrushProperties(
                D2D1::Point2F(start.x, start.y),
                D2D1::Point2F(end.x, end.y)),
            stopCollection,
            &brush_);
        stopCollection->Release();
    }
}

GradientBrush::~GradientBrush() {
    if (brush_) brush_->Release();
}

// Font implementation
Font::Font(const std::wstring& family, float size, bool bold, bool italic)
    : format_(nullptr), size_(size) {
    IDWriteFactory* factory = nullptr;
    DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory),
                        reinterpret_cast<IUnknown**>(&factory));

    if (factory) {
        factory->CreateTextFormat(
            family.c_str(),
            nullptr,
            bold ? DWRITE_FONT_WEIGHT_BOLD : DWRITE_FONT_WEIGHT_NORMAL,
            italic ? DWRITE_FONT_STYLE_ITALIC : DWRITE_FONT_STYLE_NORMAL,
            DWRITE_FONT_STRETCH_NORMAL,
            size,
            L"",
            &format_);
        factory->Release();
    }
}

Font::~Font() {
    if (format_) format_->Release();
}

// Image implementation
Image::Image() : bitmap_(nullptr), wicFactory_(nullptr) {
    CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER,
                     IID_PPV_ARGS(&wicFactory_));
}

Image::~Image() {
    if (bitmap_) bitmap_->Release();
    if (wicFactory_) wicFactory_->Release();
}

bool Image::loadFromFile(ID2D1RenderTarget* target, const std::wstring& path) {
    if (!wicFactory_) return false;

    IWICBitmapDecoder* decoder = nullptr;
    if (FAILED(wicFactory_->CreateDecoderFromFilename(path.c_str(), nullptr,
                                                       GENERIC_READ, WICDecodeMetadataCacheOnLoad,
                                                       &decoder))) {
        return false;
    }

    IWICBitmapFrameDecode* frame = nullptr;
    decoder->GetFrame(0, &frame);

    IWICFormatConverter* converter = nullptr;
    wicFactory_->CreateFormatConverter(&converter);

    if (converter && frame) {
        converter->Initialize(frame, GUID_WICPixelFormat32bppPBGRA,
                              WICBitmapDitherTypeNone, nullptr, 0.0,
                              WICBitmapPaletteTypeMedianCut);

        target->CreateBitmapFromWicBitmap(converter, nullptr, &bitmap_);
    }

    if (converter) converter->Release();
    if (frame) frame->Release();
    if (decoder) decoder->Release();

    return bitmap_ != nullptr;
}

bool Image::loadFromMemory(ID2D1RenderTarget* target, const void* data, size_t size) {
    if (!wicFactory_) return false;

    IWICStream* stream = nullptr;
    wicFactory_->CreateStream(&stream);

    if (!stream) return false;

    stream->InitializeFromMemory(static_cast<BYTE*>(const_cast<void*>(data)), size);

    IWICBitmapDecoder* decoder = nullptr;
    wicFactory_->CreateDecoderFromStream(stream, nullptr, WICDecodeMetadataCacheOnLoad, &decoder);

    IWICBitmapFrameDecode* frame = nullptr;
    if (decoder) decoder->GetFrame(0, &frame);

    IWICFormatConverter* converter = nullptr;
    wicFactory_->CreateFormatConverter(&converter);

    if (converter && frame) {
        converter->Initialize(frame, GUID_WICPixelFormat32bppPBGRA,
                              WICBitmapDitherTypeNone, nullptr, 0.0,
                              WICBitmapPaletteTypeMedianCut);

        target->CreateBitmapFromWicBitmap(converter, nullptr, &bitmap_);
    }

    if (converter) converter->Release();
    if (frame) frame->Release();
    if (decoder) decoder->Release();
    if (stream) stream->Release();

    return bitmap_ != nullptr;
}

int Image::getWidth() const {
    if (!bitmap_) return 0;
    auto size = bitmap_->GetSize();
    return static_cast<int>(size.width);
}

int Image::getHeight() const {
    if (!bitmap_) return 0;
    auto size = bitmap_->GetSize();
    return static_cast<int>(size.height);
}

// Renderer implementation
Renderer::Renderer()
    : hwnd_(nullptr)
    , factory_(nullptr)
    , renderTarget_(nullptr)
    , writeFactory_(nullptr)
    , currentPath_(nullptr)
    , currentSink_(nullptr) {
}

Renderer::~Renderer() {
    shutdown();
}

bool Renderer::initialize(HWND hwnd) {
    hwnd_ = hwnd;

    HRESULT hr = D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, &factory_);
    if (FAILED(hr)) return false;

    hr = DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory),
                             reinterpret_cast<IUnknown**>(&writeFactory_));
    if (FAILED(hr)) return false;

    createDeviceResources();

    return renderTarget_ != nullptr;
}

void Renderer::shutdown() {
    discardDeviceResources();

    if (writeFactory_) {
        writeFactory_->Release();
        writeFactory_ = nullptr;
    }

    if (factory_) {
        factory_->Release();
        factory_ = nullptr;
    }
}

void Renderer::createDeviceResources() {
    if (renderTarget_) return;

    RECT rc;
    GetClientRect(hwnd_, &rc);

    D2D1_SIZE_U size = D2D1::SizeU(rc.right - rc.left, rc.bottom - rc.top);

    factory_->CreateHwndRenderTarget(
        D2D1::RenderTargetProperties(),
        D2D1::HwndRenderTargetProperties(hwnd_, size),
        &renderTarget_);
}

void Renderer::discardDeviceResources() {
    if (renderTarget_) {
        renderTarget_->Release();
        renderTarget_ = nullptr;
    }
}

void Renderer::beginDraw() {
    if (!renderTarget_) createDeviceResources();
    if (renderTarget_) {
        renderTarget_->BeginDraw();
    }
}

void Renderer::endDraw() {
    if (renderTarget_) {
        HRESULT hr = renderTarget_->EndDraw();
        if (hr == D2DERR_RECREATE_TARGET) {
            discardDeviceResources();
        }
    }
}

void Renderer::clear(const Color& color) {
    if (renderTarget_) {
        renderTarget_->Clear(color.toD2D());
    }
}

void Renderer::resize(int width, int height) {
    if (renderTarget_) {
        renderTarget_->Resize(D2D1::SizeU(width, height));
    }
}

void Renderer::drawLine(const Point& p1, const Point& p2, Brush* brush, float width) {
    if (renderTarget_ && brush) {
        renderTarget_->DrawLine(D2D1::Point2F(p1.x, p1.y),
                                D2D1::Point2F(p2.x, p2.y),
                                brush->getBrush(), width);
    }
}

void Renderer::drawRectangle(const Rect& rect, Brush* brush, float width) {
    if (renderTarget_ && brush) {
        renderTarget_->DrawRectangle(rect.toD2D(), brush->getBrush(), width);
    }
}

void Renderer::fillRectangle(const Rect& rect, Brush* brush) {
    if (renderTarget_ && brush) {
        renderTarget_->FillRectangle(rect.toD2D(), brush->getBrush());
    }
}

void Renderer::drawRoundedRectangle(const Rect& rect, float radiusX, float radiusY,
                                    Brush* brush, float width) {
    if (renderTarget_ && brush) {
        D2D1_ROUNDED_RECT roundedRect = D2D1::RoundedRect(rect.toD2D(), radiusX, radiusY);
        renderTarget_->DrawRoundedRectangle(roundedRect, brush->getBrush(), width);
    }
}

void Renderer::fillRoundedRectangle(const Rect& rect, float radiusX, float radiusY, Brush* brush) {
    if (renderTarget_ && brush) {
        D2D1_ROUNDED_RECT roundedRect = D2D1::RoundedRect(rect.toD2D(), radiusX, radiusY);
        renderTarget_->FillRoundedRectangle(roundedRect, brush->getBrush());
    }
}

void Renderer::drawEllipse(const Point& center, float radiusX, float radiusY,
                           Brush* brush, float width) {
    if (renderTarget_ && brush) {
        D2D1_ELLIPSE ellipse = D2D1::Ellipse(D2D1::Point2F(center.x, center.y), radiusX, radiusY);
        renderTarget_->DrawEllipse(ellipse, brush->getBrush(), width);
    }
}

void Renderer::fillEllipse(const Point& center, float radiusX, float radiusY, Brush* brush) {
    if (renderTarget_ && brush) {
        D2D1_ELLIPSE ellipse = D2D1::Ellipse(D2D1::Point2F(center.x, center.y), radiusX, radiusY);
        renderTarget_->FillEllipse(ellipse, brush->getBrush());
    }
}

void Renderer::drawCircle(const Point& center, float radius, Brush* brush, float width) {
    drawEllipse(center, radius, radius, brush, width);
}

void Renderer::fillCircle(const Point& center, float radius, Brush* brush) {
    fillEllipse(center, radius, radius, brush);
}

void Renderer::drawText(const std::wstring& text, const Rect& rect, Font* font,
                        Brush* brush, DWRITE_TEXT_ALIGNMENT halign,
                        DWRITE_PARAGRAPH_ALIGNMENT valign) {
    if (renderTarget_ && font && brush) {
        auto format = font->getFormat();
        format->SetTextAlignment(halign);
        format->SetParagraphAlignment(valign);
        renderTarget_->DrawText(text.c_str(), text.length(), format,
                                rect.toD2D(), brush->getBrush());
    }
}

void Renderer::measureText(const std::wstring& text, Font* font, float& width, float& height) {
    if (!writeFactory_ || !font) return;

    IDWriteTextLayout* layout = nullptr;
    writeFactory_->CreateTextLayout(text.c_str(), text.length(), font->getFormat(),
                                    10000.0f, 10000.0f, &layout);

    if (layout) {
        DWRITE_TEXT_METRICS metrics;
        layout->GetMetrics(&metrics);
        width = metrics.width;
        height = metrics.height;
        layout->Release();
    }
}

void Renderer::drawImage(Image* image, const Rect& destRect, float opacity) {
    if (renderTarget_ && image && image->getBitmap()) {
        renderTarget_->DrawBitmap(image->getBitmap(), destRect.toD2D(), opacity);
    }
}

void Renderer::drawImage(Image* image, const Point& position, float opacity) {
    if (renderTarget_ && image && image->getBitmap()) {
        auto size = image->getBitmap()->GetSize();
        Rect destRect(position.x, position.y, size.width, size.height);
        renderTarget_->DrawBitmap(image->getBitmap(), destRect.toD2D(), opacity);
    }
}

void Renderer::beginPath() {
    if (factory_) {
        factory_->CreatePathGeometry(&currentPath_);
        if (currentPath_) {
            currentPath_->Open(&currentSink_);
        }
    }
}

void Renderer::moveTo(const Point& p) {
    if (currentSink_) {
        currentSink_->BeginFigure(D2D1::Point2F(p.x, p.y), D2D1_FIGURE_BEGIN_FILLED);
    }
}

void Renderer::lineTo(const Point& p) {
    if (currentSink_) {
        currentSink_->AddLine(D2D1::Point2F(p.x, p.y));
    }
}

void Renderer::bezierTo(const Point& c1, const Point& c2, const Point& p) {
    if (currentSink_) {
        currentSink_->AddBezier(D2D1::BezierSegment(
            D2D1::Point2F(c1.x, c1.y),
            D2D1::Point2F(c2.x, c2.y),
            D2D1::Point2F(p.x, p.y)));
    }
}

void Renderer::closePath() {
    if (currentSink_) {
        currentSink_->EndFigure(D2D1_FIGURE_END_CLOSED);
    }
}

void Renderer::strokePath(Brush* brush, float width) {
    if (renderTarget_ && currentPath_ && brush) {
        renderTarget_->DrawGeometry(currentPath_, brush->getBrush(), width);
    }
}

void Renderer::fillPath(Brush* brush) {
    if (renderTarget_ && currentPath_ && brush) {
        renderTarget_->FillGeometry(currentPath_, brush->getBrush());
    }
}

void Renderer::endPath() {
    if (currentSink_) {
        currentSink_->Close();
        currentSink_->Release();
        currentSink_ = nullptr;
    }
    if (currentPath_) {
        currentPath_->Release();
        currentPath_ = nullptr;
    }
}

void Renderer::pushTransform() {
    if (renderTarget_) {
        D2D1::Matrix3x2F transform;
        renderTarget_->GetTransform(&transform);
        transformStack_.push_back(transform);
    }
}

void Renderer::popTransform() {
    if (renderTarget_ && !transformStack_.empty()) {
        renderTarget_->SetTransform(transformStack_.back());
        transformStack_.pop_back();
    }
}

void Renderer::translate(float x, float y) {
    if (renderTarget_) {
        D2D1::Matrix3x2F transform;
        renderTarget_->GetTransform(&transform);
        renderTarget_->SetTransform(transform * D2D1::Matrix3x2F::Translation(x, y));
    }
}

void Renderer::rotate(float angle, const Point& center) {
    if (renderTarget_) {
        D2D1::Matrix3x2F transform;
        renderTarget_->GetTransform(&transform);
        renderTarget_->SetTransform(transform *
            D2D1::Matrix3x2F::Rotation(angle, D2D1::Point2F(center.x, center.y)));
    }
}

void Renderer::scale(float sx, float sy, const Point& center) {
    if (renderTarget_) {
        D2D1::Matrix3x2F transform;
        renderTarget_->GetTransform(&transform);
        renderTarget_->SetTransform(transform *
            D2D1::Matrix3x2F::Scale(sx, sy, D2D1::Point2F(center.x, center.y)));
    }
}

void Renderer::pushClip(const Rect& rect) {
    if (renderTarget_) {
        renderTarget_->PushAxisAlignedClip(rect.toD2D(), D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
    }
}

void Renderer::popClip() {
    if (renderTarget_) {
        renderTarget_->PopAxisAlignedClip();
    }
}

std::unique_ptr<SolidBrush> Renderer::createSolidBrush(const Color& color) {
    if (renderTarget_) {
        return std::make_unique<SolidBrush>(renderTarget_, color);
    }
    return nullptr;
}

std::unique_ptr<GradientBrush> Renderer::createGradientBrush(
    const Point& start, const Point& end,
    const std::vector<GradientBrush::GradientStop>& stops) {
    if (renderTarget_) {
        return std::make_unique<GradientBrush>(renderTarget_, start, end, stops);
    }
    return nullptr;
}

std::unique_ptr<Font> Renderer::createFont(const std::wstring& family, float size,
                                           bool bold, bool italic) {
    return std::make_unique<Font>(family, size, bold, italic);
}

std::unique_ptr<Image> Renderer::createImage() {
    return std::make_unique<Image>();
}

}}
