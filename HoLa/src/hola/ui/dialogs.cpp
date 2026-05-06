// hola/ui/dialogs.cpp - Dialog system implementation
#include "hola/ui/dialogs.h"

#include <algorithm>
#include <cstring>
#include <cstdio>

#ifdef _WIN32
#  ifndef WIN32_LEAN_AND_MEAN
#    define WIN32_LEAN_AND_MEAN
#  endif
#  include <windows.h>
#else
#  include <dirent.h>
#  include <sys/stat.h>
#endif

namespace hola {

// ---- Dialog base ----

void Dialog::close(DialogResult result) {
    open_ = false;
    result_ = result;
    on_closed.emit(result);
}

// ---- MessageDialog ----

MessageDialog::MessageDialog(std::string title, std::string message, Type type)
    : title_(std::move(title)), message_(std::move(message)), type_(type) {}

void MessageDialog::draw() {
    if (!open_) return;

    // In a real ImGui context:
    // ImGui::OpenPopup(title_.c_str());
    // if (ImGui::BeginPopupModal(title_.c_str(), nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
    //     const char* icon = "";
    //     switch (type_) {
    //         case Type::Info:     icon = "[i]"; break;
    //         case Type::Warning:  icon = "[!]"; break;
    //         case Type::Error:    icon = "[X]"; break;
    //         case Type::Question: icon = "[?]"; break;
    //     }
    //     ImGui::Text("%s %s", icon, message_.c_str());
    //     ImGui::Separator();
    //     if (ImGui::Button("OK", ImVec2(120, 0))) {
    //         close(DialogResult::Ok);
    //         ImGui::CloseCurrentPopup();
    //     }
    //     ImGui::EndPopup();
    // }
}

// ---- ConfirmDialog ----

ConfirmDialog::ConfirmDialog(std::string title, std::string message)
    : title_(std::move(title)), message_(std::move(message)) {}

void ConfirmDialog::draw() {
    if (!open_) return;

    // In a real ImGui context:
    // ImGui::OpenPopup(title_.c_str());
    // if (ImGui::BeginPopupModal(title_.c_str(), nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
    //     ImGui::Text("%s", message_.c_str());
    //     ImGui::Separator();
    //     if (ImGui::Button("Yes", ImVec2(120, 0))) {
    //         close(DialogResult::Yes);
    //         ImGui::CloseCurrentPopup();
    //     }
    //     ImGui::SameLine();
    //     if (ImGui::Button("No", ImVec2(120, 0))) {
    //         close(DialogResult::No);
    //         ImGui::CloseCurrentPopup();
    //     }
    //     ImGui::EndPopup();
    // }
}

// ---- InputDialog ----

InputDialog::InputDialog(std::string title, std::string prompt, std::string default_value)
    : title_(std::move(title)), prompt_(std::move(prompt)), value_(std::move(default_value)) {
    // Copy default value into edit buffer
    std::strncpy(buffer_, value_.c_str(), sizeof(buffer_) - 1);
    buffer_[sizeof(buffer_) - 1] = '\0';
}

void InputDialog::draw() {
    if (!open_) return;

    // In a real ImGui context:
    // ImGui::OpenPopup(title_.c_str());
    // if (ImGui::BeginPopupModal(title_.c_str(), nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
    //     ImGui::Text("%s", prompt_.c_str());
    //     ImGui::InputText("##input", buffer_, sizeof(buffer_));
    //     ImGui::Separator();
    //     if (ImGui::Button("OK", ImVec2(120, 0))) {
    //         value_ = buffer_;
    //         close(DialogResult::Ok);
    //         ImGui::CloseCurrentPopup();
    //     }
    //     ImGui::SameLine();
    //     if (ImGui::Button("Cancel", ImVec2(120, 0))) {
    //         close(DialogResult::Cancel);
    //         ImGui::CloseCurrentPopup();
    //     }
    //     ImGui::EndPopup();
    // }
}

// ---- FilePickerDialog ----

FilePickerDialog::FilePickerDialog(std::string title, Mode mode,
                                   std::vector<std::string> filters)
    : title_(std::move(title)), mode_(mode), filters_(std::move(filters)) {
    // Start in current working directory
#ifdef _WIN32
    char buf[MAX_PATH];
    if (GetCurrentDirectoryA(MAX_PATH, buf)) {
        current_dir_ = buf;
    }
#else
    char buf[4096];
    if (getcwd(buf, sizeof(buf))) {
        current_dir_ = buf;
    }
#endif
    refresh_entries();
}

void FilePickerDialog::draw() {
    if (!open_) return;

    // In a real ImGui context:
    // ImGui::OpenPopup(title_.c_str());
    // if (ImGui::BeginPopupModal(title_.c_str(), nullptr, ImVec2(600, 400))) {
    //     ImGui::Text("Directory: %s", current_dir_.c_str());
    //     ImGui::Separator();
    //
    //     // Directory listing
    //     ImGui::BeginChild("files", ImVec2(0, -60), true);
    //     for (i32 i = 0; i < static_cast<i32>(entries_.size()); ++i) {
    //         bool selected = (i == selected_index_);
    //         if (ImGui::Selectable(entries_[i].c_str(), selected)) {
    //             selected_index_ = i;
    //         }
    //         if (ImGui::IsItemHovered() && ImGui::IsMouseDoubleClicked(0)) {
    //             // Navigate into directory or select file
    //         }
    //     }
    //     ImGui::EndChild();
    //
    //     // Filename input (for Save mode)
    //     if (mode_ == Mode::Save) {
    //         ImGui::InputText("Filename", filename_buf_, sizeof(filename_buf_));
    //     }
    //
    //     // Buttons
    //     const char* ok_label = (mode_ == Mode::Save) ? "Save" : "Open";
    //     if (ImGui::Button(ok_label, ImVec2(120, 0))) {
    //         if (mode_ == Mode::Save) {
    //             selected_path_ = current_dir_ + "/" + filename_buf_;
    //         } else if (selected_index_ >= 0) {
    //             selected_path_ = current_dir_ + "/" + entries_[selected_index_];
    //         }
    //         close(DialogResult::Ok);
    //         ImGui::CloseCurrentPopup();
    //     }
    //     ImGui::SameLine();
    //     if (ImGui::Button("Cancel", ImVec2(120, 0))) {
    //         close(DialogResult::Cancel);
    //         ImGui::CloseCurrentPopup();
    //     }
    //     ImGui::EndPopup();
    // }
}

void FilePickerDialog::refresh_entries() {
    entries_.clear();
    entries_.push_back("..");  // parent directory

#ifdef _WIN32
    WIN32_FIND_DATAA fd;
    std::string search_path = current_dir_ + "\\*";
    HANDLE hFind = FindFirstFileA(search_path.c_str(), &fd);
    if (hFind != INVALID_HANDLE_VALUE) {
        do {
            std::string name = fd.cFileName;
            if (name == "." || name == "..") continue;

            bool is_dir = (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
            if (mode_ == Mode::SelectFolder && !is_dir) continue;

            if (!is_dir && !filters_.empty()) {
                // Check extension filter
                auto dot = name.rfind('.');
                if (dot != std::string::npos) {
                    std::string ext = name.substr(dot);
                    bool match = false;
                    for (const auto& f : filters_) {
                        if (f == ext || f == "*") { match = true; break; }
                    }
                    if (!match) continue;
                }
            }

            if (is_dir) {
                entries_.push_back("[DIR] " + name);
            } else {
                entries_.push_back(name);
            }
        } while (FindNextFileA(hFind, &fd));
        FindClose(hFind);
    }
#else
    DIR* dir = opendir(current_dir_.c_str());
    if (dir) {
        struct dirent* ent;
        while ((ent = readdir(dir)) != nullptr) {
            std::string name = ent->d_name;
            if (name == "." || name == "..") continue;

            std::string full = current_dir_ + "/" + name;
            struct stat st;
            bool is_dir = false;
            if (stat(full.c_str(), &st) == 0) {
                is_dir = S_ISDIR(st.st_mode);
            }

            if (mode_ == Mode::SelectFolder && !is_dir) continue;

            if (!is_dir && !filters_.empty()) {
                auto dot = name.rfind('.');
                if (dot != std::string::npos) {
                    std::string ext = name.substr(dot);
                    bool match = false;
                    for (const auto& f : filters_) {
                        if (f == ext || f == "*") { match = true; break; }
                    }
                    if (!match) continue;
                }
            }

            if (is_dir) {
                entries_.push_back("[DIR] " + name);
            } else {
                entries_.push_back(name);
            }
        }
        closedir(dir);
    }
#endif

    std::sort(entries_.begin() + 1, entries_.end()); // keep ".." first
    selected_index_ = -1;
}

// ---- ProgressDialog ----

ProgressDialog::ProgressDialog(std::string title, std::string message)
    : title_(std::move(title)), message_(std::move(message)) {}

void ProgressDialog::draw() {
    if (!open_) return;

    // In a real ImGui context:
    // ImGui::OpenPopup(title_.c_str());
    // if (ImGui::BeginPopupModal(title_.c_str(), nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
    //     ImGui::Text("%s", message_.c_str());
    //     ImGui::ProgressBar(progress_ / 100.0f, ImVec2(300, 0));
    //     char pct[32];
    //     std::snprintf(pct, sizeof(pct), "%.0f%%", static_cast<double>(progress_));
    //     ImGui::SameLine();
    //     ImGui::Text("%s", pct);
    //     if (show_cancel_) {
    //         ImGui::Separator();
    //         if (ImGui::Button("Cancel", ImVec2(120, 0))) {
    //             cancelled_ = true;
    //             close(DialogResult::Cancel);
    //             ImGui::CloseCurrentPopup();
    //         }
    //     }
    //     ImGui::EndPopup();
    // }
}

void ProgressDialog::set_progress(f32 percent) {
    if (percent < 0.0f) percent = 0.0f;
    if (percent > 100.0f) percent = 100.0f;
    progress_ = percent;
}

void ProgressDialog::set_message(std::string msg) {
    message_ = std::move(msg);
}

// ---- DialogManager ----

DialogManager& DialogManager::instance() {
    static DialogManager mgr;
    return mgr;
}

void DialogManager::show(std::shared_ptr<Dialog> dialog) {
    if (dialog) {
        dialogs_.push_back(std::move(dialog));
    }
}

void DialogManager::draw_all() {
    // Draw all active dialogs
    for (auto& dlg : dialogs_) {
        if (dlg && dlg->is_open()) {
            dlg->draw();
        }
    }

    // Remove closed dialogs
    dialogs_.erase(
        std::remove_if(dialogs_.begin(), dialogs_.end(),
            [](const std::shared_ptr<Dialog>& d) {
                return !d || !d->is_open();
            }),
        dialogs_.end());
}

void DialogManager::show_message(std::string title, std::string message,
                                 MessageDialog::Type type) {
    show(std::make_shared<MessageDialog>(std::move(title), std::move(message), type));
}

void DialogManager::show_confirm(std::string title, std::string message,
                                 std::function<void(bool)> callback) {
    auto dlg = std::make_shared<ConfirmDialog>(std::move(title), std::move(message));
    if (callback) {
        dlg->on_closed.connect([cb = std::move(callback)](DialogResult r) {
            cb(r == DialogResult::Yes);
        });
    }
    show(dlg);
}

void DialogManager::show_input(std::string title, std::string prompt,
                               std::function<void(std::string)> callback,
                               std::string default_val) {
    auto dlg = std::make_shared<InputDialog>(std::move(title), std::move(prompt),
                                             std::move(default_val));
    if (callback) {
        auto weak = std::weak_ptr<InputDialog>(dlg);
        dlg->on_closed.connect([cb = std::move(callback), weak](DialogResult r) {
            if (r == DialogResult::Ok) {
                if (auto d = weak.lock()) {
                    cb(d->input_value());
                }
            }
        });
    }
    show(dlg);
}

bool DialogManager::has_active_dialog() const {
    for (const auto& d : dialogs_) {
        if (d && d->is_open()) return true;
    }
    return false;
}

void DialogManager::clear() {
    dialogs_.clear();
}

} // namespace hola
