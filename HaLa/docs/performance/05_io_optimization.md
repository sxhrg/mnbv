# I/O Optimization Guide | I/O优化指南

## Table of Contents | 目录

1. [Buffering Strategies](#buffering-strategies) | 缓冲策略
2. [Asynchronous I/O](#asynchronous-io) | 异步I/O
3. [Memory-Mapped Files](#memory-mapped-files) | 内存映射文件
4. [Parallel I/O](#parallel-io) | 并行I/O
5. [Binary vs Text](#binary-vs-text) | 二进制vs文本

---

## Buffering Strategies | 缓冲策略

### Buffer Size Optimization | 缓冲区大小优化

```cpp
// Bad: Small buffer, many system calls | 差: 小缓冲区，多次系统调用
void write_small_buffer(const char* filename, float* data, size_t n) {
    FILE* f = fopen(filename, "wb");
    for (size_t i = 0; i < n; i++) {
        fwrite(&data[i], sizeof(float), 1, f);  // One syscall per float!
    }
    fclose(f);
}

// Good: Large buffer, fewer system calls | 好: 大缓冲区，更少系统调用
void write_large_buffer(const char* filename, float* data, size_t n) {
    FILE* f = fopen(filename, "wb");
    setvbuf(f, nullptr, _IOFBF, 1024 * 1024);  // 1 MB buffer
    fwrite(data, sizeof(float), n, f);  // Single write
    fclose(f);
}
```

**Performance**: 100-1000x speedup with proper buffering  
**性能**: 适当的缓冲可获得100-1000倍加速

### Custom Buffering | 自定义缓冲

```cpp
class BufferedWriter {
private:
    FILE* file;
    char* buffer;
    size_t buffer_size;
    size_t buffer_pos;
    
public:
    BufferedWriter(const char* filename, size_t buf_size = 1024*1024) 
        : buffer_size(buf_size), buffer_pos(0) {
        file = fopen(filename, "wb");
        buffer = new char[buffer_size];
    }
    
    ~BufferedWriter() {
        flush();
        fclose(file);
        delete[] buffer;
    }
    
    void write(const void* data, size_t size) {
        if (buffer_pos + size > buffer_size) {
            flush();
        }
        
        if (size > buffer_size) {
            // Write directly for large data | 大数据直接写入
            fwrite(data, 1, size, file);
        } else {
            memcpy(buffer + buffer_pos, data, size);
            buffer_pos += size;
        }
    }
    
    void flush() {
        if (buffer_pos > 0) {
            fwrite(buffer, 1, buffer_pos, file);
            buffer_pos = 0;
        }
    }
};

// Usage | 使用
BufferedWriter writer("output.bin");
for (int i = 0; i < 1000000; i++) {
    writer.write(&data[i], sizeof(float));
}
```

### Read-Ahead Buffering | 预读缓冲

```cpp
class BufferedReader {
private:
    FILE* file;
    char* buffer;
    size_t buffer_size;
    size_t buffer_pos;
    size_t buffer_valid;
    
public:
    BufferedReader(const char* filename, size_t buf_size = 1024*1024)
        : buffer_size(buf_size), buffer_pos(0), buffer_valid(0) {
        file = fopen(filename, "rb");
        buffer = new char[buffer_size];
        refill();
    }
    
    ~BufferedReader() {
        fclose(file);
        delete[] buffer;
    }
    
    bool read(void* data, size_t size) {
        if (buffer_pos + size > buffer_valid) {
            refill();
            if (buffer_valid < size) return false;
        }
        
        memcpy(data, buffer + buffer_pos, size);
        buffer_pos += size;
        return true;
    }
    
private:
    void refill() {
        // Move remaining data to front | 将剩余数据移到前面
        if (buffer_pos < buffer_valid) {
            memmove(buffer, buffer + buffer_pos, buffer_valid - buffer_pos);
            buffer_valid -= buffer_pos;
        } else {
            buffer_valid = 0;
        }
        buffer_pos = 0;
        
        // Read more data | 读取更多数据
        size_t read_size = fread(buffer + buffer_valid, 1, 
                                 buffer_size - buffer_valid, file);
        buffer_valid += read_size;
    }
};
```

---

## Asynchronous I/O | 异步I/O

### POSIX AIO | POSIX异步I/O

```cpp
#include <aio.h>

// Asynchronous read | 异步读取
void async_read_example(const char* filename) {
    int fd = open(filename, O_RDONLY);
    
    const size_t size = 1024 * 1024;
    char* buffer = new char[size];
    
    struct aiocb cb;
    memset(&cb, 0, sizeof(cb));
    cb.aio_fildes = fd;
    cb.aio_buf = buffer;
    cb.aio_nbytes = size;
    cb.aio_offset = 0;
    
    // Start async read | 启动异步读取
    aio_read(&cb);
    
    // Do other work while I/O happens | I/O进行时做其他工作
    compute_something();
    
    // Wait for completion | 等待完成
    while (aio_error(&cb) == EINPROGRESS) {
        // Can do more work here | 可以在这里做更多工作
    }
    
    ssize_t ret = aio_return(&cb);
    printf("Read %zd bytes\n", ret);
    
    delete[] buffer;
    close(fd);
}
```

### io_uring (Linux) | io_uring（Linux）

```cpp
#include <liburing.h>

// Modern high-performance async I/O | 现代高性能异步I/O
void io_uring_example(const char* filename) {
    struct io_uring ring;
    io_uring_queue_init(32, &ring, 0);
    
    int fd = open(filename, O_RDONLY);
    
    const size_t size = 1024 * 1024;
    char* buffer = new char[size];
    
    // Submit read request | 提交读取请求
    struct io_uring_sqe* sqe = io_uring_get_sqe(&ring);
    io_uring_prep_read(sqe, fd, buffer, size, 0);
    io_uring_submit(&ring);
    
    // Do other work | 做其他工作
    compute_something();
    
    // Wait for completion | 等待完成
    struct io_uring_cqe* cqe;
    io_uring_wait_cqe(&ring, &cqe);
    
    printf("Read %d bytes\n", cqe->res);
    io_uring_cqe_seen(&ring, cqe);
    
    delete[] buffer;
    close(fd);
    io_uring_queue_exit(&ring);
}
```

**Performance**: 2-5x throughput improvement over synchronous I/O  
**性能**: 比同步I/O吞吐量提升2-5倍

### Overlapping I/O and Computation | 重叠I/O和计算

```cpp
// Pipeline: Read -> Process -> Write | 流水线: 读取 -> 处理 -> 写入
void pipeline_io(const char* input, const char* output) {
    const int NUM_BUFFERS = 3;
    const size_t BUFFER_SIZE = 1024 * 1024;
    
    std::vector<char*> buffers(NUM_BUFFERS);
    for (int i = 0; i < NUM_BUFFERS; i++) {
        buffers[i] = new char[BUFFER_SIZE];
    }
    
    FILE* fin = fopen(input, "rb");
    FILE* fout = fopen(output, "wb");
    
    // Start first read | 启动第一次读取
    size_t read_size = fread(buffers[0], 1, BUFFER_SIZE, fin);
    
    int read_buf = 1;
    int process_buf = 0;
    int write_buf = -1;
    
    while (read_size > 0) {
        // Async read next buffer | 异步读取下一个缓冲区
        std::future<size_t> read_future = std::async(std::launch::async, [&]() {
            return fread(buffers[read_buf], 1, BUFFER_SIZE, fin);
        });
        
        // Process current buffer | 处理当前缓冲区
        process_data(buffers[process_buf], read_size);
        
        // Write previous buffer if exists | 如果存在则写入前一个缓冲区
        if (write_buf >= 0) {
            fwrite(buffers[write_buf], 1, read_size, fout);
        }
        
        // Wait for read to complete | 等待读取完成
        read_size = read_future.get();
        
        // Rotate buffers | 轮换缓冲区
        write_buf = process_buf;
        process_buf = read_buf;
        read_buf = (read_buf + 1) % NUM_BUFFERS;
    }
    
    fclose(fin);
    fclose(fout);
    
    for (char* buf : buffers) {
        delete[] buf;
    }
}
```

---

## Memory-Mapped Files | 内存映射文件

### Basic Memory Mapping | 基本内存映射

```cpp
#include <sys/mman.h>
#include <fcntl.h>

// Map file to memory | 将文件映射到内存
void* map_file_read(const char* filename, size_t* size) {
    int fd = open(filename, O_RDONLY);
    if (fd < 0) return nullptr;
    
    struct stat sb;
    fstat(fd, &sb);
    *size = sb.st_size;
    
    void* addr = mmap(nullptr, *size, PROT_READ, MAP_PRIVATE, fd, 0);
    close(fd);
    
    if (addr == MAP_FAILED) return nullptr;
    
    // Advise kernel about access pattern | 建议内核访问模式
    madvise(addr, *size, MADV_SEQUENTIAL);  // Sequential access
    // madvise(addr, *size, MADV_RANDOM);   // Random access
    // madvise(addr, *size, MADV_WILLNEED); // Prefetch
    
    return addr;
}

// Usage | 使用
size_t size;
float* data = (float*)map_file_read("data.bin", &size);
if (data) {
    process_data(data, size / sizeof(float));
    munmap(data, size);
}
```

**Performance**: Zero-copy, lazy loading, OS-managed caching  
**性能**: 零拷贝，延迟加载，操作系统管理的缓存

### Memory-Mapped Write | 内存映射写入

```cpp
// Create and map file for writing | 创建并映射文件用于写入
float* map_file_write(const char* filename, size_t count) {
    int fd = open(filename, O_RDWR | O_CREAT | O_TRUNC, 0644);
    if (fd < 0) return nullptr;
    
    size_t size = count * sizeof(float);
    
    // Set file size | 设置文件大小
    ftruncate(fd, size);
    
    void* addr = mmap(nullptr, size, PROT_READ | PROT_WRITE, 
                      MAP_SHARED, fd, 0);
    close(fd);
    
    if (addr == MAP_FAILED) return nullptr;
    
    return (float*)addr;
}

// Usage | 使用
float* data = map_file_write("output.bin", 1000000);
if (data) {
    for (int i = 0; i < 1000000; i++) {
        data[i] = compute(i);  // Write directly to file
    }
    msync(data, 1000000 * sizeof(float), MS_SYNC);  // Flush to disk
    munmap(data, 1000000 * sizeof(float));
}
```

### Large File Handling | 大文件处理

```cpp
// Process file larger than RAM | 处理大于RAM的文件
void process_large_file(const char* filename) {
    int fd = open(filename, O_RDONLY);
    struct stat sb;
    fstat(fd, &sb);
    size_t file_size = sb.st_size;
    
    const size_t WINDOW_SIZE = 1024 * 1024 * 1024;  // 1 GB window
    
    for (size_t offset = 0; offset < file_size; offset += WINDOW_SIZE) {
        size_t map_size = std::min(WINDOW_SIZE, file_size - offset);
        
        // Map window | 映射窗口
        void* addr = mmap(nullptr, map_size, PROT_READ, MAP_PRIVATE, 
                         fd, offset);
        
        // Process window | 处理窗口
        process_data((float*)addr, map_size / sizeof(float));
        
        // Unmap window | 取消映射窗口
        munmap(addr, map_size);
    }
    
    close(fd);
}
```

---

## Parallel I/O | 并行I/O

### Thread-Level Parallelism | 线程级并行

```cpp
// Parallel file reading | 并行文件读取
void parallel_read(const char* filename, float* data, size_t n) {
    const int NUM_THREADS = 8;
    size_t chunk_size = n / NUM_THREADS;
    
    #pragma omp parallel num_threads(NUM_THREADS)
    {
        int tid = omp_get_thread_num();
        size_t start = tid * chunk_size;
        size_t count = (tid == NUM_THREADS - 1) ? (n - start) : chunk_size;
        
        // Each thread reads its chunk | 每个线程读取其块
        FILE* f = fopen(filename, "rb");
        fseek(f, start * sizeof(float), SEEK_SET);
        fread(&data[start], sizeof(float), count, f);
        fclose(f);
    }
}
```

### MPI-IO | MPI-IO

```cpp
#include <mpi.h>

// Parallel I/O with MPI | 使用MPI的并行I/O
void mpi_parallel_io(const char* filename, float* local_data, 
                     int local_count, MPI_Comm comm) {
    int rank, size;
    MPI_Comm_rank(comm, &rank);
    MPI_Comm_size(comm, &size);
    
    // Open file collectively | 集体打开文件
    MPI_File fh;
    MPI_File_open(comm, filename, MPI_MODE_RDONLY, MPI_INFO_NULL, &fh);
    
    // Calculate offset for this rank | 计算此rank的偏移
    MPI_Offset offset = rank * local_count * sizeof(float);
    
    // Collective read | 集体读取
    MPI_File_read_at_all(fh, offset, local_data, local_count, 
                         MPI_FLOAT, MPI_STATUS_IGNORE);
    
    MPI_File_close(&fh);
}
```

**Performance**: Near-linear scaling on parallel filesystems  
**性能**: 在并行文件系统上接近线性扩展

### HDF5 Parallel I/O | HDF5并行I/O

```cpp
#include <hdf5.h>

// HDF5 parallel write | HDF5并行写入
void hdf5_parallel_write(const char* filename, float* data, 
                         int local_rows, int cols, MPI_Comm comm) {
    int rank, size;
    MPI_Comm_rank(comm, &rank);
    MPI_Comm_size(comm, &size);
    
    // Setup file access property list with parallel I/O
    // 设置并行I/O的文件访问属性列表
    hid_t plist_id = H5Pcreate(H5P_FILE_ACCESS);
    H5Pset_fapl_mpio(plist_id, comm, MPI_INFO_NULL);
    
    // Create file | 创建文件
    hid_t file_id = H5Fcreate(filename, H5F_ACC_TRUNC, H5P_DEFAULT, plist_id);
    H5Pclose(plist_id);
    
    // Create dataspace | 创建数据空间
    hsize_t dims[2] = {(hsize_t)(local_rows * size), (hsize_t)cols};
    hid_t filespace = H5Screate_simple(2, dims, NULL);
    
    // Create dataset | 创建数据集
    hid_t dset_id = H5Dcreate(file_id, "data", H5T_NATIVE_FLOAT, 
                              filespace, H5P_DEFAULT, H5P_DEFAULT, H5P_DEFAULT);
    
    // Select hyperslab for this rank | 为此rank选择超平板
    hsize_t start[2] = {(hsize_t)(rank * local_rows), 0};
    hsize_t count[2] = {(hsize_t)local_rows, (hsize_t)cols};
    H5Sselect_hyperslab(filespace, H5S_SELECT_SET, start, NULL, count, NULL);
    
    // Create memory dataspace | 创建内存数据空间
    hid_t memspace = H5Screate_simple(2, count, NULL);
    
    // Collective write | 集体写入
    plist_id = H5Pcreate(H5P_DATASET_XFER);
    H5Pset_dxpl_mpio(plist_id, H5FD_MPIO_COLLECTIVE);
    H5Dwrite(dset_id, H5T_NATIVE_FLOAT, memspace, filespace, plist_id, data);
    
    // Cleanup | 清理
    H5Pclose(plist_id);
    H5Sclose(memspace);
    H5Sclose(filespace);
    H5Dclose(dset_id);
    H5Fclose(file_id);
}
```

---

## Binary vs Text | 二进制vs文本

### Performance Comparison | 性能对比

```cpp
// Text I/O (slow) | 文本I/O（慢）
void write_text(const char* filename, float* data, size_t n) {
    FILE* f = fopen(filename, "w");
    for (size_t i = 0; i < n; i++) {
        fprintf(f, "%.6f\n", data[i]);  // Conversion overhead
    }
    fclose(f);
}

// Binary I/O (fast) | 二进制I/O（快）
void write_binary(const char* filename, float* data, size_t n) {
    FILE* f = fopen(filename, "wb");
    fwrite(data, sizeof(float), n, f);  // Direct write
    fclose(f);
}

// Benchmark results for 1M floats | 100万浮点数的基准测试结果:
// Text write: 450 ms, 25 MB file
// Binary write: 15 ms, 4 MB file (30x faster, 6x smaller)
```

### Portable Binary Format | 可移植二进制格式

```cpp
// Write with endianness handling | 处理字节序的写入
void write_portable_binary(const char* filename, float* data, size_t n) {
    FILE* f = fopen(filename, "wb");
    
    // Write header with magic number and endianness marker
    // 写入带有魔数和字节序标记的头部
    uint32_t magic = 0x48614C61;  // "HaLa"
    uint32_t endian_marker = 0x01020304;
    fwrite(&magic, sizeof(uint32_t), 1, f);
    fwrite(&endian_marker, sizeof(uint32_t), 1, f);
    fwrite(&n, sizeof(size_t), 1, f);
    
    // Write data | 写入数据
    fwrite(data, sizeof(float), n, f);
    
    fclose(f);
}

// Read with endianness detection | 检测字节序的读取
bool read_portable_binary(const char* filename, float** data, size_t* n) {
    FILE* f = fopen(filename, "rb");
    if (!f) return false;
    
    uint32_t magic, endian_marker;
    fread(&magic, sizeof(uint32_t), 1, f);
    fread(&endian_marker, sizeof(uint32_t), 1, f);
    
    if (magic != 0x48614C61) {
        fclose(f);
        return false;  // Invalid file
    }
    
    bool need_swap = (endian_marker != 0x01020304);
    
    fread(n, sizeof(size_t), 1, f);
    if (need_swap) *n = byte_swap(*n);
    
    *data = new float[*n];
    fread(*data, sizeof(float), *n, f);
    
    if (need_swap) {
        for (size_t i = 0; i < *n; i++) {
            (*data)[i] = byte_swap_float((*data)[i]);
        }
    }
    
    fclose(f);
    return true;
}
```

---

## Summary | 总结

### Key Takeaways | 关键要点

1. **Buffering**: Large buffers (1+ MB) provide 100-1000x speedup
   **缓冲**: 大缓冲区（1+ MB）可提供100-1000倍加速

2. **Async I/O**: Overlapping I/O and computation improves throughput 2-5x
   **异步I/O**: 重叠I/O和计算可提升2-5倍吞吐量

3. **Memory Mapping**: Zero-copy access, OS-managed caching
   **内存映射**: 零拷贝访问，操作系统管理的缓存

4. **Parallel I/O**: Near-linear scaling on parallel filesystems
   **并行I/O**: 在并行文件系统上接近线性扩展

5. **Binary Format**: 30x faster and 6x smaller than text
   **二进制格式**: 比文本快30倍，小6倍

### I/O Performance Hierarchy | I/O性能层次

```
Fastest to Slowest | 从快到慢:
1. Memory-mapped files (zero-copy) | 内存映射文件（零拷贝）
2. Async I/O with large buffers | 大缓冲区异步I/O
3. Buffered binary I/O | 缓冲二进制I/O
4. Unbuffered binary I/O | 无缓冲二进制I/O
5. Buffered text I/O | 缓冲文本I/O
6. Unbuffered text I/O | 无缓冲文本I/O
```

### Best Practices Checklist | 最佳实践清单

- [ ] Use large buffers (1+ MB) for sequential I/O | 对顺序I/O使用大缓冲区（1+ MB）
- [ ] Prefer binary format over text | 优先使用二进制格式而非文本
- [ ] Use memory-mapped files for read-only access | 对只读访问使用内存映射文件
- [ ] Implement async I/O to overlap with computation | 实现异步I/O以与计算重叠
- [ ] Use parallel I/O on parallel filesystems | 在并行文件系统上使用并行I/O
- [ ] Batch small I/O operations | 批处理小I/O操作
- [ ] Align I/O to filesystem block size | 将I/O对齐到文件系统块大小
- [ ] Use direct I/O for large sequential access | 对大型顺序访问使用直接I/O
- [ ] Profile I/O with iostat/iotop | 使用iostat/iotop分析I/O
- [ ] Consider compression for network filesystems | 对网络文件系统考虑压缩

---

**Next**: [Algorithm Optimization](./06_algorithm_optimization.md) | [算法优化](./06_algorithm_optimization.md)
