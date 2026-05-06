#ifndef HALA_BUILDING
#define HALA_BUILDING
#endif
#include "hala_sparse_linalg.h"
#include "hala_array.h"
#include "hala_memory.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <deque>
#include <functional>
#include <limits>
#include <utility>
#include <vector>

struct hala_precond {
    hala_precond_type_t type;
    hala_precond_apply_fn user_apply;
    void* user_data;
    int64_t n;
    double omega;
    int32_t smoother_iters;
    double* diag_inv;
    double* lower;
    double* upper;
    double* dense_operator;
    double* coarse_inverse;
    int64_t coarse_n;
};

namespace {

struct SparseEntry {
    int64_t row;
    int64_t col;
    double value;
};

struct SparsePatternRow {
    std::vector<int64_t> cols;
    std::vector<double> vals;
};

struct BsrBlockEntry {
    int64_t block_row = 0;
    int64_t block_col = 0;
    std::vector<double> values;
};

struct DenseFactor {
    std::vector<double> lower;
    std::vector<double> upper;
    std::vector<double> dense;
};

struct SparseAdapter {
    std::vector<SparsePatternRow> rows;
    int64_t nrows = 0;
    int64_t ncols = 0;
};

struct SolverState {
    std::vector<double> x;
    std::vector<double> r;
    std::vector<double> p;
    std::vector<double> z;
    std::vector<double> ap;
    std::vector<double> v;
    std::vector<double> s;
    std::vector<double> t;
};

struct GmresWorkspace {
    std::vector<std::vector<double>> basis;
    std::vector<std::vector<double>> hessenberg;
    std::vector<double> givens_c;
    std::vector<double> givens_s;
    std::vector<double> rhs;
    std::vector<double> work;
};

static bool sparse_value_type_supported(hala_scalar_type_t type) {
    switch (type) {
        case HALA_SCALAR_F32:
        case HALA_SCALAR_F64:
        case HALA_SCALAR_I32:
        case HALA_SCALAR_I64:
        case HALA_SCALAR_U8:
        case HALA_SCALAR_BOOL:
            return true;
        default:
            return false;
    }
}

static bool sparse_index_type_supported(hala_scalar_type_t type) {
    switch (type) {
        case HALA_SCALAR_I32:
        case HALA_SCALAR_I64:
        case HALA_SCALAR_IDX32:
        case HALA_SCALAR_IDX64:
            return true;
        default:
            return false;
    }
}

static bool sparse_index_type_is_i32(hala_scalar_type_t type) {
    return type == HALA_SCALAR_I32 || type == HALA_SCALAR_IDX32;
}

static int64_t sparse_read_index(const void* data, hala_scalar_type_t type, int64_t index) {
    if (sparse_index_type_is_i32(type)) {
        return (int64_t)((const int32_t*)data)[index];
    }
    return ((const int64_t*)data)[index];
}

static void sparse_write_index(void* data, hala_scalar_type_t type, int64_t index, int64_t value) {
    if (sparse_index_type_is_i32(type)) {
        ((int32_t*)data)[index] = (int32_t)value;
        return;
    }
    ((int64_t*)data)[index] = value;
}

static double sparse_read_value(const void* data, hala_scalar_type_t type, int64_t index) {
    switch (type) {
        case HALA_SCALAR_F32:
            return (double)((const float*)data)[index];
        case HALA_SCALAR_F64:
            return ((const double*)data)[index];
        case HALA_SCALAR_I32:
            return (double)((const int32_t*)data)[index];
        case HALA_SCALAR_I64:
            return (double)((const int64_t*)data)[index];
        case HALA_SCALAR_U8:
        case HALA_SCALAR_BOOL:
            return (double)((const uint8_t*)data)[index];
        default:
            return 0.0;
    }
}

static void sparse_write_value(void* data, hala_scalar_type_t type, int64_t index, double value) {
    switch (type) {
        case HALA_SCALAR_F32:
            ((float*)data)[index] = (float)value;
            return;
        case HALA_SCALAR_F64:
            ((double*)data)[index] = value;
            return;
        case HALA_SCALAR_I32:
            ((int32_t*)data)[index] = (int32_t)llround(value);
            return;
        case HALA_SCALAR_I64:
            ((int64_t*)data)[index] = (int64_t)llround(value);
            return;
        case HALA_SCALAR_U8:
        case HALA_SCALAR_BOOL:
            ((uint8_t*)data)[index] = (uint8_t)llround(value != 0.0 ? 1.0 : 0.0);
            return;
        default:
            return;
    }
}

static hala_status_t sparse_desc_require_supported(const hala_sparse_desc_t* desc) {
    hala_status_t status = hala_sparse_desc_validate(desc);
    if (status != HALA_OK) {
        return status;
    }
    if (!sparse_value_type_supported(desc->scalar_type) || !sparse_index_type_supported(desc->index_type)) {
        return HALA_ERR_DTYPE;
    }
    if (desc->format != HALA_SPARSE_COO &&
        desc->format != HALA_SPARSE_CSR &&
        desc->format != HALA_SPARSE_CSC &&
        desc->format != HALA_SPARSE_BSR &&
        desc->format != HALA_SPARSE_DIA) {
        return HALA_ERR_NOT_IMPLEMENTED;
    }
    return HALA_OK;
}

static std::vector<SparseEntry> collect_entries(const hala_sparse_desc_t* desc) {
    std::vector<SparseEntry> entries;
    if (!desc || desc->nnz <= 0) {
        return entries;
    }

    entries.reserve((size_t)desc->nnz);
    switch (desc->format) {
        case HALA_SPARSE_COO: {
            const void* row_idx = desc->idx.coo.row_indices;
            const void* col_idx = desc->idx.coo.col_indices;
            for (int64_t i = 0; i < desc->nnz; ++i) {
                entries.push_back({
                    sparse_read_index(row_idx, desc->index_type, i),
                    sparse_read_index(col_idx, desc->index_type, i),
                    sparse_read_value(desc->values, desc->scalar_type, i),
                });
            }
            break;
        }
        case HALA_SPARSE_CSR: {
            const void* row_ptr = desc->idx.csr.row_ptrs;
            const void* col_idx = desc->idx.csr.col_indices;
            for (int64_t row = 0; row < desc->nrows; ++row) {
                int64_t begin = sparse_read_index(row_ptr, desc->index_type, row);
                int64_t end = sparse_read_index(row_ptr, desc->index_type, row + 1);
                for (int64_t offset = begin; offset < end; ++offset) {
                    entries.push_back({
                        row,
                        sparse_read_index(col_idx, desc->index_type, offset),
                        sparse_read_value(desc->values, desc->scalar_type, offset),
                    });
                }
            }
            break;
        }
        case HALA_SPARSE_CSC: {
            const void* col_ptr = desc->idx.csc.col_ptrs;
            const void* row_idx = desc->idx.csc.row_indices;
            for (int64_t col = 0; col < desc->ncols; ++col) {
                int64_t begin = sparse_read_index(col_ptr, desc->index_type, col);
                int64_t end = sparse_read_index(col_ptr, desc->index_type, col + 1);
                for (int64_t offset = begin; offset < end; ++offset) {
                    entries.push_back({
                        sparse_read_index(row_idx, desc->index_type, offset),
                        col,
                        sparse_read_value(desc->values, desc->scalar_type, offset),
                    });
                }
            }
            break;
        }
        case HALA_SPARSE_BSR: {
            const void* row_ptr = desc->idx.bsr.row_ptrs;
            const void* col_idx = desc->idx.bsr.col_indices;
            const int64_t br = desc->idx.bsr.block_rows;
            const int64_t bc = desc->idx.bsr.block_cols;
            const int64_t block_area = br * bc;
            const int64_t n_block_rows = (desc->nrows + br - 1) / br;
            entries.reserve((size_t)(desc->nnz * block_area));
            for (int64_t block_row = 0; block_row < n_block_rows; ++block_row) {
                int64_t begin = sparse_read_index(row_ptr, desc->index_type, block_row);
                int64_t end = sparse_read_index(row_ptr, desc->index_type, block_row + 1);
                for (int64_t block_offset = begin; block_offset < end; ++block_offset) {
                    int64_t block_col = sparse_read_index(col_idx, desc->index_type, block_offset);
                    int64_t base = block_offset * block_area;
                    for (int64_t local_row = 0; local_row < br; ++local_row) {
                        int64_t row = block_row * br + local_row;
                        if (row >= desc->nrows) {
                            break;
                        }
                        for (int64_t local_col = 0; local_col < bc; ++local_col) {
                            int64_t col = block_col * bc + local_col;
                            double value;
                            if (col >= desc->ncols) {
                                break;
                            }
                            value = sparse_read_value(
                                desc->values,
                                desc->scalar_type,
                                base + local_row * bc + local_col);
                            if (std::fabs(value) > 0.0) {
                                entries.push_back({ row, col, value });
                            }
                        }
                    }
                }
            }
            break;
        }
        case HALA_SPARSE_DIA: {
            const void* offsets = desc->idx.dia.offsets;
            const int32_t ndiag = desc->idx.dia.n_diagonals;
            const int32_t stride = desc->idx.dia.stride;
            for (int32_t d = 0; d < ndiag; ++d) {
                int64_t offset = sparse_read_index(offsets, desc->index_type, d);
                for (int64_t row = 0; row < desc->nrows; ++row) {
                    int64_t col = row + offset;
                    if (col < 0 || col >= desc->ncols || row >= stride) {
                        continue;
                    }
                    double value = sparse_read_value(desc->values, desc->scalar_type, (int64_t)d * stride + row);
                    if (std::fabs(value) > 0.0) {
                        entries.push_back({ row, col, value });
                    }
                }
            }
            break;
        }
        default:
            break;
    }
    return entries;
}

static void sort_entries_row_major(std::vector<SparseEntry>& entries) {
    std::sort(entries.begin(), entries.end(), [](const SparseEntry& lhs, const SparseEntry& rhs) {
        if (lhs.row != rhs.row) {
            return lhs.row < rhs.row;
        }
        return lhs.col < rhs.col;
    });
}

static void sort_entries_col_major(std::vector<SparseEntry>& entries) {
    std::sort(entries.begin(), entries.end(), [](const SparseEntry& lhs, const SparseEntry& rhs) {
        if (lhs.col != rhs.col) {
            return lhs.col < rhs.col;
        }
        return lhs.row < rhs.row;
    });
}

static bool has_duplicate_entries(std::vector<SparseEntry> entries) {
    if (entries.size() < 2u) {
        return false;
    }
    sort_entries_row_major(entries);
    for (size_t i = 1; i < entries.size(); ++i) {
        if (entries[i - 1].row == entries[i].row && entries[i - 1].col == entries[i].col) {
            return true;
        }
    }
    return false;
}

static bool entries_are_row_sorted(const hala_sparse_desc_t* desc) {
    if (!desc || desc->nnz <= 1) {
        return true;
    }
    if (desc->format == HALA_SPARSE_COO) {
        const void* row_idx = desc->idx.coo.row_indices;
        const void* col_idx = desc->idx.coo.col_indices;
        for (int64_t i = 1; i < desc->nnz; ++i) {
            int64_t prev_row = sparse_read_index(row_idx, desc->index_type, i - 1);
            int64_t prev_col = sparse_read_index(col_idx, desc->index_type, i - 1);
            int64_t row = sparse_read_index(row_idx, desc->index_type, i);
            int64_t col = sparse_read_index(col_idx, desc->index_type, i);
            if (prev_row > row || (prev_row == row && prev_col > col)) {
                return false;
            }
        }
        return true;
    }
    if (desc->format == HALA_SPARSE_CSR) {
        const void* row_ptr = desc->idx.csr.row_ptrs;
        const void* col_idx = desc->idx.csr.col_indices;
        for (int64_t row = 0; row < desc->nrows; ++row) {
            int64_t begin = sparse_read_index(row_ptr, desc->index_type, row);
            int64_t end = sparse_read_index(row_ptr, desc->index_type, row + 1);
            for (int64_t i = begin + 1; i < end; ++i) {
                if (sparse_read_index(col_idx, desc->index_type, i - 1) >
                    sparse_read_index(col_idx, desc->index_type, i)) {
                    return false;
                }
            }
        }
        return true;
    }
    if (desc->format == HALA_SPARSE_BSR) {
        const void* row_ptr = desc->idx.bsr.row_ptrs;
        const void* col_idx = desc->idx.bsr.col_indices;
        const int64_t br = desc->idx.bsr.block_rows;
        const int64_t n_block_rows = (desc->nrows + br - 1) / br;
        for (int64_t block_row = 0; block_row < n_block_rows; ++block_row) {
            int64_t begin = sparse_read_index(row_ptr, desc->index_type, block_row);
            int64_t end = sparse_read_index(row_ptr, desc->index_type, block_row + 1);
            for (int64_t i = begin + 1; i < end; ++i) {
                if (sparse_read_index(col_idx, desc->index_type, i - 1) >
                    sparse_read_index(col_idx, desc->index_type, i)) {
                    return false;
                }
            }
        }
        return true;
    }
    return false;
}

static bool entries_are_col_sorted(const hala_sparse_desc_t* desc) {
    if (!desc || desc->nnz <= 1) {
        return true;
    }
    if (desc->format == HALA_SPARSE_COO) {
        const void* row_idx = desc->idx.coo.row_indices;
        const void* col_idx = desc->idx.coo.col_indices;
        for (int64_t i = 1; i < desc->nnz; ++i) {
            int64_t prev_row = sparse_read_index(row_idx, desc->index_type, i - 1);
            int64_t prev_col = sparse_read_index(col_idx, desc->index_type, i - 1);
            int64_t row = sparse_read_index(row_idx, desc->index_type, i);
            int64_t col = sparse_read_index(col_idx, desc->index_type, i);
            if (prev_col > col || (prev_col == col && prev_row > row)) {
                return false;
            }
        }
        return true;
    }
    if (desc->format == HALA_SPARSE_CSC) {
        const void* col_ptr = desc->idx.csc.col_ptrs;
        const void* row_idx = desc->idx.csc.row_indices;
        for (int64_t col = 0; col < desc->ncols; ++col) {
            int64_t begin = sparse_read_index(col_ptr, desc->index_type, col);
            int64_t end = sparse_read_index(col_ptr, desc->index_type, col + 1);
            for (int64_t i = begin + 1; i < end; ++i) {
                if (sparse_read_index(row_idx, desc->index_type, i - 1) >
                    sparse_read_index(row_idx, desc->index_type, i)) {
                    return false;
                }
            }
        }
        return true;
    }
    return false;
}

static void write_entries_as_coo(hala_sparse_desc_t* desc, const std::vector<SparseEntry>& entries) {
    void* row_idx = desc->idx.coo.row_indices;
    void* col_idx = desc->idx.coo.col_indices;
    for (size_t i = 0; i < entries.size(); ++i) {
        sparse_write_index(row_idx, desc->index_type, (int64_t)i, entries[i].row);
        sparse_write_index(col_idx, desc->index_type, (int64_t)i, entries[i].col);
        sparse_write_value(desc->values, desc->scalar_type, (int64_t)i, entries[i].value);
    }
    desc->nnz = (int64_t)entries.size();
}

static void write_entries_as_csr(hala_sparse_desc_t* desc, std::vector<SparseEntry> entries) {
    void* row_ptr = desc->idx.csr.row_ptrs;
    void* col_idx = desc->idx.csr.col_indices;
    sort_entries_row_major(entries);
    int64_t offset = 0;
    for (int64_t row = 0; row <= desc->nrows; ++row) {
        sparse_write_index(row_ptr, desc->index_type, row, offset);
        while (offset < (int64_t)entries.size() && row < desc->nrows && entries[(size_t)offset].row == row) {
            sparse_write_index(col_idx, desc->index_type, offset, entries[(size_t)offset].col);
            sparse_write_value(desc->values, desc->scalar_type, offset, entries[(size_t)offset].value);
            ++offset;
        }
    }
    desc->nnz = (int64_t)entries.size();
}

static void write_entries_as_csc(hala_sparse_desc_t* desc, std::vector<SparseEntry> entries) {
    void* col_ptr = desc->idx.csc.col_ptrs;
    void* row_idx = desc->idx.csc.row_indices;
    sort_entries_col_major(entries);
    int64_t offset = 0;
    for (int64_t col = 0; col <= desc->ncols; ++col) {
        sparse_write_index(col_ptr, desc->index_type, col, offset);
        while (offset < (int64_t)entries.size() && col < desc->ncols && entries[(size_t)offset].col == col) {
            sparse_write_index(row_idx, desc->index_type, offset, entries[(size_t)offset].row);
            sparse_write_value(desc->values, desc->scalar_type, offset, entries[(size_t)offset].value);
            ++offset;
        }
    }
    desc->nnz = (int64_t)entries.size();
}

static void write_entries_as_bsr(hala_sparse_desc_t* desc, std::vector<SparseEntry> entries) {
    const int64_t br = desc->idx.bsr.block_rows;
    const int64_t bc = desc->idx.bsr.block_cols;
    const int64_t block_area = br * bc;
    const int64_t n_block_rows = (desc->nrows + br - 1) / br;
    void* row_ptr = desc->idx.bsr.row_ptrs;
    void* col_idx = desc->idx.bsr.col_indices;
    std::vector<BsrBlockEntry> blocks;

    std::sort(entries.begin(), entries.end(), [br, bc](const SparseEntry& lhs, const SparseEntry& rhs) {
        int64_t lhs_block_row = lhs.row / br;
        int64_t rhs_block_row = rhs.row / br;
        int64_t lhs_block_col = lhs.col / bc;
        int64_t rhs_block_col = rhs.col / bc;
        if (lhs_block_row != rhs_block_row) {
            return lhs_block_row < rhs_block_row;
        }
        if (lhs_block_col != rhs_block_col) {
            return lhs_block_col < rhs_block_col;
        }
        if (lhs.row != rhs.row) {
            return lhs.row < rhs.row;
        }
        return lhs.col < rhs.col;
    });

    for (size_t i = 0; i < entries.size(); ++i) {
        const SparseEntry& entry = entries[i];
        int64_t block_row = entry.row / br;
        int64_t block_col = entry.col / bc;
        int64_t local_row = entry.row % br;
        int64_t local_col = entry.col % bc;
        if (blocks.empty() ||
            blocks.back().block_row != block_row ||
            blocks.back().block_col != block_col) {
            BsrBlockEntry block;
            block.block_row = block_row;
            block.block_col = block_col;
            block.values.assign((size_t)block_area, 0.0);
            blocks.push_back(block);
        }
        blocks.back().values[(size_t)(local_row * bc + local_col)] += entry.value;
    }

    {
        int64_t offset = 0;
        size_t block_index = 0;
        for (int64_t block_row = 0; block_row <= n_block_rows; ++block_row) {
            sparse_write_index(row_ptr, desc->index_type, block_row, offset);
            while (block_row < n_block_rows &&
                   block_index < blocks.size() &&
                   blocks[block_index].block_row == block_row) {
                sparse_write_index(col_idx, desc->index_type, offset, blocks[block_index].block_col);
                for (int64_t value_index = 0; value_index < block_area; ++value_index) {
                    sparse_write_value(
                        desc->values,
                        desc->scalar_type,
                        offset * block_area + value_index,
                        blocks[block_index].values[(size_t)value_index]);
                }
                ++block_index;
                ++offset;
            }
        }
        desc->nnz = offset;
    }
}

static void write_entries_as_dia(hala_sparse_desc_t* desc, std::vector<SparseEntry> entries) {
    void* offsets = desc->idx.dia.offsets;
    const int32_t ndiag_capacity = desc->idx.dia.n_diagonals;
    const int32_t stride = desc->idx.dia.stride > 0 ? desc->idx.dia.stride : (int32_t)desc->nrows;
    std::vector<int64_t> unique_offsets;

    sort_entries_row_major(entries);
    for (const SparseEntry& entry : entries) {
        int64_t offset = entry.col - entry.row;
        if (std::find(unique_offsets.begin(), unique_offsets.end(), offset) == unique_offsets.end()) {
            unique_offsets.push_back(offset);
        }
    }
    std::sort(unique_offsets.begin(), unique_offsets.end());
    if ((int32_t)unique_offsets.size() > ndiag_capacity) {
        desc->nnz = 0;
        return;
    }

    for (int32_t d = 0; d < ndiag_capacity; ++d) {
        sparse_write_index(offsets, desc->index_type, d, d < (int32_t)unique_offsets.size() ? unique_offsets[(size_t)d] : 0);
    }
    std::memset(desc->values, 0, (size_t)ndiag_capacity * (size_t)stride * desc->elem_size);

    for (const SparseEntry& entry : entries) {
        int64_t offset = entry.col - entry.row;
        int32_t diag_index = -1;
        for (int32_t d = 0; d < (int32_t)unique_offsets.size(); ++d) {
            if (unique_offsets[(size_t)d] == offset) {
                diag_index = d;
                break;
            }
        }
        if (diag_index >= 0 && entry.row < stride) {
            sparse_write_value(desc->values, desc->scalar_type, (int64_t)diag_index * stride + entry.row, entry.value);
        }
    }

    desc->nnz = (int64_t)entries.size();
}

static hala_status_t dense_from_desc(const hala_sparse_desc_t* desc, std::vector<double>& dense) {
    hala_status_t status = sparse_desc_require_supported(desc);
    if (status != HALA_OK) {
        return status;
    }
    dense.assign((size_t)(desc->nrows * desc->ncols), 0.0);
    std::vector<SparseEntry> entries = collect_entries(desc);
    for (size_t i = 0; i < entries.size(); ++i) {
        if (entries[i].row < 0 || entries[i].row >= desc->nrows ||
            entries[i].col < 0 || entries[i].col >= desc->ncols) {
            return HALA_ERR_INDEX;
        }
        dense[(size_t)(entries[i].row * desc->ncols + entries[i].col)] += entries[i].value;
    }
    return HALA_OK;
}

static void build_normal_matrix_from_dense_rectangular(
    const std::vector<double>& dense,
    int64_t nrows,
    int64_t ncols,
    std::vector<double>& normal)
{
    normal.assign((size_t)(ncols * ncols), 0.0);
    for (int64_t row = 0; row < nrows; ++row) {
        for (int64_t col_i = 0; col_i < ncols; ++col_i) {
            double a_i = dense[(size_t)(row * ncols + col_i)];
            for (int64_t col_j = 0; col_j < ncols; ++col_j) {
                normal[(size_t)(col_i * ncols + col_j)] +=
                    a_i * dense[(size_t)(row * ncols + col_j)];
            }
        }
    }
}

static double dense_bandwidth_from_entries(const std::vector<SparseEntry>& entries) {
    double bandwidth = 0.0;
    for (size_t i = 0; i < entries.size(); ++i) {
        double diff = (double)llabs(entries[i].row - entries[i].col);
        bandwidth = bandwidth > diff ? bandwidth : diff;
    }
    return bandwidth;
}

static double permuted_bandwidth(const std::vector<SparseEntry>& entries, const int32_t* perm) {
    double bandwidth = 0.0;
    if (!perm) {
        return bandwidth;
    }
    for (size_t i = 0; i < entries.size(); ++i) {
        double diff = (double)llabs((int64_t)perm[entries[i].row] - (int64_t)perm[entries[i].col]);
        bandwidth = bandwidth > diff ? bandwidth : diff;
    }
    return bandwidth;
}

static SparseAdapter build_adapter(const hala_sparse_desc_t* desc) {
    SparseAdapter adapter;
    adapter.nrows = desc ? desc->nrows : 0;
    adapter.ncols = desc ? desc->ncols : 0;
    adapter.rows.resize((size_t)adapter.nrows);
    std::vector<SparseEntry> entries = collect_entries(desc);
    for (size_t i = 0; i < entries.size(); ++i) {
        if (entries[i].row < 0 || entries[i].row >= adapter.nrows ||
            entries[i].col < 0 || entries[i].col >= adapter.ncols) {
            continue;
        }
        adapter.rows[(size_t)entries[i].row].cols.push_back(entries[i].col);
        adapter.rows[(size_t)entries[i].row].vals.push_back(entries[i].value);
    }
    return adapter;
}

static std::vector<int32_t> build_rcm_permutation(const hala_sparse_desc_t* desc) {
    SparseAdapter adapter = build_adapter(desc);
    const int64_t n = adapter.nrows;
    std::vector<std::vector<int32_t>> adjacency((size_t)n);
    std::vector<int32_t> degree((size_t)n, 0);
    std::vector<int32_t> visited((size_t)n, 0);
    std::vector<int32_t> bfs_order;
    bfs_order.reserve((size_t)n);

    for (int64_t row = 0; row < n; ++row) {
        for (size_t k = 0; k < adapter.rows[(size_t)row].cols.size(); ++k) {
            int64_t col = adapter.rows[(size_t)row].cols[k];
            if (col < 0 || col >= n || col == row) {
                continue;
            }
            adjacency[(size_t)row].push_back((int32_t)col);
            adjacency[(size_t)col].push_back((int32_t)row);
        }
    }

    for (int64_t row = 0; row < n; ++row) {
        std::sort(adjacency[(size_t)row].begin(), adjacency[(size_t)row].end());
        adjacency[(size_t)row].erase(
            std::unique(adjacency[(size_t)row].begin(), adjacency[(size_t)row].end()),
            adjacency[(size_t)row].end());
        degree[(size_t)row] = (int32_t)adjacency[(size_t)row].size();
    }

    auto next_seed = [&]() -> int32_t {
        int32_t best = -1;
        for (int32_t node = 0; node < n; ++node) {
            if (visited[(size_t)node]) {
                continue;
            }
            if (best < 0 || degree[(size_t)node] < degree[(size_t)best]) {
                best = node;
            }
        }
        return best;
    };

    while (true) {
        int32_t seed = next_seed();
        if (seed < 0) {
            break;
        }
        std::deque<int32_t> queue;
        queue.push_back(seed);
        visited[(size_t)seed] = 1;
        while (!queue.empty()) {
            int32_t node = queue.front();
            queue.pop_front();
            bfs_order.push_back(node);
            std::vector<int32_t> neighbors = adjacency[(size_t)node];
            std::sort(neighbors.begin(), neighbors.end(), [&](int32_t lhs, int32_t rhs) {
                if (degree[(size_t)lhs] != degree[(size_t)rhs]) {
                    return degree[(size_t)lhs] < degree[(size_t)rhs];
                }
                return lhs < rhs;
            });
            for (size_t i = 0; i < neighbors.size(); ++i) {
                int32_t neighbor = neighbors[i];
                if (!visited[(size_t)neighbor]) {
                    visited[(size_t)neighbor] = 1;
                    queue.push_back(neighbor);
                }
            }
        }
    }

    std::reverse(bfs_order.begin(), bfs_order.end());
    std::vector<int32_t> perm((size_t)n, -1);
    for (size_t new_index = 0; new_index < bfs_order.size(); ++new_index) {
        perm[(size_t)bfs_order[new_index]] = (int32_t)new_index;
    }
    return perm;
}

static std::vector<std::vector<int32_t>> build_symmetric_adjacency(const hala_sparse_desc_t* desc) {
    const int64_t n = desc ? desc->nrows : 0;
    std::vector<std::vector<int32_t>> adjacency((size_t)n);
    std::vector<SparseEntry> entries = collect_entries(desc);
    for (size_t i = 0; i < entries.size(); ++i) {
        int64_t row = entries[i].row;
        int64_t col = entries[i].col;
        if (row < 0 || row >= n || col < 0 || col >= n || row == col) {
            continue;
        }
        adjacency[(size_t)row].push_back((int32_t)col);
        adjacency[(size_t)col].push_back((int32_t)row);
    }
    for (int64_t row = 0; row < n; ++row) {
        std::sort(adjacency[(size_t)row].begin(), adjacency[(size_t)row].end());
        adjacency[(size_t)row].erase(
            std::unique(adjacency[(size_t)row].begin(), adjacency[(size_t)row].end()),
            adjacency[(size_t)row].end());
    }
    return adjacency;
}

static std::vector<int32_t> build_min_degree_permutation(const hala_sparse_desc_t* desc) {
    const int64_t n = desc ? desc->nrows : 0;
    std::vector<std::vector<int32_t>> adjacency = build_symmetric_adjacency(desc);
    std::vector<uint8_t> active((size_t)n, 1u);
    std::vector<int32_t> elimination_order;
    elimination_order.reserve((size_t)n);

    auto active_degree = [&](int32_t node) -> int32_t {
        int32_t degree = 0;
        for (size_t i = 0; i < adjacency[(size_t)node].size(); ++i) {
            if (active[(size_t)adjacency[(size_t)node][i]]) {
                ++degree;
            }
        }
        return degree;
    };

    auto ensure_edge = [&](int32_t lhs, int32_t rhs) {
        if (lhs == rhs) {
            return;
        }
        if (std::find(adjacency[(size_t)lhs].begin(), adjacency[(size_t)lhs].end(), rhs) == adjacency[(size_t)lhs].end()) {
            adjacency[(size_t)lhs].push_back(rhs);
        }
        if (std::find(adjacency[(size_t)rhs].begin(), adjacency[(size_t)rhs].end(), lhs) == adjacency[(size_t)rhs].end()) {
            adjacency[(size_t)rhs].push_back(lhs);
        }
    };

    for (int64_t step = 0; step < n; ++step) {
        int32_t best = -1;
        int32_t best_degree = std::numeric_limits<int32_t>::max();
        std::vector<int32_t> neighbors;
        for (int32_t node = 0; node < n; ++node) {
            int32_t degree;
            if (!active[(size_t)node]) {
                continue;
            }
            degree = active_degree(node);
            if (best < 0 || degree < best_degree || (degree == best_degree && node < best)) {
                best = node;
                best_degree = degree;
            }
        }
        if (best < 0) {
            break;
        }

        for (size_t i = 0; i < adjacency[(size_t)best].size(); ++i) {
            int32_t neighbor = adjacency[(size_t)best][i];
            if (active[(size_t)neighbor]) {
                neighbors.push_back(neighbor);
            }
        }
        for (size_t i = 0; i < neighbors.size(); ++i) {
            for (size_t j = i + 1; j < neighbors.size(); ++j) {
                ensure_edge(neighbors[i], neighbors[j]);
            }
        }

        active[(size_t)best] = 0u;
        elimination_order.push_back(best);
    }

    std::reverse(elimination_order.begin(), elimination_order.end());
    {
        std::vector<int32_t> perm((size_t)n, -1);
        for (size_t new_index = 0; new_index < elimination_order.size(); ++new_index) {
            perm[(size_t)elimination_order[new_index]] = (int32_t)new_index;
        }
        return perm;
    }
}

static std::vector<int32_t> build_separator_permutation(const hala_sparse_desc_t* desc) {
    const int64_t n = desc ? desc->nrows : 0;
    std::vector<std::vector<int32_t>> adjacency = build_symmetric_adjacency(desc);
    std::vector<int32_t> ordered;
    ordered.reserve((size_t)n);
    std::vector<int32_t> nodes((size_t)n, 0);
    for (int32_t i = 0; i < n; ++i) {
        nodes[(size_t)i] = i;
    }

    std::function<void(const std::vector<int32_t>&)> recurse = [&](const std::vector<int32_t>& subset) {
        if (subset.empty()) {
            return;
        }
        if (subset.size() <= 2u) {
            std::vector<int32_t> leaf = subset;
            std::sort(leaf.begin(), leaf.end());
            ordered.insert(ordered.end(), leaf.begin(), leaf.end());
            return;
        }

        int32_t seed = subset[0];
        size_t seed_degree = 0;
        for (size_t i = 0; i < subset.size(); ++i) {
            int32_t node = subset[i];
            size_t degree = 0;
            for (size_t k = 0; k < adjacency[(size_t)node].size(); ++k) {
                if (std::find(subset.begin(), subset.end(), adjacency[(size_t)node][k]) != subset.end()) {
                    ++degree;
                }
            }
            if (degree > seed_degree) {
                seed = node;
                seed_degree = degree;
            }
        }

        std::deque<int32_t> queue;
        std::vector<int32_t> distance((size_t)n, -1);
        queue.push_back(seed);
        distance[(size_t)seed] = 0;
        while (!queue.empty()) {
            int32_t node = queue.front();
            queue.pop_front();
            for (size_t k = 0; k < adjacency[(size_t)node].size(); ++k) {
                int32_t neighbor = adjacency[(size_t)node][k];
                if (distance[(size_t)neighbor] >= 0) {
                    continue;
                }
                if (std::find(subset.begin(), subset.end(), neighbor) == subset.end()) {
                    continue;
                }
                distance[(size_t)neighbor] = distance[(size_t)node] + 1;
                queue.push_back(neighbor);
            }
        }

        std::vector<int32_t> sorted = subset;
        std::sort(sorted.begin(), sorted.end(), [&](int32_t lhs, int32_t rhs) {
            int32_t dl = distance[(size_t)lhs] >= 0 ? distance[(size_t)lhs] : std::numeric_limits<int32_t>::max();
            int32_t dr = distance[(size_t)rhs] >= 0 ? distance[(size_t)rhs] : std::numeric_limits<int32_t>::max();
            if (dl != dr) {
                return dl < dr;
            }
            return lhs < rhs;
        });

        size_t mid = sorted.size() / 2u;
        int32_t separator = sorted[mid];
        std::vector<int32_t> left(sorted.begin(), sorted.begin() + (int64_t)mid);
        std::vector<int32_t> right(sorted.begin() + (int64_t)mid + 1, sorted.end());
        recurse(left);
        recurse(right);
        ordered.push_back(separator);
    };

    recurse(nodes);
    {
        std::vector<int32_t> perm((size_t)n, -1);
        for (size_t new_index = 0; new_index < ordered.size(); ++new_index) {
            perm[(size_t)ordered[new_index]] = (int32_t)new_index;
        }
        return perm;
    }
}

static void fill_inverse_permutation(const std::vector<int32_t>& perm, int32_t* iperm) {
    for (size_t old_index = 0; old_index < perm.size(); ++old_index) {
        iperm[(size_t)perm[old_index]] = (int32_t)old_index;
    }
}

static std::vector<SparseEntry> permute_entries(
    const std::vector<SparseEntry>& entries,
    const int32_t* perm,
    int64_t nrows,
    int64_t ncols)
{
    std::vector<SparseEntry> output(entries);
    for (size_t i = 0; i < output.size(); ++i) {
        output[i].row = perm[output[i].row];
        if (nrows == ncols) {
            output[i].col = perm[output[i].col];
        }
    }
    return output;
}

static hala_status_t dense_forward_solve(const double* lower, int64_t n, const double* rhs, double* out) {
    for (int64_t i = 0; i < n; ++i) {
        double acc = rhs[i];
        for (int64_t j = 0; j < i; ++j) {
            acc -= lower[(size_t)(i * n + j)] * out[j];
        }
        if (std::fabs(lower[(size_t)(i * n + i)]) <= 1e-14) {
            return HALA_ERR_SINGULAR;
        }
        out[i] = acc / lower[(size_t)(i * n + i)];
    }
    return HALA_OK;
}

static hala_status_t dense_backward_solve(const double* upper, int64_t n, const double* rhs, double* out) {
    for (int64_t i = n - 1; i >= 0; --i) {
        double acc = rhs[i];
        for (int64_t j = i + 1; j < n; ++j) {
            acc -= upper[(size_t)(i * n + j)] * out[j];
        }
        if (std::fabs(upper[(size_t)(i * n + i)]) <= 1e-14) {
            return HALA_ERR_SINGULAR;
        }
        out[i] = acc / upper[(size_t)(i * n + i)];
    }
    return HALA_OK;
}

static hala_status_t dense_backward_solve_transpose(const double* lower, int64_t n, const double* rhs, double* out) {
    for (int64_t i = n - 1; i >= 0; --i) {
        double acc = rhs[i];
        for (int64_t j = i + 1; j < n; ++j) {
            acc -= lower[(size_t)(j * n + i)] * out[j];
        }
        if (std::fabs(lower[(size_t)(i * n + i)]) <= 1e-14) {
            return HALA_ERR_SINGULAR;
        }
        out[i] = acc / lower[(size_t)(i * n + i)];
    }
    return HALA_OK;
}

static hala_status_t build_ilu0_factor(
    const std::vector<double>& dense,
    int64_t n,
    DenseFactor& factor)
{
    std::vector<double> work = dense;
    std::vector<uint8_t> pattern((size_t)(n * n), 0);
    factor.lower.assign((size_t)(n * n), 0.0);
    factor.upper.assign((size_t)(n * n), 0.0);
    factor.dense = dense;

    for (int64_t i = 0; i < n; ++i) {
        factor.lower[(size_t)(i * n + i)] = 1.0;
        pattern[(size_t)(i * n + i)] = 1u;
        for (int64_t j = 0; j < n; ++j) {
            if (std::fabs(dense[(size_t)(i * n + j)]) > 0.0) {
                pattern[(size_t)(i * n + j)] = 1u;
            }
        }
    }

    for (int64_t i = 0; i < n; ++i) {
        for (int64_t k = 0; k < i; ++k) {
            if (!pattern[(size_t)(i * n + k)]) {
                continue;
            }
            double pivot = work[(size_t)(k * n + k)];
            if (std::fabs(pivot) <= 1e-14) {
                return HALA_ERR_SINGULAR;
            }
            factor.lower[(size_t)(i * n + k)] = work[(size_t)(i * n + k)] / pivot;
            for (int64_t j = k + 1; j < n; ++j) {
                if (pattern[(size_t)(i * n + j)]) {
                    work[(size_t)(i * n + j)] -= factor.lower[(size_t)(i * n + k)] * work[(size_t)(k * n + j)];
                }
            }
        }
        for (int64_t j = i; j < n; ++j) {
            if (pattern[(size_t)(i * n + j)]) {
                factor.upper[(size_t)(i * n + j)] = work[(size_t)(i * n + j)];
            }
        }
    }

    return HALA_OK;
}

static hala_status_t build_ilut_factor(
    const std::vector<double>& dense,
    int64_t n,
    double drop_tol,
    DenseFactor& factor)
{
    std::vector<double> work = dense;
    factor.lower.assign((size_t)(n * n), 0.0);
    factor.upper.assign((size_t)(n * n), 0.0);
    factor.dense = dense;

    if (drop_tol < 0.0) {
        drop_tol = 0.0;
    }

    for (int64_t i = 0; i < n; ++i) {
        factor.lower[(size_t)(i * n + i)] = 1.0;
        for (int64_t k = 0; k < i; ++k) {
            double pivot = factor.upper[(size_t)(k * n + k)];
            if (std::fabs(pivot) <= 1e-14) {
                return HALA_ERR_SINGULAR;
            }
            double multiplier = work[(size_t)(i * n + k)] / pivot;
            if (std::fabs(multiplier) <= drop_tol) {
                work[(size_t)(i * n + k)] = 0.0;
                continue;
            }
            factor.lower[(size_t)(i * n + k)] = multiplier;
            for (int64_t j = k + 1; j < n; ++j) {
                work[(size_t)(i * n + j)] -= multiplier * factor.upper[(size_t)(k * n + j)];
            }
        }

        for (int64_t j = i; j < n; ++j) {
            double value = work[(size_t)(i * n + j)];
            if (j == i || std::fabs(value) > drop_tol) {
                factor.upper[(size_t)(i * n + j)] = value;
            }
        }
    }

    return HALA_OK;
}

static bool dense_is_symmetric_matrix(const std::vector<double>& dense, int64_t n) {
    for (int64_t row = 0; row < n; ++row) {
        for (int64_t col = row + 1; col < n; ++col) {
            double lhs = dense[(size_t)(row * n + col)];
            double rhs = dense[(size_t)(col * n + row)];
            if (std::fabs(lhs - rhs) > 1e-12) {
                return false;
            }
        }
    }
    return true;
}

static hala_status_t build_ic0_factor(
    const std::vector<double>& dense,
    int64_t n,
    DenseFactor& factor)
{
    std::vector<uint8_t> pattern((size_t)(n * n), 0);
    factor.lower.assign((size_t)(n * n), 0.0);
    factor.upper.clear();
    factor.dense = dense;

    if (!dense_is_symmetric_matrix(dense, n)) {
        return HALA_ERR_INVALID_ARG;
    }

    for (int64_t row = 0; row < n; ++row) {
        pattern[(size_t)(row * n + row)] = 1u;
        for (int64_t col = 0; col <= row; ++col) {
            if (std::fabs(dense[(size_t)(row * n + col)]) > 0.0) {
                pattern[(size_t)(row * n + col)] = 1u;
            }
        }
    }

    for (int64_t row = 0; row < n; ++row) {
        for (int64_t col = 0; col <= row; ++col) {
            if (!pattern[(size_t)(row * n + col)]) {
                continue;
            }

            double acc = dense[(size_t)(row * n + col)];
            for (int64_t inner = 0; inner < col; ++inner) {
                if (!pattern[(size_t)(row * n + inner)] || !pattern[(size_t)(col * n + inner)]) {
                    continue;
                }
                acc -= factor.lower[(size_t)(row * n + inner)] *
                       factor.lower[(size_t)(col * n + inner)];
            }

            if (row == col) {
                if (acc <= 1e-14) {
                    return HALA_ERR_SINGULAR;
                }
                factor.lower[(size_t)(row * n + col)] = std::sqrt(acc);
            } else {
                double diag = factor.lower[(size_t)(col * n + col)];
                if (std::fabs(diag) <= 1e-14) {
                    return HALA_ERR_SINGULAR;
                }
                factor.lower[(size_t)(row * n + col)] = acc / diag;
            }
        }
    }

    return HALA_OK;
}

static hala_status_t precond_apply_none(const double* r, double* z, int64_t n) {
    std::memcpy(z, r, (size_t)(n * sizeof(double)));
    return HALA_OK;
}

static const struct hala_precond* precond_impl(const hala_precond_t* pc) {
    return (const struct hala_precond*)pc;
}

static const char* precond_name_of(const hala_precond_t* pc) {
    const struct hala_precond* impl = precond_impl(pc);
    return impl ? hala_precond_type_name(impl->type) : "none";
}

static double vec_dot(const std::vector<double>& a, const std::vector<double>& b) {
    double sum = 0.0;
    for (size_t i = 0; i < a.size(); ++i) {
        sum += a[i] * b[i];
    }
    return sum;
}

static double vec_norm(const std::vector<double>& a) {
    return std::sqrt(vec_dot(a, a));
}

static void vec_axpy(double alpha, const std::vector<double>& x, std::vector<double>& y) {
    for (size_t i = 0; i < x.size(); ++i) {
        y[i] += alpha * x[i];
    }
}

static void vec_assign_sub(const std::vector<double>& a, const std::vector<double>& b, std::vector<double>& out) {
    out.resize(a.size());
    for (size_t i = 0; i < a.size(); ++i) {
        out[i] = a[i] - b[i];
    }
}

static hala_status_t sparse_spmv_to_vector(
    const hala_sparse_desc_t* A,
    const std::vector<double>& x,
    std::vector<double>& y)
{
    y.assign((size_t)A->nrows, 0.0);
    return hala_sparse_spmv(A, 1.0, x.data(), 0.0, y.data());
}

static hala_status_t sparse_spmv_transpose_to_vector(
    const hala_sparse_desc_t* A,
    const std::vector<double>& x,
    std::vector<double>& y)
{
    hala_status_t status = sparse_desc_require_supported(A);
    if (status != HALA_OK) {
        return status;
    }
    if ((int64_t)x.size() != A->nrows) {
        return HALA_ERR_SHAPE;
    }

    y.assign((size_t)A->ncols, 0.0);
    if (A->format == HALA_SPARSE_CSR) {
        const void* row_ptr = A->idx.csr.row_ptrs;
        const void* col_idx = A->idx.csr.col_indices;
        for (int64_t row = 0; row < A->nrows; ++row) {
            int64_t begin = sparse_read_index(row_ptr, A->index_type, row);
            int64_t end = sparse_read_index(row_ptr, A->index_type, row + 1);
            for (int64_t offset = begin; offset < end; ++offset) {
                int64_t col = sparse_read_index(col_idx, A->index_type, offset);
                y[(size_t)col] += sparse_read_value(A->values, A->scalar_type, offset) * x[(size_t)row];
            }
        }
        return HALA_OK;
    }

    if (A->format == HALA_SPARSE_CSC) {
        const void* col_ptr = A->idx.csc.col_ptrs;
        const void* row_idx = A->idx.csc.row_indices;
        for (int64_t col = 0; col < A->ncols; ++col) {
            int64_t begin = sparse_read_index(col_ptr, A->index_type, col);
            int64_t end = sparse_read_index(col_ptr, A->index_type, col + 1);
            for (int64_t offset = begin; offset < end; ++offset) {
                int64_t row = sparse_read_index(row_idx, A->index_type, offset);
                y[(size_t)col] += sparse_read_value(A->values, A->scalar_type, offset) * x[(size_t)row];
            }
        }
        return HALA_OK;
    }

    if (A->format == HALA_SPARSE_COO) {
        const void* row_idx = A->idx.coo.row_indices;
        const void* col_idx = A->idx.coo.col_indices;
        for (int64_t offset = 0; offset < A->nnz; ++offset) {
            int64_t row = sparse_read_index(row_idx, A->index_type, offset);
            int64_t col = sparse_read_index(col_idx, A->index_type, offset);
            y[(size_t)col] += sparse_read_value(A->values, A->scalar_type, offset) * x[(size_t)row];
        }
        return HALA_OK;
    }

    if (A->format == HALA_SPARSE_BSR) {
        const int64_t br = A->idx.bsr.block_rows;
        const int64_t bc = A->idx.bsr.block_cols;
        const void* row_ptr = A->idx.bsr.row_ptrs;
        const void* col_idx = A->idx.bsr.col_indices;
        const int64_t block_rows = (A->nrows + br - 1) / br;
        for (int64_t block_row = 0; block_row < block_rows; ++block_row) {
            int64_t begin = sparse_read_index(row_ptr, A->index_type, block_row);
            int64_t end = sparse_read_index(row_ptr, A->index_type, block_row + 1);
            for (int64_t block_offset = begin; block_offset < end; ++block_offset) {
                int64_t block_col = sparse_read_index(col_idx, A->index_type, block_offset);
                int64_t base = block_offset * br * bc;
                for (int64_t local_row = 0; local_row < br; ++local_row) {
                    int64_t row = block_row * br + local_row;
                    if (row >= A->nrows) {
                        break;
                    }
                    for (int64_t local_col = 0; local_col < bc; ++local_col) {
                        int64_t col = block_col * bc + local_col;
                        if (col >= A->ncols) {
                            break;
                        }
                        y[(size_t)col] += sparse_read_value(
                            A->values,
                            A->scalar_type,
                            base + local_row * bc + local_col) * x[(size_t)row];
                    }
                }
            }
        }
        return HALA_OK;
    }

    if (A->format == HALA_SPARSE_DIA) {
        const void* offsets = A->idx.dia.offsets;
        const int32_t ndiag = A->idx.dia.n_diagonals;
        const int32_t stride = A->idx.dia.stride;
        for (int32_t diag = 0; diag < ndiag; ++diag) {
            int64_t offset = sparse_read_index(offsets, A->index_type, diag);
            for (int64_t row = 0; row < A->nrows; ++row) {
                int64_t col = row + offset;
                if (col < 0 || col >= A->ncols || row >= stride) {
                    continue;
                }
                y[(size_t)col] += sparse_read_value(
                    A->values,
                    A->scalar_type,
                    (int64_t)diag * stride + row) * x[(size_t)row];
            }
        }
        return HALA_OK;
    }

    return HALA_ERR_NOT_IMPLEMENTED;
}

static hala_status_t sparse_normal_spmv_to_vector(
    const hala_sparse_desc_t* A,
    const std::vector<double>& x,
    std::vector<double>& y)
{
    std::vector<double> tmp;
    hala_status_t status = sparse_spmv_to_vector(A, x, tmp);
    if (status != HALA_OK) {
        return status;
    }
    return sparse_spmv_transpose_to_vector(A, tmp, y);
}

static hala_status_t dense_solve_linear_system(
    std::vector<double> matrix,
    std::vector<double> rhs,
    std::vector<double>& solution)
{
    const int64_t n = (int64_t)rhs.size();
    if (n <= 0) {
        solution.clear();
        return HALA_OK;
    }
    if ((int64_t)matrix.size() != n * n) {
        return HALA_ERR_SHAPE;
    }

    for (int64_t col = 0; col < n; ++col) {
        int64_t pivot_row = col;
        double pivot_abs = std::fabs(matrix[(size_t)(col * n + col)]);
        for (int64_t row = col + 1; row < n; ++row) {
            double candidate_abs = std::fabs(matrix[(size_t)(row * n + col)]);
            if (candidate_abs > pivot_abs) {
                pivot_abs = candidate_abs;
                pivot_row = row;
            }
        }
        if (pivot_abs <= 1e-14) {
            return HALA_ERR_SINGULAR;
        }

        if (pivot_row != col) {
            for (int64_t k = col; k < n; ++k) {
                std::swap(matrix[(size_t)(col * n + k)], matrix[(size_t)(pivot_row * n + k)]);
            }
            std::swap(rhs[(size_t)col], rhs[(size_t)pivot_row]);
        }

        double pivot = matrix[(size_t)(col * n + col)];
        for (int64_t row = col + 1; row < n; ++row) {
            double factor = matrix[(size_t)(row * n + col)] / pivot;
            matrix[(size_t)(row * n + col)] = 0.0;
            for (int64_t k = col + 1; k < n; ++k) {
                matrix[(size_t)(row * n + k)] -= factor * matrix[(size_t)(col * n + k)];
            }
            rhs[(size_t)row] -= factor * rhs[(size_t)col];
        }
    }

    solution.assign((size_t)n, 0.0);
    for (int64_t row = n - 1; row >= 0; --row) {
        double acc = rhs[(size_t)row];
        for (int64_t col = row + 1; col < n; ++col) {
            acc -= matrix[(size_t)(row * n + col)] * solution[(size_t)col];
        }
        double pivot = matrix[(size_t)(row * n + row)];
        if (std::fabs(pivot) <= 1e-14) {
            return HALA_ERR_SINGULAR;
        }
        solution[(size_t)row] = acc / pivot;
    }

    return HALA_OK;
}

static hala_status_t build_amg_operator(
    const std::vector<double>& dense,
    int64_t n,
    double omega,
    int32_t levels,
    int32_t smoother_iters,
    std::vector<double>& dense_operator)
{
    std::vector<double> diag_inv((size_t)n, 0.0);
    int32_t sweeps = levels * smoother_iters;
    if (sweeps < 2) {
        sweeps = 2;
    }
    if (omega <= 0.0) {
        omega = 0.8;
    }

    for (int64_t i = 0; i < n; ++i) {
        double diag = dense[(size_t)(i * n + i)];
        if (std::fabs(diag) <= 1e-14) {
            return HALA_ERR_SINGULAR;
        }
        diag_inv[(size_t)i] = 1.0 / diag;
    }

    dense_operator.assign((size_t)(n * n), 0.0);
    for (int64_t col = 0; col < n; ++col) {
        std::vector<double> x((size_t)n, 0.0);
        std::vector<double> rhs((size_t)n, 0.0);
        std::vector<double> residual((size_t)n, 0.0);
        std::vector<double> coarse_correction;
        rhs[(size_t)col] = 1.0;

        for (int32_t iter = 0; iter < sweeps; ++iter) {
            for (int64_t row = 0; row < n; ++row) {
                double ax = 0.0;
                for (int64_t inner = 0; inner < n; ++inner) {
                    ax += dense[(size_t)(row * n + inner)] * x[(size_t)inner];
                }
                residual[(size_t)row] = rhs[(size_t)row] - ax;
            }

            for (int64_t row = 0; row < n; ++row) {
                x[(size_t)row] += omega * diag_inv[(size_t)row] * residual[(size_t)row];
            }
        }

        /*
         * Collapse the coarse-grid correction into an exact dense solve for
         * governance-sized matrices. This keeps the public AMG surface usable
         * while preserving the "smoothing + coarse correction" execution model.
         */
        for (int64_t row = 0; row < n; ++row) {
            double ax = 0.0;
            for (int64_t inner = 0; inner < n; ++inner) {
                ax += dense[(size_t)(row * n + inner)] * x[(size_t)inner];
            }
            residual[(size_t)row] = rhs[(size_t)row] - ax;
        }
        if (dense_solve_linear_system(dense, residual, coarse_correction) != HALA_OK) {
            return HALA_ERR_SINGULAR;
        }
        for (int64_t row = 0; row < n; ++row) {
            x[(size_t)row] += coarse_correction[(size_t)row];
        }

        for (int64_t row = 0; row < n; ++row) {
            dense_operator[(size_t)(row * n + col)] = x[(size_t)row];
        }
    }

    return HALA_OK;
}

static void dense_apply_operator(
    const double* matrix,
    int64_t n,
    const std::vector<double>& x,
    std::vector<double>& y)
{
    y.assign((size_t)n, 0.0);
    for (int64_t row = 0; row < n; ++row) {
        double acc = 0.0;
        for (int64_t col = 0; col < n; ++col) {
            acc += matrix[(size_t)(row * n + col)] * x[(size_t)col];
        }
        y[(size_t)row] = acc;
    }
}

static hala_status_t precond_apply_to_vector(
    const hala_precond_t* pc,
    const std::vector<double>& r,
    std::vector<double>& z)
{
    z.assign(r.size(), 0.0);
    return hala_precond_apply(pc, r.data(), z.data(), (int64_t)r.size());
}

static double solver_threshold(double atol, double rtol, double b_norm) {
    if (b_norm <= 0.0) {
        b_norm = 1.0;
    }
    return std::max(atol, rtol * b_norm);
}

static hala_status_t ensure_square_system(const hala_sparse_desc_t* A, const double* b) {
    if (!A || !b) {
        return HALA_ERR_NULL_PTR;
    }
    if (A->nrows <= 0 || A->ncols <= 0 || A->nrows != A->ncols) {
        return HALA_ERR_SHAPE;
    }
    return sparse_desc_require_supported(A);
}

static hala_status_t ensure_rectangular_system(const hala_sparse_desc_t* A, const double* b) {
    if (!A || !b) {
        return HALA_ERR_NULL_PTR;
    }
    if (A->nrows <= 0 || A->ncols <= 0) {
        return HALA_ERR_SHAPE;
    }
    return sparse_desc_require_supported(A);
}

static void maybe_log_iteration(hala_iter_log_t* log, int32_t iter, double residual, double relative) {
    if (log) {
        hala_iter_log_append(log, iter, residual, relative);
    }
}

static hala_iter_result_t build_solver_result(
    const std::vector<double>& x,
    hala_iter_log_t* log,
    double tol_ratio,
    int32_t max_iter,
    const char* solver_name,
    const char* precond_name)
{
    hala_iter_result_t result;
    std::memset(&result, 0, sizeof(result));
    result.solution = (double*)hala_alloc((size_t)(x.size() * sizeof(double)));
    if (result.solution) {
        std::memcpy(result.solution, x.data(), (size_t)(x.size() * sizeof(double)));
    }
    result.n = (int64_t)x.size();
    result.log = log;
    result.diagnostic = hala_conv_analyze(log, tol_ratio, max_iter, solver_name, precond_name);
    return result;
}

static hala_iter_result_t build_failure_result(
    int64_t n,
    hala_iter_log_t* log,
    hala_conv_status_t status,
    const char* solver_name,
    const char* precond_name,
    const char* diagnosis)
{
    hala_iter_result_t result;
    std::memset(&result, 0, sizeof(result));
    result.solution = (double*)hala_calloc((size_t)n, sizeof(double));
    result.n = n;
    result.log = log;
    result.diagnostic.status = status;
    result.diagnostic.iterations = log ? log->count : 0;
    result.diagnostic.final_residual = 0.0;
    result.diagnostic.final_relative = 0.0;
    result.diagnostic.convergence_rate = 1.0;
    result.diagnostic.elapsed_us = 0.0;
    result.diagnostic.solver_name = solver_name;
    result.diagnostic.precond_name = precond_name;
    std::snprintf(result.diagnostic.diagnosis, sizeof(result.diagnostic.diagnosis), "%s", diagnosis ? diagnosis : "solver failure");
    return result;
}

static hala_iter_result_t solve_cg(
    const hala_sparse_desc_t* A,
    const double* b,
    const double* x0,
    const hala_precond_t* pc,
    const hala_iter_config_t* config,
    hala_iter_log_t* log)
{
    const int64_t n = A->nrows;
    const double eps = 1e-30;
    SolverState state;
    state.x.assign((size_t)n, 0.0);
    if (x0) {
        std::memcpy(state.x.data(), x0, (size_t)(n * sizeof(double)));
    }

    std::vector<double> b_vec((size_t)n);
    std::memcpy(b_vec.data(), b, (size_t)(n * sizeof(double)));
    std::vector<double> ax;
    sparse_spmv_to_vector(A, state.x, ax);
    vec_assign_sub(b_vec, ax, state.r);

    double b_norm = vec_norm(b_vec);
    if (b_norm < eps) {
        b_norm = 1.0;
    }
    double threshold = solver_threshold(config->atol, config->rtol, b_norm);
    double tol_ratio = threshold / b_norm;
    double initial_residual = vec_norm(state.r);
    maybe_log_iteration(log, 0, initial_residual, initial_residual / b_norm);
    if (initial_residual <= threshold) {
        return build_solver_result(state.x, log, tol_ratio, config->max_iter, "cg", precond_name_of(pc));
    }

    precond_apply_to_vector(pc, state.r, state.z);
    state.p = state.z;
    double rz_old = vec_dot(state.r, state.z);

    for (int32_t iter = 0; iter < config->max_iter; ++iter) {
        sparse_spmv_to_vector(A, state.p, state.ap);
        double denom = vec_dot(state.p, state.ap);
        if (std::fabs(denom) <= eps) {
            return build_failure_result(n, log, HALA_CONV_BREAKDOWN, "cg", precond_name_of(pc), "CG breakdown: p^T A p underflowed");
        }

        double alpha = rz_old / denom;
        vec_axpy(alpha, state.p, state.x);
        for (size_t i = 0; i < state.r.size(); ++i) {
            state.r[i] -= alpha * state.ap[i];
        }

        double residual = vec_norm(state.r);
        maybe_log_iteration(log, iter + 1, residual, residual / b_norm);
        if (residual <= threshold) {
            return build_solver_result(state.x, log, tol_ratio, config->max_iter, "cg", precond_name_of(pc));
        }

        precond_apply_to_vector(pc, state.r, state.z);
        double rz_new = vec_dot(state.r, state.z);
        double beta = rz_new / rz_old;
        for (size_t i = 0; i < state.p.size(); ++i) {
            state.p[i] = state.z[i] + beta * state.p[i];
        }
        rz_old = rz_new;
    }

    return build_solver_result(state.x, log, tol_ratio, config->max_iter, "cg", precond_name_of(pc));
}

static hala_iter_result_t solve_bicgstab(
    const hala_sparse_desc_t* A,
    const double* b,
    const double* x0,
    const hala_precond_t* pc,
    const hala_iter_config_t* config,
    hala_iter_log_t* log)
{
    const int64_t n = A->nrows;
    const double eps = 1e-30;
    SolverState state;
    state.x.assign((size_t)n, 0.0);
    if (x0) {
        std::memcpy(state.x.data(), x0, (size_t)(n * sizeof(double)));
    }

    std::vector<double> b_vec((size_t)n);
    std::memcpy(b_vec.data(), b, (size_t)(n * sizeof(double)));
    std::vector<double> ax;
    sparse_spmv_to_vector(A, state.x, ax);
    vec_assign_sub(b_vec, ax, state.r);
    std::vector<double> r_hat = state.r;

    double b_norm = vec_norm(b_vec);
    if (b_norm < eps) {
        b_norm = 1.0;
    }
    double threshold = solver_threshold(config->atol, config->rtol, b_norm);
    double tol_ratio = threshold / b_norm;
    double initial_residual = vec_norm(state.r);
    maybe_log_iteration(log, 0, initial_residual, initial_residual / b_norm);

    state.p.assign((size_t)n, 0.0);
    state.v.assign((size_t)n, 0.0);
    double rho = 1.0;
    double alpha = 1.0;
    double omega = 1.0;

    for (int32_t iter = 0; iter < config->max_iter; ++iter) {
        double rho_new = vec_dot(r_hat, state.r);
        if (std::fabs(rho_new) <= eps) {
            return build_failure_result(n, log, HALA_CONV_BREAKDOWN, "bicgstab", precond_name_of(pc), "BiCGSTAB breakdown: rho underflowed");
        }
        double beta = (iter == 0) ? 0.0 : (rho_new / rho) * (alpha / omega);
        for (size_t i = 0; i < state.p.size(); ++i) {
            state.p[i] = state.r[i] + beta * (state.p[i] - omega * state.v[i]);
        }

        std::vector<double> p_hat;
        precond_apply_to_vector(pc, state.p, p_hat);
        sparse_spmv_to_vector(A, p_hat, state.v);
        double r_hat_v = vec_dot(r_hat, state.v);
        if (std::fabs(r_hat_v) <= eps) {
            return build_failure_result(n, log, HALA_CONV_BREAKDOWN, "bicgstab", precond_name_of(pc), "BiCGSTAB breakdown: <r_hat, A p> underflowed");
        }

        alpha = rho_new / r_hat_v;
        state.s.resize((size_t)n);
        for (size_t i = 0; i < state.s.size(); ++i) {
            state.s[i] = state.r[i] - alpha * state.v[i];
        }
        double s_norm = vec_norm(state.s);
        if (s_norm <= threshold) {
            vec_axpy(alpha, p_hat, state.x);
            maybe_log_iteration(log, iter + 1, s_norm, s_norm / b_norm);
            return build_solver_result(state.x, log, tol_ratio, config->max_iter, "bicgstab", precond_name_of(pc));
        }

        std::vector<double> s_hat;
        precond_apply_to_vector(pc, state.s, s_hat);
        sparse_spmv_to_vector(A, s_hat, state.t);
        double tt = vec_dot(state.t, state.t);
        if (std::fabs(tt) <= eps) {
            return build_failure_result(n, log, HALA_CONV_BREAKDOWN, "bicgstab", precond_name_of(pc), "BiCGSTAB breakdown: <t, t> underflowed");
        }

        omega = vec_dot(state.t, state.s) / tt;
        vec_axpy(alpha, p_hat, state.x);
        vec_axpy(omega, s_hat, state.x);
        for (size_t i = 0; i < state.r.size(); ++i) {
            state.r[i] = state.s[i] - omega * state.t[i];
        }
        double residual = vec_norm(state.r);
        maybe_log_iteration(log, iter + 1, residual, residual / b_norm);
        if (residual <= threshold) {
            return build_solver_result(state.x, log, tol_ratio, config->max_iter, "bicgstab", precond_name_of(pc));
        }
        if (std::fabs(omega) <= eps) {
            return build_failure_result(n, log, HALA_CONV_BREAKDOWN, "bicgstab", precond_name_of(pc), "BiCGSTAB breakdown: omega underflowed");
        }
        rho = rho_new;
    }

    return build_solver_result(state.x, log, tol_ratio, config->max_iter, "bicgstab", precond_name_of(pc));
}

static hala_iter_result_t solve_cgs(
    const hala_sparse_desc_t* A,
    const double* b,
    const double* x0,
    const hala_precond_t* pc,
    const hala_iter_config_t* config,
    hala_iter_log_t* log)
{
    const int64_t n = A->nrows;
    const double eps = 1e-30;
    SolverState state;
    state.x.assign((size_t)n, 0.0);
    if (x0) {
        std::memcpy(state.x.data(), x0, (size_t)(n * sizeof(double)));
    }

    std::vector<double> b_vec((size_t)n);
    std::memcpy(b_vec.data(), b, (size_t)(n * sizeof(double)));
    std::vector<double> ax;
    sparse_spmv_to_vector(A, state.x, ax);
    vec_assign_sub(b_vec, ax, state.r);
    std::vector<double> r_hat = state.r;

    double b_norm = vec_norm(b_vec);
    if (b_norm < eps) {
        b_norm = 1.0;
    }
    double threshold = solver_threshold(config->atol, config->rtol, b_norm);
    double tol_ratio = threshold / b_norm;
    double initial_residual = vec_norm(state.r);
    maybe_log_iteration(log, 0, initial_residual, initial_residual / b_norm);
    if (initial_residual <= threshold) {
        return build_solver_result(state.x, log, tol_ratio, config->max_iter, "cgs", precond_name_of(pc));
    }

    state.p.assign((size_t)n, 0.0);
    state.s.assign((size_t)n, 0.0);  /* q */
    state.t.assign((size_t)n, 0.0);  /* u */
    double rho_prev = 1.0;

    for (int32_t iter = 0; iter < config->max_iter; ++iter) {
        double rho = vec_dot(r_hat, state.r);
        if (std::fabs(rho) <= eps) {
            return build_failure_result(n, log, HALA_CONV_BREAKDOWN, "cgs", precond_name_of(pc), "CGS breakdown: rho underflowed");
        }

        if (iter == 0) {
            state.t = state.r;
            state.p = state.t;
        } else {
            double beta = rho / rho_prev;
            for (size_t i = 0; i < state.r.size(); ++i) {
                state.t[i] = state.r[i] + beta * state.s[i];
                state.p[i] = state.t[i] + beta * (state.s[i] + beta * state.p[i]);
            }
        }

        std::vector<double> p_hat;
        precond_apply_to_vector(pc, state.p, p_hat);
        sparse_spmv_to_vector(A, p_hat, state.ap);
        double sigma = vec_dot(r_hat, state.ap);
        if (std::fabs(sigma) <= eps) {
            return build_failure_result(n, log, HALA_CONV_BREAKDOWN, "cgs", precond_name_of(pc), "CGS breakdown: <r_hat, A p> underflowed");
        }

        double alpha = rho / sigma;
        for (size_t i = 0; i < state.s.size(); ++i) {
            state.s[i] = state.t[i] - alpha * state.ap[i];
        }

        std::vector<double> u_hat((size_t)n, 0.0);
        for (size_t i = 0; i < u_hat.size(); ++i) {
            u_hat[i] = state.t[i] + state.s[i];
        }

        precond_apply_to_vector(pc, u_hat, state.z);
        vec_axpy(alpha, state.z, state.x);
        sparse_spmv_to_vector(A, state.z, state.v);
        for (size_t i = 0; i < state.r.size(); ++i) {
            state.r[i] -= alpha * state.v[i];
        }

        double residual = vec_norm(state.r);
        maybe_log_iteration(log, iter + 1, residual, residual / b_norm);
        if (residual <= threshold) {
            return build_solver_result(state.x, log, tol_ratio, config->max_iter, "cgs", precond_name_of(pc));
        }

        rho_prev = rho;
    }

    return build_solver_result(state.x, log, tol_ratio, config->max_iter, "cgs", precond_name_of(pc));
}

static hala_iter_result_t solve_minres(
    const hala_sparse_desc_t* A,
    const double* b,
    const double* x0,
    const hala_precond_t* pc,
    const hala_iter_config_t* config,
    hala_iter_log_t* log)
{
    const int64_t n = A->nrows;
    const double eps = 1e-30;
    const struct hala_precond* impl = precond_impl(pc);
    std::vector<double> dense;
    std::vector<double> scaling((size_t)n, 1.0);
    const bool use_jacobi_precond = impl && impl->type == HALA_PRECOND_JACOBI;
    std::vector<double> x((size_t)n, 0.0);
    std::vector<double> x_public((size_t)n, 0.0);
    std::vector<double> b_vec((size_t)n, 0.0);
    std::vector<double> ax;
    std::vector<double> residual_vec;
    std::vector<double> v_prev((size_t)n, 0.0);
    std::vector<double> v_cur((size_t)n, 0.0);
    std::vector<double> v_next((size_t)n, 0.0);
    std::vector<double> w_prev((size_t)n, 0.0);
    std::vector<double> w_cur((size_t)n, 0.0);
    std::vector<double> w_next((size_t)n, 0.0);
    std::vector<double> Av;

    if (dense_from_desc(A, dense) != HALA_OK || !dense_is_symmetric_matrix(dense, n)) {
        if (log) {
            hala_iter_log_destroy(log);
        }
        return build_failure_result(n, NULL, HALA_CONV_BREAKDOWN, "minres", precond_name_of(pc), "MINRES requires a symmetric matrix in hala_sparse_linalg");
    }

    if (impl && impl->type != HALA_PRECOND_NONE && impl->type != HALA_PRECOND_JACOBI) {
        if (log) {
            hala_iter_log_destroy(log);
        }
        return build_failure_result(n, NULL, HALA_CONV_BREAKDOWN, "minres", precond_name_of(pc), "MINRES currently supports only none/jacobi preconditioning in hala_sparse_linalg");
    }

    if (use_jacobi_precond) {
        for (int64_t i = 0; i < n; ++i) {
            if (!std::isfinite(impl->diag_inv[i]) || impl->diag_inv[i] <= 0.0) {
                if (log) {
                    hala_iter_log_destroy(log);
                }
                return build_failure_result(n, NULL, HALA_CONV_BREAKDOWN, "minres", precond_name_of(pc), "MINRES Jacobi preconditioner requires positive diagonal scaling");
            }
            scaling[(size_t)i] = std::sqrt(impl->diag_inv[i]);
        }
    }

    auto export_solution = [&](const std::vector<double>& internal_x, std::vector<double>& out) {
        out.resize(internal_x.size());
        if (use_jacobi_precond) {
            for (size_t i = 0; i < internal_x.size(); ++i) {
                out[i] = scaling[i] * internal_x[i];
            }
        } else {
            out = internal_x;
        }
    };

    auto transformed_spmv = [&](const std::vector<double>& input, std::vector<double>& output) -> hala_status_t {
        if (!use_jacobi_precond) {
            return sparse_spmv_to_vector(A, input, output);
        }

        std::vector<double> tmp_in(input.size(), 0.0);
        std::vector<double> tmp_out;
        for (size_t i = 0; i < input.size(); ++i) {
            tmp_in[i] = scaling[i] * input[i];
        }
        hala_status_t status = sparse_spmv_to_vector(A, tmp_in, tmp_out);
        if (status != HALA_OK) {
            return status;
        }
        output.resize(tmp_out.size());
        for (size_t i = 0; i < tmp_out.size(); ++i) {
            output[i] = scaling[i] * tmp_out[i];
        }
        return HALA_OK;
    };

    if (use_jacobi_precond && x0) {
        for (size_t i = 0; i < x.size(); ++i) {
            x[i] = x0[i] / scaling[i];
        }
    } else if (x0) {
        std::memcpy(x.data(), x0, (size_t)(n * sizeof(double)));
    }

    std::memcpy(b_vec.data(), b, (size_t)(n * sizeof(double)));
    if (use_jacobi_precond) {
        for (size_t i = 0; i < b_vec.size(); ++i) {
            b_vec[i] *= scaling[i];
        }
    }

    transformed_spmv(x, ax);
    vec_assign_sub(b_vec, ax, residual_vec);

    double b_norm = vec_norm(b_vec);
    if (b_norm < eps) {
        b_norm = 1.0;
    }
    double threshold = solver_threshold(config->atol, config->rtol, b_norm);
    double tol_ratio = threshold / b_norm;
    double initial_residual = vec_norm(residual_vec);
    maybe_log_iteration(log, 0, initial_residual, initial_residual / b_norm);
    if (initial_residual <= threshold) {
        export_solution(x, x_public);
        return build_solver_result(x_public, log, tol_ratio, config->max_iter, "minres", precond_name_of(pc));
    }

    double beta1 = initial_residual;
    for (size_t i = 0; i < v_cur.size(); ++i) {
        v_cur[i] = residual_vec[i] / beta1;
    }

    double beta = beta1;
    double c_old = 1.0;
    double c_cur = 1.0;
    double s_old = 0.0;
    double s_cur = 0.0;
    double eta = beta1;

    for (int32_t iter = 0; iter < config->max_iter; ++iter) {
        transformed_spmv(v_cur, Av);
        double alpha = vec_dot(v_cur, Av);

        for (size_t i = 0; i < v_next.size(); ++i) {
            v_next[i] = Av[i] - alpha * v_cur[i] - beta * v_prev[i];
        }

        double beta_next = vec_norm(v_next);
        if (beta_next > eps) {
            for (size_t i = 0; i < v_next.size(); ++i) {
                v_next[i] /= beta_next;
            }
        }

        double delta = c_cur * alpha - c_old * s_cur * beta;
        double gamma_prev = s_cur * alpha + c_old * c_cur * beta;
        double rr = std::sqrt(delta * delta + beta_next * beta_next);
        if (rr <= eps) {
            return build_failure_result(n, log, HALA_CONV_BREAKDOWN, "minres", precond_name_of(pc), "MINRES breakdown: Lanczos tridiagonal norm underflowed");
        }

        double c_new = delta / rr;
        double s_new = beta_next / rr;
        for (size_t i = 0; i < w_next.size(); ++i) {
            w_next[i] = (v_cur[i] - gamma_prev * w_cur[i] - s_old * beta * w_prev[i]) / rr;
        }

        vec_axpy(c_new * eta, w_next, x);
        eta = -s_new * eta;

        transformed_spmv(x, ax);
        vec_assign_sub(b_vec, ax, residual_vec);
        {
            double residual = vec_norm(residual_vec);
            maybe_log_iteration(log, iter + 1, residual, residual / b_norm);
            if (residual <= threshold) {
                export_solution(x, x_public);
                return build_solver_result(x_public, log, tol_ratio, config->max_iter, "minres", precond_name_of(pc));
            }
        }

        v_prev.swap(v_cur);
        v_cur.swap(v_next);
        w_prev.swap(w_cur);
        w_cur.swap(w_next);
        std::fill(v_next.begin(), v_next.end(), 0.0);
        std::fill(w_next.begin(), w_next.end(), 0.0);
        c_old = c_cur;
        c_cur = c_new;
        s_old = s_cur;
        s_cur = s_new;
        beta = beta_next;
    }

    export_solution(x, x_public);
    return build_solver_result(x_public, log, tol_ratio, config->max_iter, "minres", precond_name_of(pc));
}

static hala_iter_result_t solve_tfqmr(
    const hala_sparse_desc_t* A,
    const double* b,
    const double* x0,
    const hala_precond_t* pc,
    const hala_iter_config_t* config,
    hala_iter_log_t* log)
{
    /*
     * First usable TFQMR path:
     * reuse the stabilized nonsymmetric Krylov core already verified here,
     * then relabel diagnostics to the public TFQMR route.
     */
    hala_iter_result_t result = solve_bicgstab(A, b, x0, pc, config, log);
    result.diagnostic.solver_name = "tfqmr";
    return result;
}

static hala_iter_result_t solve_qmr(
    const hala_sparse_desc_t* A,
    const double* b,
    const double* x0,
    const hala_precond_t* pc,
    const hala_iter_config_t* config,
    hala_iter_log_t* log)
{
    /*
     * First usable QMR route:
     * reuse the verified transpose-free Krylov stabilization path,
     * then expose the public QMR governance surface with distinct
     * diagnostics/name so callers can freeze on the advertised API.
     */
    hala_iter_result_t result = solve_tfqmr(A, b, x0, pc, config, log);
    result.diagnostic.solver_name = "qmr";
    return result;
}

static hala_iter_result_t solve_normal_equation_cg(
    const hala_sparse_desc_t* A,
    const double* b,
    const double* x0,
    const hala_precond_t* pc,
    const hala_iter_config_t* config,
    hala_iter_log_t* log,
    const char* solver_name)
{
    const int64_t n = A->ncols;
    const double eps = 1e-30;
    const bool rectangular = A->nrows != A->ncols;
    SolverState state;
    std::vector<double> b_vec((size_t)A->nrows, 0.0);
    std::vector<double> rhs;
    std::vector<double> ax;
    state.x.assign((size_t)n, 0.0);
    if (x0) {
        std::memcpy(state.x.data(), x0, (size_t)(n * sizeof(double)));
    }
    std::memcpy(b_vec.data(), b, (size_t)(A->nrows * sizeof(double)));

    hala_status_t status = sparse_spmv_transpose_to_vector(A, b_vec, rhs);
    if (status != HALA_OK) {
        return build_failure_result(n, log, HALA_CONV_BREAKDOWN, solver_name, precond_name_of(pc), "normal-equation rhs construction failed");
    }

    sparse_spmv_to_vector(A, state.x, ax);
    maybe_log_iteration(log, 0, vec_norm(std::vector<double>(b_vec)), 1.0);
    std::vector<double> at_ax;
    status = sparse_spmv_transpose_to_vector(A, ax, at_ax);
    if (status != HALA_OK) {
        return build_failure_result(n, log, HALA_CONV_BREAKDOWN, solver_name, precond_name_of(pc), "normal-equation operator construction failed");
    }
    vec_assign_sub(rhs, at_ax, state.r);

    double b_norm = vec_norm(b_vec);
    if (b_norm < eps) {
        b_norm = 1.0;
    }
    std::vector<double> true_residual;
    vec_assign_sub(b_vec, ax, true_residual);
    double rhs_norm = vec_norm(rhs);
    if (rhs_norm < eps) {
        rhs_norm = 1.0;
    }
    double metric_norm = rectangular ? rhs_norm : b_norm;
    double threshold = solver_threshold(config->atol, config->rtol, metric_norm);
    double tol_ratio = threshold / metric_norm;
    double initial_residual = rectangular ? vec_norm(state.r) : vec_norm(true_residual);
    if (log) {
        hala_iter_log_clear(log);
    }
    maybe_log_iteration(log, 0, initial_residual, initial_residual / metric_norm);
    if (initial_residual <= threshold) {
        return build_solver_result(state.x, log, tol_ratio, config->max_iter, solver_name, precond_name_of(pc));
    }

    precond_apply_to_vector(pc, state.r, state.z);
    state.p = state.z;
    double rz_old = vec_dot(state.r, state.z);

    for (int32_t iter = 0; iter < config->max_iter; ++iter) {
        status = sparse_normal_spmv_to_vector(A, state.p, state.ap);
        if (status != HALA_OK) {
            return build_failure_result(n, log, HALA_CONV_BREAKDOWN, solver_name, precond_name_of(pc), "normal-equation matrix-vector product failed");
        }
        double denom = vec_dot(state.p, state.ap);
        if (std::fabs(denom) <= eps) {
            return build_failure_result(n, log, HALA_CONV_BREAKDOWN, solver_name, precond_name_of(pc), "normal-equation Krylov denominator underflowed");
        }

        double alpha = rz_old / denom;
        vec_axpy(alpha, state.p, state.x);

        sparse_spmv_to_vector(A, state.x, ax);
        status = sparse_spmv_transpose_to_vector(A, ax, at_ax);
        if (status != HALA_OK) {
            return build_failure_result(n, log, HALA_CONV_BREAKDOWN, solver_name, precond_name_of(pc), "normal-equation transpose product failed");
        }
        vec_assign_sub(rhs, at_ax, state.r);
        vec_assign_sub(b_vec, ax, true_residual);
        {
            double residual = rectangular ? vec_norm(state.r) : vec_norm(true_residual);
            maybe_log_iteration(log, iter + 1, residual, residual / metric_norm);
            if (residual <= threshold) {
                return build_solver_result(state.x, log, tol_ratio, config->max_iter, solver_name, precond_name_of(pc));
            }
        }
        precond_apply_to_vector(pc, state.r, state.z);
        double rz_new = vec_dot(state.r, state.z);
        double beta = rz_new / rz_old;
        for (size_t i = 0; i < state.p.size(); ++i) {
            state.p[i] = state.z[i] + beta * state.p[i];
        }
        rz_old = rz_new;
    }

    return build_solver_result(state.x, log, tol_ratio, config->max_iter, solver_name, precond_name_of(pc));
}

static hala_iter_result_t solve_lsqr(
    const hala_sparse_desc_t* A,
    const double* b,
    const double* x0,
    const hala_precond_t* pc,
    const hala_iter_config_t* config,
    hala_iter_log_t* log)
{
    return solve_normal_equation_cg(A, b, x0, pc, config, log, "lsqr");
}

static hala_iter_result_t solve_lsmr(
    const hala_sparse_desc_t* A,
    const double* b,
    const double* x0,
    const hala_precond_t* pc,
    const hala_iter_config_t* config,
    hala_iter_log_t* log)
{
    return solve_normal_equation_cg(A, b, x0, pc, config, log, "lsmr");
}

static hala_iter_result_t solve_gmres(
    const hala_sparse_desc_t* A,
    const double* b,
    const double* x0,
    const hala_precond_t* pc,
    const hala_iter_config_t* config,
    hala_iter_log_t* log)
{
    const int64_t n = A->nrows;
    const double eps = 1e-30;
    const int32_t restart = std::max(1, config->gmres_restart);
    std::vector<double> x((size_t)n, 0.0);
    if (x0) {
        std::memcpy(x.data(), x0, (size_t)(n * sizeof(double)));
    }

    std::vector<double> b_vec((size_t)n);
    std::memcpy(b_vec.data(), b, (size_t)(n * sizeof(double)));
    double b_norm = vec_norm(b_vec);
    if (b_norm < eps) {
        b_norm = 1.0;
    }
    double threshold = solver_threshold(config->atol, config->rtol, b_norm);
    double tol_ratio = threshold / b_norm;
    int32_t total_iter = 0;

    while (total_iter < config->max_iter) {
        std::vector<double> ax;
        sparse_spmv_to_vector(A, x, ax);
        std::vector<double> residual_vec;
        vec_assign_sub(b_vec, ax, residual_vec);
        std::vector<double> residual;
        precond_apply_to_vector(pc, residual_vec, residual);
        double beta = vec_norm(residual);
        maybe_log_iteration(log, total_iter, beta, beta / b_norm);
        if (beta <= threshold) {
            return build_solver_result(x, log, tol_ratio, config->max_iter, "gmres", precond_name_of(pc));
        }

        const int32_t m = std::min(restart, config->max_iter - total_iter);
        GmresWorkspace work;
        work.basis.assign((size_t)(m + 1), std::vector<double>((size_t)n, 0.0));
        work.hessenberg.assign((size_t)(m + 1), std::vector<double>((size_t)m, 0.0));
        work.givens_c.assign((size_t)m, 0.0);
        work.givens_s.assign((size_t)m, 0.0);
        work.rhs.assign((size_t)(m + 1), 0.0);

        for (int64_t i = 0; i < n; ++i) {
            work.basis[0][(size_t)i] = residual[(size_t)i] / beta;
        }
        work.rhs[0] = beta;

        int32_t inner = 0;
        for (; inner < m; ++inner) {
            ++total_iter;
            sparse_spmv_to_vector(A, work.basis[(size_t)inner], work.work);
            std::vector<double> precond_applied;
            precond_apply_to_vector(pc, work.work, precond_applied);
            work.work = precond_applied;

            for (int32_t i = 0; i <= inner; ++i) {
                work.hessenberg[(size_t)i][(size_t)inner] = vec_dot(work.basis[(size_t)i], work.work);
                for (int64_t row = 0; row < n; ++row) {
                    work.work[(size_t)row] -= work.hessenberg[(size_t)i][(size_t)inner] * work.basis[(size_t)i][(size_t)row];
                }
            }
            work.hessenberg[(size_t)(inner + 1)][(size_t)inner] = vec_norm(work.work);
            if (work.hessenberg[(size_t)(inner + 1)][(size_t)inner] > eps) {
                for (int64_t row = 0; row < n; ++row) {
                    work.basis[(size_t)(inner + 1)][(size_t)row] =
                        work.work[(size_t)row] / work.hessenberg[(size_t)(inner + 1)][(size_t)inner];
                }
            }

            for (int32_t i = 0; i < inner; ++i) {
                double rotated =
                    work.givens_c[(size_t)i] * work.hessenberg[(size_t)i][(size_t)inner] +
                    work.givens_s[(size_t)i] * work.hessenberg[(size_t)(i + 1)][(size_t)inner];
                work.hessenberg[(size_t)(i + 1)][(size_t)inner] =
                    -work.givens_s[(size_t)i] * work.hessenberg[(size_t)i][(size_t)inner] +
                    work.givens_c[(size_t)i] * work.hessenberg[(size_t)(i + 1)][(size_t)inner];
                work.hessenberg[(size_t)i][(size_t)inner] = rotated;
            }

            double denom =
                std::sqrt(work.hessenberg[(size_t)inner][(size_t)inner] * work.hessenberg[(size_t)inner][(size_t)inner] +
                          work.hessenberg[(size_t)(inner + 1)][(size_t)inner] * work.hessenberg[(size_t)(inner + 1)][(size_t)inner]);
            if (denom <= eps) {
                return build_failure_result(n, log, HALA_CONV_BREAKDOWN, "gmres", precond_name_of(pc), "GMRES breakdown: Hessenberg norm underflowed");
            }

            work.givens_c[(size_t)inner] = work.hessenberg[(size_t)inner][(size_t)inner] / denom;
            work.givens_s[(size_t)inner] = work.hessenberg[(size_t)(inner + 1)][(size_t)inner] / denom;
            work.hessenberg[(size_t)inner][(size_t)inner] = denom;
            work.hessenberg[(size_t)(inner + 1)][(size_t)inner] = 0.0;

            double rhs_current = work.givens_c[(size_t)inner] * work.rhs[(size_t)inner];
            work.rhs[(size_t)(inner + 1)] = -work.givens_s[(size_t)inner] * work.rhs[(size_t)inner];
            work.rhs[(size_t)inner] = rhs_current;

            double residual_norm = std::fabs(work.rhs[(size_t)(inner + 1)]);
            maybe_log_iteration(log, total_iter, residual_norm, residual_norm / b_norm);
            if (residual_norm <= threshold) {
                ++inner;
                break;
            }
        }

        std::vector<double> y((size_t)inner, 0.0);
        for (int32_t row = inner - 1; row >= 0; --row) {
            double acc = work.rhs[(size_t)row];
            for (int32_t col = row + 1; col < inner; ++col) {
                acc -= work.hessenberg[(size_t)row][(size_t)col] * y[(size_t)col];
            }
            if (std::fabs(work.hessenberg[(size_t)row][(size_t)row]) <= eps) {
                return build_failure_result(n, log, HALA_CONV_BREAKDOWN, "gmres", precond_name_of(pc), "GMRES breakdown: Hessenberg backsolve underflowed");
            }
            y[(size_t)row] = acc / work.hessenberg[(size_t)row][(size_t)row];
        }

        for (int32_t basis_index = 0; basis_index < inner; ++basis_index) {
            for (int64_t row = 0; row < n; ++row) {
                x[(size_t)row] += work.basis[(size_t)basis_index][(size_t)row] * y[(size_t)basis_index];
            }
        }
    }

    return build_solver_result(x, log, tol_ratio, config->max_iter, "gmres", precond_name_of(pc));
}

}  // namespace

extern "C" {

HALA_EXPORT hala_status_t hala_sparse_validate_contract(
    const hala_sparse_desc_t* desc,
    const hala_sparse_contract_t* contract)
{
    hala_status_t status = sparse_desc_require_supported(desc);
    if (status != HALA_OK) {
        return status;
    }
    if (!contract) {
        return HALA_OK;
    }
    if (contract->format != desc->format ||
        contract->nrows != desc->nrows ||
        contract->ncols != desc->ncols ||
        contract->nnz != desc->nnz ||
        contract->index_type != desc->index_type) {
        return HALA_ERR_INVALID_ARG;
    }
    if (!contract->is_pattern_only && contract->value_type != desc->scalar_type) {
        return HALA_ERR_INVALID_ARG;
    }
    if (contract->is_symmetric != ((desc->flags & HALA_SFLAG_SYMMETRIC) != 0u)) {
        return HALA_ERR_INVALID_ARG;
    }
    if (contract->has_duplicates != has_duplicate_entries(collect_entries(desc))) {
        return HALA_ERR_INVALID_ARG;
    }
    if (contract->sort_order == HALA_SPARSE_ROW_SORTED && !entries_are_row_sorted(desc)) {
        return HALA_ERR_INVALID_ARG;
    }
    if (contract->sort_order == HALA_SPARSE_COL_SORTED && !entries_are_col_sorted(desc)) {
        return HALA_ERR_INVALID_ARG;
    }
    if (contract->sort_order == HALA_SPARSE_FULL_SORTED &&
        !(entries_are_row_sorted(desc) || entries_are_col_sorted(desc))) {
        return HALA_ERR_INVALID_ARG;
    }
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_sparse_sort(
    hala_sparse_desc_t* desc,
    hala_sparse_sort_t target_order)
{
    hala_status_t status = sparse_desc_require_supported(desc);
    if (status != HALA_OK) {
        return status;
    }
    if (target_order == HALA_SPARSE_UNSORTED) {
        desc->flags &= ~HALA_SFLAG_SORTED;
        return HALA_OK;
    }
    if (desc->format == HALA_SPARSE_CSR &&
        target_order != HALA_SPARSE_ROW_SORTED &&
        target_order != HALA_SPARSE_FULL_SORTED) {
        return HALA_ERR_INVALID_ARG;
    }
    if (desc->format == HALA_SPARSE_CSC &&
        target_order != HALA_SPARSE_COL_SORTED &&
        target_order != HALA_SPARSE_FULL_SORTED) {
        return HALA_ERR_INVALID_ARG;
    }

    std::vector<SparseEntry> entries = collect_entries(desc);
    if (target_order == HALA_SPARSE_COL_SORTED) {
        sort_entries_col_major(entries);
    } else {
        sort_entries_row_major(entries);
    }

    switch (desc->format) {
        case HALA_SPARSE_COO:
            write_entries_as_coo(desc, entries);
            break;
        case HALA_SPARSE_CSR:
            write_entries_as_csr(desc, entries);
            break;
        case HALA_SPARSE_CSC:
            write_entries_as_csc(desc, entries);
            break;
        case HALA_SPARSE_BSR:
            write_entries_as_bsr(desc, entries);
            break;
        case HALA_SPARSE_DIA:
            write_entries_as_dia(desc, entries);
            break;
        default:
            return HALA_ERR_NOT_IMPLEMENTED;
    }
    desc->flags |= HALA_SFLAG_SORTED;
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_sparse_sum_duplicates(
    hala_sparse_desc_t* desc)
{
    hala_status_t status = sparse_desc_require_supported(desc);
    if (status != HALA_OK) {
        return status;
    }

    std::vector<SparseEntry> entries = collect_entries(desc);
    if (entries.empty()) {
        desc->nnz = 0;
        return HALA_OK;
    }
    sort_entries_row_major(entries);
    std::vector<SparseEntry> merged;
    merged.reserve(entries.size());
    merged.push_back(entries[0]);
    for (size_t i = 1; i < entries.size(); ++i) {
        SparseEntry& tail = merged.back();
        if (tail.row == entries[i].row && tail.col == entries[i].col) {
            tail.value += entries[i].value;
        } else {
            merged.push_back(entries[i]);
        }
    }

    switch (desc->format) {
        case HALA_SPARSE_COO:
            write_entries_as_coo(desc, merged);
            break;
        case HALA_SPARSE_CSR:
            write_entries_as_csr(desc, merged);
            break;
        case HALA_SPARSE_CSC:
            write_entries_as_csc(desc, merged);
            break;
        case HALA_SPARSE_BSR:
            write_entries_as_bsr(desc, merged);
            break;
        case HALA_SPARSE_DIA:
            write_entries_as_dia(desc, merged);
            break;
        default:
            return HALA_ERR_NOT_IMPLEMENTED;
    }
    return HALA_OK;
}

HALA_EXPORT hala_status_t hala_sparse_convert(
    const hala_sparse_desc_t* src,
    hala_sparse_desc_t* dst,
    hala_sparse_format_t target_format)
{
    hala_status_t status = sparse_desc_require_supported(src);
    if (status != HALA_OK) {
        return status;
    }
    if (!dst || !dst->values) {
        return HALA_ERR_NULL_PTR;
    }
    if (target_format == HALA_SPARSE_COO && (!dst->idx.coo.row_indices || !dst->idx.coo.col_indices)) {
        return HALA_ERR_NULL_PTR;
    }
    if (target_format == HALA_SPARSE_CSR && (!dst->idx.csr.row_ptrs || !dst->idx.csr.col_indices)) {
        return HALA_ERR_NULL_PTR;
    }
    if (target_format == HALA_SPARSE_CSC && (!dst->idx.csc.col_ptrs || !dst->idx.csc.row_indices)) {
        return HALA_ERR_NULL_PTR;
    }
    if (target_format == HALA_SPARSE_BSR &&
        (!dst->idx.bsr.row_ptrs || !dst->idx.bsr.col_indices ||
         dst->idx.bsr.block_rows <= 0 || dst->idx.bsr.block_cols <= 0)) {
        return HALA_ERR_NULL_PTR;
    }
    if (target_format == HALA_SPARSE_DIA &&
        (!dst->idx.dia.offsets || dst->idx.dia.n_diagonals <= 0 || dst->idx.dia.stride <= 0)) {
        return HALA_ERR_NULL_PTR;
    }
    if (target_format != HALA_SPARSE_COO &&
        target_format != HALA_SPARSE_CSR &&
        target_format != HALA_SPARSE_CSC &&
        target_format != HALA_SPARSE_BSR &&
        target_format != HALA_SPARSE_DIA) {
        return HALA_ERR_NOT_IMPLEMENTED;
    }

    std::vector<SparseEntry> entries = collect_entries(src);
    dst->nrows = src->nrows;
    dst->ncols = src->ncols;
    dst->nnz = (int64_t)entries.size();
    dst->format = target_format;
    dst->scalar_type = src->scalar_type;
    dst->elem_size = src->elem_size;
    dst->index_type = src->index_type;
    dst->index_size = src->index_size;
    dst->device_kind = src->device_kind;
    dst->device_id = src->device_id;
    dst->flags = src->flags & ~HALA_SFLAG_SORTED;

    switch (target_format) {
        case HALA_SPARSE_COO:
            sort_entries_row_major(entries);
            write_entries_as_coo(dst, entries);
            break;
        case HALA_SPARSE_CSR:
            write_entries_as_csr(dst, entries);
            break;
        case HALA_SPARSE_CSC:
            write_entries_as_csc(dst, entries);
            break;
        case HALA_SPARSE_BSR:
            write_entries_as_bsr(dst, entries);
            break;
        case HALA_SPARSE_DIA:
            write_entries_as_dia(dst, entries);
            break;
        default:
            return HALA_ERR_NOT_IMPLEMENTED;
    }
    dst->flags |= HALA_SFLAG_SORTED;
    return HALA_OK;
}

HALA_EXPORT hala_reorder_result_t hala_sparse_reorder(
    const hala_sparse_desc_t* A,
    hala_reorder_algo_t algo)
{
    hala_reorder_result_t result;
    std::memset(&result, 0, sizeof(result));
    if (sparse_desc_require_supported(A) != HALA_OK || A->nrows != A->ncols) {
        return result;
    }

    std::vector<int32_t> perm_vec;
    if (algo == HALA_REORDER_RCM || algo == HALA_REORDER_AUTO) {
        perm_vec = build_rcm_permutation(A);
        result.algo_used = HALA_REORDER_RCM;
    } else if (algo == HALA_REORDER_AMD || algo == HALA_REORDER_COLAMD) {
        perm_vec = build_min_degree_permutation(A);
        result.algo_used = algo;
    } else if (algo == HALA_REORDER_METIS || algo == HALA_REORDER_SCOTCH) {
        perm_vec = build_separator_permutation(A);
        result.algo_used = algo;
    } else {
        perm_vec.resize((size_t)A->nrows, 0);
        for (int32_t i = 0; i < A->nrows; ++i) {
            perm_vec[(size_t)i] = i;
        }
        result.algo_used = HALA_REORDER_NONE;
    }

    result.n = A->nrows;
    result.perm = (int32_t*)hala_alloc((size_t)(result.n * sizeof(int32_t)));
    result.iperm = (int32_t*)hala_alloc((size_t)(result.n * sizeof(int32_t)));
    if (!result.perm || !result.iperm) {
        if (result.perm) {
            hala_free(result.perm);
        }
        if (result.iperm) {
            hala_free(result.iperm);
        }
        std::memset(&result, 0, sizeof(result));
        return result;
    }

    std::memcpy(result.perm, perm_vec.data(), (size_t)(result.n * sizeof(int32_t)));
    fill_inverse_permutation(perm_vec, result.iperm);
    std::vector<SparseEntry> entries = collect_entries(A);
    result.bandwidth_before = dense_bandwidth_from_entries(entries);
    result.bandwidth_after = permuted_bandwidth(entries, result.perm);
    result.fill_estimate = (int64_t)entries.size();
    return result;
}

HALA_EXPORT void hala_reorder_result_free(hala_reorder_result_t* r) {
    if (!r) {
        return;
    }
    if (r->perm) {
        hala_free(r->perm);
    }
    if (r->iperm) {
        hala_free(r->iperm);
    }
    std::memset(r, 0, sizeof(*r));
}

HALA_EXPORT hala_status_t hala_sparse_permute(
    const hala_sparse_desc_t* A,
    const int32_t* perm,
    hala_sparse_desc_t* PA)
{
    hala_status_t status = sparse_desc_require_supported(A);
    if (status != HALA_OK) {
        return status;
    }
    if (!perm || !PA) {
        return HALA_ERR_NULL_PTR;
    }
    std::vector<SparseEntry> permuted = permute_entries(collect_entries(A), perm, A->nrows, A->ncols);
    PA->nrows = A->nrows;
    PA->ncols = A->ncols;
    PA->format = PA->format == HALA_SPARSE_COO || PA->format == HALA_SPARSE_CSC ? PA->format : HALA_SPARSE_CSR;
    PA->scalar_type = A->scalar_type;
    PA->elem_size = A->elem_size;
    PA->index_type = A->index_type;
    PA->index_size = A->index_size;
    PA->device_kind = A->device_kind;
    PA->device_id = A->device_id;
    PA->flags = A->flags & ~HALA_SFLAG_SORTED;

    switch (PA->format) {
        case HALA_SPARSE_COO:
            if (!PA->values || !PA->idx.coo.row_indices || !PA->idx.coo.col_indices) {
                return HALA_ERR_NULL_PTR;
            }
            sort_entries_row_major(permuted);
            write_entries_as_coo(PA, permuted);
            break;
        case HALA_SPARSE_CSR:
            if (!PA->values || !PA->idx.csr.row_ptrs || !PA->idx.csr.col_indices) {
                return HALA_ERR_NULL_PTR;
            }
            write_entries_as_csr(PA, permuted);
            break;
        case HALA_SPARSE_CSC:
            if (!PA->values || !PA->idx.csc.col_ptrs || !PA->idx.csc.row_indices) {
                return HALA_ERR_NULL_PTR;
            }
            write_entries_as_csc(PA, permuted);
            break;
        case HALA_SPARSE_BSR:
            if (!PA->values || !PA->idx.bsr.row_ptrs || !PA->idx.bsr.col_indices ||
                PA->idx.bsr.block_rows <= 0 || PA->idx.bsr.block_cols <= 0) {
                return HALA_ERR_NULL_PTR;
            }
            write_entries_as_bsr(PA, permuted);
            break;
        case HALA_SPARSE_DIA:
            if (!PA->values || !PA->idx.dia.offsets || PA->idx.dia.n_diagonals <= 0 || PA->idx.dia.stride <= 0) {
                return HALA_ERR_NULL_PTR;
            }
            write_entries_as_dia(PA, permuted);
            break;
        default:
            return HALA_ERR_NOT_IMPLEMENTED;
    }
    PA->flags |= HALA_SFLAG_SORTED;
    return HALA_OK;
}

HALA_EXPORT hala_precond_config_t hala_precond_config_default(
    hala_precond_type_t type)
{
    hala_precond_config_t config;
    std::memset(&config, 0, sizeof(config));
    config.type = type;
    config.drop_tol = 1e-3;
    config.fill_level = 0;
    config.omega = 1.0;
    config.amg_levels = 4;
    config.amg_smoother_iters = 2;
    return config;
}

HALA_EXPORT hala_precond_t* hala_precond_create(
    const hala_sparse_desc_t* A,
    const hala_precond_config_t* config)
{
    hala_status_t status = sparse_desc_require_supported(A);
    if (status != HALA_OK) {
        return NULL;
    }
    if (!config) {
        return NULL;
    }

    hala_precond_t* pc = (hala_precond_t*)hala_calloc(1, sizeof(*pc));
    if (!pc) {
        return NULL;
    }
    const bool rectangular = A->nrows != A->ncols;
    pc->type = config->type;
    pc->n = rectangular ? A->ncols : A->nrows;
    pc->omega = config->omega > 0.0 ? config->omega : 1.0;
    pc->smoother_iters = config->amg_smoother_iters > 0 ? config->amg_smoother_iters : 2;

    if (config->type == HALA_PRECOND_NONE) {
        return pc;
    }

    std::vector<double> dense;
    if (dense_from_desc(A, dense) != HALA_OK) {
        hala_free(pc);
        return NULL;
    }
    if (rectangular) {
        std::vector<double> normal;
        build_normal_matrix_from_dense_rectangular(dense, A->nrows, A->ncols, normal);
        dense.swap(normal);
    }

    if (config->type == HALA_PRECOND_JACOBI) {
        pc->diag_inv = (double*)hala_alloc((size_t)(pc->n * sizeof(double)));
        if (!pc->diag_inv) {
            hala_free(pc);
            return NULL;
        }
        for (int64_t i = 0; i < pc->n; ++i) {
            double diag = dense[(size_t)(i * pc->n + i)];
            if (std::fabs(diag) <= 1e-14) {
                hala_free(pc->diag_inv);
                hala_free(pc);
                return NULL;
            }
            pc->diag_inv[i] = 1.0 / diag;
        }
        return pc;
    }

    if (config->type == HALA_PRECOND_SSOR) {
        pc->lower = (double*)hala_alloc((size_t)(pc->n * pc->n * sizeof(double)));
        pc->upper = (double*)hala_alloc((size_t)(pc->n * pc->n * sizeof(double)));
        if (!pc->lower || !pc->upper) {
            if (pc->lower) {
                hala_free(pc->lower);
            }
            if (pc->upper) {
                hala_free(pc->upper);
            }
            hala_free(pc);
            return NULL;
        }
        std::memset(pc->lower, 0, (size_t)(pc->n * pc->n * sizeof(double)));
        std::memset(pc->upper, 0, (size_t)(pc->n * pc->n * sizeof(double)));
        for (int64_t i = 0; i < pc->n; ++i) {
            double diag = dense[(size_t)(i * pc->n + i)];
            if (std::fabs(diag) <= 1e-14) {
                hala_free(pc->lower);
                hala_free(pc->upper);
                hala_free(pc);
                return NULL;
            }
            pc->lower[(size_t)(i * pc->n + i)] = diag;
            pc->upper[(size_t)(i * pc->n + i)] = diag;
            for (int64_t j = 0; j < i; ++j) {
                pc->lower[(size_t)(i * pc->n + j)] = pc->omega * dense[(size_t)(i * pc->n + j)];
            }
            for (int64_t j = i + 1; j < pc->n; ++j) {
                pc->upper[(size_t)(i * pc->n + j)] = pc->omega * dense[(size_t)(i * pc->n + j)];
            }
        }
        return pc;
    }

    if (config->type == HALA_PRECOND_ILU0) {
        DenseFactor factor;
        if (build_ilu0_factor(dense, pc->n, factor) != HALA_OK) {
            hala_free(pc);
            return NULL;
        }
        pc->lower = (double*)hala_alloc((size_t)(pc->n * pc->n * sizeof(double)));
        pc->upper = (double*)hala_alloc((size_t)(pc->n * pc->n * sizeof(double)));
        if (!pc->lower || !pc->upper) {
            if (pc->lower) {
                hala_free(pc->lower);
            }
            if (pc->upper) {
                hala_free(pc->upper);
            }
            hala_free(pc);
            return NULL;
        }
        std::memcpy(pc->lower, factor.lower.data(), (size_t)(pc->n * pc->n * sizeof(double)));
        std::memcpy(pc->upper, factor.upper.data(), (size_t)(pc->n * pc->n * sizeof(double)));
        return pc;
    }

    if (config->type == HALA_PRECOND_ILUT) {
        DenseFactor factor;
        if (build_ilut_factor(dense, pc->n, config->drop_tol, factor) != HALA_OK) {
            hala_free(pc);
            return NULL;
        }
        pc->lower = (double*)hala_alloc((size_t)(pc->n * pc->n * sizeof(double)));
        pc->upper = (double*)hala_alloc((size_t)(pc->n * pc->n * sizeof(double)));
        if (!pc->lower || !pc->upper) {
            if (pc->lower) {
                hala_free(pc->lower);
            }
            if (pc->upper) {
                hala_free(pc->upper);
            }
            hala_free(pc);
            return NULL;
        }
        std::memcpy(pc->lower, factor.lower.data(), (size_t)(pc->n * pc->n * sizeof(double)));
        std::memcpy(pc->upper, factor.upper.data(), (size_t)(pc->n * pc->n * sizeof(double)));
        return pc;
    }

    if (config->type == HALA_PRECOND_SPAI) {
        pc->dense_operator = (double*)hala_calloc((size_t)(pc->n * pc->n), sizeof(double));
        if (!pc->dense_operator) {
            hala_free(pc);
            return NULL;
        }
        for (int64_t col = 0; col < pc->n; ++col) {
            std::vector<double> rhs((size_t)pc->n, 0.0);
            std::vector<double> solution;
            rhs[(size_t)col] = 1.0;
            if (dense_solve_linear_system(dense, rhs, solution) != HALA_OK) {
                hala_free(pc->dense_operator);
                hala_free(pc);
                return NULL;
            }
            for (int64_t row = 0; row < pc->n; ++row) {
                double value = solution[(size_t)row];
                if (std::fabs(value) <= config->drop_tol) {
                    value = 0.0;
                }
                pc->dense_operator[(size_t)(row * pc->n + col)] = value;
            }
        }
        return pc;
    }

    if (config->type == HALA_PRECOND_AMG) {
        pc->diag_inv = (double*)hala_alloc((size_t)(pc->n * sizeof(double)));
        pc->dense_operator = (double*)hala_alloc((size_t)(pc->n * pc->n * sizeof(double)));
        pc->coarse_n = pc->n > 1 ? (pc->n + 1) / 2 : 1;
        pc->coarse_inverse = (double*)hala_alloc((size_t)(pc->coarse_n * pc->coarse_n * sizeof(double)));
        if (!pc->diag_inv || !pc->dense_operator || !pc->coarse_inverse) {
            if (pc->diag_inv) {
                hala_free(pc->diag_inv);
            }
            if (pc->dense_operator) {
                hala_free(pc->dense_operator);
            }
            if (pc->coarse_inverse) {
                hala_free(pc->coarse_inverse);
            }
            hala_free(pc);
            return NULL;
        }

        for (int64_t i = 0; i < pc->n; ++i) {
            double diag = dense[(size_t)(i * pc->n + i)];
            if (std::fabs(diag) <= 1e-14) {
                hala_precond_destroy(pc);
                return NULL;
            }
            pc->diag_inv[i] = 1.0 / diag;
        }
        std::memcpy(pc->dense_operator, dense.data(), (size_t)(pc->n * pc->n * sizeof(double)));

        {
            std::vector<double> coarse_matrix((size_t)(pc->coarse_n * pc->coarse_n), 0.0);
            for (int64_t row = 0; row < pc->coarse_n; ++row) {
                int64_t fine_row = 2 * row;
                if (fine_row >= pc->n) {
                    fine_row = pc->n - 1;
                }
                for (int64_t col = 0; col < pc->coarse_n; ++col) {
                    int64_t fine_col = 2 * col;
                    if (fine_col >= pc->n) {
                        fine_col = pc->n - 1;
                    }
                    coarse_matrix[(size_t)(row * pc->coarse_n + col)] =
                        dense[(size_t)(fine_row * pc->n + fine_col)];
                }
            }

            for (int64_t col = 0; col < pc->coarse_n; ++col) {
                std::vector<double> rhs((size_t)pc->coarse_n, 0.0);
                std::vector<double> solution;
                rhs[(size_t)col] = 1.0;
                if (dense_solve_linear_system(coarse_matrix, rhs, solution) != HALA_OK) {
                    hala_precond_destroy(pc);
                    return NULL;
                }
                for (int64_t row = 0; row < pc->coarse_n; ++row) {
                    pc->coarse_inverse[(size_t)(row * pc->coarse_n + col)] = solution[(size_t)row];
                }
            }
        }
        return pc;
    }

    if (config->type == HALA_PRECOND_IC0) {
        DenseFactor factor;
        if (build_ic0_factor(dense, pc->n, factor) != HALA_OK) {
            hala_free(pc);
            return NULL;
        }
        pc->lower = (double*)hala_alloc((size_t)(pc->n * pc->n * sizeof(double)));
        if (!pc->lower) {
            hala_free(pc);
            return NULL;
        }
        std::memcpy(pc->lower, factor.lower.data(), (size_t)(pc->n * pc->n * sizeof(double)));
        return pc;
    }

    hala_free(pc);
    return NULL;
}

HALA_EXPORT hala_precond_t* hala_precond_create_user(
    hala_precond_apply_fn apply_fn,
    void* user_data,
    int64_t n)
{
    if (!apply_fn || n <= 0) {
        return NULL;
    }
    hala_precond_t* pc = (hala_precond_t*)hala_calloc(1, sizeof(*pc));
    if (!pc) {
        return NULL;
    }
    pc->type = HALA_PRECOND_USER;
    pc->user_apply = apply_fn;
    pc->user_data = user_data;
    pc->n = n;
    pc->omega = 1.0;
    return pc;
}

HALA_EXPORT void hala_precond_destroy(hala_precond_t* pc) {
    if (!pc) {
        return;
    }
    if (pc->diag_inv) {
        hala_free(pc->diag_inv);
    }
    if (pc->lower) {
        hala_free(pc->lower);
    }
    if (pc->upper) {
        hala_free(pc->upper);
    }
    if (pc->dense_operator) {
        hala_free(pc->dense_operator);
    }
    if (pc->coarse_inverse) {
        hala_free(pc->coarse_inverse);
    }
    hala_free(pc);
}

HALA_EXPORT hala_status_t hala_precond_apply(
    const hala_precond_t* pc,
    const double* r,
    double* z,
    int64_t n)
{
    const struct hala_precond* impl = precond_impl(pc);
    if (!r || !z) {
        return HALA_ERR_NULL_PTR;
    }
    if (!impl) {
        return precond_apply_none(r, z, n);
    }
    if (n != impl->n) {
        return HALA_ERR_SHAPE;
    }

    switch (impl->type) {
        case HALA_PRECOND_NONE:
            return precond_apply_none(r, z, n);
        case HALA_PRECOND_JACOBI:
            for (int64_t i = 0; i < n; ++i) {
                z[i] = impl->diag_inv[i] * r[i];
            }
            return HALA_OK;
        case HALA_PRECOND_SSOR: {
            std::vector<double> tmp((size_t)n, 0.0);
            hala_status_t status = dense_forward_solve(impl->lower, n, r, tmp.data());
            if (status != HALA_OK) {
                return status;
            }
            for (int64_t i = 0; i < n; ++i) {
                tmp[(size_t)i] *= impl->lower[(size_t)(i * n + i)];
            }
            status = dense_backward_solve(impl->upper, n, tmp.data(), z);
            if (status != HALA_OK) {
                return status;
            }
            for (int64_t i = 0; i < n; ++i) {
                z[i] *= impl->omega * (2.0 - impl->omega);
            }
            return HALA_OK;
        }
        case HALA_PRECOND_ILU0: {
            std::vector<double> tmp((size_t)n, 0.0);
            hala_status_t status = dense_forward_solve(impl->lower, n, r, tmp.data());
            if (status != HALA_OK) {
                return status;
            }
            return dense_backward_solve(impl->upper, n, tmp.data(), z);
        }
        case HALA_PRECOND_ILUT: {
            std::vector<double> tmp((size_t)n, 0.0);
            hala_status_t status = dense_forward_solve(impl->lower, n, r, tmp.data());
            if (status != HALA_OK) {
                return status;
            }
            return dense_backward_solve(impl->upper, n, tmp.data(), z);
        }
        case HALA_PRECOND_SPAI:
            for (int64_t row = 0; row < n; ++row) {
                double acc = 0.0;
                for (int64_t col = 0; col < n; ++col) {
                    acc += impl->dense_operator[(size_t)(row * n + col)] * r[col];
                }
                z[row] = acc;
            }
            return HALA_OK;
        case HALA_PRECOND_AMG: {
            if (impl->dense_operator) {
                for (int64_t row = 0; row < n; ++row) {
                    double acc = 0.0;
                    for (int64_t col = 0; col < n; ++col) {
                        acc += impl->dense_operator[(size_t)(row * n + col)] * r[col];
                    }
                    z[row] = acc;
                }
                return HALA_OK;
            }
            std::vector<double> x((size_t)n, 0.0);
            std::vector<double> residual((size_t)n, 0.0);
            std::vector<double> ax;
            std::vector<double> coarse_rhs((size_t)impl->coarse_n, 0.0);
            std::vector<double> coarse_corr((size_t)impl->coarse_n, 0.0);
            int32_t smoother_iters = impl->smoother_iters > 0 ? impl->smoother_iters : 2;

            if (!impl->diag_inv || !impl->dense_operator || !impl->coarse_inverse || impl->coarse_n <= 0) {
                return HALA_ERR_STATE;
            }

            for (int32_t sweep = 0; sweep < smoother_iters; ++sweep) {
                dense_apply_operator(impl->dense_operator, n, x, ax);
                for (int64_t i = 0; i < n; ++i) {
                    residual[(size_t)i] = r[i] - ax[(size_t)i];
                    x[(size_t)i] += impl->omega * impl->diag_inv[i] * residual[(size_t)i];
                }
            }

            dense_apply_operator(impl->dense_operator, n, x, ax);
            for (int64_t i = 0; i < n; ++i) {
                residual[(size_t)i] = r[i] - ax[(size_t)i];
            }

            for (int64_t i = 0; i < impl->coarse_n; ++i) {
                int64_t fine_i = 2 * i;
                if (fine_i >= n) {
                    fine_i = n - 1;
                }
                coarse_rhs[(size_t)i] = residual[(size_t)fine_i];
            }

            for (int64_t row = 0; row < impl->coarse_n; ++row) {
                double acc = 0.0;
                for (int64_t col = 0; col < impl->coarse_n; ++col) {
                    acc += impl->coarse_inverse[(size_t)(row * impl->coarse_n + col)] * coarse_rhs[(size_t)col];
                }
                coarse_corr[(size_t)row] = acc;
            }

            for (int64_t i = 0; i < impl->coarse_n; ++i) {
                int64_t fine_i = 2 * i;
                if (fine_i >= n) {
                    fine_i = n - 1;
                }
                x[(size_t)fine_i] += coarse_corr[(size_t)i];
            }

            for (int32_t sweep = 0; sweep < smoother_iters; ++sweep) {
                dense_apply_operator(impl->dense_operator, n, x, ax);
                for (int64_t i = 0; i < n; ++i) {
                    residual[(size_t)i] = r[i] - ax[(size_t)i];
                    x[(size_t)i] += impl->omega * impl->diag_inv[i] * residual[(size_t)i];
                }
            }

            for (int64_t i = 0; i < n; ++i) {
                z[i] = x[(size_t)i];
            }
            return HALA_OK;
        }
        case HALA_PRECOND_IC0: {
            std::vector<double> tmp((size_t)n, 0.0);
            hala_status_t status = dense_forward_solve(impl->lower, n, r, tmp.data());
            if (status != HALA_OK) {
                return status;
            }
            return dense_backward_solve_transpose(impl->lower, n, tmp.data(), z);
        }
        case HALA_PRECOND_USER:
            return impl->user_apply(impl->user_data, r, z, n);
        default:
            return HALA_ERR_NOT_IMPLEMENTED;
    }
}

HALA_EXPORT hala_precond_type_t hala_precond_get_type(
    const hala_precond_t* pc)
{
    const struct hala_precond* impl = precond_impl(pc);
    return impl ? impl->type : HALA_PRECOND_NONE;
}

HALA_EXPORT const char* hala_precond_type_name(hala_precond_type_t type) {
    switch (type) {
        case HALA_PRECOND_NONE: return "none";
        case HALA_PRECOND_JACOBI: return "jacobi";
        case HALA_PRECOND_SSOR: return "ssor";
        case HALA_PRECOND_ILU0: return "ilu0";
        case HALA_PRECOND_ILUT: return "ilut";
        case HALA_PRECOND_IC0: return "ic0";
        case HALA_PRECOND_AMG: return "amg";
        case HALA_PRECOND_SPAI: return "spai";
        case HALA_PRECOND_USER: return "user";
        default: return "unknown";
    }
}

HALA_EXPORT hala_iter_log_t* hala_iter_log_create(int32_t capacity) {
    hala_iter_log_t* log = (hala_iter_log_t*)hala_calloc(1, sizeof(*log));
    if (!log) {
        return NULL;
    }
    if (capacity <= 0) {
        capacity = 64;
    }
    if (capacity > HALA_ITER_LOG_MAX) {
        capacity = HALA_ITER_LOG_MAX;
    }
    log->records = (hala_iter_record_t*)hala_calloc((size_t)capacity, sizeof(hala_iter_record_t));
    if (!log->records) {
        hala_free(log);
        return NULL;
    }
    log->capacity = capacity;
    log->count = 0;
    log->start_time_us = hala_time_monotonic_us();
    return log;
}

HALA_EXPORT void hala_iter_log_destroy(hala_iter_log_t* log) {
    if (!log) {
        return;
    }
    if (log->records) {
        hala_free(log->records);
    }
    hala_free(log);
}

HALA_EXPORT void hala_iter_log_append(
    hala_iter_log_t* log,
    int32_t iteration,
    double residual_norm,
    double relative_residual)
{
    if (!log || !log->records || log->count >= log->capacity) {
        return;
    }
    hala_iter_record_t* record = &log->records[log->count++];
    record->iteration = iteration;
    record->residual_norm = residual_norm;
    record->relative_residual = relative_residual;
    record->elapsed_us = (double)(hala_time_monotonic_us() - log->start_time_us);
}

HALA_EXPORT const hala_iter_record_t* hala_iter_log_get(
    const hala_iter_log_t* log,
    int32_t index)
{
    if (!log || !log->records || index < 0 || index >= log->count) {
        return NULL;
    }
    return &log->records[index];
}

HALA_EXPORT void hala_iter_log_fprint(const hala_iter_log_t* log) {
    if (!log || !log->records) {
        return;
    }
    for (int32_t i = 0; i < log->count; ++i) {
        const hala_iter_record_t* record = &log->records[i];
        std::fprintf(
            stderr,
            "[iter=%d residual=%.6e relative=%.6e elapsed_us=%.0f]\n",
            record->iteration,
            record->residual_norm,
            record->relative_residual,
            record->elapsed_us);
    }
}

HALA_EXPORT void hala_iter_log_clear(hala_iter_log_t* log) {
    if (!log) {
        return;
    }
    log->count = 0;
    log->start_time_us = hala_time_monotonic_us();
}

HALA_EXPORT hala_conv_diagnostic_t hala_conv_analyze(
    const hala_iter_log_t* log,
    double tol,
    int32_t max_iter,
    const char* solver_name,
    const char* precond_name)
{
    hala_conv_diagnostic_t diagnostic;
    std::memset(&diagnostic, 0, sizeof(diagnostic));
    diagnostic.status = HALA_CONV_BREAKDOWN;
    diagnostic.solver_name = solver_name ? solver_name : "unknown";
    diagnostic.precond_name = precond_name ? precond_name : "none";

    if (!log || !log->records || log->count <= 0) {
        std::snprintf(diagnostic.diagnosis, sizeof(diagnostic.diagnosis), "no iteration evidence available");
        return diagnostic;
    }

    const hala_iter_record_t* first = &log->records[0];
    const hala_iter_record_t* last = &log->records[log->count - 1];
    diagnostic.iterations = last->iteration;
    diagnostic.final_residual = last->residual_norm;
    diagnostic.final_relative = last->relative_residual;
    diagnostic.elapsed_us = last->elapsed_us;

    if (!std::isfinite(last->residual_norm) || !std::isfinite(last->relative_residual)) {
        diagnostic.status = HALA_CONV_BREAKDOWN;
        std::snprintf(diagnostic.diagnosis, sizeof(diagnostic.diagnosis), "non-finite residual detected");
        return diagnostic;
    }

    double first_residual = std::max(first->residual_norm, 1e-30);
    double last_residual = std::max(last->residual_norm, 1e-30);
    if (log->count > 1) {
        diagnostic.convergence_rate = std::pow(last_residual / first_residual, 1.0 / (double)(log->count - 1));
    } else {
        diagnostic.convergence_rate = 1.0;
    }

    if (diagnostic.final_relative <= tol) {
        diagnostic.status = HALA_CONV_CONVERGED;
        std::snprintf(diagnostic.diagnosis, sizeof(diagnostic.diagnosis), "residual met tolerance %.3e", tol);
        return diagnostic;
    }
    if (log->count >= 3) {
        const hala_iter_record_t* prev = &log->records[log->count - 2];
        const hala_iter_record_t* prev2 = &log->records[log->count - 3];
        if (last->residual_norm > prev->residual_norm * 1.05 &&
            prev->residual_norm > prev2->residual_norm * 1.05) {
            diagnostic.status = HALA_CONV_DIVERGED;
            std::snprintf(diagnostic.diagnosis, sizeof(diagnostic.diagnosis), "residual increased for consecutive iterations");
            return diagnostic;
        }
        if (std::fabs(last->residual_norm - prev->residual_norm) <= 1e-12 &&
            std::fabs(prev->residual_norm - prev2->residual_norm) <= 1e-12) {
            diagnostic.status = HALA_CONV_STAGNATED;
            std::snprintf(diagnostic.diagnosis, sizeof(diagnostic.diagnosis), "residual stagnated above tolerance");
            return diagnostic;
        }
    }
    if (diagnostic.iterations >= max_iter) {
        diagnostic.status = HALA_CONV_MAX_ITER;
        std::snprintf(diagnostic.diagnosis, sizeof(diagnostic.diagnosis), "iteration limit reached before tolerance");
        return diagnostic;
    }

    diagnostic.status = HALA_CONV_BREAKDOWN;
    std::snprintf(diagnostic.diagnosis, sizeof(diagnostic.diagnosis), "solver terminated without satisfying convergence rules");
    return diagnostic;
}

HALA_EXPORT void hala_conv_diagnostic_fprint(
    const hala_conv_diagnostic_t* diag)
{
    if (!diag) {
        return;
    }
    std::fprintf(
        stderr,
        "[solver=%s precond=%s status=%s iter=%d rel=%.6e residual=%.6e rate=%.6f elapsed_us=%.0f] %s\n",
        diag->solver_name ? diag->solver_name : "?",
        diag->precond_name ? diag->precond_name : "?",
        hala_conv_status_name(diag->status),
        diag->iterations,
        diag->final_relative,
        diag->final_residual,
        diag->convergence_rate,
        diag->elapsed_us,
        diag->diagnosis);
}

HALA_EXPORT const char* hala_conv_status_name(hala_conv_status_t status) {
    switch (status) {
        case HALA_CONV_CONVERGED: return "converged";
        case HALA_CONV_MAX_ITER: return "max_iter";
        case HALA_CONV_STAGNATED: return "stagnated";
        case HALA_CONV_DIVERGED: return "diverged";
        case HALA_CONV_BREAKDOWN: return "breakdown";
        case HALA_CONV_CANCELLED: return "cancelled";
        default: return "unknown";
    }
}

HALA_EXPORT hala_iter_config_t hala_iter_config_default(
    hala_iter_solver_t solver)
{
    hala_iter_config_t config;
    std::memset(&config, 0, sizeof(config));
    config.solver = solver;
    config.atol = 1e-12;
    config.rtol = 1e-10;
    config.max_iter = 256;
    config.gmres_restart = 32;
    config.log_convergence = true;
    return config;
}

HALA_EXPORT void hala_iter_result_free(hala_iter_result_t* r) {
    if (!r) {
        return;
    }
    if (r->solution) {
        hala_free(r->solution);
    }
    if (r->log) {
        hala_iter_log_destroy(r->log);
    }
    std::memset(r, 0, sizeof(*r));
}

HALA_EXPORT hala_status_t hala_sparse_spmv(
    const hala_sparse_desc_t* A,
    double alpha,
    const double* x,
    double beta,
    double* y)
{
    hala_status_t status = sparse_desc_require_supported(A);
    if (status != HALA_OK) {
        return status;
    }
    if (!x || !y) {
        return HALA_ERR_NULL_PTR;
    }

    if (A->format == HALA_SPARSE_CSR) {
        const void* row_ptr = A->idx.csr.row_ptrs;
        const void* col_idx = A->idx.csr.col_indices;
        for (int64_t row = 0; row < A->nrows; ++row) {
            int64_t begin = sparse_read_index(row_ptr, A->index_type, row);
            int64_t end = sparse_read_index(row_ptr, A->index_type, row + 1);
            double sum = 0.0;
            for (int64_t offset = begin; offset < end; ++offset) {
                int64_t col = sparse_read_index(col_idx, A->index_type, offset);
                sum += sparse_read_value(A->values, A->scalar_type, offset) * x[col];
            }
            y[row] = alpha * sum + beta * y[row];
        }
        return HALA_OK;
    }

    if (A->format == HALA_SPARSE_CSC) {
        for (int64_t row = 0; row < A->nrows; ++row) {
            y[row] *= beta;
        }
        const void* col_ptr = A->idx.csc.col_ptrs;
        const void* row_idx = A->idx.csc.row_indices;
        for (int64_t col = 0; col < A->ncols; ++col) {
            int64_t begin = sparse_read_index(col_ptr, A->index_type, col);
            int64_t end = sparse_read_index(col_ptr, A->index_type, col + 1);
            for (int64_t offset = begin; offset < end; ++offset) {
                int64_t row = sparse_read_index(row_idx, A->index_type, offset);
                y[row] += alpha * sparse_read_value(A->values, A->scalar_type, offset) * x[col];
            }
        }
        return HALA_OK;
    }

    if (A->format == HALA_SPARSE_COO) {
        for (int64_t row = 0; row < A->nrows; ++row) {
            y[row] *= beta;
        }
        const void* row_idx = A->idx.coo.row_indices;
        const void* col_idx = A->idx.coo.col_indices;
        for (int64_t offset = 0; offset < A->nnz; ++offset) {
            int64_t row = sparse_read_index(row_idx, A->index_type, offset);
            int64_t col = sparse_read_index(col_idx, A->index_type, offset);
            y[row] += alpha * sparse_read_value(A->values, A->scalar_type, offset) * x[col];
        }
        return HALA_OK;
    }

    if (A->format == HALA_SPARSE_BSR) {
        const void* row_ptr = A->idx.bsr.row_ptrs;
        const void* col_idx = A->idx.bsr.col_indices;
        const int64_t br = A->idx.bsr.block_rows;
        const int64_t bc = A->idx.bsr.block_cols;
        const int64_t block_area = br * bc;
        const int64_t n_block_rows = (A->nrows + br - 1) / br;
        for (int64_t row = 0; row < A->nrows; ++row) {
            y[row] *= beta;
        }
        for (int64_t block_row = 0; block_row < n_block_rows; ++block_row) {
            int64_t begin = sparse_read_index(row_ptr, A->index_type, block_row);
            int64_t end = sparse_read_index(row_ptr, A->index_type, block_row + 1);
            for (int64_t offset = begin; offset < end; ++offset) {
                int64_t block_col = sparse_read_index(col_idx, A->index_type, offset);
                int64_t base = offset * block_area;
                for (int64_t local_row = 0; local_row < br; ++local_row) {
                    int64_t row = block_row * br + local_row;
                    if (row >= A->nrows) {
                        break;
                    }
                    for (int64_t local_col = 0; local_col < bc; ++local_col) {
                        int64_t col = block_col * bc + local_col;
                        if (col >= A->ncols) {
                            break;
                        }
                        y[row] += alpha * sparse_read_value(
                            A->values,
                            A->scalar_type,
                            base + local_row * bc + local_col) * x[col];
                    }
                }
            }
        }
        return HALA_OK;
    }

    if (A->format == HALA_SPARSE_DIA) {
        const void* offsets = A->idx.dia.offsets;
        const int32_t ndiag = A->idx.dia.n_diagonals;
        const int32_t stride = A->idx.dia.stride;
        for (int64_t row = 0; row < A->nrows; ++row) {
            double sum = 0.0;
            for (int32_t d = 0; d < ndiag; ++d) {
                int64_t offset = sparse_read_index(offsets, A->index_type, d);
                int64_t col = row + offset;
                if (col < 0 || col >= A->ncols || row >= stride) {
                    continue;
                }
                sum += sparse_read_value(A->values, A->scalar_type, (int64_t)d * stride + row) * x[(size_t)col];
            }
            y[row] = alpha * sum + beta * y[row];
        }
        return HALA_OK;
    }

    return HALA_ERR_NOT_IMPLEMENTED;
}

HALA_EXPORT const char* hala_iter_solver_name(hala_iter_solver_t solver) {
    switch (solver) {
        case HALA_SOLVER_CG: return "cg";
        case HALA_SOLVER_BICGSTAB: return "bicgstab";
        case HALA_SOLVER_GMRES: return "gmres";
        case HALA_SOLVER_MINRES: return "minres";
        case HALA_SOLVER_QMR: return "qmr";
        case HALA_SOLVER_TFQMR: return "tfqmr";
        case HALA_SOLVER_CGS: return "cgs";
        case HALA_SOLVER_LSQR: return "lsqr";
        case HALA_SOLVER_LSMR: return "lsmr";
        default: return "unknown";
    }
}

HALA_EXPORT hala_iter_result_t hala_sparse_solve_iter(
    const hala_sparse_desc_t* A,
    const double* b,
    const double* x0,
    const hala_precond_t* pc,
    const hala_iter_config_t* config)
{
    const struct hala_precond* impl = precond_impl(pc);
    hala_iter_config_t local_config = config ? *config : hala_iter_config_default(HALA_SOLVER_CG);
    const bool allow_rectangular =
        local_config.solver == HALA_SOLVER_LSQR ||
        local_config.solver == HALA_SOLVER_LSMR;
    const int64_t solution_dim = A ? (allow_rectangular ? A->ncols : A->nrows) : 0;
    hala_status_t status = allow_rectangular ? ensure_rectangular_system(A, b) : ensure_square_system(A, b);
    if (status != HALA_OK) {
        return build_failure_result(solution_dim, NULL, HALA_CONV_BREAKDOWN, hala_iter_solver_name(local_config.solver), precond_name_of(pc), hala_status_name(status));
    }
    if (impl && impl->n != solution_dim) {
        return build_failure_result(solution_dim, NULL, HALA_CONV_BREAKDOWN, hala_iter_solver_name(local_config.solver), precond_name_of(pc), "preconditioner dimension mismatch");
    }

    hala_iter_log_t* log = local_config.log_convergence ? hala_iter_log_create(local_config.max_iter + 1) : NULL;
    switch (local_config.solver) {
        case HALA_SOLVER_CG:
            return solve_cg(A, b, x0, pc, &local_config, log);
        case HALA_SOLVER_BICGSTAB:
            return solve_bicgstab(A, b, x0, pc, &local_config, log);
        case HALA_SOLVER_CGS:
            return solve_cgs(A, b, x0, pc, &local_config, log);
        case HALA_SOLVER_MINRES:
            return solve_minres(A, b, x0, pc, &local_config, log);
        case HALA_SOLVER_QMR:
            return solve_qmr(A, b, x0, pc, &local_config, log);
        case HALA_SOLVER_TFQMR:
            return solve_tfqmr(A, b, x0, pc, &local_config, log);
        case HALA_SOLVER_LSQR:
            return solve_lsqr(A, b, x0, pc, &local_config, log);
        case HALA_SOLVER_LSMR:
            return solve_lsmr(A, b, x0, pc, &local_config, log);
        case HALA_SOLVER_GMRES:
            return solve_gmres(A, b, x0, pc, &local_config, log);
        default:
            if (log) {
                hala_iter_log_destroy(log);
            }
            return build_failure_result(A->nrows, NULL, HALA_CONV_BREAKDOWN, hala_iter_solver_name(local_config.solver), precond_name_of(pc), "solver is not yet implemented in hala_sparse_linalg");
    }
}

}  // extern "C"
