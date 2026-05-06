/**
 * HaLa WASM - Performance Benchmark
 * 性能基准测试
 */

const HaLa = require('../dist/hala.js');

// 基准测试框架
class Benchmark {
    constructor(name) {
        this.name = name;
        this.results = [];
    }

    async run(fn, iterations = 100) {
        const times = [];

        // 预热
        for (let i = 0; i < 10; i++) {
            await fn();
        }

        // 测试
        for (let i = 0; i < iterations; i++) {
            const t0 = performance.now();
            await fn();
            const t1 = performance.now();
            times.push(t1 - t0);
        }

        const mean = times.reduce((a, b) => a + b, 0) / times.length;
        const sorted = times.sort((a, b) => a - b);
        const median = sorted[Math.floor(sorted.length / 2)];
        const min = sorted[0];
        const max = sorted[sorted.length - 1];

        return { mean, median, min, max };
    }

    async compare(name, wasmFn, jsFn, iterations = 100) {
        console.log(`\n测试: ${name}`);
        console.log('='.repeat(60));

        const wasmResult = await this.run(wasmFn, iterations);
        const jsResult = await this.run(jsFn, iterations);

        const speedup = jsResult.mean / wasmResult.mean;

        console.log(`WASM: ${wasmResult.mean.toFixed(3)}ms (中位数: ${wasmResult.median.toFixed(3)}ms)`);
        console.log(`JS:   ${jsResult.mean.toFixed(3)}ms (中位数: ${jsResult.median.toFixed(3)}ms)`);
        console.log(`加速比: ${speedup.toFixed(2)}x`);

        this.results.push({
            name,
            wasm: wasmResult,
            js: jsResult,
            speedup
        });

        return speedup;
    }

    printSummary() {
        console.log('\n' + '='.repeat(60));
        console.log('基准测试总结');
        console.log('='.repeat(60));

        console.log('\n| 测试项 | WASM (ms) | JS (ms) | 加速比 |');
        console.log('|--------|-----------|---------|--------|');

        for (const result of this.results) {
            console.log(`| ${result.name.padEnd(20)} | ${result.wasm.mean.toFixed(2).padStart(9)} | ${result.js.mean.toFixed(2).padStart(7)} | ${result.speedup.toFixed(2).padStart(6)}x |`);
        }

        const avgSpeedup = this.results.reduce((sum, r) => sum + r.speedup, 0) / this.results.length;
        console.log('\n平均加速比: ' + avgSpeedup.toFixed(2) + 'x');
    }
}

// 主测试函数
async function runBenchmarks() {
    console.log('HaLa WASM 性能基准测试');
    console.log('='.repeat(60));

    const Module = await HaLa();
    console.log('WASM模块已加载:', Module.wasmVersion);

    const bench = new Benchmark('HaLa WASM');

    // ========================================================================
    // 测试1: 向量求和
    // ========================================================================

    const sizes = [1000, 10000, 100000, 1000000];

    for (const size of sizes) {
        const data = Array(size).fill(0).map(() => Math.random());

        await bench.compare(
            `向量求和 (${size})`,
            () => {
                const vec = Module.createVector(data);
                const sum = Module.sum(vec);
                vec.free();
                return sum;
            },
            () => {
                return data.reduce((a, b) => a + b, 0);
            },
            50
        );
    }

    // ========================================================================
    // 测试2: 向量L2范数
    // ========================================================================

    for (const size of sizes) {
        const data = Array(size).fill(0).map(() => Math.random());

        await bench.compare(
            `L2范数 (${size})`,
            () => {
                const vec = Module.createVector(data);
                const norm = Module.norm2(vec);
                vec.free();
                return norm;
            },
            () => {
                return Math.sqrt(data.reduce((a, b) => a + b * b, 0));
            },
            50
        );
    }

    // ========================================================================
    // 测试3: 向量点积
    // ========================================================================

    for (const size of sizes) {
        const x = Array(size).fill(0).map(() => Math.random());
        const y = Array(size).fill(0).map(() => Math.random());

        await bench.compare(
            `点积 (${size})`,
            () => {
                const vecX = Module.createVector(x);
                const vecY = Module.createVector(y);
                const dot = Module.dot(vecX, vecY);
                vecX.free();
                vecY.free();
                return dot;
            },
            () => {
                let sum = 0;
                for (let i = 0; i < x.length; i++) {
                    sum += x[i] * y[i];
                }
                return sum;
            },
            50
        );
    }

    // ========================================================================
    // 测试4: 统计函数
    // ========================================================================

    const statsSize = 100000;
    const statsData = Array(statsSize).fill(0).map(() => Math.random());

    await bench.compare(
        '均值',
        () => Module.mean(statsData),
        () => statsData.reduce((a, b) => a + b, 0) / statsData.length,
        100
    );

    await bench.compare(
        '方差',
        () => Module.variance(statsData, 1),
        () => {
            const mean = statsData.reduce((a, b) => a + b, 0) / statsData.length;
            const sumSq = statsData.reduce((sum, x) => sum + (x - mean) ** 2, 0);
            return sumSq / (statsData.length - 1);
        },
        100
    );

    await bench.compare(
        '标准差',
        () => Module.std(statsData, 1),
        () => {
            const mean = statsData.reduce((a, b) => a + b, 0) / statsData.length;
            const sumSq = statsData.reduce((sum, x) => sum + (x - mean) ** 2, 0);
            return Math.sqrt(sumSq / (statsData.length - 1));
        },
        100
    );

    // ========================================================================
    // 测试5: 内存操作
    // ========================================================================

    await bench.compare(
        '向量创建/销毁',
        () => {
            const vec = Module.createVector(Array(10000).fill(1));
            vec.free();
        },
        () => {
            const arr = Array(10000).fill(1);
        },
        1000
    );

    // ========================================================================
    // 测试6: 批量操作
    // ========================================================================

    const batchSize = 100;
    const batchData = Array(batchSize).fill(0).map(() =>
        Array(1000).fill(0).map(() => Math.random())
    );

    await bench.compare(
        '批量求和',
        () => {
            const results = [];
            for (const data of batchData) {
                const vec = Module.createVector(data);
                results.push(Module.sum(vec));
                vec.free();
            }
            return results;
        },
        () => {
            const results = [];
            for (const data of batchData) {
                results.push(data.reduce((a, b) => a + b, 0));
            }
            return results;
        },
        10
    );

    // 打印总结
    bench.printSummary();

    // ========================================================================
    // 内存使用测试
    // ========================================================================

    console.log('\n' + '='.repeat(60));
    console.log('内存使用测试');
    console.log('='.repeat(60));

    const memTestSize = 1000000;
    const memTestData = Array(memTestSize).fill(0).map(() => Math.random());

    console.log(`\n创建 ${memTestSize} 元素向量...`);
    const vec = Module.createVector(memTestData);
    console.log('向量指针:', vec.ptr);
    console.log('向量长度:', vec.length);
    console.log('数据类型:', vec.data.constructor.name);
    console.log('内存大小:', (vec.length * 8 / 1024 / 1024).toFixed(2), 'MB');

    vec.free();
    console.log('内存已释放');

    // ========================================================================
    // 精度测试
    // ========================================================================

    console.log('\n' + '='.repeat(60));
    console.log('精度测试');
    console.log('='.repeat(60));

    const precisionData = [1.0, 2.0, 3.0, 4.0, 5.0];

    const wasmMean = Module.mean(precisionData);
    const jsMean = precisionData.reduce((a, b) => a + b, 0) / precisionData.length;

    console.log('\n均值计算:');
    console.log('WASM:', wasmMean);
    console.log('JS:  ', jsMean);
    console.log('差异:', Math.abs(wasmMean - jsMean));

    const wasmStd = Module.std(precisionData, 1);
    const jsMean2 = precisionData.reduce((a, b) => a + b, 0) / precisionData.length;
    const jsVar = precisionData.reduce((sum, x) => sum + (x - jsMean2) ** 2, 0) / (precisionData.length - 1);
    const jsStd = Math.sqrt(jsVar);

    console.log('\n标准差计算:');
    console.log('WASM:', wasmStd);
    console.log('JS:  ', jsStd);
    console.log('差异:', Math.abs(wasmStd - jsStd));

    console.log('\n测试完成!');
}

// 运行测试
if (require.main === module) {
    runBenchmarks().catch(err => {
        console.error('测试失败:', err);
        process.exit(1);
    });
}

module.exports = { Benchmark, runBenchmarks };
