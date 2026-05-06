/**
 * hala_py_core.cpp - Core Python bindings for HaLa
 *
 * Provides comprehensive Python interface for HaLa's core functionality
 * with NumPy integration, zero-copy operations, and proper error handling.
 */

#include <pybind11/pybind11.h>
#include <pybind11/numpy.h>
#include <pybind11/stl.h>
#include <pybind11/functional.h>
#include <pybind11/operators.h>
#include <cstring>
#include <vector>
#include <string>
#include <stdexcept>
#include <sstream>

extern "C" {
#include "hala.h"
#include "hala_array.h"
#include "hala_dtype.h"
#include "hala_memory.h"
#include "hala_runtime.h"
}

namespace py = pybind11;

namespace hala {
namespace python {

// ══════════════════════════════════════════════════════════════════
//  Type conversion utilities
// ══════════════════════════════════════════════════════════════════

class DTypeConverter {
public:
    static hala_dtype_t from_numpy(py::dtype dt) {
        if (dt.is(py::dtype::of<float>()))         return HALA_F32;
        if (dt.is(py::dtype::of<double>()))        return HALA_F64;
        if (dt.is(py::dtype::of<int8_t>()))        return HALA_I8;
        if (dt.is(py::dtype::of<int16_t>()))       return HALA_I16;
        if (dt.is(py::dtype::of<int32_t>()))       return HALA_I32;
        if (dt.is(py::dtype::of<int64_t>()))       return HALA_I64;
        if (dt.is(py::dtype::of<uint8_t>()))       return HALA_U8;
        if (dt.is(py::dtype::of<uint16_t>()))      return HALA_U16;
        if (dt.is(py::dtype::of<uint32_t>()))      return HALA_U32;
        if (dt.is(py::dtype::of<uint64_t>()))      return HALA_U64;
        if (dt.is(py::dtype::of<bool>()))          return HALA_BOOL;
        if (dt.is(py::dtype("complex64")))         return HALA_C64;
        if (dt.is(py::dtype("complex128")))        return HALA_C128;
        throw std::runtime_error("Unsupported NumPy dtype: " + std::string(py::str(dt)));
    }

    static py::dtype to_numpy(hala_dtype_t dt) {
        switch (dt) {
            case HALA_F32:  return py::dtype::of<float>();
            case HALA_F64:  return py::dtype::of<double>();
            case HALA_I8:   return py::dtype::of<int8_t>();
            case HALA_I16:  return py::dtype::of<int16_t>();
            case HALA_I32:  return py::dtype::of<int32_t>();
            case HALA_I64:  return py::dtype::of<int64_t>();
            case HALA_U8:   return py::dtype::of<uint8_t>();
            case HALA_U16:  return py::dtype::of<uint16_t>();
            case HALA_U32:  return py::dtype::of<uint32_t>();
            case HALA_U64:  return py::dtype::of<uint64_t>();
            case HALA_BOOL: return py::dtype::of<bool>();
            case HALA_C64:  return py::dtype("complex64");
            case HALA_C128: return py::dtype("complex128");
            default:
                throw std::runtime_error("Unknown HaLa dtype: " + std::to_string(dt));
        }
    }

    static hala_dtype_t from_string(const std::string& s) {
        if (s == "float32" || s == "f32" || s == "float") return HALA_F32;
        if (s == "float64" || s == "f64" || s == "double") return HALA_F64;
        if (s == "int8" || s == "i8") return HALA_I8;
        if (s == "int16" || s == "i16") return HALA_I16;
        if (s == "int32" || s == "i32" || s == "int") return HALA_I32;
        if (s == "int64" || s == "i64" || s == "long") return HALA_I64;
        if (s == "uint8" || s == "u8" || s == "byte") return HALA_U8;
        if (s == "uint16" || s == "u16") return HALA_U16;
        if (s == "uint32" || s == "u32") return HALA_U32;
        if (s == "uint64" || s == "u64") return HALA_U64;
        if (s == "bool" || s == "boolean") return HALA_BOOL;
        if (s == "complex64" || s == "c64") return HALA_C64;
        if (s == "complex128" || s == "c128" || s == "complex") return HALA_C128;
        throw std::runtime_error("Unknown dtype string: " + s);
    }
};

// ══════════════════════════════════════════════════════════════════
//  Array wrapper with RAII and Python buffer protocol
// ══════════════════════════════════════════════════════════════════

class Array {
private:
    hala_array_t* m_ptr;
    bool m_owned;

public:
    // Constructors
    Array() : m_ptr(nullptr), m_owned(false) {}

    explicit Array(hala_array_t* ptr, bool owned = true)
        : m_ptr(ptr), m_owned(owned) {
        if (!m_ptr) {
            throw std::runtime_error("Failed to create HaLa array");
        }
    }

    // Destructor
    ~Array() {
        if (m_ptr && m_owned) {
            hala_array_decref(m_ptr);
        }
    }

    // Move semantics
    Array(Array&& other) noexcept
        : m_ptr(other.m_ptr), m_owned(other.m_owned) {
        other.m_ptr = nullptr;
        other.m_owned = false;
    }

    Array& operator=(Array&& other) noexcept {
        if (this != &other) {
            if (m_ptr && m_owned) {
                hala_array_decref(m_ptr);
            }
            m_ptr = other.m_ptr;
            m_owned = other.m_owned;
            other.m_ptr = nullptr;
            other.m_owned = false;
        }
        return *this;
    }

    // Delete copy operations
    Array(const Array&) = delete;
    Array& operator=(const Array&) = delete;

    // Accessors
    hala_array_t* ptr() const { return m_ptr; }
    bool is_valid() const { return m_ptr != nullptr; }

    // Properties
    std::vector<int64_t> shape() const {
        if (!m_ptr) return {};
        return std::vector<int64_t>(m_ptr->shape, m_ptr->shape + m_ptr->ndim);
    }

    std::vector<int64_t> strides() const {
        if (!m_ptr) return {};
        return std::vector<int64_t>(m_ptr->strides, m_ptr->strides + m_ptr->ndim);
    }

    int32_t ndim() const { return m_ptr ? m_ptr->ndim : 0; }
    int64_t size() const { return m_ptr ? m_ptr->size : 0; }
    int64_t nbytes() const { return m_ptr ? hala_array_nbytes(m_ptr) : 0; }

    std::string dtype_name() const {
        return m_ptr ? hala_dtype_name(m_ptr->dtype) : "unknown";
    }

    hala_dtype_t dtype() const {
        return m_ptr ? m_ptr->dtype : HALA_F64;
    }

    bool is_contiguous() const {
        return m_ptr ? hala_array_is_contiguous(m_ptr) : false;
    }

    // NumPy conversion
    static Array from_numpy(py::array arr) {
        // Make contiguous if needed
        py::array contiguous = py::module_::import("numpy")
            .attr("ascontiguousarray")(arr)
            .cast<py::array>();

        py::buffer_info buf = contiguous.request();
        hala_dtype_t dt = DTypeConverter::from_numpy(contiguous.dtype());

        std::vector<int64_t> shape(buf.ndim);
        for (py::ssize_t i = 0; i < buf.ndim; i++) {
            shape[i] = buf.shape[i];
        }

        hala_array_t* ha = hala_array_from_data(
            buf.ptr,
            static_cast<int32_t>(buf.ndim),
            shape.data(),
            dt
        );

        return Array(ha, true);
    }

    py::array to_numpy() const {
        if (!m_ptr) {
            throw std::runtime_error("Cannot convert null array to NumPy");
        }

        // Ensure contiguous
        hala_array_t* c = hala_array_contiguous(m_ptr);
        if (!c) {
            throw std::runtime_error("Failed to make array contiguous");
        }

        py::dtype ndt = DTypeConverter::to_numpy(m_ptr->dtype);
        std::vector<py::ssize_t> shape(m_ptr->ndim);
        std::vector<py::ssize_t> strides(m_ptr->ndim);

        size_t elem_size = hala_dtype_size(m_ptr->dtype);
        for (int32_t i = 0; i < m_ptr->ndim; i++) {
            shape[i] = static_cast<py::ssize_t>(c->shape[i]);
            strides[i] = static_cast<py::ssize_t>(c->strides[i]);
        }

        // Copy data to NumPy-owned buffer
        py::array result(ndt, shape, strides);
        std::memcpy(result.mutable_data(), c->data, c->size * elem_size);

        if (c != m_ptr) {
            hala_array_decref(c);
        }

        return result;
    }

    // String representation
    std::string repr() const {
        if (!m_ptr) return "Array(null)";

        std::ostringstream oss;
        oss << "Array(shape=[";
        for (int32_t i = 0; i < m_ptr->ndim; i++) {
            oss << m_ptr->shape[i];
            if (i < m_ptr->ndim - 1) oss << ", ";
        }
        oss << "], dtype=" << hala_dtype_name(m_ptr->dtype) << ")";
        return oss.str();
    }

    std::string str() const {
        return to_numpy().attr("__str__")().cast<std::string>();
    }
};

// ══════════════════════════════════════════════════════════════════
//  Module registration
// ══════════════════════════════════════════════════════════════════

void register_core_types(py::module_& m) {
    // Array class with full NumPy compatibility
    py::class_<Array>(m, "Array", py::buffer_protocol())
        .def(py::init(&Array::from_numpy),
             py::arg("data"),
             "Create Array from NumPy array")

        // Properties
        .def_property_readonly("shape", &Array::shape,
            "Array shape as tuple")
        .def_property_readonly("strides", &Array::strides,
            "Array strides in bytes")
        .def_property_readonly("ndim", &Array::ndim,
            "Number of dimensions")
        .def_property_readonly("size", &Array::size,
            "Total number of elements")
        .def_property_readonly("nbytes", &Array::nbytes,
            "Total bytes consumed")
        .def_property_readonly("dtype", &Array::dtype_name,
            "Data type name")
        .def_property_readonly("is_contiguous", &Array::is_contiguous,
            "Whether array is C-contiguous")

        // Conversion
        .def("numpy", &Array::to_numpy,
            "Convert to NumPy array")
        .def("__array__", &Array::to_numpy,
            "NumPy array interface")

        // String representation
        .def("__repr__", &Array::repr)
        .def("__str__", &Array::str)
        ;
}

void register_dtype_functions(py::module_& m) {
    m.def("dtype_size", &hala_dtype_size,
          py::arg("dtype"),
          "Get size in bytes of a dtype");

    m.def("dtype_name", &hala_dtype_name,
          py::arg("dtype"),
          "Get string name of a dtype");
}

void register_memory_functions(py::module_& m) {
    m.def("memory_usage", &hala_memory_usage,
          "Get current memory usage in bytes");

    m.def("peak_memory_usage", &hala_peak_memory_usage,
          "Get peak memory usage in bytes");

    m.def("reset_peak_memory", &hala_reset_peak_memory,
          "Reset peak memory counter");
}

} // namespace python
} // namespace hala

// Module entry point
PYBIND11_MODULE(_hala_core, m) {
    m.doc() = "HaLa Core - High-performance scientific computing library";

    // Initialize HaLa runtime
    hala_init();

    // Register core types and functions
    hala::python::register_core_types(m);
    hala::python::register_dtype_functions(m);
    hala::python::register_memory_functions(m);

    // Version info
    m.def("version", &hala_version,
          "Get HaLa version string");

    m.def("simd_name", &hala_simd_name,
          "Get SIMD instruction set name");

    // Dtype constants
    m.attr("float32") = py::int_(HALA_F32);
    m.attr("float64") = py::int_(HALA_F64);
    m.attr("int32") = py::int_(HALA_I32);
    m.attr("int64") = py::int_(HALA_I64);
    m.attr("uint8") = py::int_(HALA_U8);
    m.attr("bool_") = py::int_(HALA_BOOL);
    m.attr("complex64") = py::int_(HALA_C64);
    m.attr("complex128") = py::int_(HALA_C128);
}
