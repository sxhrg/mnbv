/**
 * hala/shell/active_context.h - Active context tracking
 *
 * Tracks the current user navigation context: which editor, panel,
 * document, and project are active, plus a breadcrumb trail with
 * full back/forward navigation history.
 *
 * C++20, no external dependencies.
 */
#pragma once

#include "types.h"
#include "event.h"

#include <optional>
#include <vector>

namespace hala::shell {

// ── ContextType ──────────────────────────────────────────────────

enum class ContextType : uint32_t {
    Editor     = 0,
    Notebook   = 1,
    ModelView  = 2,
    ResultView = 3,
    Terminal   = 4,
    Settings   = 5,
    Help       = 6,
    Custom     = 100,
};

/// Human-readable name for a ContextType.
constexpr StringView context_type_to_string(ContextType ct) noexcept {
    switch (ct) {
        case ContextType::Editor:     return "Editor";
        case ContextType::Notebook:   return "Notebook";
        case ContextType::ModelView:  return "ModelView";
        case ContextType::ResultView: return "ResultView";
        case ContextType::Terminal:   return "Terminal";
        case ContextType::Settings:   return "Settings";
        case ContextType::Help:       return "Help";
        case ContextType::Custom:     return "Custom";
    }
    return "Unknown";
}

/// Parse a ContextType from its string name. Returns Custom on failure.
ContextType context_type_from_string(StringView sv) noexcept;

// ── ContextEntry ─────────────────────────────────────────────────

/// A single entry in the navigation breadcrumb trail.
struct ContextEntry {
    ContextType context_type = ContextType::Editor;
    String      label;
    UniqueId    target_id    = UniqueId::null();
    Timestamp   timestamp    = {};

    [[nodiscard]] bool operator==(const ContextEntry& o) const noexcept {
        return context_type == o.context_type
            && target_id   == o.target_id
            && label       == o.label;
    }

    [[nodiscard]] bool operator!=(const ContextEntry& o) const noexcept {
        return !(*this == o);
    }
};

// ── ActiveContext ─────────────────────────────────────────────────

/// Tracks the current user context and provides breadcrumb-based
/// navigation with full back/forward history.
///
/// Navigation model:
///   - push_context() appends to the breadcrumb trail and clears the
///     forward stack (like a browser when you click a new link).
///   - navigate_back() moves the current entry onto the forward stack.
///   - navigate_forward() moves the top of the forward stack back.
///   - navigate_to() is equivalent to push_context() — it clears forward.
class ActiveContext {
public:
    /// Construct with a new random context_id.
    ActiveContext();

    /// Construct with a specific context_id.
    explicit ActiveContext(UniqueId context_id);

    // ── Identification ───────────────────────────────────────────

    [[nodiscard]] UniqueId    context_id()   const noexcept { return context_id_; }
    [[nodiscard]] ContextType context_type() const noexcept { return context_type_; }
    void set_context_type(ContextType ct) noexcept { context_type_ = ct; }

    // ── Active object tracking ───────────────────────────────────

    [[nodiscard]] std::optional<UniqueId> active_document_id() const noexcept { return active_document_id_; }
    [[nodiscard]] std::optional<UniqueId> active_panel_id()    const noexcept { return active_panel_id_; }
    [[nodiscard]] std::optional<UniqueId> active_project_id()  const noexcept { return active_project_id_; }

    [[nodiscard]] ShellStatus set_active_document(UniqueId doc_id);
    [[nodiscard]] ShellStatus set_active_panel(UniqueId panel_id);
    [[nodiscard]] ShellStatus set_active_project(UniqueId project_id);

    void clear_active_document() noexcept { active_document_id_.reset(); }
    void clear_active_panel()    noexcept { active_panel_id_.reset(); }
    void clear_active_project()  noexcept { active_project_id_.reset(); }

    // ── Breadcrumb navigation ────────────────────────────────────

    /// Push a new context entry. Clears the forward stack.
    [[nodiscard]] ShellStatus push_context(ContextEntry entry);

    /// Pop the most recent breadcrumb entry.
    [[nodiscard]] ShellResult<ContextEntry> pop_context();

    /// Peek at the most recent breadcrumb entry without removing it.
    [[nodiscard]] const ContextEntry* peek_context() const noexcept;

    /// Navigate to a new context (equivalent to push_context).
    [[nodiscard]] ShellStatus navigate_to(ContextEntry entry);

    /// Navigate back in history. The current top moves to the forward stack.
    [[nodiscard]] ShellStatus navigate_back();

    /// Navigate forward in history.
    [[nodiscard]] ShellStatus navigate_forward();

    /// Read-only access to the full breadcrumb trail.
    [[nodiscard]] const std::vector<ContextEntry>& get_breadcrumb() const noexcept { return breadcrumb_; }

    /// Number of entries available for navigate_back().
    [[nodiscard]] size_t back_count() const noexcept;

    /// Number of entries available for navigate_forward().
    [[nodiscard]] size_t forward_count() const noexcept { return forward_stack_.size(); }

    /// Clear all navigation history (breadcrumb + forward stack).
    void clear_history() noexcept;

    // ── Serialization ────────────────────────────────────────────

    /// Serialize to a JSON string.
    [[nodiscard]] String to_json() const;

    /// Deserialize from a JSON string.
    [[nodiscard]] static ShellResult<ActiveContext> from_json(StringView json);

private:
    UniqueId    context_id_;
    ContextType context_type_ = ContextType::Editor;

    std::optional<UniqueId> active_document_id_;
    std::optional<UniqueId> active_panel_id_;
    std::optional<UniqueId> active_project_id_;

    /// The breadcrumb trail (back stack). Last element = current position.
    std::vector<ContextEntry> breadcrumb_;

    /// Forward stack for navigate_forward(). Top = most recent forward entry.
    std::vector<ContextEntry> forward_stack_;
};

} // namespace hala::shell
