# HaLa.jl - Julia bindings for HaLa
#
# Provides high-level Julia interface to HaLa C API

module HaLa

using LinearAlgebra
using Statistics

# Load shared library
const libhala = joinpath(@__DIR__, "..", "lib", "libhala_c")

# ══════════════════════════════════════════════════════════════════
#  Error Handling
# ══════════════════════════════════════════════════════════════════

struct HaLaError <: Exception
    code::Int32
    message::String
end

function check_error()
    err = ccall((:hala_get_last_error, libhala), Tuple{Int32, Ptr{UInt8}}, ())
    if err[1] != 0
        msg = unsafe_string(err[2])
        ccall((:hala_clear_error, libhala), Cvoid, ())
        throw(HaLaError(err[1], msg))
    end
end

# ══════════════════════════════════════════════════════════════════
#  Data Types
# ══════════════════════════════════════════════════════════════════

@enum DType begin
    Float32 = 0
    Float64 = 1
    Int8 = 2
    Int16 = 3
    Int32 = 4
    Int64 = 5
    UInt8 = 6
    UInt16 = 7
    UInt32 = 8
    UInt64 = 9
    Bool = 10
    ComplexF32 = 11
    ComplexF64 = 12
end

function julia_to_hala_dtype(::Type{T}) where T
    T == Float32 && return Float32
    T == Float64 && return Float64
    T == Int32 && return Int32
    T == Int64 && return Int64
    T == UInt8 && return UInt8
    T == Bool && return Bool
    T == ComplexF32 && return ComplexF32
    T == ComplexF64 && return ComplexF64
    error("Unsupported Julia type: $T")
end

function hala_to_julia_dtype(dt::DType)
    dt == Float32 && return Float32
    dt == Float64 && return Float64
    dt == Int32 && return Int32
    dt == Int64 && return Int64
    dt == UInt8 && return UInt8
    dt == Bool && return Bool
    dt == ComplexF32 && return ComplexF32
    dt == ComplexF64 && return ComplexF64
    error("Unsupported HaLa dtype: $dt")
end

# ══════════════════════════════════════════════════════════════════
#  Array Type
# ══════════════════════════════════════════════════════════════════

mutable struct Array{T,N}
    handle::Ptr{Cvoid}

    function Array{T,N}(handle::Ptr{Cvoid}) where {T,N}
        arr = new{T,N}(handle)
        finalizer(arr) do a
            if a.handle != C_NULL
                ccall((:hala_c_array_decref, libhala), Cvoid, (Ptr{Cvoid},), a.handle)
            end
        end
        return arr
    end
end

# Constructors
function Array(data::AbstractArray{T,N}) where {T,N}
    dtype = julia_to_hala_dtype(T)
    shape = collect(Int64, size(data))

    handle = ccall(
        (:hala_c_array_create, libhala),
        Ptr{Cvoid},
        (Ptr{Cvoid}, Int32, Ptr{Int64}, Int32),
        pointer(data), N, pointer(shape), Int32(dtype)
    )
    check_error()

    return Array{T,N}(handle)
end

function zeros(::Type{T}, dims::Vararg{Int,N}) where {T,N}
    dtype = julia_to_hala_dtype(T)
    shape = collect(Int64, dims)

    handle = ccall(
        (:hala_c_array_zeros, libhala),
        Ptr{Cvoid},
        (Int32, Ptr{Int64}, Int32),
        N, pointer(shape), Int32(dtype)
    )
    check_error()

    return Array{T,N}(handle)
end

function ones(::Type{T}, dims::Vararg{Int,N}) where {T,N}
    dtype = julia_to_hala_dtype(T)
    shape = collect(Int64, dims)

    handle = ccall(
        (:hala_c_array_ones, libhala),
        Ptr{Cvoid},
        (Int32, Ptr{Int64}, Int32),
        N, pointer(shape), Int32(dtype)
    )
    check_error()

    return Array{T,N}(handle)
end

function eye(::Type{T}, n::Int) where T
    dtype = julia_to_hala_dtype(T)

    handle = ccall(
        (:hala_c_array_eye, libhala),
        Ptr{Cvoid},
        (Int64, Int32),
        n, Int32(dtype)
    )
    check_error()

    return Array{T,2}(handle)
end

# Convert to Julia array
function Base.Array(arr::Array{T,N}) where {T,N}
    ndim = ccall((:hala_c_array_ndim, libhala), Int32, (Ptr{Cvoid},), arr.handle)
    size_arr = ccall((:hala_c_array_size, libhala), Int64, (Ptr{Cvoid},), arr.handle)

    shape = Vector{Int64}(undef, ndim)
    ccall((:hala_c_array_shape, libhala), Cvoid, (Ptr{Cvoid}, Ptr{Int64}), arr.handle, pointer(shape))

    data_ptr = ccall((:hala_c_array_data, libhala), Ptr{T}, (Ptr{Cvoid},), arr.handle)

    result = Base.Array{T,N}(undef, Tuple(shape)...)
    unsafe_copyto!(pointer(result), data_ptr, size_arr)

    return result
end

# Properties
Base.size(arr::Array) = begin
    ndim = ccall((:hala_c_array_ndim, libhala), Int32, (Ptr{Cvoid},), arr.handle)
    shape = Vector{Int64}(undef, ndim)
    ccall((:hala_c_array_shape, libhala), Cvoid, (Ptr{Cvoid}, Ptr{Int64}), arr.handle, pointer(shape))
    return Tuple(shape)
end

Base.ndims(arr::Array{T,N}) where {T,N} = N
Base.length(arr::Array) = ccall((:hala_c_array_size, libhala), Int64, (Ptr{Cvoid},), arr.handle)
Base.eltype(arr::Array{T,N}) where {T,N} = T

# ══════════════════════════════════════════════════════════════════
#  Arithmetic Operations
# ══════════════════════════════════════════════════════════════════

for (jl_op, c_func) in [
    (:+, :hala_c_add),
    (:-, :hala_c_sub),
    (:*, :hala_c_mul),
    (:/, :hala_c_div)
]
    @eval begin
        function Base.$jl_op(a::Array{T,N}, b::Array{T,N}) where {T,N}
            handle = ccall(
                ($(QuoteNode(c_func)), libhala),
                Ptr{Cvoid},
                (Ptr{Cvoid}, Ptr{Cvoid}),
                a.handle, b.handle
            )
            check_error()
            return Array{T,N}(handle)
        end
    end
end

# Matrix multiplication
function LinearAlgebra.mul!(C::Array{T,2}, A::Array{T,2}, B::Array{T,2}) where T
    handle = ccall(
        (:hala_c_matmul, libhala),
        Ptr{Cvoid},
        (Ptr{Cvoid}, Ptr{Cvoid}),
        A.handle, B.handle
    )
    check_error()

    # Copy result to C
    result = Array{T,2}(handle)
    copyto!(C, Base.Array(result))
    return C
end

Base.:*(A::Array{T,2}, B::Array{T,2}) where T = begin
    handle = ccall(
        (:hala_c_matmul, libhala),
        Ptr{Cvoid},
        (Ptr{Cvoid}, Ptr{Cvoid}),
        A.handle, B.handle
    )
    check_error()
    return Array{T,2}(handle)
end

# ══════════════════════════════════════════════════════════════════
#  Unary Operations
# ══════════════════════════════════════════════════════════════════

for (jl_func, c_func) in [
    (:sqrt, :hala_c_sqrt),
    (:exp, :hala_c_exp),
    (:log, :hala_c_log),
    (:sin, :hala_c_sin),
    (:cos, :hala_c_cos),
    (:abs, :hala_c_abs)
]
    @eval begin
        function Base.$jl_func(arr::Array{T,N}) where {T,N}
            handle = ccall(
                ($(QuoteNode(c_func)), libhala),
                Ptr{Cvoid},
                (Ptr{Cvoid},),
                arr.handle
            )
            check_error()
            return Array{T,N}(handle)
        end
    end
end

# ══════════════════════════════════════════════════════════════════
#  Reduction Operations
# ══════════════════════════════════════════════════════════════════

Base.sum(arr::Array) = ccall((:hala_c_sum_all, libhala), Float64, (Ptr{Cvoid},), arr.handle)
Statistics.mean(arr::Array) = ccall((:hala_c_mean_all, libhala), Float64, (Ptr{Cvoid},), arr.handle)
Base.minimum(arr::Array) = ccall((:hala_c_min_all, libhala), Float64, (Ptr{Cvoid},), arr.handle)
Base.maximum(arr::Array) = ccall((:hala_c_max_all, libhala), Float64, (Ptr{Cvoid},), arr.handle)

# ══════════════════════════════════════════════════════════════════
#  Linear Algebra
# ══════════════════════════════════════════════════════════════════

module LinAlg

using ..HaLa

function solve(A::HaLa.Array{T,2}, b::HaLa.Array{T,1}) where T
    handle = ccall(
        (:hala_c_solve, HaLa.libhala),
        Ptr{Cvoid},
        (Ptr{Cvoid}, Ptr{Cvoid}),
        A.handle, b.handle
    )
    HaLa.check_error()
    return HaLa.Array{T,1}(handle)
end

function inv(A::HaLa.Array{T,2}) where T
    handle = ccall(
        (:hala_c_inv, HaLa.libhala),
        Ptr{Cvoid},
        (Ptr{Cvoid},),
        A.handle
    )
    HaLa.check_error()
    return HaLa.Array{T,2}(handle)
end

function det(A::HaLa.Array{T,2}) where T
    return ccall(
        (:hala_c_det, HaLa.libhala),
        Float64,
        (Ptr{Cvoid},),
        A.handle
    )
end

function cholesky(A::HaLa.Array{T,2}) where T
    handle = ccall(
        (:hala_c_cholesky, HaLa.libhala),
        Ptr{Cvoid},
        (Ptr{Cvoid},),
        A.handle
    )
    HaLa.check_error()
    return HaLa.Array{T,2}(handle)
end

end # module LinAlg

# ══════════════════════════════════════════════════════════════════
#  Initialization
# ══════════════════════════════════════════════════════════════════

function __init__()
    ccall((:hala_c_init, libhala), Cvoid, ())
end

function version()
    ptr = ccall((:hala_c_version, libhala), Ptr{UInt8}, ())
    return unsafe_string(ptr)
end

function simd_name()
    ptr = ccall((:hala_c_simd_name, libhala), Ptr{UInt8}, ())
    return unsafe_string(ptr)
end

# Export public API
export Array, zeros, ones, eye
export LinAlg
export version, simd_name

end # module HaLa
