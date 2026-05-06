// hola/ml/serialize.cpp - Model weight serialization implementation
#include "hola/ml/serialize.h"
#include <fstream>
#include <cstring>

namespace hola::ml {

static constexpr char kMagic[4] = {'H', 'L', 'A', 'T'};
static constexpr u32 kVersion = 1;

void TensorStore::add(std::string name, const Tensor& tensor) {
    tensors_.insert_or_assign(std::move(name), tensor.clone());
}

const Tensor* TensorStore::get(std::string_view name) const {
    auto it = tensors_.find(std::string(name));
    if (it == tensors_.end()) return nullptr;
    return &it->second;
}

bool TensorStore::has(std::string_view name) const {
    return tensors_.find(std::string(name)) != tensors_.end();
}

std::vector<std::string> TensorStore::names() const {
    std::vector<std::string> result;
    result.reserve(tensors_.size());
    for (auto& [k, v] : tensors_) {
        result.push_back(k);
    }
    return result;
}

i32 TensorStore::count() const {
    return static_cast<i32>(tensors_.size());
}

void TensorStore::clear() {
    tensors_.clear();
}

Result<void> TensorStore::save(std::string_view path) const {
    std::ofstream file(std::string(path), std::ios::binary);
    if (!file.is_open())
        return Status::io_error("TensorStore: cannot open file for writing: " + std::string(path), "ml");

    // Magic
    file.write(kMagic, 4);

    // Version
    u32 ver = kVersion;
    file.write(reinterpret_cast<const char*>(&ver), 4);

    // Number of tensors
    u32 num = static_cast<u32>(tensors_.size());
    file.write(reinterpret_cast<const char*>(&num), 4);

    for (auto& [name, tensor] : tensors_) {
        // Name length + name
        u32 name_len = static_cast<u32>(name.size());
        file.write(reinterpret_cast<const char*>(&name_len), 4);
        file.write(name.data(), name_len);

        // ndim
        u32 ndim = static_cast<u32>(tensor.ndim());
        file.write(reinterpret_cast<const char*>(&ndim), 4);

        // shape
        for (i32 i = 0; i < tensor.ndim(); ++i) {
            i32 d = tensor.dim(i);
            file.write(reinterpret_cast<const char*>(&d), 4);
        }

        // dtype as u32
        u32 dt = static_cast<u32>(tensor.dtype());
        file.write(reinterpret_cast<const char*>(&dt), 4);

        // data size (bytes) as u64
        u64 data_sz = static_cast<u64>(tensor.byte_size());
        file.write(reinterpret_cast<const char*>(&data_sz), 8);

        // raw data
        file.write(reinterpret_cast<const char*>(tensor.data()), static_cast<std::streamsize>(data_sz));
    }

    if (!file.good())
        return Status::io_error("TensorStore: write error", "ml");

    return {};
}

Result<TensorStore> TensorStore::load(std::string_view path) {
    std::ifstream file(std::string(path), std::ios::binary);
    if (!file.is_open())
        return Status::io_error("TensorStore: cannot open file for reading: " + std::string(path), "ml");

    // Magic
    char magic[4];
    file.read(magic, 4);
    if (std::memcmp(magic, kMagic, 4) != 0)
        return Status::parse_error("TensorStore: invalid magic bytes", "ml");

    // Version
    u32 ver = 0;
    file.read(reinterpret_cast<char*>(&ver), 4);
    if (ver != kVersion)
        return Status::parse_error("TensorStore: unsupported version", "ml");

    // Number of tensors
    u32 num = 0;
    file.read(reinterpret_cast<char*>(&num), 4);

    TensorStore store;

    for (u32 t = 0; t < num; ++t) {
        // Name
        u32 name_len = 0;
        file.read(reinterpret_cast<char*>(&name_len), 4);
        std::string name(name_len, '\0');
        file.read(name.data(), name_len);

        // ndim
        u32 ndim = 0;
        file.read(reinterpret_cast<char*>(&ndim), 4);

        // shape
        std::vector<i32> shape(ndim);
        for (u32 i = 0; i < ndim; ++i) {
            file.read(reinterpret_cast<char*>(&shape[i]), 4);
        }

        // dtype
        u32 dt = 0;
        file.read(reinterpret_cast<char*>(&dt), 4);
        DataType dtype = static_cast<DataType>(dt);

        // data size
        u64 data_sz = 0;
        file.read(reinterpret_cast<char*>(&data_sz), 8);

        // Create tensor and read data
        auto r = Tensor::create(shape, dtype);
        if (!r.ok()) return r.error();
        auto& tensor = r.value();

        file.read(reinterpret_cast<char*>(tensor.data()), static_cast<std::streamsize>(data_sz));

        if (!file.good())
            return Status::io_error("TensorStore: read error at tensor '" + name + "'", "ml");

        store.tensors_.insert_or_assign(std::move(name), std::move(tensor));
    }

    return store;
}

} // namespace hola::ml
