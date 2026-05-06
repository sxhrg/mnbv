# HaLa I/O模块

高性能数据I/O和格式编解码库。

## 功能特性

### 科学数据格式
- **HDF5**: 层次化数据格式，支持大规模数组和元数据
- **NetCDF**: 网络通用数据格式，广泛用于气象和海洋数据
- **MATLAB .mat**: MATLAB数据文件读写
- **NumPy .npy/.npz**: Python NumPy数组格式
- **Parquet**: 列式存储格式，适合大数据分析

### 通用文本格式
- **CSV/TSV**: 高性能解析器，支持自定义分隔符和引号
- **JSON**: 完整的JSON解析和生成
- **XML**: DOM风格的XML解析器
- **YAML**: YAML配置文件支持

### 二进制序列化
- **Protocol Buffers**: Google的序列化协议
- **MessagePack**: 高效的二进制JSON格式
- **自定义格式**: 灵活的二进制格式定义

### 压缩支持
- **GZIP**: 标准压缩格式
- **ZSTD**: Facebook的高性能压缩
- **LZ4**: 超快速压缩算法

### 流式I/O
- **异步I/O**: 多线程异步读写
- **内存映射**: 零拷贝文件访问
- **缓冲管理**: 智能缓冲策略
- **分块处理**: 大文件流式处理

## 使用示例

### CSV读写
```cpp
#include "io/text_formats.hpp"

using namespace hala::io;

// 读取CSV
CSVParser parser;
parser.parse_file("data.csv");

auto headers = parser.get_headers();
auto rows = parser.get_rows();

// 按列获取数据
auto column = parser.get_column<double>(0);

// 写入CSV
CSVWriter writer;
writer.open("output.csv");
writer.write_header({"Name", "Age", "Score"});
writer.write_row({"Alice", "25", "95.5"});
writer.close();
```

### HDF5读写
```cpp
#include "io/hdf5_io.hpp"

using namespace hala::io;

// 写入HDF5
HDF5Writer writer;
writer.create("data.h5");

std::vector<double> data = {1.0, 2.0, 3.0, 4.0};
writer.write_dataset("dataset1", data, {2, 2});
writer.write_attribute("units", "meters", "dataset1");
writer.close();

// 读取HDF5
HDF5Reader reader;
reader.open("data.h5");

auto datasets = reader.list_datasets();
auto info = reader.get_dataset_info("dataset1");
auto data = reader.read_dataset<double>("dataset1");
reader.close();
```

### JSON解析
```cpp
#include "io/text_formats.hpp"

using namespace hala::io;

// 解析JSON
JSONParser parser;
parser.parse_file("config.json");

auto& root = parser.root();
std::string name = root["name"].as_string();
int age = root["age"].as_number();

// 生成JSON
JSONValue obj;
obj["name"] = JSONValue("Alice");
obj["age"] = JSONValue(25);
obj["scores"].push_back(JSONValue(95.5));

JSONWriter writer;
writer.write_file("output.json", obj, true);
```

### 压缩文件
```cpp
#include "io/compression.hpp"

using namespace hala::io;

// 压缩数据
GZIPCompressor compressor(6);
std::vector<uint8_t> input = {...};
std::vector<uint8_t> output(compressor.max_compressed_size(input.size()));

size_t compressed_size = output.size();
compressor.compress(input.data(), input.size(), 
                   output.data(), compressed_size);

// 解压数据
std::vector<uint8_t> decompressed(input.size());
size_t decompressed_size = decompressed.size();
compressor.decompress(output.data(), compressed_size,
                     decompressed.data(), decompressed_size);
```

### 异步I/O
```cpp
#include "io/async_io.hpp"

using namespace hala::io;

// 异步读取
AsyncFileIO async_io("data.bin", IOMode::READ);

std::vector<uint8_t> buffer(1024);
async_io.async_read(buffer.data(), buffer.size(),
    [](bool success, size_t bytes, const std::string& error) {
        if (success) {
            std::cout << "Read " << bytes << " bytes\n";
        }
    });

async_io.wait_all();

// I/O线程池
AsyncIOPool pool(4);
auto future = pool.submit_read("data.bin", buffer.data(), buffer.size());
size_t bytes_read = future.get();
```

### 内存映射文件
```cpp
#include "io/io_base.hpp"

using namespace hala::io;

// 映射文件到内存
MemoryMappedFile mmap;
mmap.open("large_file.dat", IOMode::READ);

const uint8_t* data = static_cast<const uint8_t*>(mmap.data());
size_t size = mmap.size();

// 直接访问数据，无需读取
for (size_t i = 0; i < size; i++) {
    // 处理 data[i]
}

mmap.close();
```

### 分块处理大文件
```cpp
#include "io/io_base.hpp"

using namespace hala::io;

ChunkProcessor processor(1024 * 1024); // 1MB chunks

processor.process_file("huge_file.dat",
    [](const void* data, size_t size, size_t chunk_index) {
        // 处理每个数据块
        std::cout << "Processing chunk " << chunk_index 
                  << " (" << size << " bytes)\n";
        return true; // 继续处理
    });
```

### MessagePack序列化
```cpp
#include "io/binary_formats.hpp"

using namespace hala::io;

// 创建MessagePack数据
MsgPackValue root;
root["name"] = MsgPackValue("Alice");
root["age"] = MsgPackValue(25);
root["scores"][0] = MsgPackValue(95.5);

// 序列化
MsgPackSerializer serializer;
std::vector<uint8_t> data;
serializer.serialize(root, data);

// 反序列化
MsgPackValue loaded;
serializer.deserialize(data, loaded);
```

## 编译

### 基本编译
```bash
mkdir build && cd build
cmake ..
make
```

### 启用可选依赖
```bash
# 安装依赖库
sudo apt-get install libhdf5-dev libnetcdf-dev
sudo apt-get install zlib1g-dev libzstd-dev liblz4-dev

# 编译时启用
cmake -DHALA_ENABLE_HDF5=ON \
      -DHALA_ENABLE_NETCDF=ON \
      -DHALA_ENABLE_COMPRESSION=ON \
      ..
make
```

## 性能特性

- **零拷贝**: 内存映射和直接I/O
- **并行处理**: 多线程异步I/O
- **流式处理**: 支持超大文件
- **智能缓冲**: 自适应缓冲策略
- **压缩支持**: 透明的压缩/解压

## 依赖库

### 必需
- C++17编译器
- CMake 3.15+
- 线程库

### 可选
- HDF5 (科学数据格式)
- NetCDF (气象数据格式)
- zlib (GZIP压缩)
- zstd (ZSTD压缩)
- lz4 (LZ4压缩)
- Protocol Buffers (序列化)

## 注意事项

1. 框架实现：部分格式（HDF5、NetCDF等）提供了接口框架，实际使用需要链接相应的库
2. 线程安全：大部分类不是线程安全的，需要外部同步
3. 错误处理：使用异常处理I/O错误
4. 内存管理：大文件建议使用流式处理或内存映射

## 许可证

MIT License
