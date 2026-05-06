// hola/automation/macro.cpp - Macro recording and playback implementation
#include "hola/automation/macro.h"
#include <fstream>
#include <sstream>

namespace hola::automation {

// --- Macro ---

Macro::Macro(std::string name)
    : name_(std::move(name)) {}

void Macro::add_action(MacroAction action) {
    actions_.push_back(std::move(action));
}

void Macro::clear() {
    actions_.clear();
}

std::string Macro::to_json() const {
    JsonWriter w;
    w.begin_object();
    w.write("name", name_);
    w.key("actions");
    w.begin_array();
    for (auto& a : actions_) {
        w.begin_object();
        w.write("command", a.command_name);
        w.write("timestamp", a.timestamp);
        w.key("parameters");
        w.begin_object();
        for (auto& [k, v] : a.parameters) {
            w.write(k, v);
        }
        w.end_object();
        w.end_object();
    }
    w.end_array();
    w.end_object();
    return w.to_string();
}

static Result<MacroAction> parse_action(JsonReader& r) {
    MacroAction action;
    // We are right after ObjectBegin for this action
    while (true) {
        auto tok = r.next();
        if (tok == JsonReader::Token::ObjectEnd) break;
        if (tok != JsonReader::Token::Key) {
            return Status::parse_error("Expected key in action object", "macro");
        }
        auto key = std::string(r.string_value());
        if (key == "command") {
            auto t = r.next();
            if (t != JsonReader::Token::String)
                return Status::parse_error("Expected string for command", "macro");
            action.command_name = std::string(r.string_value());
        } else if (key == "timestamp") {
            auto t = r.next();
            if (t != JsonReader::Token::Number)
                return Status::parse_error("Expected number for timestamp", "macro");
            action.timestamp = r.integer_value();
        } else if (key == "parameters") {
            auto t = r.next();
            if (t != JsonReader::Token::ObjectBegin)
                return Status::parse_error("Expected object for parameters", "macro");
            while (true) {
                auto pt = r.next();
                if (pt == JsonReader::Token::ObjectEnd) break;
                if (pt != JsonReader::Token::Key)
                    return Status::parse_error("Expected key in parameters", "macro");
                auto pk = std::string(r.string_value());
                auto vt = r.next();
                if (vt != JsonReader::Token::String)
                    return Status::parse_error("Expected string value in parameters", "macro");
                action.parameters[pk] = std::string(r.string_value());
            }
        } else {
            auto skip_res = r.skip_value();
            if (!skip_res.ok()) return skip_res.error();
        }
    }
    return action;
}

Result<Macro> Macro::from_json(std::string_view json) {
    JsonReader r(json);
    auto tok = r.next();
    if (tok != JsonReader::Token::ObjectBegin) {
        return Status::parse_error("Expected object at root", "macro");
    }

    std::string name;
    std::vector<MacroAction> actions;

    while (true) {
        tok = r.next();
        if (tok == JsonReader::Token::ObjectEnd) break;
        if (tok != JsonReader::Token::Key) {
            return Status::parse_error("Expected key in root object", "macro");
        }
        auto key = std::string(r.string_value());
        if (key == "name") {
            auto t = r.next();
            if (t != JsonReader::Token::String)
                return Status::parse_error("Expected string for name", "macro");
            name = std::string(r.string_value());
        } else if (key == "actions") {
            auto t = r.next();
            if (t != JsonReader::Token::ArrayBegin)
                return Status::parse_error("Expected array for actions", "macro");
            while (true) {
                auto at = r.next();
                if (at == JsonReader::Token::ArrayEnd) break;
                if (at != JsonReader::Token::ObjectBegin)
                    return Status::parse_error("Expected object in actions array", "macro");
                auto action_result = parse_action(r);
                if (!action_result.ok()) return action_result.error();
                actions.push_back(std::move(action_result.value()));
            }
        } else {
            auto skip_res = r.skip_value();
            if (!skip_res.ok()) return skip_res.error();
        }
    }

    if (r.has_error()) {
        return Status::parse_error(r.error_message(), "macro");
    }

    Macro m(std::move(name));
    for (auto& a : actions) {
        m.add_action(std::move(a));
    }
    return m;
}

Result<void> Macro::save(std::string_view path) const {
    std::ofstream f(std::string(path), std::ios::out | std::ios::trunc);
    if (!f.is_open()) {
        return Status::io_error("Failed to open file for writing: " + std::string(path), "macro");
    }
    f << to_json();
    if (f.fail()) {
        return Status::io_error("Failed to write macro file: " + std::string(path), "macro");
    }
    return {};
}

Result<Macro> Macro::load(std::string_view path) {
    std::ifstream f(std::string(path), std::ios::in);
    if (!f.is_open()) {
        return Status::io_error("Failed to open file for reading: " + std::string(path), "macro");
    }
    std::ostringstream ss;
    ss << f.rdbuf();
    if (f.fail() && !f.eof()) {
        return Status::io_error("Failed to read macro file: " + std::string(path), "macro");
    }
    return from_json(ss.str());
}

// --- MacroRecorder ---

void MacroRecorder::start_recording(std::string macro_name) {
    current_ = Macro(std::move(macro_name));
    recording_ = true;
}

void MacroRecorder::stop_recording() {
    recording_ = false;
}

void MacroRecorder::record_action(MacroAction action) {
    if (recording_) {
        current_.add_action(std::move(action));
    }
}

Macro MacroRecorder::take_macro() {
    recording_ = false;
    return std::move(current_);
}

} // namespace hola::automation
