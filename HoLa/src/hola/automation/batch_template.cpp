// hola/automation/batch_template.cpp - Batch processing templates implementation
#include "hola/automation/batch_template.h"
#include "hola/core/json_writer.h"
#include "hola/core/json_reader.h"
#include "hola/core/logger.h"
#include <fstream>
#include <sstream>

namespace hola::automation {

// ============================================================================
// BatchTemplate
// ============================================================================

BatchTemplate::BatchTemplate(std::string name)
    : name_(std::move(name)) {}

void BatchTemplate::add_variable(TemplateVar var) {
    variables_.push_back(std::move(var));
}

void BatchTemplate::add_step(TemplateStep step) {
    steps_.push_back(std::move(step));
}

std::string BatchTemplate::resolve(std::string_view text,
                                   const std::unordered_map<std::string, std::string>& values) const {
    std::string result(text);
    // Replace all ${var_name} occurrences
    size_t pos = 0;
    while ((pos = result.find("${", pos)) != std::string::npos) {
        auto end = result.find('}', pos + 2);
        if (end == std::string::npos) break;

        std::string var_name = result.substr(pos + 2, end - pos - 2);
        std::string replacement;

        auto it = values.find(var_name);
        if (it != values.end()) {
            replacement = it->second;
        } else {
            // Try default value from variables
            for (auto& v : variables_) {
                if (v.name == var_name) {
                    replacement = v.default_value;
                    break;
                }
            }
        }

        result.replace(pos, end - pos + 1, replacement);
        pos += replacement.size();
    }
    return result;
}

static const char* var_type_to_string(TemplateVar::Type t) {
    switch (t) {
        case TemplateVar::Type::String:   return "string";
        case TemplateVar::Type::Int:      return "int";
        case TemplateVar::Type::Float:    return "float";
        case TemplateVar::Type::Bool:     return "bool";
        case TemplateVar::Type::FilePath: return "filepath";
        case TemplateVar::Type::Choice:   return "choice";
    }
    return "string";
}

static TemplateVar::Type var_type_from_string(std::string_view s) {
    if (s == "int")      return TemplateVar::Type::Int;
    if (s == "float")    return TemplateVar::Type::Float;
    if (s == "bool")     return TemplateVar::Type::Bool;
    if (s == "filepath") return TemplateVar::Type::FilePath;
    if (s == "choice")   return TemplateVar::Type::Choice;
    return TemplateVar::Type::String;
}

Result<void> BatchTemplate::save(std::string_view path) const {
    JsonWriter w;
    w.begin_object();
    w.write("name", name_);
    w.write("description", description_);

    // Variables
    w.key("variables");
    w.begin_array();
    for (auto& v : variables_) {
        w.begin_object();
        w.write("name", v.name);
        w.write("description", v.description);
        w.write("default_value", v.default_value);
        w.write("type", std::string_view(var_type_to_string(v.type)));
        if (!v.choices.empty()) {
            w.key("choices");
            w.begin_array();
            for (auto& c : v.choices) {
                w.value_string(c);
            }
            w.end_array();
        }
        w.end_object();
    }
    w.end_array();

    // Steps
    w.key("steps");
    w.begin_array();
    for (auto& s : steps_) {
        w.begin_object();
        w.write("action", s.action);
        w.write("continue_on_error", s.continue_on_error);
        w.key("params");
        w.begin_object();
        for (auto& [k, v] : s.params) {
            w.write(k, v);
        }
        w.end_object();
        w.end_object();
    }
    w.end_array();

    w.end_object();

    std::ofstream f(std::string(path), std::ios::out | std::ios::trunc);
    if (!f.is_open()) {
        return Status::io_error("Failed to open file for writing: " + std::string(path), "batch_template");
    }
    f << w.to_string();
    if (f.fail()) {
        return Status::io_error("Failed to write batch template file: " + std::string(path), "batch_template");
    }
    return {};
}

Result<BatchTemplate> BatchTemplate::load(std::string_view path) {
    std::ifstream f(std::string(path), std::ios::in);
    if (!f.is_open()) {
        return Status::io_error("Failed to open file for reading: " + std::string(path), "batch_template");
    }
    std::ostringstream ss;
    ss << f.rdbuf();
    if (f.fail() && !f.eof()) {
        return Status::io_error("Failed to read batch template file: " + std::string(path), "batch_template");
    }

    std::string json = ss.str();
    JsonReader r(json);

    auto tok = r.next();
    if (tok != JsonReader::Token::ObjectBegin) {
        return Status::parse_error("Expected object at root", "batch_template");
    }

    std::string name, description;
    std::vector<TemplateVar> variables;
    std::vector<TemplateStep> steps;

    while (true) {
        tok = r.next();
        if (tok == JsonReader::Token::ObjectEnd) break;
        if (tok != JsonReader::Token::Key) {
            return Status::parse_error("Expected key in root object", "batch_template");
        }
        auto key = std::string(r.string_value());

        if (key == "name") {
            r.next(); name = std::string(r.string_value());
        } else if (key == "description") {
            r.next(); description = std::string(r.string_value());
        } else if (key == "variables") {
            r.next(); // ArrayBegin
            while (true) {
                auto vt = r.next();
                if (vt == JsonReader::Token::ArrayEnd) break;
                // ObjectBegin for each variable
                TemplateVar var;
                while (true) {
                    auto kt = r.next();
                    if (kt == JsonReader::Token::ObjectEnd) break;
                    auto vk = std::string(r.string_value());
                    if (vk == "name") { r.next(); var.name = std::string(r.string_value()); }
                    else if (vk == "description") { r.next(); var.description = std::string(r.string_value()); }
                    else if (vk == "default_value") { r.next(); var.default_value = std::string(r.string_value()); }
                    else if (vk == "type") { r.next(); var.type = var_type_from_string(r.string_value()); }
                    else if (vk == "choices") {
                        r.next(); // ArrayBegin
                        while (true) {
                            auto ct = r.next();
                            if (ct == JsonReader::Token::ArrayEnd) break;
                            var.choices.push_back(std::string(r.string_value()));
                        }
                    } else {
                        r.skip_value();
                    }
                }
                variables.push_back(std::move(var));
            }
        } else if (key == "steps") {
            r.next(); // ArrayBegin
            while (true) {
                auto st = r.next();
                if (st == JsonReader::Token::ArrayEnd) break;
                // ObjectBegin for each step
                TemplateStep step;
                while (true) {
                    auto kt = r.next();
                    if (kt == JsonReader::Token::ObjectEnd) break;
                    auto sk = std::string(r.string_value());
                    if (sk == "action") { r.next(); step.action = std::string(r.string_value()); }
                    else if (sk == "continue_on_error") { r.next(); step.continue_on_error = r.bool_value(); }
                    else if (sk == "params") {
                        r.next(); // ObjectBegin
                        while (true) {
                            auto pt = r.next();
                            if (pt == JsonReader::Token::ObjectEnd) break;
                            auto pk = std::string(r.string_value());
                            r.next();
                            step.params[pk] = std::string(r.string_value());
                        }
                    } else {
                        r.skip_value();
                    }
                }
                steps.push_back(std::move(step));
            }
        } else {
            r.skip_value();
        }
    }

    if (r.has_error()) {
        return Status::parse_error(r.error_message(), "batch_template");
    }

    BatchTemplate tmpl(std::move(name));
    tmpl.set_description(std::move(description));
    for (auto& v : variables) tmpl.add_variable(std::move(v));
    for (auto& s : steps) tmpl.add_step(std::move(s));
    return tmpl;
}

void BatchTemplate::clear() {
    variables_.clear();
    steps_.clear();
}

// ============================================================================
// BatchProcessor
// ============================================================================

Result<void> BatchProcessor::run(
    const BatchTemplate& tmpl,
    const std::vector<std::string>& input_files,
    const std::unordered_map<std::string, std::string>& variables,
    CancelTokenPtr cancel)
{
    progress_ = {};
    progress_.total_items = static_cast<i32>(input_files.size());
    progress_.total_steps = tmpl.step_count();

    for (i32 item_idx = 0; item_idx < progress_.total_items; ++item_idx) {
        if (cancel && cancel->is_cancelled()) {
            return Status::cancelled("Batch processing cancelled", "batch_processor");
        }

        progress_.current_item = item_idx;

        // Build per-item variable map with ${input_file} injected
        auto item_vars = variables;
        item_vars["input_file"] = input_files[static_cast<size_t>(item_idx)];

        for (i32 step_idx = 0; step_idx < progress_.total_steps; ++step_idx) {
            if (cancel && cancel->is_cancelled()) {
                return Status::cancelled("Batch processing cancelled", "batch_processor");
            }

            auto& step = tmpl.steps()[static_cast<size_t>(step_idx)];
            progress_.current_step = step_idx;
            progress_.current_action = step.action;

            // Calculate overall percent
            f32 item_frac = static_cast<f32>(item_idx) / static_cast<f32>(progress_.total_items);
            f32 step_frac = static_cast<f32>(step_idx) / static_cast<f32>(progress_.total_steps);
            progress_.percent = (item_frac + step_frac / static_cast<f32>(progress_.total_items)) * 100.0f;

            on_progress.emit(progress_);

            // Resolve parameters
            std::unordered_map<std::string, std::string> resolved_params;
            for (auto& [k, v] : step.params) {
                resolved_params[k] = tmpl.resolve(v, item_vars);
            }

            // Log the action (simulated execution)
            HOLA_INFO("batch: item %d/%d step %d/%d action='%s' file='%s'",
                      item_idx + 1, progress_.total_items,
                      step_idx + 1, progress_.total_steps,
                      step.action.c_str(),
                      input_files[static_cast<size_t>(item_idx)].c_str());

            // In a real implementation, we'd dispatch to a command executor here.
            // For now, we simulate success unless the action is "fail_action".
            if (step.action == "fail_action") {
                progress_.errors++;
                std::string msg = "Step '" + step.action + "' failed for file: " +
                                  input_files[static_cast<size_t>(item_idx)];
                on_error.emit(msg);
                if (!step.continue_on_error) {
                    return Status::internal(msg, "batch_processor");
                }
            }
        }
    }

    progress_.percent = 100.0f;
    on_progress.emit(progress_);
    on_complete.emit();

    return {};
}

BatchProgress BatchProcessor::progress() const {
    return progress_;
}

// ============================================================================
// Built-in batch templates
// ============================================================================

namespace batch_templates {

BatchTemplate transcode_to_proxy() {
    BatchTemplate t("transcode_to_proxy");
    t.set_description("Transcode media files to lightweight proxy format");

    TemplateVar codec;
    codec.name = "codec";
    codec.description = "Output codec";
    codec.default_value = "prores_proxy";
    codec.type = TemplateVar::Type::Choice;
    codec.choices = {"prores_proxy", "dnxhr_lb", "h264_low"};
    t.add_variable(codec);

    TemplateVar width;
    width.name = "width";
    width.description = "Output width";
    width.default_value = "1280";
    width.type = TemplateVar::Type::Int;
    t.add_variable(width);

    TemplateStep step;
    step.action = "transcode";
    step.params["input"] = "${input_file}";
    step.params["codec"] = "${codec}";
    step.params["width"] = "${width}";
    t.add_step(step);

    return t;
}

BatchTemplate export_stills() {
    BatchTemplate t("export_stills");
    t.set_description("Export still frames from video files");

    TemplateVar format;
    format.name = "format";
    format.description = "Image format";
    format.default_value = "png";
    format.type = TemplateVar::Type::Choice;
    format.choices = {"png", "jpg", "tiff", "exr"};
    t.add_variable(format);

    TemplateVar frame;
    frame.name = "frame";
    frame.description = "Frame number to export";
    frame.default_value = "0";
    frame.type = TemplateVar::Type::Int;
    t.add_variable(frame);

    TemplateStep step;
    step.action = "export_still";
    step.params["input"] = "${input_file}";
    step.params["format"] = "${format}";
    step.params["frame"] = "${frame}";
    t.add_step(step);

    return t;
}

BatchTemplate apply_lut_batch() {
    BatchTemplate t("apply_lut_batch");
    t.set_description("Apply a LUT to a batch of media files");

    TemplateVar lut_path;
    lut_path.name = "lut_path";
    lut_path.description = "Path to LUT file";
    lut_path.default_value = "";
    lut_path.type = TemplateVar::Type::FilePath;
    t.add_variable(lut_path);

    TemplateVar intensity;
    intensity.name = "intensity";
    intensity.description = "LUT intensity (0.0 - 1.0)";
    intensity.default_value = "1.0";
    intensity.type = TemplateVar::Type::Float;
    t.add_variable(intensity);

    TemplateStep step;
    step.action = "apply_lut";
    step.params["input"] = "${input_file}";
    step.params["lut"] = "${lut_path}";
    step.params["intensity"] = "${intensity}";
    t.add_step(step);

    return t;
}

BatchTemplate rename_sequence() {
    BatchTemplate t("rename_sequence");
    t.set_description("Rename files in a sequence with a new pattern");

    TemplateVar prefix;
    prefix.name = "prefix";
    prefix.description = "New filename prefix";
    prefix.default_value = "shot_";
    prefix.type = TemplateVar::Type::String;
    t.add_variable(prefix);

    TemplateVar start_num;
    start_num.name = "start_number";
    start_num.description = "Starting sequence number";
    start_num.default_value = "1001";
    start_num.type = TemplateVar::Type::Int;
    t.add_variable(start_num);

    TemplateStep step;
    step.action = "rename_file";
    step.params["input"] = "${input_file}";
    step.params["prefix"] = "${prefix}";
    step.params["start_number"] = "${start_number}";
    t.add_step(step);

    return t;
}

} // namespace batch_templates

} // namespace hola::automation
