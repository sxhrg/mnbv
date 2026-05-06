/**
 * HaLa Quantum Computing Module
 * 量子计算模拟模块主头文件
 *
 * 提供量子态表示、量子门、量子电路、量子算法和噪声模拟功能
 * 支持20+量子比特模拟，集成线性代数和张量模块，支持GPU加速
 */

#ifndef HALA_QUANTUM_H
#define HALA_QUANTUM_H

#include "../include/hala.h"
#include "../include/hala_dense_linalg.h"
#include "../include/hala_complex.h"
#include "../include/hala_container.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ========== 量子态表示 ========== */

typedef enum {
    HALA_QSTATE_VECTOR,      // 态向量表示 (ket)
    HALA_QSTATE_DENSITY,     // 密度矩阵表示
    HALA_QSTATE_STABILIZER,  // 稳定子表示
    HALA_QSTATE_SPARSE       // 稀疏态向量
} hala_qstate_type_t;

typedef struct {
    hala_qstate_type_t type;
    uint32_t num_qubits;
    uint64_t dim;            // 希尔伯特空间维度 2^n
    void* data;              // 态向量或密度矩阵数据
    hala_dtype_t dtype;      // 数据类型 (complex64/complex128)
    bool is_normalized;
    void* metadata;          // 扩展元数据
} hala_qstate_t;

// 量子态创建和销毁
hala_qstate_t* hala_qstate_create(uint32_t num_qubits, hala_qstate_type_t type, hala_dtype_t dtype);
void hala_qstate_destroy(hala_qstate_t* state);

// 量子态初始化
int hala_qstate_init_zero(hala_qstate_t* state);
int hala_qstate_init_one(hala_qstate_t* state);
int hala_qstate_init_plus(hala_qstate_t* state);
int hala_qstate_init_custom(hala_qstate_t* state, const void* amplitudes);

// 量子态操作
int hala_qstate_normalize(hala_qstate_t* state);
int hala_qstate_tensor_product(const hala_qstate_t* state1, const hala_qstate_t* state2, hala_qstate_t* result);
int hala_qstate_partial_trace(const hala_qstate_t* state, const uint32_t* traced_qubits, uint32_t num_traced, hala_qstate_t* result);
double hala_qstate_fidelity(const hala_qstate_t* state1, const hala_qstate_t* state2);
double hala_qstate_purity(const hala_qstate_t* state);

// 量子态测量
typedef struct {
    uint64_t outcome;        // 测量结果 (比特串)
    double probability;      // 测量概率
} hala_qmeasurement_t;

int hala_qstate_measure(hala_qstate_t* state, const uint32_t* qubits, uint32_t num_qubits, hala_qmeasurement_t* result);
int hala_qstate_measure_all(hala_qstate_t* state, hala_qmeasurement_t* result);
int hala_qstate_sample(const hala_qstate_t* state, uint32_t num_shots, uint64_t* outcomes, double* probabilities);

/* ========== 量子门 ========== */

typedef enum {
    // 单量子比特门
    HALA_QGATE_I,           // 单位门
    HALA_QGATE_X,           // Pauli-X (NOT)
    HALA_QGATE_Y,           // Pauli-Y
    HALA_QGATE_Z,           // Pauli-Z
    HALA_QGATE_H,           // Hadamard
    HALA_QGATE_S,           // S门 (相位门)
    HALA_QGATE_T,           // T门
    HALA_QGATE_RX,          // X轴旋转
    HALA_QGATE_RY,          // Y轴旋转
    HALA_QGATE_RZ,          // Z轴旋转
    HALA_QGATE_U,           // 通用单量子比特门

    // 双量子比特门
    HALA_QGATE_CNOT,        // 受控非门
    HALA_QGATE_CZ,          // 受控Z门
    HALA_QGATE_SWAP,        // 交换门
    HALA_QGATE_CRX,         // 受控RX
    HALA_QGATE_CRY,         // 受控RY
    HALA_QGATE_CRZ,         // 受控RZ

    // 多量子比特门
    HALA_QGATE_TOFFOLI,     // Toffoli门 (CCNOT)
    HALA_QGATE_FREDKIN,     // Fredkin门 (CSWAP)
    HALA_QGATE_CUSTOM       // 自定义门
} hala_qgate_type_t;

typedef struct {
    hala_qgate_type_t type;
    uint32_t* qubits;        // 作用的量子比特索引
    uint32_t num_qubits;     // 门作用的量子比特数
    double* params;          // 参数化门的参数
    uint32_t num_params;
    void* matrix;            // 自定义门矩阵
    char* name;              // 门名称
} hala_qgate_t;

// 量子门创建
hala_qgate_t* hala_qgate_create(hala_qgate_type_t type, const uint32_t* qubits, uint32_t num_qubits);
hala_qgate_t* hala_qgate_create_parametric(hala_qgate_type_t type, const uint32_t* qubits, uint32_t num_qubits, const double* params, uint32_t num_params);
hala_qgate_t* hala_qgate_create_custom(const uint32_t* qubits, uint32_t num_qubits, const void* matrix, hala_dtype_t dtype);
void hala_qgate_destroy(hala_qgate_t* gate);

// 量子门应用
int hala_qgate_apply(const hala_qgate_t* gate, hala_qstate_t* state);
int hala_qgate_get_matrix(const hala_qgate_t* gate, void* matrix, hala_dtype_t dtype);

/* ========== 量子电路 ========== */

typedef struct {
    uint32_t num_qubits;
    uint32_t num_classical;  // 经典比特数
    hala_qgate_t** gates;
    uint32_t num_gates;
    uint32_t capacity;
    char* name;
    void* metadata;
} hala_qcircuit_t;

// 量子电路创建和销毁
hala_qcircuit_t* hala_qcircuit_create(uint32_t num_qubits, uint32_t num_classical);
void hala_qcircuit_destroy(hala_qcircuit_t* circuit);

// 量子电路构建
int hala_qcircuit_add_gate(hala_qcircuit_t* circuit, hala_qgate_t* gate);
int hala_qcircuit_insert_gate(hala_qcircuit_t* circuit, uint32_t position, hala_qgate_t* gate);
int hala_qcircuit_remove_gate(hala_qcircuit_t* circuit, uint32_t position);

// 量子电路模拟
int hala_qcircuit_simulate(const hala_qcircuit_t* circuit, hala_qstate_t* state);
int hala_qcircuit_simulate_shots(const hala_qcircuit_t* circuit, uint32_t num_shots, uint64_t* outcomes, double* probabilities);

// 量子电路优化
int hala_qcircuit_optimize(hala_qcircuit_t* circuit);
int hala_qcircuit_decompose(hala_qcircuit_t* circuit);
int hala_qcircuit_depth(const hala_qcircuit_t* circuit);

/* ========== 量子算法 ========== */

// 量子傅里叶变换 (QFT)
int hala_qft(hala_qcircuit_t* circuit, const uint32_t* qubits, uint32_t num_qubits, bool inverse);

// Grover搜索算法
typedef bool (*hala_oracle_func_t)(uint64_t state, void* user_data);
int hala_grover_search(hala_qcircuit_t* circuit, uint32_t num_qubits, hala_oracle_func_t oracle, void* user_data, uint32_t num_iterations);

// 变分量子本征求解器 (VQE)
typedef struct {
    void* hamiltonian;       // 哈密顿量
    hala_qcircuit_t* ansatz; // 变分线路
    double* params;          // 变分参数
    uint32_t num_params;
    double energy;           // 计算得到的能量
    uint32_t num_iterations;
} hala_vqe_t;

hala_vqe_t* hala_vqe_create(void* hamiltonian, hala_qcircuit_t* ansatz, uint32_t num_params);
void hala_vqe_destroy(hala_vqe_t* vqe);
int hala_vqe_optimize(hala_vqe_t* vqe, double tolerance, uint32_t max_iterations);

// 量子近似优化算法 (QAOA)
typedef struct {
    void* cost_hamiltonian;
    void* mixer_hamiltonian;
    uint32_t num_layers;
    double* beta;            // 混合参数
    double* gamma;           // 成本参数
    hala_qcircuit_t* circuit;
} hala_qaoa_t;

hala_qaoa_t* hala_qaoa_create(void* cost_hamiltonian, void* mixer_hamiltonian, uint32_t num_layers);
void hala_qaoa_destroy(hala_qaoa_t* qaoa);
int hala_qaoa_optimize(hala_qaoa_t* qaoa, double tolerance, uint32_t max_iterations);

/* ========== 噪声模型 ========== */

typedef enum {
    HALA_NOISE_DEPOLARIZING,    // 去极化噪声
    HALA_NOISE_AMPLITUDE_DAMPING, // 振幅阻尼
    HALA_NOISE_PHASE_DAMPING,   // 相位阻尼
    HALA_NOISE_BIT_FLIP,        // 比特翻转
    HALA_NOISE_PHASE_FLIP,      // 相位翻转
    HALA_NOISE_THERMAL,         // 热噪声
    HALA_NOISE_CUSTOM           // 自定义噪声
} hala_noise_type_t;

typedef struct {
    hala_noise_type_t type;
    double* params;          // 噪声参数
    uint32_t num_params;
    void* kraus_ops;         // Kraus算符
    uint32_t num_kraus;
} hala_noise_model_t;

// 噪声模型创建
hala_noise_model_t* hala_noise_create(hala_noise_type_t type, const double* params, uint32_t num_params);
hala_noise_model_t* hala_noise_create_custom(const void* kraus_ops, uint32_t num_kraus, hala_dtype_t dtype);
void hala_noise_destroy(hala_noise_model_t* noise);

// 噪声应用
int hala_noise_apply(const hala_noise_model_t* noise, hala_qstate_t* state, const uint32_t* qubits, uint32_t num_qubits);
int hala_qcircuit_add_noise(hala_qcircuit_t* circuit, const hala_noise_model_t* noise, const uint32_t* qubits, uint32_t num_qubits);

// 量子误差校正
typedef struct {
    char* code_name;         // 编码名称 (e.g., "Steane", "Surface")
    uint32_t num_physical;   // 物理量子比特数
    uint32_t num_logical;    // 逻辑量子比特数
    hala_qcircuit_t* encoder;
    hala_qcircuit_t* decoder;
    hala_qcircuit_t* syndrome_measurement;
} hala_qec_code_t;

hala_qec_code_t* hala_qec_create(const char* code_name, uint32_t num_logical);
void hala_qec_destroy(hala_qec_code_t* qec);
int hala_qec_encode(const hala_qec_code_t* qec, hala_qstate_t* state);
int hala_qec_decode(const hala_qec_code_t* qec, hala_qstate_t* state);

/* ========== GPU加速 ========== */

typedef struct {
    bool use_gpu;
    int device_id;
    size_t max_memory;
    void* device_context;
} hala_quantum_device_t;

int hala_quantum_device_init(hala_quantum_device_t* device, int device_id);
int hala_quantum_device_finalize(hala_quantum_device_t* device);
int hala_qstate_to_device(hala_qstate_t* state, hala_quantum_device_t* device);
int hala_qstate_to_host(hala_qstate_t* state);

#ifdef __cplusplus
}
#endif

#endif /* HALA_QUANTUM_H */
