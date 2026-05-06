// hola/ui/dialogs.h - Dialog system
// Modal dialog infrastructure: message boxes, confirmations, input, file picker, progress
#pragma once

#include "hola/core/types.h"
#include "hola/core/status.h"
#include "hola/core/signal.h"
#include <string>
#include <vector>
#include <functional>
#include <memory>

namespace hola {

// Dialog result
enum class DialogResult { Ok, Cancel, Yes, No };

// Modal dialog base
class Dialog {
public:
    virtual ~Dialog() = default;

    virtual std::string title() const = 0;
    virtual void draw() = 0;
    virtual bool is_open() const { return open_; }
    virtual void close(DialogResult result = DialogResult::Cancel);

    DialogResult result() const { return result_; }
    Signal<DialogResult> on_closed;

protected:
    bool open_ = true;
    DialogResult result_ = DialogResult::Cancel;
};

// Message box dialog
class MessageDialog : public Dialog {
public:
    enum class Type { Info, Warning, Error, Question };

    MessageDialog(std::string title, std::string message, Type type = Type::Info);
    std::string title() const override { return title_; }
    void draw() override;

    const std::string& message() const { return message_; }
    Type type() const { return type_; }

private:
    std::string title_;
    std::string message_;
    Type type_;
};

// Confirmation dialog (Yes/No)
class ConfirmDialog : public Dialog {
public:
    ConfirmDialog(std::string title, std::string message);
    std::string title() const override { return title_; }
    void draw() override;

    const std::string& message() const { return message_; }

private:
    std::string title_;
    std::string message_;
};

// Text input dialog
class InputDialog : public Dialog {
public:
    InputDialog(std::string title, std::string prompt, std::string default_value = "");
    std::string title() const override { return title_; }
    void draw() override;

    const std::string& input_value() const { return value_; }
    const std::string& prompt() const { return prompt_; }

private:
    std::string title_;
    std::string prompt_;
    std::string value_;
    char buffer_[256] = {};
};

// File picker dialog (simplified - uses ImGui)
class FilePickerDialog : public Dialog {
public:
    enum class Mode { Open, Save, SelectFolder };

    FilePickerDialog(std::string title, Mode mode,
                     std::vector<std::string> filters = {});
    std::string title() const override { return title_; }
    void draw() override;

    const std::string& selected_path() const { return selected_path_; }
    Mode mode() const { return mode_; }
    const std::vector<std::string>& filters() const { return filters_; }
    const std::string& current_dir() const { return current_dir_; }

    void set_current_dir(const std::string& dir) { current_dir_ = dir; }

private:
    std::string title_;
    Mode mode_;
    std::vector<std::string> filters_;
    std::string selected_path_;
    std::string current_dir_;
    std::vector<std::string> entries_;
    i32 selected_index_ = -1;
    char filename_buf_[256] = {};

    void refresh_entries();
};

// Progress dialog
class ProgressDialog : public Dialog {
public:
    ProgressDialog(std::string title, std::string message);
    std::string title() const override { return title_; }
    void draw() override;

    void set_progress(f32 percent);
    void set_message(std::string msg);
    f32 progress() const { return progress_; }
    const std::string& message() const { return message_; }
    bool is_cancelled() const { return cancelled_; }
    void set_show_cancel(bool v) { show_cancel_ = v; }
    bool show_cancel() const { return show_cancel_; }

private:
    std::string title_;
    std::string message_;
    f32 progress_ = 0;
    bool cancelled_ = false;
    bool show_cancel_ = true;
};

// Dialog manager (handles modal dialog stack)
class DialogManager {
public:
    static DialogManager& instance();

    // Show a dialog (takes ownership)
    void show(std::shared_ptr<Dialog> dialog);

    // Draw all active dialogs
    void draw_all();

    // Quick helpers
    void show_message(std::string title, std::string message,
                      MessageDialog::Type type = MessageDialog::Type::Info);
    void show_confirm(std::string title, std::string message,
                      std::function<void(bool)> callback);
    void show_input(std::string title, std::string prompt,
                    std::function<void(std::string)> callback,
                    std::string default_val = "");

    bool has_active_dialog() const;
    i32 dialog_count() const { return static_cast<i32>(dialogs_.size()); }

    // For testing: clear all dialogs
    void clear();

private:
    DialogManager() = default;
    std::vector<std::shared_ptr<Dialog>> dialogs_;
};

} // namespace hola
