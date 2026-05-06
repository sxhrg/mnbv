# HaLa GUI Framework

Modern C++ GUI framework for Windows using Direct2D and DirectWrite.

## Features

### Window System
- Window creation and management (Win32 API)
- Event loop and message handling
- Multi-window support
- High DPI awareness
- Window styles (default, borderless, tool window, dialog)

### UI Components
- **Basic Widgets**: Button, Label, TextBox, CheckBox, Slider, Panel
- **Layout Managers**: Vertical, Horizontal, Grid, Absolute layouts
- **Dialogs**: MessageBox, FileDialog, FolderDialog, ColorDialog
- **Menus**: MenuBar, ContextMenu, ToolBar, StatusBar

### Graphics Rendering
- Direct2D integration for hardware-accelerated rendering
- DirectWrite for high-quality text rendering
- Drawing primitives (lines, rectangles, circles, ellipses)
- Rounded rectangles and custom paths
- Gradient brushes and solid brushes
- Image loading and display (PNG, JPEG, BMP, etc.)
- Transformations (translate, rotate, scale)
- Clipping regions

### Event Handling
- Mouse events (move, click, double-click, wheel)
- Keyboard events (key down/up, character input)
- Focus management
- Event bubbling and capturing

### Theme System
- Light and dark mode support
- Customizable color schemes
- System theme detection
- Style sheets (basic CSS-like syntax)

### Clipboard & Drag-Drop
- Text clipboard operations
- Custom format support
- Drag-drop file handling

## Architecture

```
gui/
├── window.hpp/cpp          - Window management
├── renderer.hpp/cpp        - Direct2D rendering
├── widgets.hpp/cpp         - UI components
├── layout.hpp/cpp          - Layout managers
├── event.hpp/cpp           - Event dispatching
├── theme.hpp/cpp           - Theming system
├── application.hpp/cpp     - Application framework
├── dialog.hpp/cpp          - Dialog boxes
├── menu.hpp/cpp            - Menus and toolbars
├── clipboard.hpp/cpp       - Clipboard operations
├── gui.hpp                 - Main header
└── examples/               - Example applications
```

## Building

### Requirements
- Windows 10 or later
- Visual Studio 2019 or later (MSVC)
- CMake 3.15 or later

### Build Instructions

```bash
cd HaLa/csrc/gui
mkdir build
cd build
cmake ..
cmake --build . --config Release
```

### Run Examples

```bash
# Simple application with widgets
./bin/examples/simple_app.exe

# Drawing and graphics demo
./bin/examples/drawing_app.exe

# Menu and dialog demo
./bin/examples/menu_app.exe
```

## Quick Start

```cpp
#include "gui/gui.hpp"

using namespace hala::gui;

class MyApp : public Application {
protected:
    void onCreate() override {
        Application::onCreate();
        
        // Create UI
        auto panel = new Panel();
        panel->setBounds(Rect(0, 0, 800, 600));
        
        auto button = new Button(L"Click Me!");
        button->setBounds(Rect(300, 250, 200, 50));
        button->setOnClick([]() {
            MessageBox::showInfo(L"Hello, World!");
        });
        
        panel->addChild(button);
        setRootWidget(panel);
    }
};

int main() {
    hala::gui::initialize();
    
    MyApp app;
    WindowCreateInfo info;
    info.title = L"My Application";
    info.width = 800;
    info.height = 600;
    
    if (app.initialize(info)) {
        app.center();
        return app.run();
    }
    
    hala::gui::shutdown();
    return 0;
}
```

## API Overview

### Window Creation

```cpp
WindowCreateInfo info;
info.title = L"My Window";
info.width = 800;
info.height = 600;
info.resizable = true;

Window window;
window.create(info);
window.show();
```

### Drawing

```cpp
auto renderer = getRenderer();
renderer->beginDraw();

// Clear background
renderer->clear(Color::fromRGB(255, 255, 255));

// Draw shapes
auto brush = renderer->createSolidBrush(Color::fromRGB(70, 130, 180));
renderer->fillRectangle(Rect(50, 50, 200, 100), brush.get());

// Draw text
auto font = renderer->createFont(L"Arial", 16);
renderer->drawText(L"Hello!", Rect(50, 200, 200, 50), font.get(), brush.get());

renderer->endDraw();
```

### Widgets

```cpp
// Button
auto button = new Button(L"Click Me");
button->setOnClick([]() { /* handle click */ });

// TextBox
auto textbox = new TextBox();
textbox->setPlaceholder(L"Enter text...");
textbox->setOnTextChanged([](const std::wstring& text) {
    // Handle text change
});

// Slider
auto slider = new Slider(0, 100, 50);
slider->setOnValueChanged([](float value) {
    // Handle value change
});
```

### Layouts

```cpp
auto container = new LayoutContainer();

auto layout = std::make_unique<VerticalLayout>();
LayoutParams params;
params.padding = 10;
params.spacing = 5;
layout->setParams(params);

container->setLayout(std::move(layout));
container->addChild(widget1);
container->addChild(widget2);
container->updateLayout();
```

## Performance

- Hardware-accelerated rendering via Direct2D
- Efficient event dispatching
- Minimal memory footprint
- Optimized for Windows 10/11

## License

Part of the HaLa project.
