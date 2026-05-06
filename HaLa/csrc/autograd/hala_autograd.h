/**
 * hala_autograd.h - Tensor automatic differentiation engine
 *
 * Core data structures and API for reverse-mode autodiff over N-dimensional
 * tensors.  Built on top of hala_array_t (data storage), hala_memory
 * (aligned allocation), and hala_dtype (type system).
 *
 * Design goals:
 *   - Dynamic computational graph (define-by-run, like PyTorch)
 *   - Thread-safe reference counting via platform atomics
 *   - Zero external dependencies; pure C11
 *   - Composable with existing HaLa array/SIMD infrastructure
 *
 * Copyright (c) HaLa Project
 */
#pragma once

#include "../include/hala_platform.h"
#include "../include/hala_dtype.h"
#include "../include/hala_memory.h"
#include "../include/hala_array.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ================================================================== */
/*  Forward declarations                                               */
/* ================================================================== */

typedef struct hala_tensor    hala_tensor_t;
typedef struct hala_grad_fn   hala_grad_fn_t;

/* ================================================================== */
/*  Operation type enumeration                                         */
/* ================================================================== */

/**
 * Every differentiable operation that can appear in the computational graph.
 * HALA_OP_LEAF marks tensors created directly by the user (no grad_fn).
 */
typedef enum {
    HALA_OP_LEAF = 0,       /* 叶子节点，用户直接创建 */

    /* ---- 算术运算 ---- */
    HALA_OP_ADD,            /* a + b  element-wise */
    HALA_OP_SUB,            /* a - b  element-wise */
    HALA_OP_MUL,            /* a * b  element-wise (Hadamard) */
    HALA_OP_DIV,            /* a / b  element-wise */
    HALA_OP_NEG,            /* -a */
    HALA_OP_POW,            /* pow(a, exponent) */

    /* ---- 矩阵运算 ---- */
    HALA_OP_MATMUL,         /* a @ b  矩阵乘法 */

    /* ---- 归约运算 ---- */
    HALA_OP_SUM,            /* sum(a, axis) */
    HALA_OP_MEAN,           /* mean(a, axis) */

    /* ---- 激活函数 ---- */
    HALA_OP_RELU,
    HALA_OP_SIGMOID,
    HALA_OP_TANH,
    HALA_OP_SOFTMAX,
    HALA_OP_GELU,

    /* ---- 逐元素数学 ---- */
    HALA_OP_EXP,
    HALA_OP_LOG,
    HALA_OP_SQRT,
    HALA_OP_ABS,

    /* ---- 形状操作 ---- */
    HALA_OP_RESHAPE,
    HALA_OP_TRANSPOSE,
    HALA_OP_SLICE,

    /* ---- 扩展运算（预留） ---- */
    HALA_OP_CONV2D,
    HALA_OP_MAXPOOL2D,
    HALA_OP_BATCHNORM,
    HALA_OP_LAYERNORM,
    HALA_OP_EMBEDDING,
    HALA_OP_DROPOUT,
    HALA_OP_CONCAT,
    HALA_OP_CLAMP,

    HALA_OP_COUNT            /* 哨兵值，用于边界检查 */
} hala_op_type_t;

/* ================================================================== */
/*  Device identifier (CPU-only for now)                               */
/* ================================================================== */

typedef enum {
    HALA_DEVICE_CPU = 0,
    HALA_DEVICE_CUDA,        /* 预留 */
    HALA_DEVICE_METAL,       /* 预留 */
} hala_device_t;

/* ================================================================== */
/*  Maximum limits                                                     */
/* ================================================================== */

/** Maximum number of inputs a single grad_fn node can have. */
#define HALA_AUTOGRAD_MAX_INPUTS   8

/** Maximum number of tensors saved for backward in one node. */
#define HALA_AUTOGRAD_MAX_SAVED    8

/* ================================================================== */
/*  HalaGradFn - gradient function node (computational graph vertex)   */
/* ================================================================== */

/**
 * Backward context passed to each node's backward function.
 *
 * @field grad_output   上游传入的梯度 (与该节点输出同形状)
 * @field saved_tensors 前向传播时保存的中间张量
 * @field num_saved     saved_tensors 的有效数量
 * @field attrs         操作特有的标量属性 (如 pow 的指数, axis 等)
 * @field num_attrs     attrs 的有效数量
 */
typedef struct hala_backward_ctx {
    hala_array_t*   grad_output;
    hala_array_t*   saved_tensors[HALA_AUTOGRAD_MAX_SAVED];
    int32_t         num_saved;
    double          attrs[8];       /* 标量参数: axis, keepdims, exponent 等 */
    int32_t         num_attrs;
    int64_t         int_attrs[8];   /* 整型参数: axis indices, shape 等 */
    int32_t         num_int_attrs;
} hala_backward_ctx_t;

/**
 * Backward function signature.
 *
 * Given the upstream gradient (inside ctx->grad_output) and any tensors
 * saved during the forward pass, compute gradients w.r.t. each input and
 * write them into grad_inputs[0..num_inputs-1].
 *
 * @param ctx          反向传播上下文
 * @param grad_inputs  输出数组，每个元素是对应输入的梯度 (由调用者分配指针数组)
 * @param num_inputs   输入数量
 * @return HALA_OK on success
 */
typedef hala_status_t (*hala_backward_fn_t)(
    const hala_backward_ctx_t* ctx,
    hala_array_t**             grad_inputs,
    int32_t                    num_inputs
);

/**
 * HalaGradFn - 计算图中的一个节点。
 *
 * 每个非叶子张量都有一个 grad_fn，记录了创建它的操作以及输入张量。
 * 反向传播时，引擎按逆拓扑序遍历这些节点，调用 backward 函数。
 *
 * @field op_type       操作类型
 * @field inputs        输入张量指针数组 (持有引用)
 * @field num_inputs    输入数量
 * @field saved_tensors 前向传播保存的中间值 (持有引用)
 * @field num_saved     saved_tensors 数量
 * @field backward      反向传播函数指针
 * @field attrs         标量属性 (与 backward_ctx 中的对应)
 * @field num_attrs     标量属性数量
 * @field int_attrs     整型属性
 * @field num_int_attrs 整型属性数量
 * @field refcount      原子引用计数
 */
struct hala_grad_fn {
    hala_op_type_t      op_type;

    hala_tensor_t*      inputs[HALA_AUTOGRAD_MAX_INPUTS];
    int32_t             num_inputs;

    hala_array_t*       saved_tensors[HALA_AUTOGRAD_MAX_SAVED];
    int32_t             num_saved;

    hala_backward_fn_t  backward;

    double              attrs[8];
    int32_t             num_attrs;
    int64_t             int_attrs[8];
    int32_t             num_int_attrs;

    int32_t             refcount;       /* 原子引用计数 */

    /* ---- Legacy compatibility fields (used by hala_ops.c) ---- */

    /** Legacy backward function pointer (old-style: fn + grad_output) */
    void                (*backward_legacy)(struct hala_grad_fn*, hala_array_t*);

    /** Aliases for named access (ops layer convenience) */
    double              scalar_params[4];
    int32_t             int_params[4];
    int64_t             saved_shape[HALA_MAX_NDIM];
    int32_t             saved_ndim;
    int32_t             saved_axes[HALA_MAX_NDIM];
    int32_t             saved_naxes;
};

/* ================================================================== */
/*  HalaTensor - tensor with automatic differentiation support         */
/* ================================================================== */

/**
 * HalaTensor - 带自动微分支持的张量。
 *
 * 这是整个 autograd 系统的核心对象。它包装了一个 hala_array_t 用于
 * 存储实际数据，并可选地持有梯度数据和计算图连接。
 *
 * @field data           实际数据 (持有引用)
 * @field grad           梯度数据 (可为 NULL，持有引用)
 * @field grad_fn        创建此张量的操作节点 (叶子节点为 NULL)
 * @field requires_grad  是否需要计算梯度
 * @field is_leaf        是否为叶子节点 (用户直接创建的张量)
 * @field retain_grad    非叶子节点是否保留梯度
 * @field version        版本计数器，检测原地修改
 * @field device         设备标识
 * @field refcount       原子引用计数
 */
struct hala_tensor {
    hala_array_t*       data;
    hala_array_t*       grad;
    hala_grad_fn_t*     grad_fn;

    bool                requires_grad;
    bool                is_leaf;
    bool                retain_grad;

    int32_t             version;        /* 原地修改版本号 */
    hala_device_t       device;
    int32_t             refcount;       /* 原子引用计数 */
};

/* ================================================================== */
/*  GradFn lifecycle                                                   */
/* ================================================================== */

/** 创建一个新的梯度函数节点 */
HALA_EXPORT hala_grad_fn_t* hala_grad_fn_create(
    hala_op_type_t      op_type,
    hala_backward_fn_t  backward
);

/** 增加引用计数 */
HALA_EXPORT void hala_grad_fn_incref(hala_grad_fn_t* fn);

/** 减少引用计数，归零时释放 */
HALA_EXPORT void hala_grad_fn_decref(hala_grad_fn_t* fn);

/** 向 grad_fn 添加一个输入张量 (自动 incref) */
HALA_EXPORT hala_status_t hala_grad_fn_add_input(
    hala_grad_fn_t* fn,
    hala_tensor_t*  input
);

/** 向 grad_fn 保存一个张量用于反向传播 (自动 incref array) */
HALA_EXPORT hala_status_t hala_grad_fn_save_tensor(
    hala_grad_fn_t* fn,
    hala_array_t*   tensor
);

/** 向 grad_fn 添加标量属性 */
HALA_EXPORT hala_status_t hala_grad_fn_add_attr(
    hala_grad_fn_t* fn,
    double          value
);

/** 向 grad_fn 添加整型属性 */
HALA_EXPORT hala_status_t hala_grad_fn_add_int_attr(
    hala_grad_fn_t* fn,
    int64_t         value
);

/* ================================================================== */
/*  Tensor creation                                                    */
/* ================================================================== */

/**
 * 从已有的 hala_array_t 创建张量 (会 incref array)。
 * 创建的张量默认 requires_grad = false, is_leaf = true。
 */
HALA_EXPORT hala_tensor_t* hala_tensor_from_array(hala_array_t* data);

/** 创建空张量 (未初始化数据) */
HALA_EXPORT hala_tensor_t* hala_tensor_empty(
    int32_t ndim, const int64_t* shape, hala_dtype_t dtype
);

/** 创建全零张量 */
HALA_EXPORT hala_tensor_t* hala_tensor_zeros(
    int32_t ndim, const int64_t* shape, hala_dtype_t dtype
);

/** 创建全一张量 */
HALA_EXPORT hala_tensor_t* hala_tensor_ones(
    int32_t ndim, const int64_t* shape, hala_dtype_t dtype
);

/** 创建标量张量 */
HALA_EXPORT hala_tensor_t* hala_tensor_scalar(double value, hala_dtype_t dtype);

/**
 * 创建正态分布随机张量 (Box-Muller)。
 * @param seed  随机种子，0 表示使用默认种子
 */
HALA_EXPORT hala_tensor_t* hala_tensor_randn(
    int32_t ndim, const int64_t* shape, hala_dtype_t dtype, uint64_t seed
);

/**
 * 从原始数据创建张量 (复制数据)。
 */
HALA_EXPORT hala_tensor_t* hala_tensor_from_data(
    const void* data, int32_t ndim, const int64_t* shape, hala_dtype_t dtype
);

/* ================================================================== */
/*  Tensor reference counting                                          */
/* ================================================================== */

HALA_EXPORT void hala_tensor_incref(hala_tensor_t* t);
HALA_EXPORT void hala_tensor_decref(hala_tensor_t* t);

/* ================================================================== */
/*  Gradient management                                                */
/* ================================================================== */

/**
 * 设置 requires_grad 标志 (原地操作，返回自身方便链式调用)。
 * 只能对叶子张量调用。对浮点类型以外的张量设置 requires_grad=true 会失败。
 */
HALA_EXPORT hala_tensor_t* hala_tensor_requires_grad_(hala_tensor_t* t, bool requires);

/** 获取梯度数据 (可能为 NULL) */
HALA_EXPORT hala_array_t* hala_tensor_grad(const hala_tensor_t* t);

/** 清零梯度 (如果 grad 存在则 memset 0，否则无操作) */
HALA_EXPORT void hala_tensor_zero_grad(hala_tensor_t* t);

/**
 * 从计算图中分离，返回一个新的叶子张量 (共享数据)。
 * 返回的张量 requires_grad = false, grad_fn = NULL。
 */
HALA_EXPORT hala_tensor_t* hala_tensor_detach(hala_tensor_t* t);

/**
 * 设置 retain_grad 标志。
 * 默认情况下非叶子张量的梯度在反向传播后会被释放。
 * 调用此函数后，该张量的梯度会被保留。
 */
HALA_EXPORT void hala_tensor_retain_grad(hala_tensor_t* t);

/* ================================================================== */
/*  Backward pass                                                      */
/* ================================================================== */

/**
 * 从此张量开始执行反向传播。
 *
 * 对于标量张量，grad_output 可以为 NULL (默认为全1)。
 * 对于非标量张量，必须提供 grad_output。
 *
 * @param t             输出张量 (反向传播的起点)
 * @param grad_output   外部梯度 (可为 NULL，仅标量时)
 * @param retain_graph  是否保留计算图 (false 则反向传播后释放 grad_fn)
 * @return HALA_OK on success
 */
HALA_EXPORT hala_status_t hala_tensor_backward(
    hala_tensor_t*  t,
    hala_array_t*   grad_output,
    bool            retain_graph
);

/* ================================================================== */
/*  No-grad context (thread-local)                                     */
/* ================================================================== */

/**
 * 禁用当前线程的梯度追踪。
 * 在 no_grad 上下文中创建的操作不会构建计算图。
 * 支持嵌套调用 (内部维护计数器)。
 */
HALA_EXPORT void hala_tensor_no_grad_begin(void);

/** 恢复梯度追踪 (与 begin 配对) */
HALA_EXPORT void hala_tensor_no_grad_end(void);

/** 查询当前线程是否处于 no_grad 模式 */
HALA_EXPORT bool hala_tensor_is_grad_enabled(void);

/* ================================================================== */
/*  Tensor properties (convenience accessors)                          */
/* ================================================================== */

/** 获取底层数据数组 */
HALA_EXPORT hala_array_t* hala_tensor_data(const hala_tensor_t* t);

/** 获取维度数 */
HALA_EXPORT int32_t hala_tensor_ndim(const hala_tensor_t* t);

/** 获取总元素数 */
HALA_EXPORT int64_t hala_tensor_numel(const hala_tensor_t* t);

/** 获取 shape 指针 */
HALA_EXPORT const int64_t* hala_tensor_shape(const hala_tensor_t* t);

/** 获取 dtype */
HALA_EXPORT hala_dtype_t hala_tensor_dtype(const hala_tensor_t* t);

/** 获取设备 */
HALA_EXPORT hala_device_t hala_tensor_device(const hala_tensor_t* t);

/** 获取版本号 */
HALA_EXPORT int32_t hala_tensor_version(const hala_tensor_t* t);

/** 打印张量信息 (调试用) */
HALA_EXPORT void hala_tensor_print(const hala_tensor_t* t);

/* ================================================================== */
/*  Operation name lookup (for debugging / profiling)                  */
/* ================================================================== */

/** 返回操作类型的可读名称 */
HALA_EXPORT const char* hala_op_type_name(hala_op_type_t op);

#ifdef __cplusplus
}
#endif
