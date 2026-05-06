#include "../gui.hpp"
#include <memory>

using namespace hala::gui;

class SimpleApp : public Application {
public:
    SimpleApp() : button_(nullptr), label_(nullptr), textbox_(nullptr) {}

protected:
    void onCreate() override {
        Application::onCreate();

        // Create root panel
        auto panel = new LayoutContainer();
        panel->setBounds(Rect(0, 0, 800, 600));
        panel->setBackgroundColor(Color::fromRGB(240, 240, 240));

        // Set vertical layout
        auto layout = std::make_unique<VerticalLayout>();
        LayoutParams params;
        params.padding = 20;
        params.spacing = 10;
        layout->setParams(params);
        panel->setLayout(std::move(layout));

        // Create label
        label_ = new Label(L"Hello, HaLa GUI Framework!");
        label_->setTextColor(Color::fromRGB(0, 0, 0));
        label_->setFontSize(18);
        label_->setSize(760, 40);
        panel->addChild(label_);

        // Create text box
        textbox_ = new TextBox();
        textbox_->setPlaceholder(L"Enter your name...");
        textbox_->setSize(760, 40);
        textbox_->setOnTextChanged([this](const std::wstring& text) {
            label_->setText(L"Hello, " + text + L"!");
        });
        panel->addChild(textbox_);

        // Create button
        button_ = new Button(L"Click Me!");
        button_->setSize(760, 40);
        button_->setOnClick([this]() {
            MessageBox::showInfo(L"Button clicked!\nText: " + textbox_->getText(),
                                L"Button Event");
        });
        panel->addChild(button_);

        // Create checkbox
        auto checkbox = new CheckBox(L"Enable dark mode");
        checkbox->setSize(760, 30);
        checkbox->setOnChanged([this](bool checked) {
            if (checked) {
                Theme::getDefault().setMode(ThemeMode::Dark);
            } else {
                Theme::getDefault().setMode(ThemeMode::Light);
            }
        });
        panel->addChild(checkbox);

        // Create slider
        auto slider = new Slider(0, 100, 50);
        slider->setSize(760, 30);
        slider->setOnValueChanged([this](float value) {
            label_->setText(L"Slider value: " + std::to_wstring(static_cast<int>(value)));
        });
        panel->addChild(slider);

        panel->updateLayout();
        setRootWidget(panel);
    }

private:
    Button* button_;
    Label* label_;
    TextBox* textbox_;
};

int main() {
    hala::gui::initialize();

    SimpleApp app;

    WindowCreateInfo info;
    info.title = L"HaLa GUI Example";
    info.width = 800;
    info.height = 600;

    if (app.initialize(info)) {
        app.center();
        return app.run();
    }

    hala::gui::shutdown();
    return 0;
}
