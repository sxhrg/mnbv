// HaLa WASM - Pre-JS
// 在WASM模块加载前执行的JavaScript代码

var HaLa = (function() {
    var moduleOverrides = ;
    var key;
    for (key in Module) {
        if (Module.hasOwnProperty(key)) {
            moduleOverrides[key] = Module[key];
        }
    }

    // 内存管理辅助
    var allocatedPointers = new Set();

    function trackPointer(ptr) {
        if (ptr !== 0) {
            allocatedPointers.add(ptr);
        }
        return ptr;
    }

    function freePointer(ptr) {
        if (ptr !== 0 && allocatedPointers.has(ptr)) {
            Module._hala_free(ptr);
            allocatedPointers.delete(ptr);
        }
    }

    // 清理所有分配的内存
    function cleanup() {
        allocatedPointers.forEach(function(ptr) {
            Module._hala_free(ptr);
        });
        allocatedPointers.clear();
    }

    // 导出清理函数
    moduleOverrides.cleanup = cleanup;

    return moduleOverrides;
})();
