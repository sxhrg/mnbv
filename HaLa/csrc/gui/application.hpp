#pragma once

#include "window.hpp"
#include "renderer.hpp"
#include "widgets.hpp"
#include "event.hpp"
#include <memory>

namespace hala {
namespace gui {

class Application : public Window {
public:
    Application();
    ~Application();

    bool initialize(const WindowCreateInfo& info);
    int run();

    void setRootWidget(Widget* widget);
    Widget* getRootWidget() const { return rootWidget_; }

    Renderer* getRenderer() { return renderer_.get(); }
    EventDispatcher* getEventDispatcher() { return eventDispatcher_.get(); }

protected:
    void onCreate() override;
    void onDestroy() override;
    void onPaint() override;
    void onResize(int width, int height) override;

    LRESULT handleMessage(UINT msg, WPARAM wParam, LPARAM lParam) override;

private:
    void render();

    std::unique_ptr<Renderer> renderer_;
    std::unique_ptr<EventDispatcher> eventDispatcher_;
    Widget* rootWidget_;
};

}}
