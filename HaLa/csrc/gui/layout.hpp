#pragma once

#include "widgets.hpp"
#include <vector>
#include <memory>

namespace hala {
namespace gui {

enum class LayoutType {
    Vertical,
    Horizontal,
    Grid,
    Absolute
};

enum class Alignment {
    Start,
    Center,
    End,
    Stretch
};

struct LayoutParams {
    float margin = 0;
    float padding = 0;
    float spacing = 5;
    Alignment halign = Alignment::Start;
    Alignment valign = Alignment::Start;
};

class Layout {
public:
    virtual ~Layout() = default;
    virtual void apply(Widget* container) = 0;

    void setParams(const LayoutParams& params) { params_ = params; }
    const LayoutParams& getParams() const { return params_; }

protected:
    LayoutParams params_;
};

class VerticalLayout : public Layout {
public:
    void apply(Widget* container) override;
};

class HorizontalLayout : public Layout {
public:
    void apply(Widget* container) override;
};

class GridLayout : public Layout {
public:
    GridLayout(int rows, int cols);
    void apply(Widget* container) override;

    void setRows(int rows) { rows_ = rows; }
    void setCols(int cols) { cols_ = cols; }

private:
    int rows_;
    int cols_;
};

class AbsoluteLayout : public Layout {
public:
    void apply(Widget* container) override;
};

class LayoutContainer : public Panel {
public:
    LayoutContainer();

    void setLayout(std::unique_ptr<Layout> layout);
    Layout* getLayout() const { return layout_.get(); }

    void updateLayout();

    void onResize(float width, float height) override;

private:
    std::unique_ptr<Layout> layout_;
};

}}
