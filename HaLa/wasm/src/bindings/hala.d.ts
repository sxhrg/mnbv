/**
 * HaLa WASM TypeScript Type Definitions
 * TypeScript类型定义
 */

export interface HaLaVector {
    ptr: number;
    length: number;
    data: Float64Array;
    free(): void;
}

export interface HaLaMatrix {
    ptr: number;
    rows: number;
    cols: number;
    data: Float64Array;
    free(): void;
}

export interface HaLaImage {
    ptr: number;
    height: number;
    width: number;
    data: Float64Array;
    free(): void;
}

export interface HaLaModule extends EmscriptenModule {
    // 版本信息
    version: string;
    wasmVersion: string;

    // 内存管理
    cleanup(): void;

    // 向量创建和销毁
    createVector(data: number[]): HaLaVector;
    destroyVector(vec: HaLaVector): void;

    // 矩阵创建和销毁
    createMatrix(rows: number, cols: number, data?: number[]): HaLaMatrix;
    destroyMatrix(mat: HaLaMatrix): void;

    // ========================================================================
    // 向量操作
    // ========================================================================

    // 归约操作
    sum(vec: HaLaVector): number;
    dot(x: HaLaVector, y: HaLaVector): number;
    norm2(vec: HaLaVector): number;

    // ========================================================================
    // 统计函数
    // ========================================================================

    mean(data: number[]): number;
    variance(data: number[], ddof?: number): number;
    std(data: number[], ddof?: number): number;

    // ========================================================================
    // 工具函数
    // ========================================================================

    linspace(start: number, stop: number, num: number): number[];
    zeros(length: number): number[];
    ones(length: number): number[];
    range(start: number, stop: number, step?: number): number[];

    // ========================================================================
    // 错误处理
    // ========================================================================

    checkStatus(status: number): void;

    // ========================================================================
    // Promise包装
    // ========================================================================

    ready: Promise<HaLaModule>;
}

// Emscripten模块基础接口
export interface EmscriptenModule {
    HEAPF64: Float64Array;
    HEAP8: Int8Array;
    HEAP16: Int16Array;
    HEAP32: Int32Array;
    HEAPU8: Uint8Array;
    HEAPU16: Uint16Array;
    HEAPU32: Uint32Array;

    _malloc(size: number): number;
    _free(ptr: number): void;

    ccall(
        ident: string,
        returnType: string | null,
        argTypes: string[],
        args: any[]
    ): any;

    cwrap(
        ident: string,
        returnType: string | null,
        argTypes: string[]
    ): (...args: any[]) => any;

    getValue(ptr: number, type: string): number;
    setValue(ptr: number, value: number, type: string): void;

    onRuntimeInitialized?: () => void;
}

// 默认导出
declare const HaLa: () => Promise<HaLaModule>;
export default HaLa;

// ============================================================================
// 高级API类型定义
// ============================================================================

export namespace Numeric {
    /**
     * BLAS Level 1操作
     */
    export interface BLAS1 {
        sum(x: number[]): number;
        asum(x: number[]): number;
        nrm2(x: number[]): number;
        dot(x: number[], y: number[]): number;
        copy(x: number[], y: number[]): void;
        fill(value: number, x: number[]): void;
        scal(alpha: number, x: number[]): void;
        axpy(alpha: number, x: number[], y: number[]): void;
        vadd(x: number[], y: number[]): number[];
        vmul(x: number[], y: number[]): number[];
    }
}

export namespace LinAlg {
    /**
     * 矩阵操作
     */
    export interface MatrixOps {
        multiply(A: number[][], B: number[][]): number[][];
        transpose(A: number[][]): number[][];
        add(A: number[][], B: number[][]): number[][];
        scale(alpha: number, A: number[][]): number[][];
        inverse(A: number[][]): number[][];
        determinant(A: number[][]): number;
        solve(A: number[][], b: number[]): number[];
    }
}

export namespace Stats {
    /**
     * 描述统计
     */
    export interface Descriptive {
        mean(data: number[]): number;
        variance(data: number[], ddof?: number): number;
        std(data: number[], ddof?: number): number;
        median(data: number[]): number;
        min(data: number[]): number;
        max(data: number[]): number;
        percentile(data: number[], p: number): number;
    }

    /**
     * 相关性分析
     */
    export interface Correlation {
        correlation(x: number[], y: number[]): number;
        covariance(x: number[], y: number[], ddof?: number): number;
    }

    /**
     * 回归分析
     */
    export interface Regression {
        linearRegression(
            x: number[],
            y: number[]
        ): {
            slope: number;
            intercept: number;
            rSquared: number;
        };
    }

    /**
     * 概率分布
     */
    export interface Distributions {
        // 正态分布
        normalPdf(x: number, mu: number, sigma: number): number;
        normalCdf(x: number, mu: number, sigma: number): number;

        // 均匀分布
        uniformPdf(x: number, a: number, b: number): number;
        uniformCdf(x: number, a: number, b: number): number;

        // 指数分布
        exponentialPdf(x: number, lambda: number): number;
        exponentialCdf(x: number, lambda: number): number;

        // 泊松分布
        poissonPmf(k: number, lambda: number): number;

        // 二项分布
        binomialPmf(k: number, n: number, p: number): number;
    }
}

export namespace Signal {
    /**
     * FFT操作
     */
    export interface FFT {
        forward(input: number[]): { real: number[]; imag: number[] };
        inverse(real: number[], imag: number[]): { real: number[]; imag: number[] };
        powerSpectrum(input: number[]): number[];
        magnitudeSpectrum(input: number[]): number[];
        phaseSpectrum(input: number[]): number[];
    }

    /**
     * 滤波器
     */
    export interface Filters {
        convolve(signal: number[], kernel: number[]): number[];
        correlate(signal: number[], kernel: number[]): number[];
        movingAverage(input: number[], windowSize: number): number[];
        exponentialMovingAverage(input: number[], alpha: number): number[];
        medianFilter(input: number[], windowSize: number): number[];
        firLowpass(input: number[], cutoff: number, order: number): number[];
        firHighpass(input: number[], cutoff: number, order: number): number[];
        firBandpass(input: number[], lowFreq: number, highFreq: number, order: number): number[];
    }
}

export namespace Image {
    /**
     * 图像滤波
     */
    export interface Filters {
        convolve(image: number[][], kernel: number[][]): number[][];
        gaussianBlur(image: number[][], sigma: number, kernelSize: number): number[][];
        sobel(image: number[][]): number[][];
        laplacian(image: number[][]): number[][];
        medianFilter(image: number[][], kernelSize: number): number[][];
    }

    /**
     * 形态学操作
     */
    export interface Morphology {
        erode(image: number[][], kernelSize: number): number[][];
        dilate(image: number[][], kernelSize: number): number[][];
    }

    /**
     * 图像变换
     */
    export interface Transform {
        resize(image: number[][], newHeight: number, newWidth: number): number[][];
        rotate(image: number[][], angle: number): number[][];
        histogram(image: number[][], numBins: number): number[];
        histogramEqualization(image: number[][]): number[][];
        threshold(image: number[][], threshold: number): number[][];
        thresholdOtsu(image: number[][]): { threshold: number; result: number[][] };
        normalize(image: number[][]): number[][];
    }
}

// ============================================================================
// 配置选项
// ============================================================================

export interface HaLaConfig {
    /**
     * 是否启用SIMD优化
     */
    enableSIMD?: boolean;

    /**
     * 是否使用WebWorker
     */
    useWorker?: boolean;

    /**
     * 内存限制（字节）
     */
    memoryLimit?: number;

    /**
     * 是否启用调试模式
     */
    debug?: boolean;
}

// ============================================================================
// 错误类型
// ============================================================================

export enum HaLaErrorCode {
    SUCCESS = 0,
    NULL_POINTER = -1,
    INVALID_SIZE = -2,
    DIMENSION_MISMATCH = -3,
    MEMORY_ERROR = -4,
    SINGULAR_MATRIX = -5,
}

export class HaLaError extends Error {
    code: HaLaErrorCode;

    constructor(code: HaLaErrorCode, message?: string) {
        super(message || `HaLa error: ${code}`);
        this.code = code;
        this.name = 'HaLaError';
    }
}
