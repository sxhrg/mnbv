/**
 * HaLa WASM - WebWorker Example
 * 使用WebWorker进行并行计算
 */

// worker.js - WebWorker代码
const workerCode = `
    importScripts('dist/hala.js');

    let HaLaModule;

    // 初始化WASM模块
    HaLa().then(Module => {
        HaLaModule = Module;
        postMessage({ type: 'ready' });
    });

    // 处理消息
    onmessage = function(e) {
        const { type, data, id } = e.data;

        try {
            let result;

            switch(type) {
                case 'sum':
                    const vec = HaLaModule.createVector(data);
                    result = HaLaModule.sum(vec);
                    vec.free();
                    break;

                case 'norm':
                    const vec2 = HaLaModule.createVector(data);
                    result = HaLaModule.norm2(vec2);
                    vec2.free();
                    break;

                case 'stats':
                    result = {
                        mean: HaLaModule.mean(data),
                        std: HaLaModule.std(data, 1),
                        min: Math.min(...data),
                        max: Math.max(...data)
                    };
                    break;

                default:
                    throw new Error('Unknown operation: ' + type);
            }

            postMessage({ type: 'result', id, result });
        } catch (err) {
            postMessage({ type: 'error', id, error: err.message });
        }
    };
`;

// 创建Worker池
class WorkerPool {
    constructor(numWorkers = 4) {
        this.workers = [];
        this.taskQueue = [];
        this.nextTaskId = 0;
        this.pendingTasks = new Map();

        // 创建Worker Blob
        const blob = new Blob([workerCode], { type: 'application/javascript' });
        const workerUrl = URL.createObjectURL(blob);

        // 创建Workers
        for (let i = 0; i < numWorkers; i++) {
            const worker = new Worker(workerUrl);
            worker.onmessage = this.handleMessage.bind(this);
            this.workers.push({
                worker,
                busy: false,
                ready: false
            });
        }
    }

    handleMessage(e) {
        const { type, id, result, error } = e.data;

        if (type === 'ready') {
            // Worker已准备就绪
            const workerInfo = this.workers.find(w => w.worker === e.target);
            if (workerInfo) {
                workerInfo.ready = true;
                this.processQueue();
            }
        } else if (type === 'result' || type === 'error') {
            // 任务完成
            const task = this.pendingTasks.get(id);
            if (task) {
                const workerInfo = this.workers.find(w => w.worker === e.target);
                if (workerInfo) {
                    workerInfo.busy = false;
                }

                if (type === 'result') {
                    task.resolve(result);
                } else {
                    task.reject(new Error(error));
                }

                this.pendingTasks.delete(id);
                this.processQueue();
            }
        }
    }

    processQueue() {
        // 处理队列中的任务
        while (this.taskQueue.length > 0) {
            const availableWorker = this.workers.find(w => w.ready && !w.busy);
            if (!availableWorker) break;

            const task = this.taskQueue.shift();
            availableWorker.busy = true;
            availableWorker.worker.postMessage({
                type: task.type,
                data: task.data,
                id: task.id
            });
        }
    }

    execute(type, data) {
        return new Promise((resolve, reject) => {
            const id = this.nextTaskId++;
            const task = { id, type, data, resolve, reject };

            this.pendingTasks.set(id, task);
            this.taskQueue.push(task);
            this.processQueue();
        });
    }

    terminate() {
        this.workers.forEach(w => w.worker.terminate());
        this.workers = [];
        this.taskQueue = [];
        this.pendingTasks.clear();
    }
}

// 使用示例
async function parallelComputeExample() {
    console.log('创建Worker池...');
    const pool = new WorkerPool(4);

    // 等待所有Workers准备就绪
    await new Promise(resolve => setTimeout(resolve, 1000));

    console.log('开始并行计算...');

    // 生成测试数据
    const datasets = [];
    for (let i = 0; i < 10; i++) {
        const size = 100000;
        const data = Array(size).fill(0).map(() => Math.random());
        datasets.push(data);
    }

    // 并行计算
    const t0 = performance.now();
    const promises = datasets.map(data => pool.execute('stats', data));
    const results = await Promise.all(promises);
    const t1 = performance.now();

    console.log(`并行计算完成，耗时: ${(t1 - t0).toFixed(2)}ms`);
    console.log('结果:', results);

    // 串行计算对比
    const t2 = performance.now();
    const serialResults = [];
    for (const data of datasets) {
        const result = await pool.execute('stats', data);
        serialResults.push(result);
    }
    const t3 = performance.now();

    console.log(`串行计算完成，耗时: ${(t3 - t2).toFixed(2)}ms`);
    console.log(`加速比: ${((t3 - t2) / (t1 - t0)).toFixed(2)}x`);

    pool.terminate();
}

// 批量处理示例
async function batchProcessingExample() {
    const pool = new WorkerPool(4);
    await new Promise(resolve => setTimeout(resolve, 1000));

    console.log('批量处理大规模数据...');

    // 生成100个数据集
    const numDatasets = 100;
    const datasets = Array(numDatasets).fill(0).map(() => {
        const size = 10000;
        return Array(size).fill(0).map(() => Math.random());
    });

    const t0 = performance.now();

    // 分批处理
    const batchSize = 10;
    const allResults = [];

    for (let i = 0; i < datasets.length; i += batchSize) {
        const batch = datasets.slice(i, i + batchSize);
        const promises = batch.map(data => pool.execute('sum', data));
        const results = await Promise.all(promises);
        allResults.push(...results);

        console.log(`处理进度: ${Math.min(i + batchSize, datasets.length)}/${datasets.length}`);
    }

    const t1 = performance.now();

    console.log(`批量处理完成，耗时: ${(t1 - t0).toFixed(2)}ms`);
    console.log(`平均每个数据集: ${((t1 - t0) / numDatasets).toFixed(2)}ms`);

    pool.terminate();
}

// 实时数据流处理示例
class StreamProcessor {
    constructor(numWorkers = 4) {
        this.pool = new WorkerPool(numWorkers);
        this.buffer = [];
        this.bufferSize = 10;
        this.processing = false;
    }

    async push(data) {
        this.buffer.push(data);

        if (this.buffer.length >= this.bufferSize && !this.processing) {
            await this.flush();
        }
    }

    async flush() {
        if (this.buffer.length === 0) return [];

        this.processing = true;
        const batch = this.buffer.splice(0, this.buffer.length);

        const promises = batch.map(data => this.pool.execute('stats', data));
        const results = await Promise.all(promises);

        this.processing = false;
        return results;
    }

    terminate() {
        this.pool.terminate();
    }
}

// 使用流处理器
async function streamProcessingExample() {
    const processor = new StreamProcessor(4);

    console.log('开始流式处理...');

    // 模拟实时数据流
    for (let i = 0; i < 50; i++) {
        const data = Array(10000).fill(0).map(() => Math.random());
        await processor.push(data);

        if (i % 10 === 0) {
            const results = await processor.flush();
            console.log(`处理了 ${results.length} 个数据集`);
        }

        // 模拟数据到达间隔
        await new Promise(resolve => setTimeout(resolve, 50));
    }

    // 处理剩余数据
    const finalResults = await processor.flush();
    console.log(`最终处理了 ${finalResults.length} 个数据集`);

    processor.terminate();
}

// HTML界面
const html = `
<!DOCTYPE html>
<html lang="zh-CN">
<head>
    <meta charset="UTF-8">
    <meta name="viewport" content="width=device-width, initial-scale=1.0">
    <title>HaLa WASM - WebWorker并行计算</title>
    <style>
        body {
            font-family: 'Segoe UI', Tahoma, Geneva, Verdana, sans-serif;
            max-width: 1000px;
            margin: 0 auto;
            padding: 20px;
            background: #f5f5f5;
        }
        h1 { color: #333; }
        .demo {
            background: white;
            padding: 20px;
            margin-bottom: 20px;
            border-radius: 8px;
            box-shadow: 0 2px 4px rgba(0,0,0,0.1);
        }
        button {
            background: #4CAF50;
            color: white;
            border: none;
            padding: 10px 20px;
            border-radius: 5px;
            cursor: pointer;
            margin-right: 10px;
        }
        button:hover { background: #45a049; }
        button:disabled { background: #ccc; cursor: not-allowed; }
        .output {
            background: #f9f9f9;
            padding: 15px;
            border-radius: 5px;
            margin-top: 15px;
            font-family: monospace;
            white-space: pre-wrap;
            max-height: 300px;
            overflow-y: auto;
        }
        .progress {
            width: 100%;
            height: 20px;
            background: #e0e0e0;
            border-radius: 10px;
            overflow: hidden;
            margin-top: 10px;
        }
        .progress-bar {
            height: 100%;
            background: #4CAF50;
            transition: width 0.3s;
        }
    </style>
</head>
<body>
    <h1>🚀 HaLa WASM WebWorker并行计算</h1>

    <div class="demo">
        <h2>并行计算演示</h2>
        <p>使用4个WebWorkers并行处理10个数据集</p>
        <button onclick="runParallelDemo()">运行并行计算</button>
        <div class="output" id="parallelOutput"></div>
    </div>

    <div class="demo">
        <h2>批量处理演示</h2>
        <p>处理100个数据集，展示进度</p>
        <button onclick="runBatchDemo()">运行批量处理</button>
        <div class="progress"><div class="progress-bar" id="batchProgress"></div></div>
        <div class="output" id="batchOutput"></div>
    </div>

    <div class="demo">
        <h2>流式处理演示</h2>
        <p>模拟实时数据流处理</p>
        <button onclick="runStreamDemo()">运行流式处理</button>
        <div class="output" id="streamOutput"></div>
    </div>

    <script src="worker-example.js"></script>
    <script>
        function log(elementId, message) {
            const output = document.getElementById(elementId);
            output.textContent += message + '\\n';
            output.scrollTop = output.scrollHeight;
        }

        async function runParallelDemo() {
            const output = document.getElementById('parallelOutput');
            output.textContent = '';
            log('parallelOutput', '初始化Worker池...');
            await parallelComputeExample();
        }

        async function runBatchDemo() {
            const output = document.getElementById('batchOutput');
            output.textContent = '';
            const progressBar = document.getElementById('batchProgress');
            progressBar.style.width = '0%';

            // 实现带进度的批量处理
            log('batchOutput', '开始批量处理...');
        }

        async function runStreamDemo() {
            const output = document.getElementById('streamOutput');
            output.textContent = '';
            log('streamOutput', '开始流式处理...');
            await streamProcessingExample();
        }
    </script>
</body>
</html>
`;

// 导出
if (typeof module !== 'undefined' && module.exports) {
    module.exports = {
        WorkerPool,
        StreamProcessor,
        parallelComputeExample,
        batchProcessingExample,
        streamProcessingExample
    };
}
