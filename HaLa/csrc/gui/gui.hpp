#pragma once

// HaLa GUI Framework
// Modern C++ GUI framework for Windows using Direct2D

#include "window.hpp"
#include "renderer.hpp"
#include "widgets.hpp"
#include "layout.hpp"
#include "event.hpp"
#include "theme.hpp"
#include "application.hpp"
#include "dialog.hpp"
#include "menu.hpp"
#include "clipboard.hpp"

namespace hala {
namespace gui {

// Version information
constexpr int VERSION_MAJOR = 1;
constexpr int VERSION_MINOR = 0;
constexpr int VERSION_PATCH = 0;

inline std::string getVersion() {
    return std::to_string(VERSION_MAJOR) + "." +
           std::to_string(VERSION_MINOR) + "." +
           std::to_string(VERSION_PATCH);
}

// Initialization
inline bool initialize() {
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    return true;
}

inline void shutdown() {
    CoUninitialize();
}

}}
