#include "clipboard.hpp"
#include <vector>

namespace hala {
namespace gui {

bool Clipboard::setText(const std::wstring& text) {
    if (!OpenClipboard(nullptr)) {
        return false;
    }

    EmptyClipboard();

    size_t size = (text.length() + 1) * sizeof(wchar_t);
    HGLOBAL hMem = GlobalAlloc(GMEM_MOVEABLE, size);
    if (!hMem) {
        CloseClipboard();
        return false;
    }

    void* pMem = GlobalLock(hMem);
    if (pMem) {
        memcpy(pMem, text.c_str(), size);
        GlobalUnlock(hMem);
    }

    SetClipboardData(CF_UNICODETEXT, hMem);
    CloseClipboard();

    return true;
}

std::wstring Clipboard::getText() {
    if (!OpenClipboard(nullptr)) {
        return L"";
    }

    std::wstring result;
    HANDLE hData = GetClipboardData(CF_UNICODETEXT);
    if (hData) {
        wchar_t* pData = static_cast<wchar_t*>(GlobalLock(hData));
        if (pData) {
            result = pData;
            GlobalUnlock(hData);
        }
    }

    CloseClipboard();
    return result;
}

bool Clipboard::hasText() {
    return IsClipboardFormatAvailable(CF_UNICODETEXT) != 0;
}

bool Clipboard::setData(UINT format, const void* data, size_t size) {
    if (!OpenClipboard(nullptr)) {
        return false;
    }

    EmptyClipboard();

    HGLOBAL hMem = GlobalAlloc(GMEM_MOVEABLE, size);
    if (!hMem) {
        CloseClipboard();
        return false;
    }

    void* pMem = GlobalLock(hMem);
    if (pMem) {
        memcpy(pMem, data, size);
        GlobalUnlock(hMem);
    }

    SetClipboardData(format, hMem);
    CloseClipboard();

    return true;
}

bool Clipboard::getData(UINT format, void* buffer, size_t& size) {
    if (!OpenClipboard(nullptr)) {
        return false;
    }

    bool result = false;
    HANDLE hData = GetClipboardData(format);
    if (hData) {
        size_t dataSize = GlobalSize(hData);
        void* pData = GlobalLock(hData);
        if (pData && dataSize <= size) {
            memcpy(buffer, pData, dataSize);
            size = dataSize;
            result = true;
        }
        GlobalUnlock(hData);
    }

    CloseClipboard();
    return result;
}

bool Clipboard::hasFormat(UINT format) {
    return IsClipboardFormatAvailable(format) != 0;
}

void Clipboard::clear() {
    if (OpenClipboard(nullptr)) {
        EmptyClipboard();
        CloseClipboard();
    }
}

// DragDrop implementation
bool DragDrop::registerDropTarget(HWND hwnd) {
    // This would require implementing IDropTarget interface
    // For now, just enable drag-drop acceptance
    DragAcceptFiles(hwnd, TRUE);
    return true;
}

void DragDrop::unregisterDropTarget(HWND hwnd) {
    DragAcceptFiles(hwnd, FALSE);
}

}}
