#pragma once

#include <windows.h>
#include <string>

namespace hala {
namespace gui {

class Clipboard {
public:
    static bool setText(const std::wstring& text);
    static std::wstring getText();
    static bool hasText();

    static bool setData(UINT format, const void* data, size_t size);
    static bool getData(UINT format, void* buffer, size_t& size);
    static bool hasFormat(UINT format);

    static void clear();
};

class DragDrop {
public:
    enum class Effect {
        None = 0,
        Copy = 1,
        Move = 2,
        Link = 4
    };

    struct Data {
        std::wstring text;
        std::vector<std::wstring> files;
    };

    static bool registerDropTarget(HWND hwnd);
    static void unregisterDropTarget(HWND hwnd);
};

}}
