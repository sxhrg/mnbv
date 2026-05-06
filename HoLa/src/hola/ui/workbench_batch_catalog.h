#pragma once

#include "hola/automation/batch_template.h"
#include "hola/core/semantic_version.h"
#include "hola/core/status.h"

#include <string>
#include <string_view>
#include <vector>

namespace hola::ui {

enum class WorkbenchBatchTemplateSource : i32 {
    BuiltIn = 0,
    TemplateFile,
};

struct WorkbenchBatchTemplateDescriptor {
    std::string template_key;
    std::string display_name;
    std::string description;
    std::string template_path;
    SemanticVersion version{1, 0, 0};
    WorkbenchBatchTemplateSource source = WorkbenchBatchTemplateSource::BuiltIn;
    bool retryable = true;
};

std::vector<WorkbenchBatchTemplateDescriptor> list_workbench_batch_templates();
Result<automation::BatchTemplate> load_workbench_batch_template(
    std::string_view template_key,
    WorkbenchBatchTemplateSource source = WorkbenchBatchTemplateSource::BuiltIn,
    std::string_view template_path = {});

} // namespace hola::ui
