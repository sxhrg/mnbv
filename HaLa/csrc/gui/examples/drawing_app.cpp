#include "../gui.hpp"
#include <memory>

using namespace hala::gui;

class DrawingApp : public Application {
public:
    DrawingApp() {}

protected:
    void onCreate() override {
        Application::onCreate();

        auto panel = new Panel();
        panel->setBounds(Rect(0, 0, 800, 600));
        panel->setBackgroundColor(Color::fromRGB(255, 255, 255));

        setRootWidget(panel);
    }

    void onPaint() override {
        auto renderer = getRenderer();
        if (!renderer) return;

        renderer->beginDraw();
        renderer->clear(Color::fromRGB(255, 255, 255));

        // Draw shapes
        auto blueBrush = renderer->createSolidBrush(Color::fromRGB(70, 130, 180));
        auto redBrush = renderer->createSolidBrush(Color::fromRGB(220, 53, 69));
        auto greenBrush = renderer->createSolidBrush(Color::fromRGB(40, 167, 69));

        // Rectangle
        renderer->fillRectangle(Rect(50, 50, 150, 100), blueBrush.get());
        renderer->drawRectangle(Rect(50, 50, 150, 100), redBrush.get(), 2);

        // Rounded rectangle
        renderer->fillRoundedRectangle(Rect(250, 50, 150, 100), 10, 10, greenBrush.get());

        // Circle
        renderer->fillCircle(Point(125, 250), 50, redBrush.get());

        // Ellipse
        renderer->fillEllipse(Point(325, 250), 75, 50, blueBrush.get());

        // Gradient
        std::vector<GradientBrush::GradientStop> stops = {
            {0.0f, Color::fromRGB(255, 0, 0)},
            {0.5f, Color::fromRGB(0, 255, 0)},
            {1.0f, Color::fromRGB(0, 0, 255)}
        };
        auto gradientBrush = renderer->createGradientBrush(
            Point(50, 350), Point(400, 350), stops);
        renderer->fillRectangle(Rect(50, 350, 350, 50), gradientBrush.get());

        // Text
        auto font = renderer->createFont(L"Arial", 24, true);
        auto textBrush = renderer->createSolidBrush(Color::fromRGB(0, 0, 0));
        renderer->drawText(L"HaLa GUI - Drawing Example",
                          Rect(50, 450, 700, 50),
                          font.get(), textBrush.get(),
                          DWRITE_TEXT_ALIGNMENT_CENTER,
                          DWRITE_PARAGRAPH_ALIGNMENT_CENTER);

        // Path drawing
        renderer->beginPath();
        renderer->moveTo(Point(500, 100));
        renderer->lineTo(Point(600, 100));
        renderer->lineTo(Point(550, 200));
        renderer->closePath();
        renderer->fillPath(greenBrush.get());
        renderer->strokePath(redBrush.get(), 3);
        renderer->endPath();

        renderer->endDraw();
    }
};

int main() {
    hala::gui::initialize();

    DrawingApp app;

    WindowCreateInfo info;
    info.title = L"HaLa GUI - Drawing Example";
    info.width = 800;
    info.height = 600;

    if (app.initialize(info)) {
        app.center();
        return app.run();
    }

    hala::gui::shutdown();
    return 0;
}
