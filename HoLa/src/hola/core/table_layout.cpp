#include "hola/core/table_layout.h"

#include <algorithm>
#include <utility>

namespace hola::text {

TableLayout::TableLayout(i32 rows, i32 cols)
    : rows_(rows)
    , cols_(cols)
    , cells_(static_cast<size_t>(std::max(rows, 0)) * static_cast<size_t>(std::max(cols, 0)))
    , col_widths_(static_cast<size_t>(std::max(cols, 0)), 0.0f)
    , row_heights_(static_cast<size_t>(std::max(rows, 0)), 0.0f)
    , col_x_(static_cast<size_t>(std::max(cols, 0)), 0.0f)
    , row_y_(static_cast<size_t>(std::max(rows, 0)), 0.0f) {}

bool TableLayout::in_bounds(i32 row, i32 col) const {
    return row >= 0 && row < rows_ && col >= 0 && col < cols_;
}

Status TableLayout::set_cell(i32 row, i32 col, TableCell cell) {
    if (!in_bounds(row, col)) {
        return Status::invalid_argument("cell index out of bounds", "table_layout");
    }
    if (cell.col_span < 1 || cell.row_span < 1) {
        return Status::invalid_argument("span must be >= 1", "table_layout");
    }
    if (col + cell.col_span > cols_ || row + cell.row_span > rows_) {
        return Status::invalid_argument("span exceeds table bounds", "table_layout");
    }

    cells_[static_cast<size_t>(row) * static_cast<size_t>(cols_) + static_cast<size_t>(col)] =
        std::move(cell);
    layout_computed_ = false;
    return {};
}

const TableCell* TableLayout::get_cell(i32 row, i32 col) const {
    if (!in_bounds(row, col)) {
        return nullptr;
    }
    return &cells_[static_cast<size_t>(row) * static_cast<size_t>(cols_) +
                   static_cast<size_t>(col)];
}

Status TableLayout::compute_layout(f32 available_width) {
    if (rows_ <= 0 || cols_ <= 0) {
        return Status::invalid_argument("table has no rows or columns", "table_layout");
    }
    if (available_width <= 0.0f) {
        return Status::invalid_argument("available_width must be > 0", "table_layout");
    }

    bool all_col_widths_zero = true;
    for (f32 width : col_widths_) {
        if (width > 0.0f) {
            all_col_widths_zero = false;
            break;
        }
    }

    if (all_col_widths_zero) {
        const f32 uniform_width = available_width / static_cast<f32>(cols_);
        std::fill(col_widths_.begin(), col_widths_.end(), uniform_width);
    }

    for (f32& height : row_heights_) {
        if (height <= 0.0f) {
            height = 20.0f;
        }
    }

    if (!col_x_.empty()) {
        col_x_[0] = 0.0f;
        for (size_t col = 1; col < col_x_.size(); ++col) {
            col_x_[col] = col_x_[col - 1] + col_widths_[col - 1];
        }
    }

    if (!row_y_.empty()) {
        row_y_[0] = 0.0f;
        for (size_t row = 1; row < row_y_.size(); ++row) {
            row_y_[row] = row_y_[row - 1] + row_heights_[row - 1];
        }
    }

    layout_computed_ = true;
    return {};
}

geo::Rect2f TableLayout::cell_rect(i32 row, i32 col) const {
    if (!layout_computed_ || !in_bounds(row, col)) {
        return {};
    }

    const TableCell& cell =
        cells_[static_cast<size_t>(row) * static_cast<size_t>(cols_) + static_cast<size_t>(col)];

    f32 width = 0.0f;
    for (i32 current_col = col; current_col < col + cell.col_span && current_col < cols_;
         ++current_col) {
        width += col_widths_[static_cast<size_t>(current_col)];
    }

    f32 height = 0.0f;
    for (i32 current_row = row; current_row < row + cell.row_span && current_row < rows_;
         ++current_row) {
        height += row_heights_[static_cast<size_t>(current_row)];
    }

    return {
        col_x_[static_cast<size_t>(col)],
        row_y_[static_cast<size_t>(row)],
        width,
        height,
    };
}

geo::Vec2f TableLayout::total_size() const {
    if (!layout_computed_) {
        return {};
    }

    f32 width = 0.0f;
    for (f32 value : col_widths_) {
        width += value;
    }

    f32 height = 0.0f;
    for (f32 value : row_heights_) {
        height += value;
    }

    return {width, height};
}

void TableLayout::set_col_width(i32 col, f32 width) {
    if (col >= 0 && col < cols_) {
        col_widths_[static_cast<size_t>(col)] = width;
        layout_computed_ = false;
    }
}

void TableLayout::set_row_height(i32 row, f32 height) {
    if (row >= 0 && row < rows_) {
        row_heights_[static_cast<size_t>(row)] = height;
        layout_computed_ = false;
    }
}

void ListLayout::add(ListItem item) {
    items_.push_back(std::move(item));
}

std::vector<geo::Rect2f> ListLayout::compute(f32 width,
                                             f32 item_height,
                                             f32 indent_px) const {
    std::vector<geo::Rect2f> rects;
    rects.reserve(items_.size());

    f32 y = 0.0f;
    for (const auto& item : items_) {
        const f32 indent = static_cast<f32>(item.indent_level) * indent_px;
        rects.push_back({indent, y, std::max(0.0f, width - indent), item_height});
        y += item_height;
    }

    return rects;
}

i32 ListLayout::size() const {
    return static_cast<i32>(items_.size());
}

void ListLayout::clear() {
    items_.clear();
}

} // namespace hola::text
