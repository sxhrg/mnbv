#include "layout.hpp"
#include <algorithm>

namespace hala {
namespace gui {

// VerticalLayout implementation
void VerticalLayout::apply(Widget* container) {
    if (!container) return;

    const auto& children = container->getChildren();
    if (children.empty()) return;

    Rect bounds = container->getBounds();
    float x = bounds.x + params_.padding;
    float y = bounds.y + params_.padding;
    float availableWidth = bounds.width - 2 * params_.padding;
    float availableHeight = bounds.height - 2 * params_.padding;

    int visibleCount = 0;
    for (auto child : children) {
        if (child->isVisible()) visibleCount++;
    }

    if (visibleCount == 0) return;

    float totalSpacing = params_.spacing * (visibleCount - 1);
    float childHeight = (availableHeight - totalSpacing) / visibleCount;

    for (auto child : children) {
        if (!child->isVisible()) continue;

        float childWidth = availableWidth;
        float childX = x;

        switch (params_.halign) {
        case Alignment::Center:
            childWidth = std::min(child->getWidth(), availableWidth);
            childX = x + (availableWidth - childWidth) / 2;
            break;
        case Alignment::End:
            childWidth = std::min(child->getWidth(), availableWidth);
            childX = x + availableWidth - childWidth;
            break;
        case Alignment::Stretch:
            childWidth = availableWidth;
            break;
        default:
            childWidth = std::min(child->getWidth(), availableWidth);
            break;
        }

        child->setBounds(Rect(childX, y, childWidth, childHeight));
        y += childHeight + params_.spacing;
    }
}

// HorizontalLayout implementation
void HorizontalLayout::apply(Widget* container) {
    if (!container) return;

    const auto& children = container->getChildren();
    if (children.empty()) return;

    Rect bounds = container->getBounds();
    float x = bounds.x + params_.padding;
    float y = bounds.y + params_.padding;
    float availableWidth = bounds.width - 2 * params_.padding;
    float availableHeight = bounds.height - 2 * params_.padding;

    int visibleCount = 0;
    for (auto child : children) {
        if (child->isVisible()) visibleCount++;
    }

    if (visibleCount == 0) return;

    float totalSpacing = params_.spacing * (visibleCount - 1);
    float childWidth = (availableWidth - totalSpacing) / visibleCount;

    for (auto child : children) {
        if (!child->isVisible()) continue;

        float childHeight = availableHeight;
        float childY = y;

        switch (params_.valign) {
        case Alignment::Center:
            childHeight = std::min(child->getHeight(), availableHeight);
            childY = y + (availableHeight - childHeight) / 2;
            break;
        case Alignment::End:
            childHeight = std::min(child->getHeight(), availableHeight);
            childY = y + availableHeight - childHeight;
            break;
        case Alignment::Stretch:
            childHeight = availableHeight;
            break;
        default:
            childHeight = std::min(child->getHeight(), availableHeight);
            break;
        }

        child->setBounds(Rect(x, childY, childWidth, childHeight));
        x += childWidth + params_.spacing;
    }
}

// GridLayout implementation
GridLayout::GridLayout(int rows, int cols)
    : rows_(rows), cols_(cols) {
}

void GridLayout::apply(Widget* container) {
    if (!container || rows_ <= 0 || cols_ <= 0) return;

    const auto& children = container->getChildren();
    if (children.empty()) return;

    Rect bounds = container->getBounds();
    float availableWidth = bounds.width - 2 * params_.padding;
    float availableHeight = bounds.height - 2 * params_.padding;

    float cellWidth = (availableWidth - params_.spacing * (cols_ - 1)) / cols_;
    float cellHeight = (availableHeight - params_.spacing * (rows_ - 1)) / rows_;

    int index = 0;
    for (auto child : children) {
        if (!child->isVisible()) continue;
        if (index >= rows_ * cols_) break;

        int row = index / cols_;
        int col = index % cols_;

        float x = bounds.x + params_.padding + col * (cellWidth + params_.spacing);
        float y = bounds.y + params_.padding + row * (cellHeight + params_.spacing);

        child->setBounds(Rect(x, y, cellWidth, cellHeight));
        index++;
    }
}

// AbsoluteLayout implementation
void AbsoluteLayout::apply(Widget* container) {
    // Absolute layout doesn't modify child positions
    // Children maintain their manually set positions
}

// LayoutContainer implementation
LayoutContainer::LayoutContainer() {
}

void LayoutContainer::setLayout(std::unique_ptr<Layout> layout) {
    layout_ = std::move(layout);
    updateLayout();
}

void LayoutContainer::updateLayout() {
    if (layout_) {
        layout_->apply(this);
    }
}

void LayoutContainer::onResize(float width, float height) {
    Panel::onResize(width, height);
    updateLayout();
}

}}
