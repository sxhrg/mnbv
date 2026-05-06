#pragma once

#include "window.hpp"
#include <string>
#include <vector>
#include <functional>

namespace hala {
namespace gui {

enum class DialogResult {
    OK,
    Cancel,
    Yes,
    No,
    Abort,
    Retry,
    Ignore
};

enum class MessageBoxIcon {
    None,
    Information,
    Warning,
    Error,
    Question
};

enum class MessageBoxButtons {
    OK,
    OKCancel,
    YesNo,
    YesNoCancel,
    RetryCancel,
    AbortRetryIgnore
};

class Dialog : public Window {
public:
    Dialog();
    virtual ~Dialog();

    DialogResult showModal(Window* parent = nullptr);
    void close(DialogResult result);

    DialogResult getResult() const { return result_; }

protected:
    void onClose() override;

private:
    DialogResult result_;
    bool modalRunning_;
};

class MessageBox {
public:
    static DialogResult show(const std::wstring& message,
                            const std::wstring& title = L"Message",
                            MessageBoxButtons buttons = MessageBoxButtons::OK,
                            MessageBoxIcon icon = MessageBoxIcon::Information,
                            Window* parent = nullptr);

    static void showInfo(const std::wstring& message, const std::wstring& title = L"Information");
    static void showWarning(const std::wstring& message, const std::wstring& title = L"Warning");
    static void showError(const std::wstring& message, const std::wstring& title = L"Error");
    static bool showQuestion(const std::wstring& message, const std::wstring& title = L"Question");
};

class FileDialog {
public:
    FileDialog();
    ~FileDialog();

    void setTitle(const std::wstring& title) { title_ = title; }
    void setDefaultPath(const std::wstring& path) { defaultPath_ = path; }
    void setDefaultExtension(const std::wstring& ext) { defaultExt_ = ext; }
    void addFilter(const std::wstring& name, const std::wstring& pattern);

    bool showOpen(Window* parent = nullptr);
    bool showSave(Window* parent = nullptr);
    bool showOpenMultiple(Window* parent = nullptr);

    std::wstring getSelectedFile() const { return selectedFile_; }
    const std::vector<std::wstring>& getSelectedFiles() const { return selectedFiles_; }

private:
    std::wstring buildFilterString() const;

    std::wstring title_;
    std::wstring defaultPath_;
    std::wstring defaultExt_;
    std::vector<std::pair<std::wstring, std::wstring>> filters_;
    std::wstring selectedFile_;
    std::vector<std::wstring> selectedFiles_;
};

class FolderDialog {
public:
    FolderDialog();
    ~FolderDialog();

    void setTitle(const std::wstring& title) { title_ = title; }
    void setDefaultPath(const std::wstring& path) { defaultPath_ = path; }

    bool show(Window* parent = nullptr);

    std::wstring getSelectedFolder() const { return selectedFolder_; }

private:
    std::wstring title_;
    std::wstring defaultPath_;
    std::wstring selectedFolder_;
};

class ColorDialog {
public:
    ColorDialog();
    ~ColorDialog();

    void setColor(const Color& color) { color_ = color; }
    Color getColor() const { return color_; }

    bool show(Window* parent = nullptr);

private:
    Color color_;
};

}}
