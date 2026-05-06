// tests/test_table_layout.cpp - TableLayout 与 ListLayout 测试
#include "test_framework.h"
#include "hola/core/table_layout.h"

using namespace hola;
using namespace hola::text;

static constexpr f32 EPS = 1e-3f;

// ============================================================
// TableLayout tests
// ============================================================

TEST(table_layout_construct) {
    TableLayout tbl(3, 4);
    ASSERT_EQ(tbl.rows(), 3);
    ASSERT_EQ(tbl.cols(), 4);
    return true;
}

TEST(table_layout_set_get_cell) {
    TableLayout tbl(2, 2);

    TableCell c;
    c.content = "Hello";
    c.col_span = 1;
    c.row_span = 1;
    c.align = CellAlign::TopCenter;
    c.padding = 4.0f;

    auto s = tbl.set_cell(0, 0, c);
    ASSERT_TRUE(s.ok());

    const TableCell* got = tbl.get_cell(0, 0);
    ASSERT_TRUE(got != nullptr);
    ASSERT_TRUE(got->content == "Hello");
    ASSERT_TRUE(got->align == CellAlign::TopCenter);
    ASSERT_NEAR(got->padding, 4.0f, EPS);
    return true;
}

TEST(table_layout_out_of_bounds) {
    TableLayout tbl(2, 3);

    TableCell c;
    c.content = "X";

    auto s1 = tbl.set_cell(-1, 0, c);
    ASSERT_TRUE(!s1.ok());

    auto s2 = tbl.set_cell(0, 3, c);
    ASSERT_TRUE(!s2.ok());

    auto s3 = tbl.set_cell(2, 0, c);
    ASSERT_TRUE(!s3.ok());

    const TableCell* p = tbl.get_cell(5, 5);
    ASSERT_TRUE(p == nullptr);
    return true;
}

TEST(table_layout_span_validation) {
    TableLayout tbl(2, 3);

    TableCell c;
    c.content = "Wide";
    c.col_span = 4; // 超出列数
    auto s = tbl.set_cell(0, 0, c);
    ASSERT_TRUE(!s.ok());

    TableCell c2;
    c2.content = "Tall";
    c2.row_span = 3; // 超出行数
    auto s2 = tbl.set_cell(0, 0, c2);
    ASSERT_TRUE(!s2.ok());

    TableCell c3;
    c3.col_span = 0; // 无效
    auto s3 = tbl.set_cell(0, 0, c3);
    ASSERT_TRUE(!s3.ok());
    return true;
}

TEST(table_layout_compute_uniform) {
    TableLayout tbl(2, 4);
    auto s = tbl.compute_layout(400.0f);
    ASSERT_TRUE(s.ok());

    auto sz = tbl.total_size();
    ASSERT_NEAR(sz.x, 400.0f, EPS);
    // 2 rows * 20.0f default height = 40.0f
    ASSERT_NEAR(sz.y, 40.0f, EPS);

    // 每列 100px
    auto r00 = tbl.cell_rect(0, 0);
    ASSERT_NEAR(r00.origin.x, 0.0f, EPS);
    ASSERT_NEAR(r00.origin.y, 0.0f, EPS);
    ASSERT_NEAR(r00.size.x, 100.0f, EPS);
    ASSERT_NEAR(r00.size.y, 20.0f, EPS);

    auto r01 = tbl.cell_rect(0, 1);
    ASSERT_NEAR(r01.origin.x, 100.0f, EPS);

    auto r10 = tbl.cell_rect(1, 0);
    ASSERT_NEAR(r10.origin.y, 20.0f, EPS);
    return true;
}

TEST(table_layout_custom_col_row) {
    TableLayout tbl(2, 2);
    tbl.set_col_width(0, 150.0f);
    tbl.set_col_width(1, 250.0f);
    tbl.set_row_height(0, 30.0f);
    tbl.set_row_height(1, 50.0f);

    auto s = tbl.compute_layout(400.0f);
    ASSERT_TRUE(s.ok());

    auto sz = tbl.total_size();
    ASSERT_NEAR(sz.x, 400.0f, EPS);
    ASSERT_NEAR(sz.y, 80.0f, EPS);

    auto r11 = tbl.cell_rect(1, 1);
    ASSERT_NEAR(r11.origin.x, 150.0f, EPS);
    ASSERT_NEAR(r11.origin.y, 30.0f, EPS);
    ASSERT_NEAR(r11.size.x, 250.0f, EPS);
    ASSERT_NEAR(r11.size.y, 50.0f, EPS);
    return true;
}

TEST(table_layout_colspan) {
    TableLayout tbl(1, 3);

    TableCell c;
    c.content = "Merged";
    c.col_span = 2;
    tbl.set_cell(0, 0, c);

    tbl.compute_layout(300.0f);

    auto rect = tbl.cell_rect(0, 0);
    // 2 cols * 100px = 200px
    ASSERT_NEAR(rect.size.x, 200.0f, EPS);
    return true;
}

TEST(table_layout_rowspan) {
    TableLayout tbl(3, 1);

    TableCell c;
    c.content = "Tall";
    c.row_span = 2;
    tbl.set_cell(0, 0, c);

    tbl.compute_layout(100.0f);

    auto rect = tbl.cell_rect(0, 0);
    // 2 rows * 20px = 40px
    ASSERT_NEAR(rect.size.y, 40.0f, EPS);
    return true;
}

TEST(table_layout_invalid_width) {
    TableLayout tbl(1, 1);
    auto s = tbl.compute_layout(0.0f);
    ASSERT_TRUE(!s.ok());

    auto s2 = tbl.compute_layout(-10.0f);
    ASSERT_TRUE(!s2.ok());
    return true;
}

TEST(table_layout_cell_rect_before_compute) {
    TableLayout tbl(2, 2);
    // 未 compute 时返回空 rect
    auto r = tbl.cell_rect(0, 0);
    ASSERT_NEAR(r.size.x, 0.0f, EPS);
    ASSERT_NEAR(r.size.y, 0.0f, EPS);
    return true;
}

// ============================================================
// ListLayout tests
// ============================================================

TEST(list_layout_empty) {
    ListLayout list;
    ASSERT_EQ(list.size(), 0);
    auto rects = list.compute(200.0f, 20.0f, 16.0f);
    ASSERT_EQ(static_cast<i32>(rects.size()), 0);
    return true;
}

TEST(list_layout_basic) {
    ListLayout list;
    list.add({"Item 1", 0});
    list.add({"Item 2", 0});
    list.add({"Item 3", 0});
    ASSERT_EQ(list.size(), 3);

    auto rects = list.compute(300.0f, 24.0f, 20.0f);
    ASSERT_EQ(static_cast<i32>(rects.size()), 3);

    // 无缩进，全宽
    ASSERT_NEAR(rects[0].origin.x, 0.0f, EPS);
    ASSERT_NEAR(rects[0].origin.y, 0.0f, EPS);
    ASSERT_NEAR(rects[0].size.x, 300.0f, EPS);
    ASSERT_NEAR(rects[0].size.y, 24.0f, EPS);

    ASSERT_NEAR(rects[1].origin.y, 24.0f, EPS);
    ASSERT_NEAR(rects[2].origin.y, 48.0f, EPS);
    return true;
}

TEST(list_layout_indent) {
    ListLayout list;
    list.add({"Root", 0});
    list.add({"Child", 1});
    list.add({"Grandchild", 2});

    auto rects = list.compute(200.0f, 20.0f, 16.0f);
    ASSERT_EQ(static_cast<i32>(rects.size()), 3);

    // indent_level=0 -> x=0, width=200
    ASSERT_NEAR(rects[0].origin.x, 0.0f, EPS);
    ASSERT_NEAR(rects[0].size.x, 200.0f, EPS);

    // indent_level=1 -> x=16, width=184
    ASSERT_NEAR(rects[1].origin.x, 16.0f, EPS);
    ASSERT_NEAR(rects[1].size.x, 184.0f, EPS);

    // indent_level=2 -> x=32, width=168
    ASSERT_NEAR(rects[2].origin.x, 32.0f, EPS);
    ASSERT_NEAR(rects[2].size.x, 168.0f, EPS);
    return true;
}

TEST(list_layout_clear) {
    ListLayout list;
    list.add({"A", 0});
    list.add({"B", 1});
    ASSERT_EQ(list.size(), 2);

    list.clear();
    ASSERT_EQ(list.size(), 0);
    return true;
}
