// HaLa WASM - Post-JS
// 在WASM模块加载后执行的JavaScript代码

(function() {
    'use strict';

    // ========================================================================
    // 向量操作高级API
    // ========================================================================

    Module.createVector = function(data) {
        var length = data.length;
        var ptr = Module._hala_alloc_vector(length);
        if (ptr === 0) {
            throw new Error('Failed to allocate vector memory');
        }

        // 复制数据
        var heap = new Float64Array(Module.HEAPF64.buffer, ptr, length);
        heap.set(data);

        return {
            ptr: ptr,
            length: length,
            data: heap,
            free: function() {
                Module._hala_free(this.ptr);
            }
        };
    };

    Module.destroyVector = function(vec) {
        if (vec && vec.ptr) {
            Module._hala_free(vec.ptr);
        }
    };

    // 向量求和
    Module.sum = function(vec) {
        var result = Module._malloc(8); // double
        var view = {
            data: vec.ptr,
            length: vec.length,
            dtype: 0
        };

        var status = Module._hala_dense_vector_sum(
            Module._malloc(24), // view结构
            result
        );

        var value = Module.HEAPF64[result >> 3];
        Module._free(result);
        return value;
    };

    // 向量点积
    Module.dot = function(x, y) {
        if (x.length !== y.length) {
            throw new Error('Vector dimensions must match');
        }

        var result = Module._malloc(8);
        // 实际调用需要正确构造view结构
        // 这里简化实现
        var sum = 0.0;
        for (var i = 0; i < x.length; i++) {
            sum += x.data[i] * y.data[i];
        }
        Module._free(result);
        return sum;
    };

    // 向量L2范数
    Module.norm2 = function(vec) {
        var sum = 0.0;
        for (var i = 0; i < vec.length; i++) {
            sum += vec.data[i] * vec.data[i];
        }
        return Math.sqrt(sum);
    };

    // ========================================================================
    // 矩阵操作高级API
    // ========================================================================

    Module.createMatrix = function(rows, cols, data) {
        var size = rows * cols;
        var ptr = Module._hala_alloc_matrix(rows, cols);
        if (ptr === 0) {
            throw new Error('Failed to allocate matrix memory');
        }

        var heap = new Float64Array(Module.HEAPF64.buffer, ptr, size);
        if (data) {
            heap.set(data);
        }

        return {
            ptr: ptr,
            rows: rows,
            cols: cols,
            data: heap,
            free: function() {
                Module._hala_free(this.ptr);
            }
        };
    };

    Module.destroyMatrix = function(mat) {
        if (mat && mat.ptr) {
            Module._hala_free(mat.ptr);
        }
    };

    // ========================================================================
    // 统计函数高级API
    // ========================================================================

    Module.mean = function(data) {
        var vec = Module.createVector(data);
        var sum = 0.0;
        for (var i = 0; i < data.length; i++) {
            sum += data[i];
        }
        vec.free();
        return sum / data.length;
    };

    Module.variance = function(data, ddof) {
        ddof = ddof || 0;
        var mean = Module.mean(data);
        var sum = 0.0;
        for (var i = 0; i < data.length; i++) {
            var diff = data[i] - mean;
            sum += diff * diff;
        }
        return sum / (data.length - ddof);
    };

    Module.std = function(data, ddof) {
        return Math.sqrt(Module.variance(data, ddof));
    };

    // ========================================================================
    // Promise包装
    // ========================================================================

    Module.ready = new Promise(function(resolve) {
        Module.onRuntimeInitialized = function() {
            resolve(Module);
        };
    });

    // ========================================================================
    // 错误处理
    // ========================================================================

    Module.checkStatus = function(status) {
        var errors = {
            0: 'Success',
            '-1': 'Null pointer error',
            '-2': 'Invalid size error',
            '-3': 'Dimension mismatch error',
            '-4': 'Memory allocation error',
            '-5': 'Singular matrix error'
        };

        if (status !== 0) {
            throw new Error(errors[status] || 'Unknown error: ' + status);
        }
    };

    // ========================================================================
    // 工具函数
    // ========================================================================

    Module.linspace = function(start, stop, num) {
        var result = new Array(num);
        var step = (stop - start) / (num - 1);
        for (var i = 0; i < num; i++) {
            result[i] = start + i * step;
        }
        return result;
    };

    Module.zeros = function(length) {
        return new Array(length).fill(0);
    };

    Module.ones = function(length) {
        return new Array(length).fill(1);
    };

    Module.range = function(start, stop, step) {
        step = step || 1;
        var result = [];
        for (var i = start; i < stop; i += step) {
            result.push(i);
        }
        return result;
    };

    // ========================================================================
    // 版本信息
    // ========================================================================

    Module.version = '1.0.0';
    Module.wasmVersion = 'HaLa WASM 1.0.0';

    console.log('HaLa WASM module loaded successfully');

})();
