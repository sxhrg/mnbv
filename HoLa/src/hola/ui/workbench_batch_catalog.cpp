#include "hola/ui/workbench_batch_catalog.h"

#include "hola/core/path_utils.h"

#include <array>

namespace hola::ui {

namespace {

struct BuiltInBatchEntry {
    std::string_view template_key;
    std::string_view display_name;
    std::string_view description;
    automation::BatchTemplate (*factory)();
};

constexpr std::array<BuiltInBatchEntry, 4> kBuiltInBatchEntries{{
    {"transcode_to_proxy",
     "Transcode To Proxy",
     "Transcode media files into lightweight proxy representations.",
     &automation::batch_templates::transcode_to_proxy},
    {"export_stills",
     "Export Stills",
     "Export still frames from media files.",
     &automation::batch_templates::export_stills},
    {"apply_lut_batch",
     "Apply LUT Batch",
     "Apply a LUT-driven color transform to a batch of media files.",
     &automation::batch_templates::apply_lut_batch},
    {"rename_sequence",
     "Rename Sequence",
     "Rename a file sequence using a consistent naming pattern.",
     &automation::batch_templates::rename_sequence},
}};

} // namespace

std::vector<WorkbenchBatchTemplateDescriptor> list_workbench_batch_templates() {
    std::vector<WorkbenchBatchTemplateDescriptor> out;
    out.reserve(kBuiltInBatchEntries.size());
    for (const auto& entry : kBuiltInBatchEntries) {
        WorkbenchBatchTemplateDescriptor descriptor;
        descriptor.template_key = std::string(entry.template_key);
        descriptor.display_name = std::string(entry.display_name);
        descriptor.description = std::string(entry.description);
        descriptor.source = WorkbenchBatchTemplateSource::BuiltIn;
        out.push_back(std::move(descriptor));
    }
    return out;
}

Result<automation::BatchTemplate> load_workbench_batch_template(
    std::string_view template_key,
    WorkbenchBatchTemplateSource source,
    std::string_view template_path) {
    if (source == WorkbenchBatchTemplateSource::BuiltIn) {
        for (const auto& entry : kBuiltInBatchEntries) {
            if (entry.template_key == template_key) {
                return entry.factory();
            }
        }
        return Status::not_found("unknown built-in workbench batch template: " + std::string(template_key),
                                 "ui.workbench_batch_catalog");
    }

    if (source != WorkbenchBatchTemplateSource::TemplateFile) {
        return Status::unsupported("unsupported workbench batch template source",
                                   "ui.workbench_batch_catalog");
    }

    if (template_path.empty()) {
        return Status::invalid_argument("template_path is required for file-backed batch templates",
                                        "ui.workbench_batch_catalog");
    }

    auto loaded = automation::BatchTemplate::load(path::normalize(template_path));
    if (!loaded.ok()) {
        return loaded.error();
    }
    if (!template_key.empty() && loaded.value().name() != template_key) {
        return Status::failed_precondition(
            "batch template file name mismatch for template_key " + std::string(template_key),
            "ui.workbench_batch_catalog");
    }
    return loaded.value();
}

} // namespace hola::ui
