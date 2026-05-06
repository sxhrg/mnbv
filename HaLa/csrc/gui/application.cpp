#include "application.hpp"

namespace hala {
namespace gui {

Application::Application()
    : rootWidget_(nullptr) {
}

Application::~Application() {
}

bool Application::initialize(const WindowCreateInfo& info) {
    if (!create(info)) {
        return false;
    }

    renderer_ = std::make_unique<Renderer>();
    if (!renderer_->initialize(getHandle())) {
        return false;
    }

    eventDispatcher_ = std::make_unique<EventDispatcher>(this);

    return true;
}

int Application::run() {
    return WindowManager::instance().runMessageLoop();
}

void Application::setRootWidget(Widget* widget) {
    rootWidget_ = widget;
    if (eventDispatcher_) {
        eventDispatcher_->setRootWidget(widget);
    }
}

void Application::onCreate() {
    Window::onCreate();
}

void Application::onDestroy() {
    if (renderer_) {
        renderer_->shutdown();
    }
    Window::onDestroy();
}

void Application::onPaint() {
    render();
}

void Application::onResize(int width, int height) {
    if (renderer_) {
        renderer_->resize(width, height);
    }

    if (rootWidget_) {
        rootWidget_->setBounds(Rect(0, 0, static_cast<float>(width), static_cast<float>(height)));
    }

    render();
}

LRESULT Application::handleMessage(UINT msg, WPARAM wParam, LPARAM lParam) {
    if (eventDispatcher_) {
        eventDispatcher_->processEvent(msg, wParam, lParam);
    }

    if (msg == WM_PAINT) {
        PAINTSTRUCT ps;
        BeginPaint(getHandle(), &ps);
        render();
        EndPaint(getHandle(), &ps);
        return 0;
    }

    return Window::handleMessage(msg, wParam, lParam);
}

void Application::render() {
    if (!renderer_) return;

    renderer_->beginDraw();
    renderer_->clear(Color::fromRGB(240, 240, 240));

    if (rootWidget_ && rootWidget_->isVisible()) {
        rootWidget_->draw(renderer_.get());
    }

    renderer_->endDraw();
}

}}
