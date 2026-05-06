// hola/core/table_layout.h - table and list layout helpers
#pragma once

#include "hola/core/geometry2d.h"
#include "hola/core/status.h"
#include "hola/core/types.h"

#include <string>
#include <vector>

namespace hola::text {

enum class CellAlign : i32 {
    TopLeft = 0,
    TopCenter = 1,
    TopRight = 2,
    MiddleLeft = 3,
    MiddleCenter = 4,
    MiddleRight = 5,
    BottomLeft = 6,
    BottomCenter = 7,
    BottomRight = 8,
};

struct TableCell {
    std::string content;
    i32 col_span = 1;
    i32 row_span = 1;
    CellAlign align = CellAlign::MiddleLeft;
    f32 padding = 2.0f;
};

class TableLayout {
public:
    TableLayout(i32 rows, i32 cols);

    Status set_cell(i32 row, i32 col, TableCell cell);
    const TableCell* get_cell(i32 row, i32 col) const;

    Status compute_layout(f32 available_width);
    geo::Rect2f cell_rect(i32 row, i32 col) const;
    geo::Vec2f total_size() const;

    void set_col_width(i32 col, f32 width);
    void set_row_height(i32 row, f32 height);

    i32 rows() const { return rows_; }
    i32 cols() const { return cols_; }

private:
    bool in_bounds(i32 row, i32 col) const;

    i32 rows_;
    i32 cols_;
    std::vector<TableCell> cells_;
    std::vector<f32> col_widths_;
    std::vector<f32> row_heights_;
    std::vector<f32> col_x_;
    std::vector<f32> row_y_;
    bool layout_computed_ = false;
};

enum class ListStyle : i32 {
    Bullet = 0,
    Numbered = 1,
    Dash = 2,
};

struct ListItem {
    std::string content;
    i32 indent_level = 0;
};

class ListLayout {
public:
    void add(ListItem item);
    std::vector<geo::Rect2f> compute(f32 width, f32 item_height, f32 indent_px) const;
    i32 size() const;
    void clear();

private:
    std::vector<ListItem> items_;
};

} // namespace hola::text
