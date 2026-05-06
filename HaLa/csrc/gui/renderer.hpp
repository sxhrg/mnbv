#pragma once

#include <windows.h>
#include <d2d1.h>
#include <dwrite.h>
#include <wincodec.h>
#include <memory>
#include <string>
#include <vector>

#pragma comment(lib, "d2d1.lib")
#pragma comment(lib, "dwrite.lib")
#pragma comment(lib, "windowscodecs.lib")

namespace hala {
namespace gui {

struct Color {
    float r, g, b, a;

    Color(float r = 0, float g = 0, float b = 0, float a = 1.0f)
        : r(r), g(g), b(b), a(a) {}

    static Color fromRGB(int r, int g, int b, int a = 255) {
        return Color(r / 255.0f, g / 255.0f, b / 255.0f, a / 255.0f);
    }

    D2D1_COLOR_F toD2D() const {
        return D2D1::ColorF(r, g, b, a);
    }
};

struct Point {
    float x, y;
    Point(float x = 0, float y = 0) : x(x), y(y) {}
};

struct Rect {
    float x, y, width, height;
    Rect(float x = 0, float y = 0, float w = 0, float h = 0)
        : x(x), y(y), width(w), height(h) {}

    D2D1_RECT_F toD2D() const {
        return D2D1::RectF(x, y, x + width, y + height);
    }
};

class Brush {
public:
    virtual ~Brush() = default;
    virtual ID2D1Brush* getBrush() = 0;
};

class SolidBrush : public Brush {
public:
    SolidBrush(ID2D1RenderTarget* target, const Color& color);
    ~SolidBrush();

    ID2D1Brush* getBrush() override { return brush_; }
    void setColor(const Color& color);

private:
    ID2D1SolidColorBrush* brush_;
};

class GradientBrush : public Brush {
public:
    struct GradientStop {
        float position;
        Color color;
    };

    GradientBrush(ID2D1RenderTarget* target, const Point& start, const Point& end,
                  const std::vector<GradientStop>& stops);
    ~GradientBrush();

    ID2D1Brush* getBrush() override { return brush_; }

private:
    ID2D1LinearGradientBrush* brush_;
};

class Font {
public:
    Font(const std::wstring& family, float size, bool bold = false, bool italic = false);
    ~Font();

    IDWriteTextFormat* getFormat() const { return format_; }
    float getSize() const { return size_; }

private:
    IDWriteTextFormat* format_;
    float size_;
};

class Image {
public:
    Image();
    ~Image();

    bool loadFromFile(ID2D1RenderTarget* target, const std::wstring& path);
    bool loadFromMemory(ID2D1RenderTarget* target, const void* data, size_t size);

    ID2D1Bitmap* getBitmap() const { return bitmap_; }
    int getWidth() const;
    int getHeight() const;

private:
    ID2D1Bitmap* bitmap_;
    IWICImagingFactory* wicFactory_;
};

class Renderer {
public:
    Renderer();
    ~Renderer();

    bool initialize(HWND hwnd);
    void shutdown();

    void beginDraw();
    void endDraw();
    void clear(const Color& color);

    void resize(int width, int height);

    // Drawing primitives
    void drawLine(const Point& p1, const Point& p2, Brush* brush, float width = 1.0f);
    void drawRectangle(const Rect& rect, Brush* brush, float width = 1.0f);
    void fillRectangle(const Rect& rect, Brush* brush);
    void drawRoundedRectangle(const Rect& rect, float radiusX, float radiusY,
                              Brush* brush, float width = 1.0f);
    void fillRoundedRectangle(const Rect& rect, float radiusX, float radiusY, Brush* brush);
    void drawEllipse(const Point& center, float radiusX, float radiusY,
                     Brush* brush, float width = 1.0f);
    void fillEllipse(const Point& center, float radiusX, float radiusY, Brush* brush);
    void drawCircle(const Point& center, float radius, Brush* brush, float width = 1.0f);
    void fillCircle(const Point& center, float radius, Brush* brush);

    // Text rendering
    void drawText(const std::wstring& text, const Rect& rect, Font* font,
                  Brush* brush, DWRITE_TEXT_ALIGNMENT halign = DWRITE_TEXT_ALIGNMENT_LEADING,
                  DWRITE_PARAGRAPH_ALIGNMENT valign = DWRITE_PARAGRAPH_ALIGNMENT_NEAR);

    void measureText(const std::wstring& text, Font* font, float& width, float& height);

    // Image rendering
    void drawImage(Image* image, const Rect& destRect, float opacity = 1.0f);
    void drawImage(Image* image, const Point& position, float opacity = 1.0f);

    // Path drawing
    void beginPath();
    void moveTo(const Point& p);
    void lineTo(const Point& p);
    void bezierTo(const Point& c1, const Point& c2, const Point& p);
    void closePath();
    void strokePath(Brush* brush, float width = 1.0f);
    void fillPath(Brush* brush);
    void endPath();

    // Transformations
    void pushTransform();
    void popTransform();
    void translate(float x, float y);
    void rotate(float angle, const Point& center);
    void scale(float sx, float sy, const Point& center);

    // Clipping
    void pushClip(const Rect& rect);
    void popClip();

    // Factory methods
    std::unique_ptr<SolidBrush> createSolidBrush(const Color& color);
    std::unique_ptr<GradientBrush> createGradientBrush(const Point& start, const Point& end,
                                                        const std::vector<GradientBrush::GradientStop>& stops);
    std::unique_ptr<Font> createFont(const std::wstring& family, float size,
                                     bool bold = false, bool italic = false);
    std::unique_ptr<Image> createImage();

    ID2D1RenderTarget* getRenderTarget() const { return renderTarget_; }
    IDWriteFactory* getWriteFactory() const { return writeFactory_; }

private:
    void createDeviceResources();
    void discardDeviceResources();

    HWND hwnd_;
    ID2D1Factory* factory_;
    ID2D1HwndRenderTarget* renderTarget_;
    IDWriteFactory* writeFactory_;

    ID2D1PathGeometry* currentPath_;
    ID2D1GeometrySink* currentSink_;

    std::vector<D2D1::Matrix3x2F> transformStack_;
};

}}
