#include "../gui.hpp"
#include <memory>

using namespace hala::gui;

class MenuApp : public Application {
public:
    MenuApp() : menuBar_(nullptr), statusBar_(nullptr) {}

protected:
    void onCreate() override {
        Application::onCreate();

        // Create menu bar
        menuBar_ = new MenuBar(this);

        // File menu
        auto fileMenu = menuBar_->addMenu(L"File");
        auto newItem = fileMenu->addItem(L"New");
        newItem->setShortcut(L"Ctrl+N");
        newItem->setOnClick([this]() {
            MessageBox::showInfo(L"New file", L"Menu");
        });

        auto openItem = fileMenu->addItem(L"Open");
        openItem->setShortcut(L"Ctrl+O");
        openItem->setOnClick([this]() {
            FileDialog dlg;
            dlg.setTitle(L"Open File");
            dlg.addFilter(L"Text Files", L"*.txt");
            dlg.addFilter(L"All Files", L"*.*");
            if (dlg.showOpen(this)) {
                MessageBox::showInfo(L"Selected: " + dlg.getSelectedFile(), L"Open");
            }
        });

        auto saveItem = fileMenu->addItem(L"Save");
        saveItem->setShortcut(L"Ctrl+S");
        saveItem->setOnClick([this]() {
            FileDialog dlg;
            dlg.setTitle(L"Save File");
            dlg.addFilter(L"Text Files", L"*.txt");
            if (dlg.showSave(this)) {
                MessageBox::showInfo(L"Saved to: " + dlg.getSelectedFile(), L"Save");
            }
        });

        fileMenu->addSeparator();

        auto exitItem = fileMenu->addItem(L"Exit");
        exitItem->setShortcut(L"Alt+F4");
        exitItem->setOnClick([this]() {
            close(DialogResult::OK);
        });

        // Edit menu
        auto editMenu = menuBar_->addMenu(L"Edit");
        editMenu->addItem(L"Cut")->setShortcut(L"Ctrl+X");
        editMenu->addItem(L"Copy")->setShortcut(L"Ctrl+C");
        editMenu->addItem(L"Paste")->setShortcut(L"Ctrl+V");

        // View menu
        auto viewMenu = menuBar_->addMenu(L"View");
        auto darkModeItem = viewMenu->addCheckbox(L"Dark Mode", false);
        darkModeItem->setOnClick([darkModeItem]() {
            bool checked = !darkModeItem->isChecked();
            darkModeItem->setChecked(checked);
            Theme::getDefault().setMode(checked ? ThemeMode::Dark : ThemeMode::Light);
        });

        // Help menu
        auto helpMenu = menuBar_->addMenu(L"Help");
        auto aboutItem = helpMenu->addItem(L"About");
        aboutItem->setOnClick([this]() {
            MessageBox::showInfo(
                L"HaLa GUI Framework\nVersion 1.0.0\n\nModern C++ GUI for Windows",
                L"About");
        });

        menuBar_->attach();

        // Create status bar
        statusBar_ = new StatusBar(this);
        statusBar_->setText(L"Ready");

        // Create main panel
        auto panel = new Panel();
        panel->setBounds(Rect(0, 0, 800, 600));
        panel->setBackgroundColor(Color::fromRGB(240, 240, 240));

        auto label = new Label(L"Menu Example Application\n\nTry the menu items above!");
        label->setBounds(Rect(50, 50, 700, 100));
        label->setFontSize(16);
        label->setAlignment(DWRITE_TEXT_ALIGNMENT_CENTER, DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
        panel->addChild(label);

        setRootWidget(panel);
    }

private:
    MenuBar* menuBar_;
    StatusBar* statusBar_;
};

int main() {
    hala::gui::initialize();

    MenuApp app;

    WindowCreateInfo info;
    info.title = L"HaLa GUI - Menu Example";
    info.width = 800;
    info.height = 600;

    if (app.initialize(info)) {
        app.center();
        return app.run();
    }

    hala::gui::shutdown();
    return 0;
}
