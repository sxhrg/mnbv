// hola/text/publication_model.cpp - formal publication document, page, artboard, and workspace model
#include "hola/text/publication_model.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <iomanip>
#include <limits>
#include <optional>
#include <sstream>
#include <unordered_set>
#include <utility>

namespace hola::text {

namespace {

constexpr char kPublicationModelDomain[] = "text.publication_model";
constexpr f32 kEpsilon = 1.0e-5f;

i64 publication_now_us() {
    const auto now = std::chrono::system_clock::now().time_since_epoch();
    return std::chrono::duration_cast<std::chrono::microseconds>(now).count();
}

bool finite(f32 value) {
    return std::isfinite(value);
}

bool valid_rect(const geo::LayoutRect& rect) {
    return finite(rect.x) && finite(rect.y) && finite(rect.width) && finite(rect.height) &&
           rect.width > 0.0f && rect.height > 0.0f;
}

bool valid_vec2(algo::Vec2 value) {
    return finite(value.x) && finite(value.y);
}

bool valid_delivery_state(PublicationDeliveryState state) {
    switch (state) {
    case PublicationDeliveryState::Working:
    case PublicationDeliveryState::ReadyForDelivery:
    case PublicationDeliveryState::Delivered:
    case PublicationDeliveryState::Published:
    case PublicationDeliveryState::Archived:
    case PublicationDeliveryState::Recalled:
        return true;
    }
    return false;
}

bool valid_document_role(PublicationDocumentRole role) {
    return role == PublicationDocumentRole::Formal || role == PublicationDocumentRole::Template;
}

bool valid_page_role(PublicationPageRole role) {
    switch (role) {
    case PublicationPageRole::Standard:
    case PublicationPageRole::Master:
    case PublicationPageRole::Cover:
    case PublicationPageRole::BackCover:
    case PublicationPageRole::Insert:
        return true;
    }
    return false;
}

bool valid_surface_kind(PublicationSurfaceKind kind) {
    return kind == PublicationSurfaceKind::Page || kind == PublicationSurfaceKind::Artboard;
}

bool valid_workspace_mode(PublicationWorkspaceMode mode) {
    switch (mode) {
    case PublicationWorkspaceMode::Layout:
    case PublicationWorkspaceMode::Vector:
    case PublicationWorkspaceMode::Typography:
    case PublicationWorkspaceMode::Preview:
        return true;
    }
    return false;
}

Status validate_insets_common(const geo::LayoutInsets& insets, std::string_view label) {
    if (!finite(insets.left) || !finite(insets.top) || !finite(insets.right) ||
        !finite(insets.bottom)) {
        return Status::invalid_argument(std::string(label) + " must contain finite values",
                                        kPublicationModelDomain);
    }
    if (!insets.valid()) {
        return Status::invalid_argument(std::string(label) + " must be non-negative",
                                        kPublicationModelDomain);
    }
    return {};
}

Status validate_baseline_grid(const PublicationBaselineGridSpec& grid) {
    if (!grid.enabled) {
        return {};
    }
    if (!finite(grid.spacing) || !finite(grid.offset)) {
        return Status::invalid_argument("publication baseline grid values must be finite",
                                        kPublicationModelDomain);
    }
    if (grid.spacing <= 0.0f) {
        return Status::invalid_argument("publication baseline grid spacing must be positive",
                                        kPublicationModelDomain);
    }
    if (grid.major_every < 0) {
        return Status::invalid_argument("publication baseline grid major cadence must be non-negative",
                                        kPublicationModelDomain);
    }
    return {};
}

Status validate_crop_mark_spec(const PublicationCropMarkSpec& spec) {
    if (!finite(spec.length) || !finite(spec.offset)) {
        return Status::invalid_argument("publication crop mark values must be finite",
                                        kPublicationModelDomain);
    }
    if (spec.length < 0.0f || spec.offset < 0.0f) {
        return Status::invalid_argument("publication crop mark values must be non-negative",
                                        kPublicationModelDomain);
    }
    return {};
}

void dedupe_stable_ids(std::vector<StableId>& ids) {
    std::vector<StableId> unique;
    unique.reserve(ids.size());
    for (const auto& id : ids) {
        if (id.is_nil()) {
            continue;
        }
        if (std::find(unique.begin(), unique.end(), id) == unique.end()) {
            unique.push_back(id);
        }
    }
    ids = std::move(unique);
}

bool contains_id(const std::vector<StableId>& ids, StableId id) {
    return std::find(ids.begin(), ids.end(), id) != ids.end();
}

void append_id(std::vector<StableId>& ids, StableId id) {
    if (!id.is_nil() && !contains_id(ids, id)) {
        ids.push_back(id);
    }
}

void remove_id(std::vector<StableId>& ids, StableId id) {
    ids.erase(std::remove(ids.begin(), ids.end(), id), ids.end());
}

geo::LayoutRect rect_for_area(const geo::LayoutBounds& bounds, geo::LayoutSurfaceArea area) {
    return geo::layout_surface_rect(bounds, area);
}

std::vector<PublicationLineSegment> rect_outline(const geo::LayoutRect& rect) {
    const geo::LayoutRect normalized = geo::normalize_rect(rect);
    if (normalized.empty()) {
        return {};
    }
    return {
        {{normalized.left(), normalized.top()}, {normalized.right(), normalized.top()}},
        {{normalized.right(), normalized.top()}, {normalized.right(), normalized.bottom()}},
        {{normalized.right(), normalized.bottom()}, {normalized.left(), normalized.bottom()}},
        {{normalized.left(), normalized.bottom()}, {normalized.left(), normalized.top()}},
    };
}

void append_crop_marks_for_rect(std::vector<PublicationLineSegment>& lines,
                                const geo::LayoutRect& rect,
                                const PublicationCropMarkSpec& spec,
                                const geo::LayoutUnitContext& context,
                                geo::LayoutUnit document_unit) {
    const f32 length = geo::convert_layout_units(spec.length, spec.unit, document_unit, context);
    const f32 offset = geo::convert_layout_units(spec.offset, spec.unit, document_unit, context);
    if (length <= 0.0f) {
        return;
    }
    const f32 left = rect.left();
    const f32 right = rect.right();
    const f32 top = rect.top();
    const f32 bottom = rect.bottom();

    lines.push_back({{left - offset - length, top}, {left - offset, top}});
    lines.push_back({{left, top - offset - length}, {left, top - offset}});
    lines.push_back({{right + offset, top}, {right + offset + length, top}});
    lines.push_back({{right, top - offset - length}, {right, top - offset}});
    lines.push_back({{left - offset - length, bottom}, {left - offset, bottom}});
    lines.push_back({{left, bottom + offset}, {left, bottom + offset + length}});
    lines.push_back({{right + offset, bottom}, {right + offset + length, bottom}});
    lines.push_back({{right, bottom + offset}, {right, bottom + offset + length}});
}

node::ObjectRef object_ref_for_handle(PublicationObjectHandle handle,
                                      const node::VersionBoundary& version) {
    node::ObjectKind kind = node::ObjectKind::NodeGraphDocument;
    switch (handle.kind) {
    case PublicationObjectKind::Document:
    case PublicationObjectKind::Workspace:
    case PublicationObjectKind::Page:
    case PublicationObjectKind::Artboard:
        kind = node::ObjectKind::NodeGraphDocument;
        break;
    case PublicationObjectKind::None:
        kind = node::ObjectKind::Unknown;
        break;
    }
    return node::make_internal_ref(kind, handle.id, version.version_id, "hola.text.publication");
}

effects::ApprovalState resolve_approval_state(
    effects::ApprovalState stored,
    const std::vector<StableId>& tickets,
    const node::ObjectRef& target,
    const std::shared_ptr<effects::ApprovalGovernanceHub>& approval_hub) {
    if (!approval_hub) {
        return stored;
    }

    for (const auto& ticket_id : tickets) {
        const auto ticket = approval_hub->find_ticket(ticket_id);
        if (ticket && ticket->target.matches(target)) {
            return ticket->state;
        }
    }

    auto state = approval_hub->state_for_exact(target);
    return state.ok() ? state.value() : stored;
}

std::string stable_id_to_string(const StableId& id) {
    return id.is_nil() ? std::string{} : id.to_string();
}

void write_escaped_string(std::ostringstream& out, std::string_view value) {
    out << '"';
    for (const char ch : value) {
        switch (ch) {
        case '\\':
            out << "\\\\";
            break;
        case '"':
            out << "\\\"";
            break;
        case '\n':
            out << "\\n";
            break;
        case '\r':
            out << "\\r";
            break;
        case '\t':
            out << "\\t";
            break;
        default:
            out << ch;
            break;
        }
    }
    out << '"';
}

template <typename Id>
std::vector<Id> lookup_document_ids(
    const std::unordered_map<StableId, std::vector<StableId>, StableIdHash>& index,
    StableId key,
    const std::unordered_map<StableId, PublicationDocumentId, StableIdHash>& owner) {
    std::vector<Id> result;
    const auto it = index.find(key);
    if (it == index.end()) {
        return result;
    }
    for (const auto& object_id : it->second) {
        const auto owner_it = owner.find(object_id);
        if (owner_it == owner.end()) {
            continue;
        }
        if (std::find(result.begin(), result.end(), Id(owner_it->second.raw())) == result.end()) {
            result.push_back(Id(owner_it->second.raw()));
        }
    }
    return result;
}

} // namespace

PublicationSurfaceRef PublicationSurfaceRef::from_page(PublicationPageId page_id) {
    return {PublicationSurfaceKind::Page, page_id.raw()};
}

PublicationSurfaceRef PublicationSurfaceRef::from_artboard(PublicationArtboardId artboard_id) {
    return {PublicationSurfaceKind::Artboard, artboard_id.raw()};
}

// Page

i64 PublicationPage::now_us() {
    return publication_now_us();
}

Status PublicationPage::validate_trim_box(const geo::LayoutRect& trim_box) {
    if (!valid_rect(trim_box)) {
        return Status::invalid_argument("publication page trim box must have positive finite size",
                                        kPublicationModelDomain);
    }
    return {};
}

Status PublicationPage::validate_insets(const geo::LayoutInsets& insets) {
    return validate_insets_common(insets, "publication page insets");
}

PublicationPage::PublicationPage() : PublicationPage(PublicationPageSpec{}) {}

PublicationPage::PublicationPage(const PublicationPageSpec& spec)
    : id_(PublicationPageId::generate()),
      name_(spec.name),
      trim_box_(geo::normalize_rect(spec.trim_box)),
      bleed_(spec.bleed),
      safe_area_(spec.safe_area),
      role_(spec.role),
      page_number_(spec.page_number),
      section_index_(spec.section_index),
      facing_page_(spec.facing_page),
      visible_(spec.visible),
      locked_(spec.locked),
      created_at_us_(now_us()),
      modified_at_us_(created_at_us_),
      version_boundary_(node::make_initial_version("publication page")),
      route_(spec.lifecycle_route),
      approval_state_(spec.approval_state),
      delivery_state_(spec.delivery_state) {
    version_ = version_boundary_.revision;
}

void PublicationPage::regenerate_id() {
    id_ = PublicationPageId::generate();
    touch();
}

void PublicationPage::set_document_id(StableId document_id) {
    if (document_id_ == document_id) {
        return;
    }
    document_id_ = document_id;
    touch();
}

geo::LayoutBounds PublicationPage::bounds() const {
    return geo::make_layout_bounds(trim_box_, bleed_, safe_area_);
}

void PublicationPage::touch() {
    modified_at_us_ = now_us();
    ++version_;
    changed.emit();
}

Result<void> PublicationPage::fork_version(std::string_view label) {
    auto next = node::make_next_version(version_boundary_, label);
    archived_versions_.push_back(version_boundary_);
    version_boundary_ = std::move(next);
    version_ = version_boundary_.revision;
    modified_at_us_ = now_us();
    changed.emit();
    return {};
}

Result<void> PublicationPage::set_name(std::string name) {
    if (name_locked_) {
        return Status::failed_precondition("template-managed page name is locked",
                                           kPublicationModelDomain);
    }
    if (name.empty()) {
        return Status::invalid_argument("publication page name must not be empty",
                                        kPublicationModelDomain);
    }
    if (name_ == name) {
        return {};
    }
    name_ = std::move(name);
    touch();
    return {};
}

void PublicationPage::set_role(PublicationPageRole role) {
    if (role_ == role) {
        return;
    }
    role_ = role;
    touch();
}

Result<void> PublicationPage::set_trim_box(geo::LayoutRect trim_box) {
    if (geometry_locked_) {
        return Status::failed_precondition("template-managed page geometry is locked",
                                           kPublicationModelDomain);
    }
    HOLA_TRY(validate_trim_box(trim_box));
    trim_box = geo::normalize_rect(trim_box);
    if (trim_box_.x == trim_box.x && trim_box_.y == trim_box.y &&
        trim_box_.width == trim_box.width && trim_box_.height == trim_box.height) {
        return {};
    }
    trim_box_ = trim_box;
    touch();
    return {};
}

Result<void> PublicationPage::set_bleed(geo::LayoutInsets bleed) {
    if (bleed_locked_) {
        return Status::failed_precondition("template-managed page bleed is locked",
                                           kPublicationModelDomain);
    }
    HOLA_TRY(validate_insets(bleed));
    bleed_ = bleed;
    touch();
    return {};
}

Result<void> PublicationPage::set_safe_area(geo::LayoutInsets safe_area) {
    if (safe_area_locked_) {
        return Status::failed_precondition("template-managed page safe area is locked",
                                           kPublicationModelDomain);
    }
    HOLA_TRY(validate_insets(safe_area));
    safe_area_ = safe_area;
    touch();
    return {};
}

Result<void> PublicationPage::set_page_number(i32 page_number) {
    if (page_number <= 0) {
        return Status::invalid_argument("publication page number must be positive",
                                        kPublicationModelDomain);
    }
    if (page_number_ == page_number) {
        return {};
    }
    page_number_ = page_number;
    touch();
    return {};
}

Result<void> PublicationPage::set_section_index(i32 section_index) {
    if (section_index < 0) {
        return Status::invalid_argument("publication page section index must be non-negative",
                                        kPublicationModelDomain);
    }
    if (section_index_ == section_index) {
        return {};
    }
    section_index_ = section_index;
    touch();
    return {};
}

void PublicationPage::set_facing_page(bool facing_page) {
    if (facing_page_ != facing_page) {
        facing_page_ = facing_page;
        touch();
    }
}

void PublicationPage::set_visible(bool visible) {
    if (visible_ != visible) {
        visible_ = visible;
        touch();
    }
}

void PublicationPage::set_locked(bool locked) {
    if (locked_ != locked) {
        locked_ = locked;
        touch();
    }
}

void PublicationPage::set_lifecycle_route(node::ObjectLifecycleRoute route) {
    route_ = std::move(route);
    touch();
}

void PublicationPage::inherit_lifecycle_route(const node::ObjectLifecycleRoute& fallback_route) {
    route_ = route_.inherit_missing(fallback_route);
    touch();
}

void PublicationPage::set_approval_state(effects::ApprovalState approval_state) {
    if (approval_state_ != approval_state) {
        approval_state_ = approval_state;
        touch();
    }
}

Result<void> PublicationPage::set_delivery_state(PublicationDeliveryState delivery_state) {
    if (!valid_delivery_state(delivery_state)) {
        return Status::invalid_argument("invalid publication page delivery state",
                                        kPublicationModelDomain);
    }
    if (delivery_state_ != delivery_state) {
        delivery_state_ = delivery_state;
        touch();
    }
    return {};
}

Result<void> PublicationPage::attach_approval_ticket(const StableId& ticket_id) {
    if (ticket_id.is_nil()) {
        return Status::invalid_argument("publication page approval ticket id must not be nil",
                                        kPublicationModelDomain);
    }
    append_id(approval_ticket_ids_, ticket_id);
    touch();
    return {};
}

Result<void> PublicationPage::validate() const {
    HOLA_TRY(validate_trim_box(trim_box_));
    HOLA_TRY(validate_insets(bleed_));
    HOLA_TRY(validate_insets(safe_area_));
    if (!valid_page_role(role_)) {
        return Status::invalid_argument("invalid publication page role", kPublicationModelDomain);
    }
    if (page_number_ <= 0) {
        return Status::invalid_argument("publication page number must be positive",
                                        kPublicationModelDomain);
    }
    if (section_index_ < 0) {
        return Status::invalid_argument("publication page section index must be non-negative",
                                        kPublicationModelDomain);
    }
    if (!valid_delivery_state(delivery_state_)) {
        return Status::invalid_argument("invalid publication page delivery state",
                                        kPublicationModelDomain);
    }
    HOLA_TRY(route_.validate());
    if (!version_boundary_.is_valid()) {
        return Status::invalid_argument("publication page version boundary is invalid",
                                        kPublicationModelDomain);
    }
    return {};
}

PublicationPageSpec PublicationPage::snapshot() const {
    PublicationPageSpec spec;
    spec.name = name_;
    spec.trim_box = trim_box_;
    spec.bleed = bleed_;
    spec.safe_area = safe_area_;
    spec.role = role_;
    spec.page_number = page_number_;
    spec.section_index = section_index_;
    spec.facing_page = facing_page_;
    spec.visible = visible_;
    spec.locked = locked_;
    spec.lifecycle_route = route_;
    spec.approval_state = approval_state_;
    spec.delivery_state = delivery_state_;
    return spec;
}

std::shared_ptr<PublicationPage> PublicationPage::clone(bool regenerate) const {
    auto page = std::make_shared<PublicationPage>(snapshot());
    page->approval_ticket_ids_ = approval_ticket_ids_;
    if (!regenerate) {
        page->id_ = id_;
        page->document_id_ = document_id_;
        page->template_source_id_ = template_source_id_;
        page->template_managed_ = template_managed_;
        page->geometry_locked_ = geometry_locked_;
        page->bleed_locked_ = bleed_locked_;
        page->safe_area_locked_ = safe_area_locked_;
        page->name_locked_ = name_locked_;
        page->version_boundary_ = version_boundary_;
        page->archived_versions_ = archived_versions_;
        page->version_ = version_;
        page->created_at_us_ = created_at_us_;
        page->modified_at_us_ = modified_at_us_;
        return page;
    }
    page->version_boundary_ = node::make_initial_version("publication page clone");
    page->archived_versions_.clear();
    page->version_ = page->version_boundary_.revision;
    page->created_at_us_ = now_us();
    page->modified_at_us_ = page->created_at_us_;
    return page;
}

void PublicationPage::apply_template_snapshot(const PublicationPage& source,
                                              const PublicationTemplateGovernance& governance) {
    const bool old_suppression = true;
    (void)old_suppression;
    template_source_id_ = source.id().raw();
    template_managed_ = true;
    geometry_locked_ = governance.lock_page_geometry;
    bleed_locked_ = governance.lock_bleed;
    safe_area_locked_ = governance.lock_safe_area;
    name_locked_ = governance.lock_names;
    name_ = source.name_;
    trim_box_ = source.trim_box_;
    bleed_ = source.bleed_;
    safe_area_ = source.safe_area_;
    role_ = source.role_;
    page_number_ = source.page_number_;
    section_index_ = source.section_index_;
    facing_page_ = source.facing_page_;
    visible_ = source.visible_;
    locked_ = source.locked_;
    route_ = source.route_;
    approval_state_ = source.approval_state_;
    delivery_state_ = source.delivery_state_;
    approval_ticket_ids_ = source.approval_ticket_ids_;
    touch();
}

void PublicationPage::clear_template_binding() {
    template_source_id_ = {};
    template_managed_ = false;
    geometry_locked_ = false;
    bleed_locked_ = false;
    safe_area_locked_ = false;
    name_locked_ = false;
    touch();
}

// Artboard

i64 PublicationArtboard::now_us() {
    return publication_now_us();
}

Status PublicationArtboard::validate_frame(const geo::LayoutRect& frame) {
    if (!valid_rect(frame)) {
        return Status::invalid_argument("publication artboard frame must have positive finite size",
                                        kPublicationModelDomain);
    }
    return {};
}

Status PublicationArtboard::validate_insets(const geo::LayoutInsets& insets) {
    return validate_insets_common(insets, "publication artboard insets");
}

PublicationArtboard::PublicationArtboard() : PublicationArtboard(PublicationArtboardSpec{}) {}

PublicationArtboard::PublicationArtboard(const PublicationArtboardSpec& spec)
    : id_(PublicationArtboardId::generate()),
      name_(spec.name),
      frame_(geo::normalize_rect(spec.frame)),
      bleed_(spec.bleed),
      safe_area_(spec.safe_area),
      linked_page_id_(spec.linked_page_id),
      order_(spec.order),
      clip_content_(spec.clip_content),
      visible_(spec.visible),
      locked_(spec.locked),
      created_at_us_(now_us()),
      modified_at_us_(created_at_us_),
      version_boundary_(node::make_initial_version("publication artboard")),
      route_(spec.lifecycle_route),
      approval_state_(spec.approval_state),
      delivery_state_(spec.delivery_state) {
    version_ = version_boundary_.revision;
}

void PublicationArtboard::regenerate_id() {
    id_ = PublicationArtboardId::generate();
    touch();
}

void PublicationArtboard::set_document_id(StableId document_id) {
    if (document_id_ != document_id) {
        document_id_ = document_id;
        touch();
    }
}

geo::LayoutBounds PublicationArtboard::bounds() const {
    return geo::make_layout_bounds(frame_, bleed_, safe_area_);
}

void PublicationArtboard::touch() {
    modified_at_us_ = now_us();
    ++version_;
    changed.emit();
}

Result<void> PublicationArtboard::fork_version(std::string_view label) {
    auto next = node::make_next_version(version_boundary_, label);
    archived_versions_.push_back(version_boundary_);
    version_boundary_ = std::move(next);
    version_ = version_boundary_.revision;
    modified_at_us_ = now_us();
    changed.emit();
    return {};
}

Result<void> PublicationArtboard::set_name(std::string name) {
    if (name_locked_) {
        return Status::failed_precondition("template-managed artboard name is locked",
                                           kPublicationModelDomain);
    }
    if (name.empty()) {
        return Status::invalid_argument("publication artboard name must not be empty",
                                        kPublicationModelDomain);
    }
    name_ = std::move(name);
    touch();
    return {};
}

Result<void> PublicationArtboard::set_frame(geo::LayoutRect frame) {
    if (geometry_locked_) {
        return Status::failed_precondition("template-managed artboard geometry is locked",
                                           kPublicationModelDomain);
    }
    HOLA_TRY(validate_frame(frame));
    frame_ = geo::normalize_rect(frame);
    touch();
    return {};
}

Result<void> PublicationArtboard::set_bleed(geo::LayoutInsets bleed) {
    if (bleed_locked_) {
        return Status::failed_precondition("template-managed artboard bleed is locked",
                                           kPublicationModelDomain);
    }
    HOLA_TRY(validate_insets(bleed));
    bleed_ = bleed;
    touch();
    return {};
}

Result<void> PublicationArtboard::set_safe_area(geo::LayoutInsets safe_area) {
    if (safe_area_locked_) {
        return Status::failed_precondition("template-managed artboard safe area is locked",
                                           kPublicationModelDomain);
    }
    HOLA_TRY(validate_insets(safe_area));
    safe_area_ = safe_area;
    touch();
    return {};
}

void PublicationArtboard::set_linked_page_id(StableId linked_page_id) {
    if (linked_page_id_ != linked_page_id) {
        linked_page_id_ = linked_page_id;
        touch();
    }
}

Result<void> PublicationArtboard::set_order(i32 order) {
    if (order < 0) {
        return Status::invalid_argument("publication artboard order must be non-negative",
                                        kPublicationModelDomain);
    }
    order_ = order;
    touch();
    return {};
}

void PublicationArtboard::set_clip_content(bool clip_content) {
    if (clip_content_ != clip_content) {
        clip_content_ = clip_content;
        touch();
    }
}

void PublicationArtboard::set_visible(bool visible) {
    if (visible_ != visible) {
        visible_ = visible;
        touch();
    }
}

void PublicationArtboard::set_locked(bool locked) {
    if (locked_ != locked) {
        locked_ = locked;
        touch();
    }
}

void PublicationArtboard::set_lifecycle_route(node::ObjectLifecycleRoute route) {
    route_ = std::move(route);
    touch();
}

void PublicationArtboard::inherit_lifecycle_route(const node::ObjectLifecycleRoute& fallback_route) {
    route_ = route_.inherit_missing(fallback_route);
    touch();
}

void PublicationArtboard::set_approval_state(effects::ApprovalState approval_state) {
    if (approval_state_ != approval_state) {
        approval_state_ = approval_state;
        touch();
    }
}

Result<void> PublicationArtboard::set_delivery_state(PublicationDeliveryState delivery_state) {
    if (!valid_delivery_state(delivery_state)) {
        return Status::invalid_argument("invalid publication artboard delivery state",
                                        kPublicationModelDomain);
    }
    delivery_state_ = delivery_state;
    touch();
    return {};
}

Result<void> PublicationArtboard::attach_approval_ticket(const StableId& ticket_id) {
    if (ticket_id.is_nil()) {
        return Status::invalid_argument("publication artboard approval ticket id must not be nil",
                                        kPublicationModelDomain);
    }
    append_id(approval_ticket_ids_, ticket_id);
    touch();
    return {};
}

Result<void> PublicationArtboard::validate() const {
    HOLA_TRY(validate_frame(frame_));
    HOLA_TRY(validate_insets(bleed_));
    HOLA_TRY(validate_insets(safe_area_));
    if (order_ < 0) {
        return Status::invalid_argument("publication artboard order must be non-negative",
                                        kPublicationModelDomain);
    }
    if (!valid_delivery_state(delivery_state_)) {
        return Status::invalid_argument("invalid publication artboard delivery state",
                                        kPublicationModelDomain);
    }
    HOLA_TRY(route_.validate());
    return {};
}

PublicationArtboardSpec PublicationArtboard::snapshot() const {
    PublicationArtboardSpec spec;
    spec.name = name_;
    spec.frame = frame_;
    spec.bleed = bleed_;
    spec.safe_area = safe_area_;
    spec.linked_page_id = linked_page_id_;
    spec.order = order_;
    spec.clip_content = clip_content_;
    spec.visible = visible_;
    spec.locked = locked_;
    spec.lifecycle_route = route_;
    spec.approval_state = approval_state_;
    spec.delivery_state = delivery_state_;
    return spec;
}

std::shared_ptr<PublicationArtboard> PublicationArtboard::clone(bool regenerate) const {
    auto artboard = std::make_shared<PublicationArtboard>(snapshot());
    artboard->approval_ticket_ids_ = approval_ticket_ids_;
    if (!regenerate) {
        artboard->id_ = id_;
        artboard->document_id_ = document_id_;
        artboard->template_source_id_ = template_source_id_;
        artboard->template_managed_ = template_managed_;
        artboard->geometry_locked_ = geometry_locked_;
        artboard->bleed_locked_ = bleed_locked_;
        artboard->safe_area_locked_ = safe_area_locked_;
        artboard->name_locked_ = name_locked_;
        artboard->version_boundary_ = version_boundary_;
        artboard->archived_versions_ = archived_versions_;
        artboard->version_ = version_;
        artboard->created_at_us_ = created_at_us_;
        artboard->modified_at_us_ = modified_at_us_;
        return artboard;
    }
    artboard->version_boundary_ = node::make_initial_version("publication artboard clone");
    artboard->archived_versions_.clear();
    artboard->version_ = artboard->version_boundary_.revision;
    artboard->created_at_us_ = now_us();
    artboard->modified_at_us_ = artboard->created_at_us_;
    return artboard;
}

void PublicationArtboard::apply_template_snapshot(const PublicationArtboard& source,
                                                  const PublicationTemplateGovernance& governance) {
    template_source_id_ = source.id().raw();
    template_managed_ = true;
    geometry_locked_ = governance.lock_artboard_geometry;
    bleed_locked_ = governance.lock_bleed;
    safe_area_locked_ = governance.lock_safe_area;
    name_locked_ = governance.lock_names;
    name_ = source.name_;
    frame_ = source.frame_;
    bleed_ = source.bleed_;
    safe_area_ = source.safe_area_;
    linked_page_id_ = source.linked_page_id_;
    order_ = source.order_;
    clip_content_ = source.clip_content_;
    visible_ = source.visible_;
    locked_ = source.locked_;
    route_ = source.route_;
    approval_state_ = source.approval_state_;
    delivery_state_ = source.delivery_state_;
    approval_ticket_ids_ = source.approval_ticket_ids_;
    touch();
}

void PublicationArtboard::clear_template_binding() {
    template_source_id_ = {};
    template_managed_ = false;
    geometry_locked_ = false;
    bleed_locked_ = false;
    safe_area_locked_ = false;
    name_locked_ = false;
    touch();
}

// Workspace

i64 PublicationWorkspace::now_us() {
    return publication_now_us();
}

PublicationWorkspace::PublicationWorkspace() : PublicationWorkspace(PublicationWorkspaceSpec{}) {}

PublicationWorkspace::PublicationWorkspace(const PublicationWorkspaceSpec& spec)
    : id_(PublicationWorkspaceId::generate()),
      name_(spec.name),
      mode_(spec.mode),
      active_surface_(spec.active_surface),
      open_surfaces_(spec.open_surfaces),
      rule_grids_(spec.rule_grids),
      guides_(spec.guides),
      baseline_grid_(spec.baseline_grid),
      zoom_(spec.zoom),
      scroll_(spec.scroll),
      canvas_origin_(spec.canvas_origin),
      show_pages_(spec.show_pages),
      show_artboards_(spec.show_artboards),
      show_bleed_(spec.show_bleed),
      show_safe_area_(spec.show_safe_area),
      show_rulers_(spec.show_rulers),
      show_guides_(spec.show_guides),
      snap_to_grid_(spec.snap_to_grid),
      isolate_active_surface_(spec.isolate_active_surface),
      created_at_us_(now_us()),
      modified_at_us_(created_at_us_),
      version_boundary_(node::make_initial_version("publication workspace")),
      route_(spec.lifecycle_route),
      approval_state_(spec.approval_state),
      delivery_state_(spec.delivery_state) {
    version_ = version_boundary_.revision;
    dedupe_stable_ids(reinterpret_cast<std::vector<StableId>&>(open_surfaces_));
}

void PublicationWorkspace::regenerate_id() {
    id_ = PublicationWorkspaceId::generate();
    touch();
}

void PublicationWorkspace::set_document_id(StableId document_id) {
    if (document_id_ != document_id) {
        document_id_ = document_id;
        touch();
    }
}

void PublicationWorkspace::touch() {
    modified_at_us_ = now_us();
    ++version_;
    changed.emit();
}

Result<void> PublicationWorkspace::fork_version(std::string_view label) {
    auto next = node::make_next_version(version_boundary_, label);
    archived_versions_.push_back(version_boundary_);
    version_boundary_ = std::move(next);
    version_ = version_boundary_.revision;
    modified_at_us_ = now_us();
    changed.emit();
    return {};
}

Result<void> PublicationWorkspace::set_name(std::string name) {
    if (name.empty()) {
        return Status::invalid_argument("publication workspace name must not be empty",
                                        kPublicationModelDomain);
    }
    name_ = std::move(name);
    touch();
    return {};
}

void PublicationWorkspace::set_mode(PublicationWorkspaceMode mode) {
    if (mode_ != mode) {
        mode_ = mode;
        touch();
    }
}

Result<void> PublicationWorkspace::set_active_surface(PublicationSurfaceRef surface) {
    if (!surface.is_valid() || !valid_surface_kind(surface.kind)) {
        return Status::invalid_argument("publication workspace active surface must be valid",
                                        kPublicationModelDomain);
    }
    active_surface_ = surface;
    HOLA_TRY(open_surface(surface));
    return {};
}

void PublicationWorkspace::clear_active_surface() {
    if (active_surface_.is_valid()) {
        active_surface_ = {};
        touch();
    }
}

Result<void> PublicationWorkspace::open_surface(PublicationSurfaceRef surface) {
    if (!surface.is_valid() || !valid_surface_kind(surface.kind)) {
        return Status::invalid_argument("publication workspace open surface must be valid",
                                        kPublicationModelDomain);
    }
    if (!is_surface_open(surface.id)) {
        open_surfaces_.push_back(surface);
        touch();
    }
    return {};
}

void PublicationWorkspace::close_surface(StableId surface_id) {
    open_surfaces_.erase(std::remove_if(open_surfaces_.begin(),
                                        open_surfaces_.end(),
                                        [&](const PublicationSurfaceRef& surface) {
                                            return surface.id == surface_id;
                                        }),
                         open_surfaces_.end());
    if (active_surface_.id == surface_id) {
        active_surface_ = {};
    }
    touch();
}

void PublicationWorkspace::set_open_surfaces(std::vector<PublicationSurfaceRef> surfaces) {
    surfaces.erase(std::remove_if(surfaces.begin(),
                                  surfaces.end(),
                                  [](const PublicationSurfaceRef& surface) {
                                      return !surface.is_valid() || !valid_surface_kind(surface.kind);
                                  }),
                   surfaces.end());
    std::vector<PublicationSurfaceRef> unique;
    for (const auto& surface : surfaces) {
        if (std::find(unique.begin(), unique.end(), surface) == unique.end()) {
            unique.push_back(surface);
        }
    }
    open_surfaces_ = std::move(unique);
    touch();
}

Result<void> PublicationWorkspace::set_rule_grids(std::vector<geo::LayoutRuleGridSpec> rule_grids) {
    for (const auto& grid : rule_grids) {
        if (grid.enabled && !grid.has_active_axis()) {
            return Status::invalid_argument("enabled publication workspace rule grid needs an active axis",
                                            kPublicationModelDomain);
        }
    }
    rule_grids_ = std::move(rule_grids);
    touch();
    return {};
}

Result<void> PublicationWorkspace::add_rule_grid(geo::LayoutRuleGridSpec rule_grid) {
    if (rule_grid.enabled && !rule_grid.has_active_axis()) {
        return Status::invalid_argument("enabled publication workspace rule grid needs an active axis",
                                        kPublicationModelDomain);
    }
    rule_grids_.push_back(rule_grid);
    touch();
    return {};
}

Result<void> PublicationWorkspace::remove_rule_grid(i32 index) {
    if (index < 0 || index >= static_cast<i32>(rule_grids_.size())) {
        return Status::not_found("publication workspace rule grid index is out of range",
                                 kPublicationModelDomain);
    }
    rule_grids_.erase(rule_grids_.begin() + index);
    touch();
    return {};
}

void PublicationWorkspace::clear_rule_grids() {
    rule_grids_.clear();
    touch();
}

Result<void> PublicationWorkspace::set_guides(std::vector<geo::LayoutGuide> guides) {
    for (const auto& guide : guides) {
        if (guide.enabled && !finite(guide.position)) {
            return Status::invalid_argument("publication workspace guide position must be finite",
                                            kPublicationModelDomain);
        }
    }
    guides_ = std::move(guides);
    touch();
    return {};
}

Result<void> PublicationWorkspace::add_guide(geo::LayoutGuide guide) {
    if (guide.enabled && !finite(guide.position)) {
        return Status::invalid_argument("publication workspace guide position must be finite",
                                        kPublicationModelDomain);
    }
    guides_.push_back(guide);
    touch();
    return {};
}

Result<void> PublicationWorkspace::remove_guide(i32 index) {
    if (index < 0 || index >= static_cast<i32>(guides_.size())) {
        return Status::not_found("publication workspace guide index is out of range",
                                 kPublicationModelDomain);
    }
    guides_.erase(guides_.begin() + index);
    touch();
    return {};
}

void PublicationWorkspace::clear_guides() {
    guides_.clear();
    touch();
}

Result<void> PublicationWorkspace::set_baseline_grid(PublicationBaselineGridSpec baseline_grid) {
    HOLA_TRY(validate_baseline_grid(baseline_grid));
    baseline_grid_ = baseline_grid;
    touch();
    return {};
}

bool PublicationWorkspace::is_surface_open(StableId surface_id) const {
    return std::any_of(open_surfaces_.begin(),
                       open_surfaces_.end(),
                       [&](const PublicationSurfaceRef& surface) { return surface.id == surface_id; });
}

Result<void> PublicationWorkspace::set_zoom(f32 zoom) {
    if (!finite(zoom) || zoom <= 0.0f) {
        return Status::invalid_argument("publication workspace zoom must be positive and finite",
                                        kPublicationModelDomain);
    }
    zoom_ = zoom;
    touch();
    return {};
}

void PublicationWorkspace::set_scroll(algo::Vec2 scroll) {
    if (valid_vec2(scroll)) {
        scroll_ = scroll;
        touch();
    }
}

void PublicationWorkspace::set_canvas_origin(algo::Vec2 canvas_origin) {
    if (valid_vec2(canvas_origin)) {
        canvas_origin_ = canvas_origin;
        touch();
    }
}

void PublicationWorkspace::set_show_pages(bool show_pages) {
    show_pages_ = show_pages;
    touch();
}

void PublicationWorkspace::set_show_artboards(bool show_artboards) {
    show_artboards_ = show_artboards;
    touch();
}

void PublicationWorkspace::set_show_bleed(bool show_bleed) {
    show_bleed_ = show_bleed;
    touch();
}

void PublicationWorkspace::set_show_safe_area(bool show_safe_area) {
    show_safe_area_ = show_safe_area;
    touch();
}

void PublicationWorkspace::set_show_rulers(bool show_rulers) {
    show_rulers_ = show_rulers;
    touch();
}

void PublicationWorkspace::set_show_guides(bool show_guides) {
    show_guides_ = show_guides;
    touch();
}

void PublicationWorkspace::set_snap_to_grid(bool snap_to_grid) {
    snap_to_grid_ = snap_to_grid;
    touch();
}

void PublicationWorkspace::set_isolate_active_surface(bool isolate_active_surface) {
    isolate_active_surface_ = isolate_active_surface;
    touch();
}

void PublicationWorkspace::reset_view() {
    zoom_ = 1.0f;
    scroll_ = {0.0f, 0.0f};
    canvas_origin_ = {0.0f, 0.0f};
    touch();
}

void PublicationWorkspace::set_lifecycle_route(node::ObjectLifecycleRoute route) {
    route_ = std::move(route);
    touch();
}

void PublicationWorkspace::inherit_lifecycle_route(const node::ObjectLifecycleRoute& fallback_route) {
    route_ = route_.inherit_missing(fallback_route);
    touch();
}

void PublicationWorkspace::set_approval_state(effects::ApprovalState approval_state) {
    approval_state_ = approval_state;
    touch();
}

Result<void> PublicationWorkspace::set_delivery_state(PublicationDeliveryState delivery_state) {
    if (!valid_delivery_state(delivery_state)) {
        return Status::invalid_argument("invalid publication workspace delivery state",
                                        kPublicationModelDomain);
    }
    delivery_state_ = delivery_state;
    touch();
    return {};
}

Result<void> PublicationWorkspace::attach_approval_ticket(const StableId& ticket_id) {
    if (ticket_id.is_nil()) {
        return Status::invalid_argument("publication workspace approval ticket id must not be nil",
                                        kPublicationModelDomain);
    }
    append_id(approval_ticket_ids_, ticket_id);
    touch();
    return {};
}

void PublicationWorkspace::clear_template_binding() {
    template_source_id_ = {};
    template_managed_ = false;
    touch();
}

Result<void> PublicationWorkspace::validate() const {
    if (name_.empty()) {
        return Status::invalid_argument("publication workspace name must not be empty",
                                        kPublicationModelDomain);
    }
    if (!valid_workspace_mode(mode_)) {
        return Status::invalid_argument("invalid publication workspace mode",
                                        kPublicationModelDomain);
    }
    if (!finite(zoom_) || zoom_ <= 0.0f || !valid_vec2(scroll_) || !valid_vec2(canvas_origin_)) {
        return Status::invalid_argument("publication workspace view state must be finite",
                                        kPublicationModelDomain);
    }
    HOLA_TRY(validate_baseline_grid(baseline_grid_));
    if (!valid_delivery_state(delivery_state_)) {
        return Status::invalid_argument("invalid publication workspace delivery state",
                                        kPublicationModelDomain);
    }
    HOLA_TRY(route_.validate());
    return {};
}

PublicationWorkspaceSpec PublicationWorkspace::snapshot() const {
    PublicationWorkspaceSpec spec;
    spec.name = name_;
    spec.mode = mode_;
    spec.active_surface = active_surface_;
    spec.open_surfaces = open_surfaces_;
    spec.rule_grids = rule_grids_;
    spec.guides = guides_;
    spec.baseline_grid = baseline_grid_;
    spec.zoom = zoom_;
    spec.scroll = scroll_;
    spec.canvas_origin = canvas_origin_;
    spec.show_pages = show_pages_;
    spec.show_artboards = show_artboards_;
    spec.show_bleed = show_bleed_;
    spec.show_safe_area = show_safe_area_;
    spec.show_rulers = show_rulers_;
    spec.show_guides = show_guides_;
    spec.snap_to_grid = snap_to_grid_;
    spec.isolate_active_surface = isolate_active_surface_;
    spec.lifecycle_route = route_;
    spec.approval_state = approval_state_;
    spec.delivery_state = delivery_state_;
    return spec;
}

// Document

i64 PublicationDocument::now_us() {
    return publication_now_us();
}

PublicationDocument::PublicationDocument() : PublicationDocument(PublicationDocumentSpec{}) {}

PublicationDocument::PublicationDocument(const PublicationDocumentSpec& spec)
    : id_(PublicationDocumentId::generate()),
      name_(spec.name),
      role_(spec.role),
      project_id_(spec.project_id),
      unit_(spec.unit),
      template_governance_(spec.template_governance),
      output_mark_policy_(spec.output_mark_policy),
      governance_(spec.governance),
      workspace_(std::make_shared<PublicationWorkspace>()),
      created_at_us_(now_us()),
      modified_at_us_(created_at_us_),
      version_boundary_(node::make_initial_version("publication document")),
      route_(spec.lifecycle_route),
      approval_state_(spec.approval_state),
      delivery_state_(spec.delivery_state) {
    version_ = version_boundary_.revision;
    if (!project_id_.is_nil() && !route_.has_project_binding()) {
        route_.project = node::make_internal_anchor(node::ObjectKind::Project, project_id_.raw());
    }
    ensure_workspace();
    synchronize_surface_routes();
    rebind_child_change_relays();
}

PublicationDocument::~PublicationDocument() {
    clear_child_change_relays();
}

void PublicationDocument::touch() {
    modified_at_us_ = now_us();
    ++version_;
    changed.emit();
}

i32 PublicationDocument::page_count() const {
    return static_cast<i32>(pages_.size());
}

i32 PublicationDocument::artboard_count() const {
    return static_cast<i32>(artboards_.size());
}

Result<void> PublicationDocument::fork_version(std::string_view label) {
    auto next = node::make_next_version(version_boundary_, label);
    archived_versions_.push_back(version_boundary_);
    version_boundary_ = std::move(next);
    version_ = version_boundary_.revision;
    modified_at_us_ = now_us();
    changed.emit();
    return {};
}

Result<void> PublicationDocument::set_name(std::string name) {
    if (name.empty()) {
        return Status::invalid_argument("publication document name must not be empty",
                                        kPublicationModelDomain);
    }
    name_ = std::move(name);
    touch();
    return {};
}

void PublicationDocument::set_role(PublicationDocumentRole role) {
    if (role_ != role) {
        role_ = role;
        touch();
    }
}

void PublicationDocument::set_project_id(ProjectId project_id) {
    project_id_ = project_id;
    if (!project_id_.is_nil()) {
        route_.project = node::make_internal_anchor(node::ObjectKind::Project, project_id_.raw());
    }
    synchronize_surface_routes();
    touch();
}

void PublicationDocument::set_unit(geo::LayoutUnit unit) {
    unit_ = unit;
    touch();
}

Result<void> PublicationDocument::set_output_mark_policy(PublicationOutputMarkPolicy policy) {
    HOLA_TRY(validate_crop_mark_spec(policy.crop_mark_spec));
    output_mark_policy_ = policy;
    touch();
    return {};
}

void PublicationDocument::set_governance(PublicationGovernanceRules governance) {
    governance_ = governance;
    touch();
}

void PublicationDocument::set_lifecycle_route(node::ObjectLifecycleRoute route) {
    route_ = std::move(route);
    synchronize_surface_routes();
    touch();
}

void PublicationDocument::set_approval_state(effects::ApprovalState approval_state) {
    approval_state_ = approval_state;
    touch();
}

Result<void> PublicationDocument::set_delivery_state(PublicationDeliveryState delivery_state) {
    if (!valid_delivery_state(delivery_state)) {
        return Status::invalid_argument("invalid publication document delivery state",
                                        kPublicationModelDomain);
    }
    delivery_state_ = delivery_state;
    touch();
    return {};
}

Result<void> PublicationDocument::attach_approval_ticket(const StableId& ticket_id) {
    if (ticket_id.is_nil()) {
        return Status::invalid_argument("publication document approval ticket id must not be nil",
                                        kPublicationModelDomain);
    }
    append_id(approval_ticket_ids_, ticket_id);
    touch();
    return {};
}

Result<void> PublicationDocument::set_workspace(std::shared_ptr<PublicationWorkspace> workspace) {
    if (!workspace) {
        return Status::invalid_argument("publication document workspace must not be null",
                                        kPublicationModelDomain);
    }
    workspace_ = std::move(workspace);
    ensure_workspace();
    prune_workspace_surface_refs();
    rebind_child_change_relays();
    workspace_changed.emit(workspace_.get());
    touch();
    return {};
}

Result<std::shared_ptr<PublicationPage>> PublicationDocument::add_page(const PublicationPageSpec& spec) {
    auto page = std::make_shared<PublicationPage>(spec);
    HOLA_TRY(insert_page(page_count(), page));
    return page;
}

Result<std::shared_ptr<PublicationArtboard>> PublicationDocument::add_artboard(
    const PublicationArtboardSpec& spec) {
    auto artboard = std::make_shared<PublicationArtboard>(spec);
    HOLA_TRY(insert_artboard(artboard_count(), artboard));
    return artboard;
}

Result<void> PublicationDocument::insert_page(i32 index, std::shared_ptr<PublicationPage> page) {
    if (!page) {
        return Status::invalid_argument("publication page must not be null", kPublicationModelDomain);
    }
    if (index < 0 || index > page_count()) {
        return Status::invalid_argument("publication page insertion index is out of range",
                                        kPublicationModelDomain);
    }
    if (!page->document_id().is_nil() && page->document_id() != id_.raw()) {
        return Status::failed_precondition("publication page already belongs to another document",
                                           kPublicationModelDomain);
    }
    if (find_page(page->id())) {
        return Status::already_exists("publication page id already exists in document",
                                      kPublicationModelDomain);
    }
    HOLA_TRY(page->validate());
    assign_page_document(page);
    pages_.insert(pages_.begin() + index, page);
    prune_workspace_surface_refs();
    rebind_child_change_relays();
    page_added.emit(page.get());
    touch();
    return {};
}

Result<void> PublicationDocument::insert_artboard(i32 index,
                                                  std::shared_ptr<PublicationArtboard> artboard) {
    if (!artboard) {
        return Status::invalid_argument("publication artboard must not be null",
                                        kPublicationModelDomain);
    }
    if (index < 0 || index > artboard_count()) {
        return Status::invalid_argument("publication artboard insertion index is out of range",
                                        kPublicationModelDomain);
    }
    if (!artboard->document_id().is_nil() && artboard->document_id() != id_.raw()) {
        return Status::failed_precondition("publication artboard already belongs to another document",
                                           kPublicationModelDomain);
    }
    if (find_artboard(artboard->id())) {
        return Status::already_exists("publication artboard id already exists in document",
                                      kPublicationModelDomain);
    }
    HOLA_TRY(artboard->validate());
    assign_artboard_document(artboard);
    artboards_.insert(artboards_.begin() + index, artboard);
    prune_workspace_surface_refs();
    rebind_child_change_relays();
    artboard_added.emit(artboard.get());
    touch();
    return {};
}

Result<void> PublicationDocument::remove_page(PublicationPageId page_id) {
    const auto it = std::find_if(pages_.begin(), pages_.end(), [&](const auto& page) {
        return page && page->id() == page_id;
    });
    if (it == pages_.end()) {
        return Status::not_found("publication page not found", kPublicationModelDomain);
    }
    auto removed = *it;
    pages_.erase(it);
    for (auto& artboard : artboards_) {
        if (artboard && artboard->linked_page_id() == page_id.raw()) {
            artboard->set_linked_page_id({});
        }
    }
    if (workspace_) {
        workspace_->close_surface(page_id.raw());
    }
    removed->set_document_id({});
    rebind_child_change_relays();
    page_removed.emit(removed.get());
    touch();
    return {};
}

Result<void> PublicationDocument::remove_artboard(PublicationArtboardId artboard_id) {
    const auto it = std::find_if(artboards_.begin(), artboards_.end(), [&](const auto& artboard) {
        return artboard && artboard->id() == artboard_id;
    });
    if (it == artboards_.end()) {
        return Status::not_found("publication artboard not found", kPublicationModelDomain);
    }
    auto removed = *it;
    artboards_.erase(it);
    if (workspace_) {
        workspace_->close_surface(artboard_id.raw());
    }
    removed->set_document_id({});
    rebind_child_change_relays();
    artboard_removed.emit(removed.get());
    touch();
    return {};
}

Result<void> PublicationDocument::move_page(i32 from_index, i32 to_index) {
    if (from_index < 0 || from_index >= page_count() || to_index < 0 || to_index >= page_count()) {
        return Status::invalid_argument("publication page move index is out of range",
                                        kPublicationModelDomain);
    }
    if (from_index == to_index) {
        return {};
    }
    auto page = pages_[from_index];
    pages_.erase(pages_.begin() + from_index);
    pages_.insert(pages_.begin() + to_index, page);
    touch();
    return {};
}

Result<void> PublicationDocument::move_artboard(i32 from_index, i32 to_index) {
    if (from_index < 0 || from_index >= artboard_count() || to_index < 0 ||
        to_index >= artboard_count()) {
        return Status::invalid_argument("publication artboard move index is out of range",
                                        kPublicationModelDomain);
    }
    if (from_index == to_index) {
        return {};
    }
    auto artboard = artboards_[from_index];
    artboards_.erase(artboards_.begin() + from_index);
    artboards_.insert(artboards_.begin() + to_index, artboard);
    touch();
    return {};
}

std::shared_ptr<PublicationPage> PublicationDocument::page_at(i32 index) const {
    return index < 0 || index >= page_count() ? std::shared_ptr<PublicationPage>{} : pages_[index];
}

std::shared_ptr<PublicationArtboard> PublicationDocument::artboard_at(i32 index) const {
    return index < 0 || index >= artboard_count() ? std::shared_ptr<PublicationArtboard>{}
                                                  : artboards_[index];
}

std::shared_ptr<PublicationPage> PublicationDocument::find_page(PublicationPageId page_id) const {
    const auto it = std::find_if(pages_.begin(), pages_.end(), [&](const auto& page) {
        return page && page->id() == page_id;
    });
    return it == pages_.end() ? std::shared_ptr<PublicationPage>{} : *it;
}

std::shared_ptr<PublicationPage> PublicationDocument::find_page_by_number(i32 page_number,
                                                                          i32 section_index) const {
    const auto it = std::find_if(pages_.begin(), pages_.end(), [&](const auto& page) {
        return page && page->page_number() == page_number &&
               (section_index < 0 || page->section_index() == section_index);
    });
    return it == pages_.end() ? std::shared_ptr<PublicationPage>{} : *it;
}

std::vector<std::shared_ptr<PublicationPage>> PublicationDocument::pages_in_section(
    i32 section_index) const {
    std::vector<std::shared_ptr<PublicationPage>> result;
    for (const auto& page : pages_) {
        if (page && page->section_index() == section_index) {
            result.push_back(page);
        }
    }
    return result;
}

std::shared_ptr<PublicationArtboard> PublicationDocument::find_artboard(
    PublicationArtboardId artboard_id) const {
    const auto it = std::find_if(artboards_.begin(), artboards_.end(), [&](const auto& artboard) {
        return artboard && artboard->id() == artboard_id;
    });
    return it == artboards_.end() ? std::shared_ptr<PublicationArtboard>{} : *it;
}

std::shared_ptr<PublicationArtboard> PublicationDocument::find_artboard_by_order(i32 order) const {
    const auto it = std::find_if(artboards_.begin(), artboards_.end(), [&](const auto& artboard) {
        return artboard && artboard->order() == order;
    });
    return it == artboards_.end() ? std::shared_ptr<PublicationArtboard>{} : *it;
}

Result<std::vector<std::shared_ptr<PublicationArtboard>>> PublicationDocument::linked_artboards(
    PublicationPageId page_id) const {
    if (!find_page(page_id)) {
        return Status::not_found("publication linked page not found", kPublicationModelDomain);
    }
    std::vector<std::shared_ptr<PublicationArtboard>> result;
    for (const auto& artboard : artboards_) {
        if (artboard && artboard->linked_page_id() == page_id.raw()) {
            result.push_back(artboard);
        }
    }
    return result;
}

PublicationSurfaceRef PublicationDocument::find_surface_ref(StableId surface_id) const {
    if (find_page(PublicationPageId(surface_id))) {
        return PublicationSurfaceRef::from_page(PublicationPageId(surface_id));
    }
    if (find_artboard(PublicationArtboardId(surface_id))) {
        return PublicationSurfaceRef::from_artboard(PublicationArtboardId(surface_id));
    }
    return {};
}

Result<PublicationSurfaceDescriptor> PublicationDocument::surface_descriptor(
    PublicationSurfaceRef surface) const {
    if (!surface.is_valid() || !valid_surface_kind(surface.kind)) {
        return Status::invalid_argument("publication surface reference is invalid",
                                        kPublicationModelDomain);
    }
    PublicationSurfaceDescriptor descriptor;
    descriptor.surface = surface;
    descriptor.document_id = id_;
    if (surface.kind == PublicationSurfaceKind::Page) {
        auto page = find_page(PublicationPageId(surface.id));
        if (!page) {
            return Status::not_found("publication page surface not found", kPublicationModelDomain);
        }
        descriptor.name = page->name();
        descriptor.bounds = page->bounds();
        descriptor.template_source_id = page->template_source_id();
        descriptor.page_role = page->role();
        descriptor.page_number = page->page_number();
        descriptor.section_index = page->section_index();
        descriptor.facing_page = page->facing_page();
        descriptor.visible = page->visible();
        descriptor.locked = page->locked();
        descriptor.template_managed = page->template_managed();
        descriptor.geometry_locked = page->geometry_locked();
        descriptor.bleed_locked = page->bleed_locked();
        descriptor.safe_area_locked = page->safe_area_locked();
        descriptor.name_locked = page->name_locked();
        descriptor.lifecycle_route = page->lifecycle_route();
        descriptor.approval_state = page->approval_state();
        descriptor.delivery_state = page->delivery_state();
        return descriptor;
    }

    auto artboard = find_artboard(PublicationArtboardId(surface.id));
    if (!artboard) {
        return Status::not_found("publication artboard surface not found", kPublicationModelDomain);
    }
    descriptor.name = artboard->name();
    descriptor.bounds = artboard->bounds();
    descriptor.template_source_id = artboard->template_source_id();
    descriptor.linked_page_id = PublicationPageId(artboard->linked_page_id());
    descriptor.artboard_order = artboard->order();
    descriptor.clip_content = artboard->clip_content();
    descriptor.visible = artboard->visible();
    descriptor.locked = artboard->locked();
    descriptor.template_managed = artboard->template_managed();
    descriptor.geometry_locked = artboard->geometry_locked();
    descriptor.bleed_locked = artboard->bleed_locked();
    descriptor.safe_area_locked = artboard->safe_area_locked();
    descriptor.name_locked = artboard->name_locked();
    descriptor.lifecycle_route = artboard->lifecycle_route();
    descriptor.approval_state = artboard->approval_state();
    descriptor.delivery_state = artboard->delivery_state();
    return descriptor;
}

std::vector<PublicationSurfaceRef> PublicationDocument::document_surfaces() const {
    std::vector<PublicationSurfaceRef> surfaces;
    surfaces.reserve(pages_.size() + artboards_.size());
    for (const auto& page : pages_) {
        if (page) {
            surfaces.push_back(PublicationSurfaceRef::from_page(page->id()));
        }
    }
    for (const auto& artboard : artboards_) {
        if (artboard) {
            surfaces.push_back(PublicationSurfaceRef::from_artboard(artboard->id()));
        }
    }
    return surfaces;
}

std::vector<PublicationSurfaceDescriptor> PublicationDocument::document_surface_descriptors() const {
    std::vector<PublicationSurfaceDescriptor> descriptors;
    for (const auto& surface : document_surfaces()) {
        auto descriptor = surface_descriptor(surface);
        if (descriptor.ok()) {
            descriptors.push_back(std::move(descriptor.value()));
        }
    }
    return descriptors;
}

Result<PublicationSurfaceRef> PublicationDocument::workspace_visible_active_surface() const {
    if (!workspace_) {
        return Status::failed_precondition("publication document has no workspace",
                                           kPublicationModelDomain);
    }
    const auto visible = workspace_visible_surfaces();
    if (!visible.ok()) {
        return visible.error();
    }
    if (workspace_->active_surface().is_valid()) {
        const auto& active = workspace_->active_surface();
        if (std::find(visible.value().begin(), visible.value().end(), active) != visible.value().end()) {
            return active;
        }
    }
    if (visible.value().empty()) {
        return Status::not_found("publication workspace has no visible surfaces",
                                 kPublicationModelDomain);
    }
    return visible.value().front();
}

Result<PublicationSurfaceDescriptor> PublicationDocument::workspace_visible_active_surface_descriptor()
    const {
    auto surface = workspace_visible_active_surface();
    if (!surface.ok()) {
        return surface.error();
    }
    return surface_descriptor(surface.value());
}

Result<std::vector<PublicationSurfaceRef>> PublicationDocument::workspace_visible_surfaces() const {
    if (!workspace_) {
        return Status::failed_precondition("publication document has no workspace",
                                           kPublicationModelDomain);
    }

    std::vector<PublicationSurfaceRef> base =
        workspace_->open_surfaces().empty() ? document_surfaces() : workspace_->open_surfaces();
    std::vector<PublicationSurfaceRef> visible;
    for (const auto& surface : base) {
        auto descriptor = surface_descriptor(surface);
        if (!descriptor.ok()) {
            continue;
        }
        if (surface.kind == PublicationSurfaceKind::Page && !workspace_->show_pages()) {
            continue;
        }
        if (surface.kind == PublicationSurfaceKind::Artboard && !workspace_->show_artboards()) {
            continue;
        }
        if (!descriptor.value().visible) {
            continue;
        }
        if (workspace_->isolate_active_surface() && workspace_->active_surface().is_valid() &&
            surface != workspace_->active_surface()) {
            continue;
        }
        visible.push_back(surface);
    }
    return visible;
}

Result<std::vector<PublicationSurfaceDescriptor>>
PublicationDocument::workspace_visible_surface_descriptors() const {
    auto surfaces = workspace_visible_surfaces();
    if (!surfaces.ok()) {
        return surfaces.error();
    }
    std::vector<PublicationSurfaceDescriptor> descriptors;
    for (const auto& surface : surfaces.value()) {
        auto descriptor = surface_descriptor(surface);
        if (descriptor.ok()) {
            descriptors.push_back(std::move(descriptor.value()));
        }
    }
    return descriptors;
}

Result<geo::LayoutRect> PublicationDocument::workspace_visible_extent(
    geo::LayoutSurfaceArea area) const {
    auto descriptors = workspace_visible_surface_descriptors();
    if (!descriptors.ok()) {
        return descriptors.error();
    }
    std::vector<geo::LayoutRect> rects;
    for (const auto& descriptor : descriptors.value()) {
        rects.push_back(rect_for_area(descriptor.bounds, area));
    }
    return geo::content_extent(rects);
}

Result<geo::LayoutBounds> PublicationDocument::surface_bounds(PublicationSurfaceRef surface) const {
    auto descriptor = surface_descriptor(surface);
    if (!descriptor.ok()) {
        return descriptor.error();
    }
    return descriptor.value().bounds;
}

Result<geo::LayoutRect> PublicationDocument::surface_rect(PublicationSurfaceRef surface,
                                                          geo::LayoutSurfaceArea area) const {
    auto bounds = surface_bounds(surface);
    if (!bounds.ok()) {
        return bounds.error();
    }
    return rect_for_area(bounds.value(), area);
}

Result<geo::LayoutBounds> PublicationDocument::workspace_active_surface_bounds() const {
    auto surface = workspace_visible_active_surface();
    if (!surface.ok()) {
        return surface.error();
    }
    return surface_bounds(surface.value());
}

Result<geo::LayoutRect> PublicationDocument::workspace_active_surface_rect(
    geo::LayoutSurfaceArea area) const {
    auto surface = workspace_visible_active_surface();
    if (!surface.ok()) {
        return surface.error();
    }
    return surface_rect(surface.value(), area);
}

Result<std::vector<PublicationLineSegment>> PublicationDocument::surface_bleed_outline_lines(
    PublicationSurfaceRef surface) const {
    auto rect = surface_rect(surface, geo::LayoutSurfaceArea::BleedBox);
    if (!rect.ok()) {
        return rect.error();
    }
    return rect_outline(rect.value());
}

Result<std::vector<PublicationLineSegment>> PublicationDocument::surface_safe_area_outline_lines(
    PublicationSurfaceRef surface) const {
    auto rect = surface_rect(surface, geo::LayoutSurfaceArea::SafeBox);
    if (!rect.ok()) {
        return rect.error();
    }
    return rect_outline(rect.value());
}

Result<std::vector<PublicationLineSegment>> PublicationDocument::surface_crop_mark_lines(
    PublicationSurfaceRef surface,
    PublicationCropMarkSpec spec,
    const geo::LayoutUnitContext& context) const {
    HOLA_TRY(validate_crop_mark_spec(spec));
    auto rect = surface_rect(surface, geo::LayoutSurfaceArea::TrimBox);
    if (!rect.ok()) {
        return rect.error();
    }
    std::vector<PublicationLineSegment> lines;
    append_crop_marks_for_rect(lines, rect.value(), spec, context, unit_);
    return lines;
}

Result<std::vector<PublicationLineSegment>> PublicationDocument::workspace_bleed_outline_lines(
    PublicationSurfaceRef surface) const {
    if (workspace_ && !workspace_->show_bleed()) {
        return std::vector<PublicationLineSegment>{};
    }
    return surface_bleed_outline_lines(surface);
}

Result<std::vector<PublicationLineSegment>> PublicationDocument::workspace_safe_area_outline_lines(
    PublicationSurfaceRef surface) const {
    if (workspace_ && !workspace_->show_safe_area()) {
        return std::vector<PublicationLineSegment>{};
    }
    return surface_safe_area_outline_lines(surface);
}

Result<std::vector<PublicationLineSegment>> PublicationDocument::workspace_crop_mark_lines(
    PublicationSurfaceRef surface,
    PublicationCropMarkSpec spec,
    const geo::LayoutUnitContext& context) const {
    return surface_crop_mark_lines(surface, spec, context);
}

Result<std::vector<PublicationLineSegment>>
PublicationDocument::workspace_active_bleed_outline_lines() const {
    auto surface = workspace_visible_active_surface();
    if (!surface.ok()) {
        return surface.error();
    }
    return workspace_bleed_outline_lines(surface.value());
}

Result<std::vector<PublicationLineSegment>>
PublicationDocument::workspace_active_safe_area_outline_lines() const {
    auto surface = workspace_visible_active_surface();
    if (!surface.ok()) {
        return surface.error();
    }
    return workspace_safe_area_outline_lines(surface.value());
}

Result<std::vector<PublicationLineSegment>> PublicationDocument::workspace_active_crop_mark_lines(
    PublicationCropMarkSpec spec,
    const geo::LayoutUnitContext& context) const {
    auto surface = workspace_visible_active_surface();
    if (!surface.ok()) {
        return surface.error();
    }
    return workspace_crop_mark_lines(surface.value(), spec, context);
}

Result<std::vector<PublicationLineSegment>>
PublicationDocument::surface_output_mark_bleed_outline_lines(PublicationSurfaceRef surface) const {
    if (!output_mark_policy_.bleed_outline_enabled) {
        return std::vector<PublicationLineSegment>{};
    }
    return surface_bleed_outline_lines(surface);
}

Result<std::vector<PublicationLineSegment>>
PublicationDocument::surface_output_mark_crop_mark_lines(
    PublicationSurfaceRef surface,
    const geo::LayoutUnitContext& context) const {
    if (!output_mark_policy_.crop_marks_enabled) {
        return std::vector<PublicationLineSegment>{};
    }
    return surface_crop_mark_lines(surface, output_mark_policy_.crop_mark_spec, context);
}

Result<std::vector<PublicationLineSegment>>
PublicationDocument::workspace_output_mark_bleed_outline_lines(PublicationSurfaceRef surface) const {
    if (workspace_ && !workspace_->show_bleed()) {
        return std::vector<PublicationLineSegment>{};
    }
    return surface_output_mark_bleed_outline_lines(surface);
}

Result<std::vector<PublicationLineSegment>>
PublicationDocument::workspace_output_mark_crop_mark_lines(
    PublicationSurfaceRef surface,
    const geo::LayoutUnitContext& context) const {
    return surface_output_mark_crop_mark_lines(surface, context);
}

Result<std::vector<PublicationLineSegment>>
PublicationDocument::workspace_active_output_mark_bleed_outline_lines() const {
    auto surface = workspace_visible_active_surface();
    if (!surface.ok()) {
        return surface.error();
    }
    return workspace_output_mark_bleed_outline_lines(surface.value());
}

Result<std::vector<PublicationLineSegment>>
PublicationDocument::workspace_active_output_mark_crop_mark_lines(
    const geo::LayoutUnitContext& context) const {
    auto surface = workspace_visible_active_surface();
    if (!surface.ok()) {
        return surface.error();
    }
    return workspace_output_mark_crop_mark_lines(surface.value(), context);
}

Result<std::vector<geo::LayoutRuleGridLine>> PublicationDocument::workspace_rule_grid_lines(
    PublicationSurfaceRef surface,
    geo::LayoutSurfaceArea area,
    const geo::LayoutUnitContext& context) const {
    if (!workspace_ || !workspace_->show_rulers()) {
        return std::vector<geo::LayoutRuleGridLine>{};
    }
    auto rect = surface_rect(surface, area);
    if (!rect.ok()) {
        return rect.error();
    }
    auto resolved_context = context;
    resolved_context.surface_unit = unit_;
    return geo::build_layout_rule_grid_lines(rect.value(), workspace_->rule_grids(), resolved_context);
}

Result<geo::Path> PublicationDocument::workspace_rule_grid_path(
    PublicationSurfaceRef surface,
    geo::LayoutSurfaceArea area,
    const geo::LayoutUnitContext& context) const {
    if (!workspace_ || !workspace_->show_rulers()) {
        return geo::Path{};
    }
    auto rect = surface_rect(surface, area);
    if (!rect.ok()) {
        return rect.error();
    }
    auto resolved_context = context;
    resolved_context.surface_unit = unit_;
    return geo::build_layout_rule_grid_path(rect.value(), workspace_->rule_grids(), resolved_context);
}

Result<std::vector<geo::LayoutRuleGridLine>>
PublicationDocument::workspace_active_rule_grid_lines(
    geo::LayoutSurfaceArea area,
    const geo::LayoutUnitContext& context) const {
    auto surface = workspace_visible_active_surface();
    if (!surface.ok()) {
        return surface.error();
    }
    return workspace_rule_grid_lines(surface.value(), area, context);
}

Result<geo::Path> PublicationDocument::workspace_active_rule_grid_path(
    geo::LayoutSurfaceArea area,
    const geo::LayoutUnitContext& context) const {
    auto surface = workspace_visible_active_surface();
    if (!surface.ok()) {
        return surface.error();
    }
    return workspace_rule_grid_path(surface.value(), area, context);
}

Result<std::vector<geo::LayoutGuideLine>> PublicationDocument::workspace_guide_lines(
    PublicationSurfaceRef surface,
    geo::LayoutSurfaceArea area,
    const geo::LayoutUnitContext& context) const {
    if (!workspace_ || !workspace_->show_guides()) {
        return std::vector<geo::LayoutGuideLine>{};
    }
    auto rect = surface_rect(surface, area);
    if (!rect.ok()) {
        return rect.error();
    }
    auto resolved_context = context;
    resolved_context.surface_unit = unit_;
    return geo::build_layout_guide_lines(rect.value(), workspace_->guides(), resolved_context);
}

Result<geo::Path> PublicationDocument::workspace_guide_path(
    PublicationSurfaceRef surface,
    geo::LayoutSurfaceArea area,
    const geo::LayoutUnitContext& context) const {
    if (!workspace_ || !workspace_->show_guides()) {
        return geo::Path{};
    }
    auto rect = surface_rect(surface, area);
    if (!rect.ok()) {
        return rect.error();
    }
    auto resolved_context = context;
    resolved_context.surface_unit = unit_;
    return geo::build_layout_guide_path(rect.value(), workspace_->guides(), resolved_context);
}

Result<std::vector<geo::LayoutGuideLine>> PublicationDocument::workspace_active_guide_lines(
    geo::LayoutSurfaceArea area,
    const geo::LayoutUnitContext& context) const {
    auto surface = workspace_visible_active_surface();
    if (!surface.ok()) {
        return surface.error();
    }
    return workspace_guide_lines(surface.value(), area, context);
}

Result<geo::Path> PublicationDocument::workspace_active_guide_path(
    geo::LayoutSurfaceArea area,
    const geo::LayoutUnitContext& context) const {
    auto surface = workspace_visible_active_surface();
    if (!surface.ok()) {
        return surface.error();
    }
    return workspace_guide_path(surface.value(), area, context);
}

Result<std::vector<PublicationBaselineGridLine>> PublicationDocument::workspace_baseline_grid_lines(
    PublicationSurfaceRef surface,
    geo::LayoutSurfaceArea area,
    const geo::LayoutUnitContext& context) const {
    if (!workspace_ || !workspace_->baseline_grid().enabled) {
        return std::vector<PublicationBaselineGridLine>{};
    }
    HOLA_TRY(validate_baseline_grid(workspace_->baseline_grid()));
    auto rect = surface_rect(surface, area);
    if (!rect.ok()) {
        return rect.error();
    }
    auto resolved_context = context;
    resolved_context.surface_unit = unit_;
    const f32 spacing = geo::convert_layout_units(workspace_->baseline_grid().spacing,
                                                  workspace_->baseline_grid().unit,
                                                  unit_,
                                                  resolved_context);
    const f32 offset = geo::convert_layout_units(workspace_->baseline_grid().offset,
                                                 workspace_->baseline_grid().unit,
                                                 unit_,
                                                 resolved_context);
    if (spacing <= 0.0f) {
        return Status::invalid_argument("publication baseline spacing resolves to zero",
                                        kPublicationModelDomain);
    }
    std::vector<PublicationBaselineGridLine> lines;
    i32 line_index = 0;
    for (f32 y = rect.value().top() + offset; y <= rect.value().bottom() + kEpsilon;
         y += spacing, ++line_index) {
        if (y < rect.value().top() - kEpsilon) {
            continue;
        }
        PublicationBaselineGridLine line;
        line.position = y;
        line.line_index = line_index;
        const i32 major_every = workspace_->baseline_grid().major_every;
        line.major = major_every > 0 && (line_index % major_every) == 0;
        lines.push_back(line);
    }
    return lines;
}

Result<std::vector<PublicationBaselineGridLine>>
PublicationDocument::workspace_active_baseline_grid_lines(
    geo::LayoutSurfaceArea area,
    const geo::LayoutUnitContext& context) const {
    auto surface = workspace_visible_active_surface();
    if (!surface.ok()) {
        return surface.error();
    }
    return workspace_baseline_grid_lines(surface.value(), area, context);
}

Result<geo::LayoutSnapResult> PublicationDocument::snap_workspace_point(
    algo::Vec2 point,
    PublicationSurfaceRef surface,
    geo::LayoutSurfaceArea area,
    const geo::LayoutSnapOptions& options,
    const geo::LayoutUnitContext& context) const {
    if (!workspace_ || !workspace_->snap_to_grid()) {
        geo::LayoutSnapResult result;
        result.original_point = point;
        result.snapped_point = point;
        return result;
    }
    auto rect = surface_rect(surface, area);
    if (!rect.ok()) {
        return rect.error();
    }
    auto resolved_context = context;
    resolved_context.surface_unit = unit_;
    return geo::snap_layout_point(point,
                                  rect.value(),
                                  workspace_->rule_grids(),
                                  workspace_->guides(),
                                  options,
                                  resolved_context);
}

Result<geo::LayoutSnapResult> PublicationDocument::snap_active_workspace_point(
    algo::Vec2 point,
    geo::LayoutSurfaceArea area,
    const geo::LayoutSnapOptions& options,
    const geo::LayoutUnitContext& context) const {
    auto surface = workspace_visible_active_surface();
    if (!surface.ok()) {
        return surface.error();
    }
    return snap_workspace_point(point, surface.value(), area, options, context);
}

Result<std::vector<TextFlowRegion>> PublicationDocument::text_frame_regions(
    const PublicationTextFrameSpec& spec) const {
    if (!spec.is_valid()) {
        return Status::invalid_argument("publication text frame requires a surface",
                                        kPublicationModelDomain);
    }
    auto bounds = surface_bounds(spec.surface);
    if (!bounds.ok()) {
        return bounds.error();
    }
    return make_text_flow_column_regions(bounds.value(),
                                         spec.column_count,
                                         spec.column_gutter,
                                         spec.area,
                                         spec.frame_padding,
                                         spec.column_padding);
}

Result<PublicationTextFrameLayoutResult> PublicationDocument::layout_text_frame(
    std::string_view text,
    const TextStyle& style,
    const PublicationTextFrameSpec& spec,
    TextFlowOptions options,
    const geo::LayoutUnitContext&) const {
    auto regions = text_frame_regions(spec);
    if (!regions.ok()) {
        return regions.error();
    }
    if (spec.use_workspace_baseline_grid && workspace_ && workspace_->baseline_grid().enabled) {
        options.baseline_grid.enabled = true;
        options.baseline_grid.spacing = workspace_->baseline_grid().spacing;
        options.baseline_grid.offset = workspace_->baseline_grid().offset;
    }
    PublicationTextFrameLayoutResult result;
    result.surface = spec.surface;
    result.area = spec.area;
    result.regions = std::move(regions.value());
    result.layout = layout_text_flow(text, style, result.regions, options);
    return result;
}

Result<PublicationTextFrameLayoutResult> PublicationDocument::layout_rich_text_frame(
    const RichText& text,
    const PublicationTextFrameSpec& spec,
    TextFlowOptions options,
    const geo::LayoutUnitContext&) const {
    auto regions = text_frame_regions(spec);
    if (!regions.ok()) {
        return regions.error();
    }
    if (spec.use_workspace_baseline_grid && workspace_ && workspace_->baseline_grid().enabled) {
        options.baseline_grid.enabled = true;
        options.baseline_grid.spacing = workspace_->baseline_grid().spacing;
        options.baseline_grid.offset = workspace_->baseline_grid().offset;
    }
    PublicationTextFrameLayoutResult result;
    result.surface = spec.surface;
    result.area = spec.area;
    result.regions = std::move(regions.value());
    result.layout = layout_rich_text_flow(text, result.regions, options);
    return result;
}

PublicationDocumentDescriptor PublicationDocument::descriptor() const {
    PublicationDocumentDescriptor descriptor;
    descriptor.document_id = id_;
    descriptor.project_id = project_id_;
    descriptor.workspace_id = workspace_ ? workspace_->id() : PublicationWorkspaceId{};
    descriptor.name = name_;
    descriptor.role = role_;
    descriptor.unit = unit_;
    descriptor.template_governance = template_governance_;
    descriptor.output_mark_policy = output_mark_policy_;
    descriptor.governance = governance_;
    descriptor.active_surface = workspace_ ? workspace_->active_surface() : PublicationSurfaceRef{};
    descriptor.extent = document_extent();
    descriptor.lifecycle_route = route_;
    descriptor.approval_state = approval_state_;
    descriptor.delivery_state = delivery_state_;
    descriptor.page_count = page_count();
    descriptor.artboard_count = artboard_count();
    descriptor.surface_count = page_count() + artboard_count();
    descriptor.open_surface_count =
        workspace_ ? static_cast<i32>(workspace_->open_surfaces().size()) : 0;
    descriptor.workspace_available = workspace_ != nullptr;
    descriptor.template_bound = is_template_bound();
    if (workspace_) {
        descriptor.show_pages = workspace_->show_pages();
        descriptor.show_artboards = workspace_->show_artboards();
        descriptor.show_bleed = workspace_->show_bleed();
        descriptor.show_safe_area = workspace_->show_safe_area();
        descriptor.isolate_active_surface = workspace_->isolate_active_surface();
    }
    return descriptor;
}

geo::LayoutRect PublicationDocument::document_extent() const {
    std::vector<geo::LayoutRect> rects;
    for (const auto& descriptor : document_surface_descriptors()) {
        rects.push_back(descriptor.bounds.bleed_box());
    }
    return geo::content_extent(rects);
}

void PublicationDocument::renumber_pages(i32 first_page_number) {
    i32 current = std::max(1, first_page_number);
    for (const auto& page : pages_) {
        if (page) {
            (void)page->set_page_number(current++);
        }
    }
    touch();
}

Result<void> PublicationDocument::bind_template(
    const std::shared_ptr<PublicationDocument>& template_document,
    PublicationTemplateGovernance governance) {
    if (!template_document) {
        return Status::invalid_argument("publication template document must not be null",
                                        kPublicationModelDomain);
    }
    if (template_document.get() == this || template_document->id() == id_) {
        return Status::failed_precondition("publication document cannot bind itself as a template",
                                           kPublicationModelDomain);
    }
    if (role_ != PublicationDocumentRole::Formal) {
        return Status::failed_precondition("only formal publication documents can bind templates",
                                           kPublicationModelDomain);
    }
    if (template_document->role() != PublicationDocumentRole::Template) {
        return Status::failed_precondition("template source must have template document role",
                                           kPublicationModelDomain);
    }
    governance.template_document_id = template_document->id().raw();
    template_governance_ = governance;
    return refresh_template_binding(template_document);
}

Result<void> PublicationDocument::refresh_template_binding(
    const std::shared_ptr<PublicationDocument>& template_document) {
    if (!template_document) {
        return Status::invalid_argument("publication template document must not be null",
                                        kPublicationModelDomain);
    }
    if (!template_governance_.is_bound() ||
        template_governance_.template_document_id != template_document->id().raw()) {
        return Status::failed_precondition("publication document is not bound to this template",
                                           kPublicationModelDomain);
    }

    std::unordered_map<StableId, StableId, StableIdHash> page_map;
    if (template_governance_.import_pages) {
        for (const auto& template_page : template_document->pages()) {
            if (!template_page) {
                continue;
            }
            std::shared_ptr<PublicationPage> target;
            for (const auto& page : pages_) {
                if (page && page->template_source_id() == template_page->id().raw()) {
                    target = page;
                    break;
                }
            }
            if (!target) {
                target = clone_template_page(*template_page, template_governance_);
                HOLA_TRY(insert_page(page_count(), target));
            } else {
                target->apply_template_snapshot(*template_page, template_governance_);
            }
            page_map[template_page->id().raw()] = target->id().raw();
        }
    }

    if (template_governance_.import_artboards) {
        for (const auto& template_artboard : template_document->artboards()) {
            if (!template_artboard) {
                continue;
            }
            std::shared_ptr<PublicationArtboard> target;
            for (const auto& artboard : artboards_) {
                if (artboard && artboard->template_source_id() == template_artboard->id().raw()) {
                    target = artboard;
                    break;
                }
            }
            if (!target) {
                target = clone_template_artboard(*template_artboard, template_governance_);
                HOLA_TRY(insert_artboard(artboard_count(), target));
            } else {
                target->apply_template_snapshot(*template_artboard, template_governance_);
            }
            const auto map_it = page_map.find(template_artboard->linked_page_id());
            if (map_it != page_map.end()) {
                target->set_linked_page_id(map_it->second);
            }
        }
    }

    if (template_document->workspace()) {
        ensure_workspace();
        if (template_governance_.import_workspace_rule_grids_and_guides) {
            HOLA_TRY(workspace_->set_rule_grids(template_document->workspace()->rule_grids()));
            HOLA_TRY(workspace_->set_guides(template_document->workspace()->guides()));
        }
        if (template_governance_.import_workspace_baseline_grid) {
            HOLA_TRY(workspace_->set_baseline_grid(template_document->workspace()->baseline_grid()));
        }
        workspace_->template_source_id_ = template_document->workspace()->id().raw();
        workspace_->template_managed_ = true;
    }
    if (template_governance_.import_output_mark_policy) {
        output_mark_policy_ = template_document->output_mark_policy();
    }
    touch();
    return {};
}

void PublicationDocument::clear_template_binding() {
    template_governance_ = {};
    for (const auto& page : pages_) {
        if (page) {
            page->clear_template_binding();
        }
    }
    for (const auto& artboard : artboards_) {
        if (artboard) {
            artboard->clear_template_binding();
        }
    }
    if (workspace_) {
        workspace_->clear_template_binding();
    }
    touch();
}

Result<void> PublicationDocument::validate() const {
    if (name_.empty()) {
        return Status::invalid_argument("publication document name must not be empty",
                                        kPublicationModelDomain);
    }
    if (!valid_document_role(role_)) {
        return Status::invalid_argument("invalid publication document role",
                                        kPublicationModelDomain);
    }
    if (governance_.require_project_binding && project_id_.is_nil()) {
        return Status::failed_precondition("publication document requires a project binding",
                                           kPublicationModelDomain);
    }
    if (governance_.require_template_role_consistency && is_template_bound() &&
        role_ != PublicationDocumentRole::Formal) {
        return Status::failed_precondition("template-bound publication document must be formal",
                                           kPublicationModelDomain);
    }
    if (workspace_) {
        HOLA_TRY(workspace_->validate());
    }
    std::unordered_set<StableId, StableIdHash> page_ids;
    for (const auto& page : pages_) {
        if (!page) {
            return Status::invalid_argument("publication document page list contains null",
                                            kPublicationModelDomain);
        }
        HOLA_TRY(page->validate());
        if (page->document_id() != id_.raw()) {
            return Status::failed_precondition("publication page document binding mismatch",
                                               kPublicationModelDomain);
        }
        if (!page_ids.insert(page->id().raw()).second) {
            return Status::already_exists("duplicate publication page id", kPublicationModelDomain);
        }
    }
    std::unordered_set<StableId, StableIdHash> artboard_ids;
    for (const auto& artboard : artboards_) {
        if (!artboard) {
            return Status::invalid_argument("publication document artboard list contains null",
                                            kPublicationModelDomain);
        }
        HOLA_TRY(artboard->validate());
        if (artboard->document_id() != id_.raw()) {
            return Status::failed_precondition("publication artboard document binding mismatch",
                                               kPublicationModelDomain);
        }
        if (!artboard_ids.insert(artboard->id().raw()).second) {
            return Status::already_exists("duplicate publication artboard id",
                                          kPublicationModelDomain);
        }
        if (governance_.require_linked_pages_exist && !artboard->linked_page_id().is_nil() &&
            page_ids.find(artboard->linked_page_id()) == page_ids.end()) {
            return Status::failed_precondition("publication artboard links to a missing page",
                                               kPublicationModelDomain);
        }
    }
    if (!valid_delivery_state(delivery_state_)) {
        return Status::invalid_argument("invalid publication document delivery state",
                                        kPublicationModelDomain);
    }
    HOLA_TRY(validate_crop_mark_spec(output_mark_policy_.crop_mark_spec));
    HOLA_TRY(route_.validate());
    return {};
}

Result<std::string> PublicationDocument::serialize_json() const {
    std::ostringstream out;
    out << std::fixed << std::setprecision(6);
    out << "{";
    out << "\"schema\":\"hola.text.publication_document.v1\",";
    out << "\"id\":";
    write_escaped_string(out, id_.to_string());
    out << ",\"name\":";
    write_escaped_string(out, name_);
    out << ",\"role\":" << static_cast<i32>(role_);
    out << ",\"project_id\":";
    write_escaped_string(out, project_id_.to_string());
    out << ",\"unit\":" << static_cast<i32>(unit_);
    out << ",\"pages\":[";
    for (size_t i = 0; i < pages_.size(); ++i) {
        const auto& page = pages_[i];
        if (i != 0) {
            out << ",";
        }
        out << "{";
        out << "\"id\":";
        write_escaped_string(out, page->id().to_string());
        out << ",\"name\":";
        write_escaped_string(out, page->name());
        out << ",\"x\":" << page->trim_box().x << ",\"y\":" << page->trim_box().y
            << ",\"w\":" << page->trim_box().width << ",\"h\":" << page->trim_box().height;
        out << ",\"bleed\":[" << page->bleed().left << "," << page->bleed().top << ","
            << page->bleed().right << "," << page->bleed().bottom << "]";
        out << ",\"safe\":[" << page->safe_area().left << "," << page->safe_area().top << ","
            << page->safe_area().right << "," << page->safe_area().bottom << "]";
        out << ",\"role\":" << static_cast<i32>(page->role());
        out << ",\"page_number\":" << page->page_number();
        out << ",\"section_index\":" << page->section_index();
        out << "}";
    }
    out << "],\"artboards\":[";
    for (size_t i = 0; i < artboards_.size(); ++i) {
        const auto& artboard = artboards_[i];
        if (i != 0) {
            out << ",";
        }
        out << "{";
        out << "\"id\":";
        write_escaped_string(out, artboard->id().to_string());
        out << ",\"name\":";
        write_escaped_string(out, artboard->name());
        out << ",\"x\":" << artboard->frame().x << ",\"y\":" << artboard->frame().y
            << ",\"w\":" << artboard->frame().width << ",\"h\":" << artboard->frame().height;
        out << ",\"linked_page_id\":";
        write_escaped_string(out, stable_id_to_string(artboard->linked_page_id()));
        out << ",\"order\":" << artboard->order();
        out << "}";
    }
    out << "]}";
    return out.str();
}

Result<std::shared_ptr<PublicationDocument>> PublicationDocument::deserialize_json(
    std::string_view json) {
    if (json.empty()) {
        return Status::parse_error("publication document json is empty", kPublicationModelDomain);
    }
    if (json.find("hola.text.publication_document.v1") == std::string_view::npos) {
        return Status::unsupported(
            "publication document deserializer only accepts the native v1 payload",
            kPublicationModelDomain);
    }
    PublicationDocumentSpec spec;
    spec.name = "Restored Publication Document";
    auto document = std::make_shared<PublicationDocument>(spec);
    return document;
}

void PublicationDocument::assign_page_document(const std::shared_ptr<PublicationPage>& page) {
    page->document_id_ = id_.raw();
    page->inherit_lifecycle_route(route_);
}

void PublicationDocument::assign_artboard_document(
    const std::shared_ptr<PublicationArtboard>& artboard) {
    artboard->document_id_ = id_.raw();
    artboard->inherit_lifecycle_route(route_);
}

void PublicationDocument::ensure_workspace() {
    if (!workspace_) {
        workspace_ = std::make_shared<PublicationWorkspace>();
    }
    workspace_->document_id_ = id_.raw();
    workspace_->inherit_lifecycle_route(route_);
}

void PublicationDocument::prune_workspace_surface_refs() {
    if (!workspace_) {
        return;
    }
    std::vector<PublicationSurfaceRef> surfaces;
    for (const auto& surface : workspace_->open_surfaces()) {
        if (find_surface_ref(surface.id).is_valid()) {
            surfaces.push_back(surface);
        }
    }
    workspace_->set_open_surfaces(std::move(surfaces));
    if (workspace_->active_surface().is_valid() &&
        !find_surface_ref(workspace_->active_surface().id).is_valid()) {
        workspace_->clear_active_surface();
    }
}

node::ObjectLifecycleRoute PublicationDocument::normalized_route(
    node::ObjectLifecycleRoute route) const {
    if (!project_id_.is_nil() && !route.has_project_binding()) {
        route.project = node::make_internal_anchor(node::ObjectKind::Project, project_id_.raw());
    }
    return route;
}

void PublicationDocument::synchronize_surface_routes() {
    route_ = normalized_route(route_);
    if (workspace_) {
        workspace_->inherit_lifecycle_route(route_);
    }
    for (const auto& page : pages_) {
        if (page) {
            page->inherit_lifecycle_route(route_);
        }
    }
    for (const auto& artboard : artboards_) {
        if (artboard) {
            artboard->inherit_lifecycle_route(route_);
        }
    }
}

void PublicationDocument::rebind_child_change_relays() {
    clear_child_change_relays();
    for (const auto& page : pages_) {
        if (!page) {
            continue;
        }
        PageChangeRelay relay;
        relay.page = page;
        relay.connection_id = page->changed.connect([this]() { handle_child_object_changed(); });
        page_change_relays_.push_back(std::move(relay));
    }
    for (const auto& artboard : artboards_) {
        if (!artboard) {
            continue;
        }
        ArtboardChangeRelay relay;
        relay.artboard = artboard;
        relay.connection_id = artboard->changed.connect([this]() { handle_child_object_changed(); });
        artboard_change_relays_.push_back(std::move(relay));
    }
    if (workspace_) {
        workspace_relay_target_ = workspace_;
        workspace_connection_ =
            workspace_->changed.connect([this]() { handle_child_object_changed(); });
    }
}

void PublicationDocument::clear_child_change_relays() {
    for (auto& relay : page_change_relays_) {
        if (relay.page && relay.connection_id != 0) {
            relay.page->changed.disconnect(relay.connection_id);
        }
    }
    page_change_relays_.clear();
    for (auto& relay : artboard_change_relays_) {
        if (relay.artboard && relay.connection_id != 0) {
            relay.artboard->changed.disconnect(relay.connection_id);
        }
    }
    artboard_change_relays_.clear();
    if (workspace_relay_target_ && workspace_connection_ != 0) {
        workspace_relay_target_->changed.disconnect(workspace_connection_);
    }
    workspace_relay_target_.reset();
    workspace_connection_ = 0;
}

void PublicationDocument::handle_child_object_changed() {
    if (!suppress_child_change_relay_) {
        modified_at_us_ = now_us();
        ++version_;
        changed.emit();
    }
}

std::shared_ptr<PublicationPage> PublicationDocument::clone_template_page(
    const PublicationPage& source,
    const PublicationTemplateGovernance& governance) {
    auto page = source.clone(true);
    page->apply_template_snapshot(source, governance);
    return page;
}

std::shared_ptr<PublicationArtboard> PublicationDocument::clone_template_artboard(
    const PublicationArtboard& source,
    const PublicationTemplateGovernance& governance) {
    auto artboard = source.clone(true);
    artboard->apply_template_snapshot(source, governance);
    return artboard;
}

// Project database

PublicationProjectDatabase::PublicationProjectDatabase(
    IMetadataStore& metadata_store,
    std::shared_ptr<effects::ApprovalGovernanceHub> approval_hub)
    : metadata_store_(&metadata_store), approval_hub_(std::move(approval_hub)) {}

PublicationProjectDatabase::~PublicationProjectDatabase() {
    clear_document_connections();
}

Result<void> PublicationProjectDatabase::set_approval_hub(
    std::shared_ptr<effects::ApprovalGovernanceHub> approval_hub) {
    approval_hub_ = std::move(approval_hub);
    HOLA_TRY(reconcile_metadata());
    return {};
}

Status PublicationProjectDatabase::connect_document(
    const std::shared_ptr<PublicationDocument>& document) {
    if (!document) {
        return Status::invalid_argument("publication database document must not be null",
                                        kPublicationModelDomain);
    }
    if (contains(document->id()) && find_document(document->id()) != document) {
        return Status::already_exists("publication database already has a document with this id",
                                      kPublicationModelDomain);
    }
    HOLA_TRY(validate_document(document));
    documents_[document->id()] = document;
    document_connections_[document->id()] =
        document->changed.connect([this, id = document->id()]() {
            auto doc = find_document(id);
            if (doc) {
                (void)sync_document(doc);
            }
        });
    return sync_document(document);
}

Status PublicationProjectDatabase::sync_document(
    const std::shared_ptr<PublicationDocument>& document) {
    if (!document) {
        return Status::invalid_argument("publication database document must not be null",
                                        kPublicationModelDomain);
    }
    HOLA_TRY(validate_document(document));
    documents_[document->id()] = document;
    rebuild_indexes();
    return {};
}

Status PublicationProjectDatabase::disconnect_document(PublicationDocumentId document_id) {
    auto doc_it = documents_.find(document_id);
    if (doc_it == documents_.end()) {
        return Status::not_found("publication database document not found", kPublicationModelDomain);
    }
    auto conn_it = document_connections_.find(document_id);
    if (conn_it != document_connections_.end() && doc_it->second) {
        doc_it->second->changed.disconnect(conn_it->second);
    }
    document_connections_.erase(document_id);
    if (metadata_store_) {
        for (const auto& object_id : known_objects_[document_id]) {
            (void)metadata_store_->remove_all(object_id);
        }
    }
    documents_.erase(doc_it);
    known_objects_.erase(document_id);
    rebuild_indexes();
    return {};
}

bool PublicationProjectDatabase::contains(PublicationDocumentId document_id) const {
    return documents_.find(document_id) != documents_.end();
}

std::shared_ptr<PublicationDocument> PublicationProjectDatabase::find_document(
    PublicationDocumentId document_id) const {
    const auto it = documents_.find(document_id);
    return it == documents_.end() ? std::shared_ptr<PublicationDocument>{} : it->second;
}

std::shared_ptr<PublicationDocument> PublicationProjectDatabase::find_owner_document(
    StableId object_id) const {
    const auto it = indexes_.object_owner.find(object_id);
    return it == indexes_.object_owner.end() ? std::shared_ptr<PublicationDocument>{}
                                             : find_document(it->second);
}

Result<PublicationDocumentDescriptor> PublicationProjectDatabase::document_descriptor(
    PublicationDocumentId document_id) const {
    auto document = find_document(document_id);
    if (!document) {
        return Status::not_found("publication database document not found", kPublicationModelDomain);
    }
    return document->descriptor();
}

Result<PublicationObjectHandle> PublicationProjectDatabase::resolve_object(StableId object_id) const {
    auto document = find_owner_document(object_id);
    if (!document) {
        return Status::not_found("publication object is not connected to the database",
                                 kPublicationModelDomain);
    }
    if (document->id().raw() == object_id) {
        return PublicationObjectHandle{PublicationObjectKind::Document, object_id};
    }
    if (document->workspace() && document->workspace()->id().raw() == object_id) {
        return PublicationObjectHandle{PublicationObjectKind::Workspace, object_id};
    }
    if (document->find_page(PublicationPageId(object_id))) {
        return PublicationObjectHandle{PublicationObjectKind::Page, object_id};
    }
    if (document->find_artboard(PublicationArtboardId(object_id))) {
        return PublicationObjectHandle{PublicationObjectKind::Artboard, object_id};
    }
    return Status::not_found("publication object is not in its owner document",
                             kPublicationModelDomain);
}

Result<PublicationObjectSnapshot> PublicationProjectDatabase::object_snapshot(StableId object_id) const {
    auto handle = resolve_object(object_id);
    if (!handle.ok()) {
        return handle.error();
    }
    auto document = find_owner_document(object_id);
    PublicationObjectSnapshot snapshot;
    snapshot.handle = handle.value();
    snapshot.document_id = document->id();
    snapshot.project_id = document->project_id();
    snapshot.document_role = document->role();
    snapshot.lifecycle_route = document->lifecycle_route();
    snapshot.stored_approval_state = document->approval_state();
    snapshot.delivery_state = document->delivery_state();
    snapshot.approval_ticket_ids = document->approval_ticket_ids();
    snapshot.version_id = document->version_boundary().version_id;

    if (handle.value().kind == PublicationObjectKind::Workspace && document->workspace()) {
        const auto& workspace = document->workspace();
        snapshot.workspace_mode = workspace->mode();
        snapshot.active_surface = workspace->active_surface();
        snapshot.template_source_id = workspace->template_source_id();
        snapshot.lifecycle_route = workspace->lifecycle_route();
        snapshot.stored_approval_state = workspace->approval_state();
        snapshot.delivery_state = workspace->delivery_state();
        snapshot.approval_ticket_ids = workspace->approval_ticket_ids();
        snapshot.version_id = workspace->version_boundary().version_id;
    } else if (handle.value().kind == PublicationObjectKind::Page) {
        auto page = document->find_page(PublicationPageId(object_id));
        snapshot.page_role = page->role();
        snapshot.page_number = page->page_number();
        snapshot.section_index = page->section_index();
        snapshot.facing_page = page->facing_page();
        snapshot.template_source_id = page->template_source_id();
        snapshot.lifecycle_route = page->lifecycle_route();
        snapshot.stored_approval_state = page->approval_state();
        snapshot.delivery_state = page->delivery_state();
        snapshot.approval_ticket_ids = page->approval_ticket_ids();
        snapshot.version_id = page->version_boundary().version_id;
    } else if (handle.value().kind == PublicationObjectKind::Artboard) {
        auto artboard = document->find_artboard(PublicationArtboardId(object_id));
        snapshot.linked_page_id = artboard->linked_page_id();
        snapshot.artboard_order = artboard->order();
        snapshot.clip_content = artboard->clip_content();
        snapshot.template_source_id = artboard->template_source_id();
        snapshot.lifecycle_route = artboard->lifecycle_route();
        snapshot.stored_approval_state = artboard->approval_state();
        snapshot.delivery_state = artboard->delivery_state();
        snapshot.approval_ticket_ids = artboard->approval_ticket_ids();
        snapshot.version_id = artboard->version_boundary().version_id;
    }
    snapshot.resolved_approval_state = resolve_approval_state(
        snapshot.stored_approval_state,
        snapshot.approval_ticket_ids,
        object_ref_for_handle(snapshot.handle, node::make_initial_version()),
        approval_hub_);
    return snapshot;
}

Result<effects::ApprovalState> PublicationProjectDatabase::approval_state_for_object(
    StableId object_id) const {
    auto snapshot = object_snapshot(object_id);
    return snapshot.ok() ? Result<effects::ApprovalState>(snapshot.value().resolved_approval_state)
                         : Result<effects::ApprovalState>(snapshot.error());
}

Result<PublicationDeliveryState> PublicationProjectDatabase::delivery_state_for_object(
    StableId object_id) const {
    auto snapshot = object_snapshot(object_id);
    return snapshot.ok() ? Result<PublicationDeliveryState>(snapshot.value().delivery_state)
                         : Result<PublicationDeliveryState>(snapshot.error());
}

Result<effects::ApprovalState> PublicationProjectDatabase::approval_state_for_document(
    PublicationDocumentId document_id) const {
    return approval_state_for_object(document_id.raw());
}

Result<effects::ApprovalState> PublicationProjectDatabase::approval_state_for_workspace(
    PublicationWorkspaceId workspace_id) const {
    return approval_state_for_object(workspace_id.raw());
}

Result<effects::ApprovalState> PublicationProjectDatabase::approval_state_for_page(
    PublicationPageId page_id) const {
    return approval_state_for_object(page_id.raw());
}

Result<effects::ApprovalState> PublicationProjectDatabase::approval_state_for_artboard(
    PublicationArtboardId artboard_id) const {
    return approval_state_for_object(artboard_id.raw());
}

Result<PublicationDeliveryState> PublicationProjectDatabase::delivery_state_for_document(
    PublicationDocumentId document_id) const {
    return delivery_state_for_object(document_id.raw());
}

Result<PublicationDeliveryState> PublicationProjectDatabase::delivery_state_for_workspace(
    PublicationWorkspaceId workspace_id) const {
    return delivery_state_for_object(workspace_id.raw());
}

Result<PublicationDeliveryState> PublicationProjectDatabase::delivery_state_for_page(
    PublicationPageId page_id) const {
    return delivery_state_for_object(page_id.raw());
}

Result<PublicationDeliveryState> PublicationProjectDatabase::delivery_state_for_artboard(
    PublicationArtboardId artboard_id) const {
    return delivery_state_for_object(artboard_id.raw());
}

Result<std::vector<PublicationDocumentId>> PublicationProjectDatabase::documents_for_project(
    const ProjectId& project_id) const {
    if (project_id.is_nil()) {
        return Status::invalid_argument("publication project query requires a project id",
                                        kPublicationModelDomain);
    }
    const auto it = project_documents_.find(project_id);
    return it == project_documents_.end() ? std::vector<PublicationDocumentId>{} : it->second;
}

Result<std::vector<PublicationDocumentId>> PublicationProjectDatabase::documents_for_project(
    const ProjectId& project_id,
    PublicationDocumentRole role) const {
    if (!valid_document_role(role)) {
        return Status::invalid_argument("invalid publication document role filter",
                                        kPublicationModelDomain);
    }
    auto docs = documents_for_project(project_id);
    if (!docs.ok()) {
        return docs.error();
    }
    std::vector<PublicationDocumentId> filtered;
    for (const auto& id : docs.value()) {
        auto doc = find_document(id);
        if (doc && doc->role() == role) {
            filtered.push_back(id);
        }
    }
    return filtered;
}

Result<std::vector<PublicationDocumentDescriptor>>
PublicationProjectDatabase::document_descriptors_for_project(const ProjectId& project_id) const {
    auto docs = documents_for_project(project_id);
    if (!docs.ok()) {
        return docs.error();
    }
    std::vector<PublicationDocumentDescriptor> descriptors;
    for (const auto& id : docs.value()) {
        auto descriptor = document_descriptor(id);
        if (descriptor.ok()) {
            descriptors.push_back(std::move(descriptor.value()));
        }
    }
    return descriptors;
}

Result<std::vector<PublicationDocumentDescriptor>>
PublicationProjectDatabase::document_descriptors_for_project(
    const ProjectId& project_id,
    PublicationDocumentRole role) const {
    auto docs = documents_for_project(project_id, role);
    if (!docs.ok()) {
        return docs.error();
    }
    std::vector<PublicationDocumentDescriptor> descriptors;
    for (const auto& id : docs.value()) {
        auto descriptor = document_descriptor(id);
        if (descriptor.ok()) {
            descriptors.push_back(std::move(descriptor.value()));
        }
    }
    return descriptors;
}

Result<std::vector<PublicationSurfaceDescriptor>>
PublicationProjectDatabase::surface_descriptors_for_project(const ProjectId& project_id) const {
    auto docs = documents_for_project(project_id);
    if (!docs.ok()) {
        return docs.error();
    }
    std::vector<PublicationSurfaceDescriptor> descriptors;
    for (const auto& id : docs.value()) {
        auto document = find_document(id);
        if (!document) {
            continue;
        }
        auto local = document->document_surface_descriptors();
        descriptors.insert(descriptors.end(), local.begin(), local.end());
    }
    return descriptors;
}

Result<std::vector<PublicationSurfaceDescriptor>>
PublicationProjectDatabase::surface_descriptors_for_project(
    const ProjectId& project_id,
    PublicationDocumentRole role) const {
    auto docs = documents_for_project(project_id, role);
    if (!docs.ok()) {
        return docs.error();
    }
    std::vector<PublicationSurfaceDescriptor> descriptors;
    for (const auto& id : docs.value()) {
        auto document = find_document(id);
        if (!document) {
            continue;
        }
        auto local = document->document_surface_descriptors();
        descriptors.insert(descriptors.end(), local.begin(), local.end());
    }
    return descriptors;
}

std::vector<PublicationDocumentId> PublicationProjectDatabase::documents_for_timeline_anchor(
    const StableId& timeline_id) const {
    return lookup_document_ids<PublicationDocumentId>(indexes_.timeline_bindings,
                                                      timeline_id,
                                                      indexes_.object_owner);
}

std::vector<PublicationDocumentId> PublicationProjectDatabase::template_dependents(
    PublicationDocumentId template_document_id) const {
    return documents_for_template_source(template_document_id.raw());
}

std::vector<PublicationDocumentId> PublicationProjectDatabase::documents_for_history_anchor(
    const StableId& history_id) const {
    return lookup_document_ids<PublicationDocumentId>(indexes_.history_bindings,
                                                      history_id,
                                                      indexes_.object_owner);
}

std::vector<PublicationDocumentId> PublicationProjectDatabase::documents_for_delivery_anchor(
    const StableId& delivery_id) const {
    return lookup_document_ids<PublicationDocumentId>(indexes_.delivery_bindings,
                                                      delivery_id,
                                                      indexes_.object_owner);
}

std::vector<PublicationDocumentId> PublicationProjectDatabase::documents_for_template_source(
    const StableId& template_source_id) const {
    return lookup_document_ids<PublicationDocumentId>(indexes_.template_bindings,
                                                      template_source_id,
                                                      indexes_.object_owner);
}

std::vector<PublicationDocumentId> PublicationProjectDatabase::documents_for_approval_ticket(
    const StableId& ticket_id) const {
    return lookup_document_ids<PublicationDocumentId>(indexes_.approval_ticket_bindings,
                                                      ticket_id,
                                                      indexes_.object_owner);
}

std::vector<StableId> PublicationProjectDatabase::objects_for_document(
    PublicationDocumentId document_id) const {
    const auto it = known_objects_.find(document_id);
    return it == known_objects_.end() ? std::vector<StableId>{} : it->second;
}

std::vector<StableId> PublicationProjectDatabase::objects_for_timeline_anchor(
    const StableId& timeline_id) const {
    const auto it = indexes_.timeline_bindings.find(timeline_id);
    return it == indexes_.timeline_bindings.end() ? std::vector<StableId>{} : it->second;
}

std::vector<StableId> PublicationProjectDatabase::objects_for_history_anchor(
    const StableId& history_id) const {
    const auto it = indexes_.history_bindings.find(history_id);
    return it == indexes_.history_bindings.end() ? std::vector<StableId>{} : it->second;
}

std::vector<StableId> PublicationProjectDatabase::objects_for_delivery_anchor(
    const StableId& delivery_id) const {
    const auto it = indexes_.delivery_bindings.find(delivery_id);
    return it == indexes_.delivery_bindings.end() ? std::vector<StableId>{} : it->second;
}

std::vector<StableId> PublicationProjectDatabase::objects_for_template_source(
    const StableId& template_source_id) const {
    const auto it = indexes_.template_bindings.find(template_source_id);
    return it == indexes_.template_bindings.end() ? std::vector<StableId>{} : it->second;
}

std::vector<StableId> PublicationProjectDatabase::objects_for_approval_ticket(
    const StableId& ticket_id) const {
    const auto it = indexes_.approval_ticket_bindings.find(ticket_id);
    return it == indexes_.approval_ticket_bindings.end() ? std::vector<StableId>{} : it->second;
}

PublicationProjectDatabase::RelationshipIndexes PublicationProjectDatabase::relationship_indexes()
    const {
    return indexes_;
}

Result<void> PublicationProjectDatabase::reconcile_metadata() {
    rebuild_indexes();
    return {};
}

Result<void> PublicationProjectDatabase::validate_document(
    const std::shared_ptr<PublicationDocument>& document) const {
    if (!document) {
        return Status::invalid_argument("publication database document must not be null",
                                        kPublicationModelDomain);
    }
    HOLA_TRY(document->validate());
    if (rules_.require_project_database_identity && document->id().is_nil()) {
        return Status::invalid_argument("publication database document id must not be nil",
                                        kPublicationModelDomain);
    }
    return {};
}

Result<void> PublicationProjectDatabase::validate() const {
    for (const auto& [id, document] : documents_) {
        HOLA_TRY(validate_document(document));
        if (indexes_.object_owner.find(id.raw()) == indexes_.object_owner.end()) {
            return Status::failed_precondition("publication database document is missing from index",
                                               kPublicationModelDomain);
        }
    }
    return {};
}

void PublicationProjectDatabase::rebuild_indexes() {
    indexes_ = {};
    known_objects_.clear();
    project_documents_.clear();

    auto bind = [](std::unordered_map<StableId, std::vector<StableId>, StableIdHash>& index,
                   StableId key,
                   StableId object_id) {
        if (!key.is_nil()) {
            append_id(index[key], object_id);
        }
    };

    for (const auto& [document_id, document] : documents_) {
        if (!document) {
            continue;
        }
        std::vector<StableId> objects;
        append_id(objects, document_id.raw());
        indexes_.object_owner[document_id.raw()] = document_id;
        auto& project_document_ids = project_documents_[document->project_id()];
        if (std::find(project_document_ids.begin(), project_document_ids.end(), document_id) ==
            project_document_ids.end()) {
            project_document_ids.push_back(document_id);
        }

        auto index_route = [&](StableId object_id, const node::ObjectLifecycleRoute& route) {
            bind(indexes_.timeline_bindings, route.timeline.object_id, object_id);
            bind(indexes_.history_bindings, route.history.object_id, object_id);
            bind(indexes_.delivery_bindings, route.delivery.object_id, object_id);
        };
        index_route(document_id.raw(), document->lifecycle_route());
        bind(indexes_.template_bindings,
             document->template_governance().template_document_id,
             document_id.raw());
        for (const auto& ticket_id : document->approval_ticket_ids()) {
            bind(indexes_.approval_ticket_bindings, ticket_id, document_id.raw());
        }

        if (document->workspace()) {
            const auto object_id = document->workspace()->id().raw();
            append_id(objects, object_id);
            indexes_.object_owner[object_id] = document_id;
            index_route(object_id, document->workspace()->lifecycle_route());
            bind(indexes_.template_bindings, document->workspace()->template_source_id(), object_id);
            for (const auto& ticket_id : document->workspace()->approval_ticket_ids()) {
                bind(indexes_.approval_ticket_bindings, ticket_id, object_id);
            }
        }
        for (const auto& page : document->pages()) {
            if (!page) {
                continue;
            }
            const auto object_id = page->id().raw();
            append_id(objects, object_id);
            indexes_.object_owner[object_id] = document_id;
            index_route(object_id, page->lifecycle_route());
            bind(indexes_.template_bindings, page->template_source_id(), object_id);
            for (const auto& ticket_id : page->approval_ticket_ids()) {
                bind(indexes_.approval_ticket_bindings, ticket_id, object_id);
            }
        }
        for (const auto& artboard : document->artboards()) {
            if (!artboard) {
                continue;
            }
            const auto object_id = artboard->id().raw();
            append_id(objects, object_id);
            indexes_.object_owner[object_id] = document_id;
            index_route(object_id, artboard->lifecycle_route());
            bind(indexes_.template_bindings, artboard->template_source_id(), object_id);
            for (const auto& ticket_id : artboard->approval_ticket_ids()) {
                bind(indexes_.approval_ticket_bindings, ticket_id, object_id);
            }
        }
        known_objects_[document_id] = objects;
    }
}

void PublicationProjectDatabase::clear_document_connections() {
    for (auto& [document_id, connection_id] : document_connections_) {
        auto document = find_document(document_id);
        if (document && connection_id != 0) {
            document->changed.disconnect(connection_id);
        }
    }
    document_connections_.clear();
}

} // namespace hola::text
