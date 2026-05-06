#include "dialog.hpp"
#include <commdlg.h>
#include <shlobj.h>

#pragma comment(lib, "comdlg32.lib")
#pragma comment(lib, "shell32.lib")

namespace hala {
namespace gui {

// Dialog implementation
Dialog::Dialog()
    : result_(DialogResult::Cancel)
    , modalRunning_(false) {
}

Dialog::~Dialog() {
}

DialogResult Dialog::showModal(Window* parent) {
    WindowCreateInfo info;
    info.style = WindowStyle::Dialog;
    info.parent = parent;

    if (!create(info)) {
        return DialogResult::Cancel;
    }

    center();
    show();

    modalRunning_ = true;
    MSG msg;
    while (modalRunning_ && GetMessageW(&msg, nullptr, 0, 0)) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }

    return result_;
}

void Dialog::close(DialogResult result) {
    result_ = result;
    modalRunning_ = false;
    destroy();
}

void Dialog::onClose() {
    close(DialogResult::Cancel);
}

// MessageBox implementation
DialogResult MessageBox::show(const std::wstring& message, const std::wstring& title,
                              MessageBoxButtons buttons, MessageBoxIcon icon, Window* parent) {
    UINT type = 0;

    switch (buttons) {
    case MessageBoxButtons::OK:
        type |= MB_OK;
        break;
    case MessageBoxButtons::OKCancel:
        type |= MB_OKCANCEL;
        break;
    case MessageBoxButtons::YesNo:
        type |= MB_YESNO;
        break;
    case MessageBoxButtons::YesNoCancel:
        type |= MB_YESNOCANCEL;
        break;
    case MessageBoxButtons::RetryCancel:
        type |= MB_RETRYCANCEL;
        break;
    case MessageBoxButtons::AbortRetryIgnore:
        type |= MB_ABORTRETRYIGNORE;
        break;
    }

    switch (icon) {
    case MessageBoxIcon::Information:
        type |= MB_ICONINFORMATION;
        break;
    case MessageBoxIcon::Warning:
        type |= MB_ICONWARNING;
        break;
    case MessageBoxIcon::Error:
        type |= MB_ICONERROR;
        break;
    case MessageBoxIcon::Question:
        type |= MB_ICONQUESTION;
        break;
    default:
        break;
    }

    HWND hwnd = parent ? parent->getHandle() : nullptr;
    int result = MessageBoxW(hwnd, message.c_str(), title.c_str(), type);

    switch (result) {
    case IDOK:
        return DialogResult::OK;
    case IDCANCEL:
        return DialogResult::Cancel;
    case IDYES:
        return DialogResult::Yes;
    case IDNO:
        return DialogResult::No;
    case IDABORT:
        return DialogResult::Abort;
    case IDRETRY:
        return DialogResult::Retry;
    case IDIGNORE:
        return DialogResult::Ignore;
    default:
        return DialogResult::Cancel;
    }
}

void MessageBox::showInfo(const std::wstring& message, const std::wstring& title) {
    show(message, title, MessageBoxButtons::OK, MessageBoxIcon::Information);
}

void MessageBox::showWarning(const std::wstring& message, const std::wstring& title) {
    show(message, title, MessageBoxButtons::OK, MessageBoxIcon::Warning);
}

void MessageBox::showError(const std::wstring& message, const std::wstring& title) {
    show(message, title, MessageBoxButtons::OK, MessageBoxIcon::Error);
}

bool MessageBox::showQuestion(const std::wstring& message, const std::wstring& title) {
    return show(message, title, MessageBoxButtons::YesNo, MessageBoxIcon::Question) == DialogResult::Yes;
}

// FileDialog implementation
FileDialog::FileDialog() {
}

FileDialog::~FileDialog() {
}

std::wstring FileDialog::buildFilterString() const {
    std::wstring result;
    for (const auto& filter : filters_) {
        result += filter.first + L'\0' + filter.second + L'\0';
    }
    result += L'\0';
    return result;
}

void FileDialog::addFilter(const std::wstring& name, const std::wstring& pattern) {
    filters_.push_back({ name, pattern });
}

bool FileDialog::showOpen(Window* parent) {
    wchar_t filename[MAX_PATH] = {};

    OPENFILENAMEW ofn = {};
    ofn.lStructSize = sizeof(OPENFILENAMEW);
    ofn.hwndOwner = parent ? parent->getHandle() : nullptr;
    ofn.lpstrFile = filename;
    ofn.nMaxFile = MAX_PATH;
    ofn.lpstrTitle = title_.empty() ? nullptr : title_.c_str();
    ofn.lpstrInitialDir = defaultPath_.empty() ? nullptr : defaultPath_.c_str();
    ofn.lpstrDefExt = defaultExt_.empty() ? nullptr : defaultExt_.c_str();
    ofn.Flags = OFN_PATHMUSTEXIST | OFN_FILEMUSTEXIST | OFN_NOCHANGEDIR;

    std::wstring filterStr = buildFilterString();
    if (!filterStr.empty()) {
        ofn.lpstrFilter = filterStr.c_str();
    }

    if (GetOpenFileNameW(&ofn)) {
        selectedFile_ = filename;
        return true;
    }

    return false;
}

bool FileDialog::showSave(Window* parent) {
    wchar_t filename[MAX_PATH] = {};

    OPENFILENAMEW ofn = {};
    ofn.lStructSize = sizeof(OPENFILENAMEW);
    ofn.hwndOwner = parent ? parent->getHandle() : nullptr;
    ofn.lpstrFile = filename;
    ofn.nMaxFile = MAX_PATH;
    ofn.lpstrTitle = title_.empty() ? nullptr : title_.c_str();
    ofn.lpstrInitialDir = defaultPath_.empty() ? nullptr : defaultPath_.c_str();
    ofn.lpstrDefExt = defaultExt_.empty() ? nullptr : defaultExt_.c_str();
    ofn.Flags = OFN_PATHMUSTEXIST | OFN_OVERWRITEPROMPT | OFN_NOCHANGEDIR;

    std::wstring filterStr = buildFilterString();
    if (!filterStr.empty()) {
        ofn.lpstrFilter = filterStr.c_str();
    }

    if (GetSaveFileNameW(&ofn)) {
        selectedFile_ = filename;
        return true;
    }

    return false;
}

bool FileDialog::showOpenMultiple(Window* parent) {
    const int bufferSize = 65536;
    wchar_t* buffer = new wchar_t[bufferSize];
    buffer[0] = 0;

    OPENFILENAMEW ofn = {};
    ofn.lStructSize = sizeof(OPENFILENAMEW);
    ofn.hwndOwner = parent ? parent->getHandle() : nullptr;
    ofn.lpstrFile = buffer;
    ofn.nMaxFile = bufferSize;
    ofn.lpstrTitle = title_.empty() ? nullptr : title_.c_str();
    ofn.lpstrInitialDir = defaultPath_.empty() ? nullptr : defaultPath_.c_str();
    ofn.lpstrDefExt = defaultExt_.empty() ? nullptr : defaultExt_.c_str();
    ofn.Flags = OFN_PATHMUSTEXIST | OFN_FILEMUSTEXIST | OFN_ALLOWMULTISELECT | OFN_EXPLORER | OFN_NOCHANGEDIR;

    std::wstring filterStr = buildFilterString();
    if (!filterStr.empty()) {
        ofn.lpstrFilter = filterStr.c_str();
    }

    bool result = false;
    if (GetOpenFileNameW(&ofn)) {
        selectedFiles_.clear();

        std::wstring directory = buffer;
        wchar_t* ptr = buffer + directory.length() + 1;

        if (*ptr == 0) {
            selectedFiles_.push_back(directory);
        } else {
            while (*ptr) {
                std::wstring filename = ptr;
                selectedFiles_.push_back(directory + L"\\" + filename);
                ptr += filename.length() + 1;
            }
        }

        result = true;
    }

    delete[] buffer;
    return result;
}

// FolderDialog implementation
FolderDialog::FolderDialog() {
}

FolderDialog::~FolderDialog() {
}

bool FolderDialog::show(Window* parent) {
    IFileDialog* pfd = nullptr;
    HRESULT hr = CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER,
                                   IID_PPV_ARGS(&pfd));

    if (FAILED(hr)) return false;

    DWORD options;
    pfd->GetOptions(&options);
    pfd->SetOptions(options | FOS_PICKFOLDERS);

    if (!title_.empty()) {
        pfd->SetTitle(title_.c_str());
    }

    if (!defaultPath_.empty()) {
        IShellItem* psi = nullptr;
        hr = SHCreateItemFromParsingName(defaultPath_.c_str(), nullptr, IID_PPV_ARGS(&psi));
        if (SUCCEEDED(hr)) {
            pfd->SetFolder(psi);
            psi->Release();
        }
    }

    HWND hwnd = parent ? parent->getHandle() : nullptr;
    hr = pfd->Show(hwnd);

    bool result = false;
    if (SUCCEEDED(hr)) {
        IShellItem* psi = nullptr;
        hr = pfd->GetResult(&psi);
        if (SUCCEEDED(hr)) {
            PWSTR path = nullptr;
            hr = psi->GetDisplayName(SIGDN_FILESYSPATH, &path);
            if (SUCCEEDED(hr)) {
                selectedFolder_ = path;
                CoTaskMemFree(path);
                result = true;
            }
            psi->Release();
        }
    }

    pfd->Release();
    return result;
}

// ColorDialog implementation
ColorDialog::ColorDialog()
    : color_(Color::fromRGB(255, 255, 255)) {
}

ColorDialog::~ColorDialog() {
}

bool ColorDialog::show(Window* parent) {
    static COLORREF customColors[16] = {};

    CHOOSECOLORW cc = {};
    cc.lStructSize = sizeof(CHOOSECOLORW);
    cc.hwndOwner = parent ? parent->getHandle() : nullptr;
    cc.rgbResult = RGB(static_cast<int>(color_.r * 255),
                       static_cast<int>(color_.g * 255),
                       static_cast<int>(color_.b * 255));
    cc.lpCustColors = customColors;
    cc.Flags = CC_FULLOPEN | CC_RGBINIT;

    if (ChooseColorW(&cc)) {
        color_ = Color::fromRGB(GetRValue(cc.rgbResult),
                                GetGValue(cc.rgbResult),
                                GetBValue(cc.rgbResult));
        return true;
    }

    return false;
}

}}
