// hola/automation/batch_template.h - Batch processing templates
#pragma once

#include "hola/core/types.h"
#include "hola/core/status.h"
#include "hola/core/cancel_token.h"
#include "hola/core/signal.h"
#include <string>
#include <vector>
#include <functional>
#include <unordered_map>

namespace hola::automation {

using namespace hola;

// A variable in a batch template
struct TemplateVar {
    std::string name;
    std::string description;
    std::string default_value;
    enum class Type { String, Int, Float, Bool, FilePath, Choice } type = Type::String;
    std::vector<std::string> choices;   // for Choice type
};

// A step in a batch template
struct TemplateStep {
    std::string action;                 // command name
    std::unordered_map<std::string, std::string> params; // may contain ${var_name} references
    bool continue_on_error = false;
};

// A batch processing template
class BatchTemplate {
public:
    explicit BatchTemplate(std::string name);

    const std::string& name() const { return name_; }
    void set_description(std::string desc) { description_ = std::move(desc); }
    const std::string& description() const { return description_; }

    // Variables
    void add_variable(TemplateVar var);
    const std::vector<TemplateVar>& variables() const { return variables_; }

    // Steps
    void add_step(TemplateStep step);
    const std::vector<TemplateStep>& steps() const { return steps_; }
    i32 step_count() const { return static_cast<i32>(steps_.size()); }

    // Resolve variables in a parameter string
    std::string resolve(std::string_view text, const std::unordered_map<std::string, std::string>& values) const;

    // Save/load
    Result<void> save(std::string_view path) const;
    static Result<BatchTemplate> load(std::string_view path);

    void clear();

private:
    std::string name_;
    std::string description_;
    std::vector<TemplateVar> variables_;
    std::vector<TemplateStep> steps_;
};

// Batch processor: runs a template with given variable values over a list of inputs
struct BatchProgress {
    i32 current_item = 0;
    i32 total_items = 0;
    i32 current_step = 0;
    i32 total_steps = 0;
    f32 percent = 0;
    std::string current_action;
    i32 errors = 0;
};

class BatchProcessor {
public:
    BatchProcessor() = default;

    // Run a template on a list of input files
    Result<void> run(
        const BatchTemplate& tmpl,
        const std::vector<std::string>& input_files,
        const std::unordered_map<std::string, std::string>& variables,
        CancelTokenPtr cancel = nullptr);

    // Progress
    BatchProgress progress() const;

    // Signals
    Signal<BatchProgress> on_progress;
    Signal<std::string> on_error;
    Signal<> on_complete;

private:
    BatchProgress progress_;
};

// Built-in batch templates
namespace batch_templates {
    BatchTemplate transcode_to_proxy();
    BatchTemplate export_stills();
    BatchTemplate apply_lut_batch();
    BatchTemplate rename_sequence();
}

} // namespace hola::automation
