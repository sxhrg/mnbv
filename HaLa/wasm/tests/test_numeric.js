/**
 * HaLa WASM - Numeric Core Tests
 * 数值计算核心测试
 */

const HaLa = require('../dist/hala.js');

async function runTests() {
    console.log('Loading HaLa WASM module...');
    const Module = await HaLa();
    console.log('Module loaded:', Module.wasmVersion);
    console.log('');

    let passed = 0;
    let failed = 0;

    function test(name, fn) {
        try {
            fn();
            console.log('✓', name);
            passed++;
        } catch (err) {
            console.log('✗', name);
            console.log('  Error:', err.message);
            failed++;
        }
    }

    function assertClose(actual, expected, tolerance = 1e-10) {
        if (Math.abs(actual - expected) > tolerance) {
            throw new Error(`Expected ${expected}, got ${actual}`);
        }
    }

    function assertArrayClose(actual, expected, tolerance = 1e-10) {
        if (actual.length !== expected.length) {
            throw new Error(`Length mismatch: ${actual.length} vs ${expected.length}`);
        }
        for (let i = 0; i < actual.length; i++) {
            if (Math.abs(actual[i] - expected[i]) > tolerance) {
                throw new Error(`Element ${i}: expected ${expected[i]}, got ${actual[i]}`);
            }
        }
    }

    // ========================================================================
    // 向量创建和销毁
    // ========================================================================

    console.log('Testing vector creation and destruction...');

    test('Create vector', () => {
        const vec = Module.createVector([1, 2, 3, 4, 5]);
        if (vec.length !== 5) throw new Error('Wrong length');
        vec.free();
    });

    test('Create empty vector', () => {
        const vec = Module.createVector([]);
        if (vec.length !== 0) throw new Error('Should be empty');
        vec.free();
    });

    // ========================================================================
    // 向量归约操作
    // ========================================================================

    console.log('\nTesting vector reduction operations...');

    test('Vector sum', () => {
        const vec = Module.createVector([1, 2, 3, 4, 5]);
        const sum = Module.sum(vec);
        assertClose(sum, 15.0);
        vec.free();
    });

    test('Vector L2 norm', () => {
        const vec = Module.createVector([3, 4]);
        const norm = Module.norm2(vec);
        assertClose(norm, 5.0);
        vec.free();
    });

    test('Vector dot product', () => {
        const x = Module.createVector([1, 2, 3]);
        const y = Module.createVector([4, 5, 6]);
        const dot = Module.dot(x, y);
        assertClose(dot, 32.0); // 1*4 + 2*5 + 3*6 = 32
        x.free();
        y.free();
    });

    // ========================================================================
    // 统计函数
    // ========================================================================

    console.log('\nTesting statistical functions...');

    test('Mean', () => {
        const data = [1, 2, 3, 4, 5];
        const mean = Module.mean(data);
        assertClose(mean, 3.0);
    });

    test('Variance', () => {
        const data = [1, 2, 3, 4, 5];
        const variance = Module.variance(data, 1);
        assertClose(variance, 2.5);
    });

    test('Standard deviation', () => {
        const data = [1, 2, 3, 4, 5];
        const std = Module.std(data, 1);
        assertClose(std, Math.sqrt(2.5));
    });

    // ========================================================================
    // 工具函数
    // ========================================================================

    console.log('\nTesting utility functions...');

    test('Linspace', () => {
        const result = Module.linspace(0, 10, 11);
        const expected = [0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10];
        assertArrayClose(result, expected);
    });

    test('Zeros', () => {
        const result = Module.zeros(5);
        const expected = [0, 0, 0, 0, 0];
        assertArrayClose(result, expected);
    });

    test('Ones', () => {
        const result = Module.ones(5);
        const expected = [1, 1, 1, 1, 1];
        assertArrayClose(result, expected);
    });

    test('Range', () => {
        const result = Module.range(0, 10, 2);
        const expected = [0, 2, 4, 6, 8];
        assertArrayClose(result, expected);
    });

    // ========================================================================
    // 边界情况
    // ========================================================================

    console.log('\nTesting edge cases...');

    test('Single element vector', () => {
        const vec = Module.createVector([42]);
        const sum = Module.sum(vec);
        assertClose(sum, 42.0);
        vec.free();
    });

    test('Large vector', () => {
        const size = 100000;
        const data = Array(size).fill(1);
        const vec = Module.createVector(data);
        const sum = Module.sum(vec);
        assertClose(sum, size);
        vec.free();
    });

    // ========================================================================
    // 性能测试
    // ========================================================================

    console.log('\nRunning performance tests...');

    test('Performance: sum 1M elements', () => {
        const size = 1000000;
        const data = Array(size).fill(0).map(() => Math.random());

        const t0 = Date.now();
        const vec = Module.createVector(data);
        const wasmSum = Module.sum(vec);
        vec.free();
        const t1 = Date.now();

        const t2 = Date.now();
        const jsSum = data.reduce((a, b) => a + b, 0);
        const t3 = Date.now();

        console.log(`  WASM: ${t1 - t0}ms, JS: ${t3 - t2}ms, Speedup: ${((t3 - t2) / (t1 - t0)).toFixed(2)}x`);
        assertClose(wasmSum, jsSum, 1e-6);
    });

    // ========================================================================
    // 总结
    // ========================================================================

    console.log('\n' + '='.repeat(50));
    console.log(`Tests passed: ${passed}`);
    console.log(`Tests failed: ${failed}`);
    console.log('='.repeat(50));

    process.exit(failed > 0 ? 1 : 0);
}

runTests().catch(err => {
    console.error('Fatal error:', err);
    process.exit(1);
});
