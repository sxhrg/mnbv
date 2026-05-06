"""Unified sparse matrix facade.

This package keeps the original sparse API surface but removes broken imports
and standardizes common aliases.
"""

from __future__ import annotations

import numpy as np

from hala.core.results import (
    CholeskyFactorizationResult,
    DirectSolveResult,
    EigenSolveResult,
    IterativeSolveResult,
    LUFactorizationResult,
    QRFactorizationResult,
    TruncatedSVDResult,
    build_iterative_solve_result,
)

from .formats import CSCMatrix, COOMatrix, CSRMatrix, SparseMatrix
from .io import (
    MatrixMarketError,
    MatrixMarketInfo,
    mminfo,
    matrix_market_inspect,
    matrix_market_read,
    matrix_market_write,
    mmread,
    mmwrite,
    read_matrix_market,
    write_matrix_market,
)
from .formats_ext import (
    DIAMatrix,
    DOKMatrix,
    LILMatrix,
    bmat,
    hstack,
    kron,
    sparse,
    spdiags,
    speye,
    sprand,
    sprandn,
    spzeros,
    tril,
    triu,
    vstack,
)
from .graph import (
    adjacency_to_sparse,
    bellman_ford,
    bfs,
    connected_components,
    dijkstra,
    graph_laplacian,
    minimum_spanning_tree,
    pagerank,
    sparse_to_adjacency,
)
from .linalg import (
    bicgstab,
    cg,
    cond,
    eigs,
    eigsh,
    gauss_seidel,
    gmres,
    jacobi,
    norm,
    rank,
    sor,
    spchol,
    spqr,
    splu,
    sparse_linalg_backend_report,
    spsolve,
    spsolve_triangular,
    svds,
)
from .reorder import bandwidth_after_reorder, colamd, permute_matrix, symamd, symrcm
from .utils import (
    count_diagonals,
    density,
    estimate_bandwidth,
    find,
    full,
    isdiag,
    issparse,
    issymmetric,
    istril,
    istriu,
    nnz,
    sparse_equal,
    sparse_repr,
    spfun,
    spy,
)


def dense_to_sparse(matrix):
    """Compatibility alias for creating CSR matrices from dense arrays."""
    return CSRMatrix.from_dense(np.asarray(matrix))


sparsity = density
bandwidth = estimate_bandwidth
is_symmetric = issymmetric
sparse_info = sparse_repr


__all__ = [
    "SparseMatrix",
    "COOMatrix",
    "CSRMatrix",
    "CSCMatrix",
    "MatrixMarketError",
    "MatrixMarketInfo",
    "DIAMatrix",
    "DOKMatrix",
    "LILMatrix",
    "speye",
    "spdiags",
    "sprand",
    "sprandn",
    "spzeros",
    "sparse",
    "mminfo",
    "mmread",
    "mmwrite",
    "matrix_market_inspect",
    "matrix_market_read",
    "matrix_market_write",
    "read_matrix_market",
    "write_matrix_market",
    "hstack",
    "vstack",
    "bmat",
    "kron",
    "triu",
    "tril",
    "spsolve",
    "spsolve_triangular",
    "cg",
    "gmres",
    "bicgstab",
    "jacobi",
    "gauss_seidel",
    "sor",
    "splu",
    "spchol",
    "spqr",
    "sparse_linalg_backend_report",
    "eigs",
    "eigsh",
    "svds",
    "norm",
    "cond",
    "rank",
    "symrcm",
    "symamd",
    "colamd",
    "permute_matrix",
    "bandwidth_after_reorder",
    "connected_components",
    "bfs",
    "dijkstra",
    "bellman_ford",
    "minimum_spanning_tree",
    "pagerank",
    "graph_laplacian",
    "adjacency_to_sparse",
    "sparse_to_adjacency",
    "issparse",
    "spy",
    "find",
    "full",
    "nnz",
    "density",
    "sparsity",
    "estimate_bandwidth",
    "bandwidth",
    "issymmetric",
    "is_symmetric",
    "isdiag",
    "istriu",
    "istril",
    "spfun",
    "sparse_repr",
    "sparse_info",
    "count_diagonals",
    "sparse_equal",
    "dense_to_sparse",
    "sparse_to_dense",
    "to_dense",
    "spmv",
    "spmm",
    "DirectSolveResult",
    "IterativeSolveResult",
    "LUFactorizationResult",
    "QRFactorizationResult",
    "CholeskyFactorizationResult",
    "EigenSolveResult",
    "TruncatedSVDResult",
]


try:
    import ctypes as _ctypes

    from hala._c_bridge import _get_lib as _load_c_lib

    class _HalaArray(_ctypes.Structure):
        pass


    _HalaArrayPtr = _ctypes.POINTER(_HalaArray)

    _HalaArray._fields_ = [
        ("data", _ctypes.c_void_p),
        ("shape", _ctypes.c_int64 * 32),
        ("strides", _ctypes.c_int64 * 32),
        ("ndim", _ctypes.c_int32),
        ("size", _ctypes.c_int64),
        ("dtype", _ctypes.c_int32),
        ("refcount", _ctypes.c_int32),
        ("flags", _ctypes.c_uint32),
        ("base", _HalaArrayPtr),
    ]


    class _HalaSparse(_ctypes.Structure):
        _fields_ = [
            ("data", _HalaArrayPtr),
            ("indices", _HalaArrayPtr),
            ("indptr", _HalaArrayPtr),
            ("nrows", _ctypes.c_int64),
            ("ncols", _ctypes.c_int64),
            ("nnz", _ctypes.c_int64),
            ("dtype", _ctypes.c_int32),
        ]


    class _HalaSparseSolveResult(_ctypes.Structure):
        _fields_ = [
            ("x", _HalaArrayPtr),
            ("n_iter", _ctypes.c_int32),
            ("residual", _ctypes.c_double),
            ("converged", _ctypes.c_int32),
        ]


    _HalaSparsePtr = _ctypes.POINTER(_HalaSparse)
    _HALA_F32 = 0
    _HALA_F64 = 1
    _HALA_C64 = 2
    _HALA_C128 = 3
    _HALA_I32 = 4
    _HALA_I64 = 5
    _HALA_U8 = 6
    _HALA_BOOL = 7
    _HALA_DTYPE_FROM_NUMPY = {
        np.dtype(np.float32): _HALA_F32,
        np.dtype(np.float64): _HALA_F64,
        np.dtype(np.complex64): _HALA_C64,
        np.dtype(np.complex128): _HALA_C128,
        np.dtype(np.int32): _HALA_I32,
        np.dtype(np.int64): _HALA_I64,
        np.dtype(np.uint8): _HALA_U8,
        np.dtype(np.bool_): _HALA_BOOL,
    }
    _NUMPY_DTYPE_FROM_HALA = {
        _HALA_F32: np.dtype(np.float32),
        _HALA_F64: np.dtype(np.float64),
        _HALA_C64: np.dtype(np.complex64),
        _HALA_C128: np.dtype(np.complex128),
        _HALA_I32: np.dtype(np.int32),
        _HALA_I64: np.dtype(np.int64),
        _HALA_U8: np.dtype(np.uint8),
        _HALA_BOOL: np.dtype(np.bool_),
    }
    _HALA_SPARSE_REQUIRED_SYMBOLS = (
        "hala_array_from_data",
        "hala_array_decref",
        "hala_sparse_csr",
        "hala_sparse_free",
        "hala_dense_to_csr",
        "hala_sparse_to_dense",
        "hala_spmv",
        "hala_spmm",
        "hala_sparse_cg",
        "hala_sparse_gmres",
        "hala_sparse_bicgstab",
    )
    _py_dense_to_sparse = dense_to_sparse
    _py_csr_from_dense = CSRMatrix.from_dense
    _py_csr_toarray = CSRMatrix.toarray
    _py_sparse_spmv = SparseMatrix._spmv
    _py_sparse_spmm_dense = SparseMatrix._spmm_dense
    _py_cg = cg
    _py_gmres = gmres
    _py_bicgstab = bicgstab

    def _configure_sparse_signatures(lib):
        if getattr(lib, "_hala_sparse_bridge_unavailable", False):
            return None
        if getattr(lib, "_hala_sparse_signatures_ready", False):
            return lib

        missing = [name for name in _HALA_SPARSE_REQUIRED_SYMBOLS if not hasattr(lib, name)]
        if missing:
            setattr(lib, "_hala_sparse_bridge_unavailable", tuple(missing))
            return None

        try:
            lib.hala_array_from_data.argtypes = [
                _ctypes.c_void_p,
                _ctypes.c_int32,
                _ctypes.POINTER(_ctypes.c_int64),
                _ctypes.c_int32,
            ]
            lib.hala_array_from_data.restype = _HalaArrayPtr
            lib.hala_array_decref.argtypes = [_HalaArrayPtr]
            lib.hala_array_decref.restype = None

            lib.hala_sparse_csr.argtypes = [
                _HalaArrayPtr,
                _HalaArrayPtr,
                _HalaArrayPtr,
                _ctypes.c_int64,
                _ctypes.c_int64,
            ]
            lib.hala_sparse_csr.restype = _HalaSparsePtr
            lib.hala_sparse_free.argtypes = [_HalaSparsePtr]
            lib.hala_sparse_free.restype = None

            lib.hala_dense_to_csr.argtypes = [_HalaArrayPtr, _ctypes.c_double]
            lib.hala_dense_to_csr.restype = _HalaSparsePtr
            lib.hala_sparse_to_dense.argtypes = [_HalaSparsePtr]
            lib.hala_sparse_to_dense.restype = _HalaArrayPtr
            lib.hala_spmv.argtypes = [_HalaSparsePtr, _HalaArrayPtr]
            lib.hala_spmv.restype = _HalaArrayPtr
            lib.hala_spmm.argtypes = [_HalaSparsePtr, _HalaArrayPtr]
            lib.hala_spmm.restype = _HalaArrayPtr

            lib.hala_sparse_cg.argtypes = [_HalaSparsePtr, _HalaArrayPtr, _ctypes.c_double, _ctypes.c_int32]
            lib.hala_sparse_cg.restype = _HalaSparseSolveResult
            lib.hala_sparse_gmres.argtypes = [
                _HalaSparsePtr,
                _HalaArrayPtr,
                _ctypes.c_int32,
                _ctypes.c_double,
                _ctypes.c_int32,
            ]
            lib.hala_sparse_gmres.restype = _HalaSparseSolveResult
            lib.hala_sparse_bicgstab.argtypes = [_HalaSparsePtr, _HalaArrayPtr, _ctypes.c_double, _ctypes.c_int32]
            lib.hala_sparse_bicgstab.restype = _HalaSparseSolveResult
        except (AttributeError, OSError):
            setattr(lib, "_hala_sparse_bridge_unavailable", True)
            return None

        setattr(lib, "_hala_sparse_signatures_ready", True)
        return lib

    def _get_c_lib():
        try:
            lib = _load_c_lib()
        except Exception:
            return None
        if lib is None:
            return None
        return _configure_sparse_signatures(lib)

    def _coerce_supported_dtype(array):
        candidate = np.ascontiguousarray(array)
        dtype = candidate.dtype
        if dtype in _HALA_DTYPE_FROM_NUMPY:
            return candidate, dtype
        if np.issubdtype(dtype, np.floating):
            return np.ascontiguousarray(candidate, dtype=np.float64), np.dtype(np.float64)
        if np.issubdtype(dtype, np.integer):
            return np.ascontiguousarray(candidate, dtype=np.int64), np.dtype(np.int64)
        if np.issubdtype(dtype, np.bool_):
            return np.ascontiguousarray(candidate, dtype=np.bool_), np.dtype(np.bool_)
        raise TypeError(f"unsupported dtype for HaLa ctypes bridge: {dtype}")

    def _array_to_hala(array):
        lib = _get_c_lib()
        if lib is None:
            raise RuntimeError("HaLa C backend is unavailable")

        candidate, dtype = _coerce_supported_dtype(array)
        shape_values = tuple(int(dim) for dim in candidate.shape)
        if candidate.ndim == 0:
            shape = (_ctypes.c_int64 * 1)(1)
        else:
            shape = (_ctypes.c_int64 * candidate.ndim)(*shape_values)

        handle = lib.hala_array_from_data(
            candidate.ctypes.data_as(_ctypes.c_void_p),
            _ctypes.c_int32(int(candidate.ndim)),
            shape,
            _ctypes.c_int32(_HALA_DTYPE_FROM_NUMPY[dtype]),
        )
        if not handle:
            raise RuntimeError("failed to create hala_array_t")
        return handle

    def _hala_array_free(handle):
        lib = _get_c_lib()
        if lib is None or not handle:
            return
        lib.hala_array_decref(handle)

    def _hala_sparse_free(handle):
        lib = _get_c_lib()
        if lib is None or not handle:
            return
        lib.hala_sparse_free(handle)

    def _hala_to_array(handle):
        if not handle:
            raise ValueError("null hala_array_t handle")

        array_view = handle.contents
        np_dtype = _NUMPY_DTYPE_FROM_HALA.get(int(array_view.dtype))
        if np_dtype is None:
            raise TypeError(f"unsupported HaLa dtype code: {array_view.dtype}")

        size = int(array_view.size)
        nbytes = size * np_dtype.itemsize
        raw = _ctypes.string_at(array_view.data, nbytes)
        dense = np.frombuffer(raw, dtype=np_dtype, count=size).copy()
        shape = tuple(int(array_view.shape[index]) for index in range(int(array_view.ndim)))
        if not shape:
            return dense.reshape(())
        return dense.reshape(shape)

    def _to_csr_candidate(matrix):
        if isinstance(matrix, CSRMatrix):
            return matrix
        if isinstance(matrix, SparseMatrix):
            return matrix.tocsr()
        return None

    def _csr_to_hala_sparse(matrix):
        lib = _get_c_lib()
        if lib is not None:
            csr = _to_csr_candidate(matrix)
            if csr is None:
                raise TypeError("expected a HaLa sparse matrix")

            data = np.ascontiguousarray(csr.data)
            if data.dtype not in _HALA_DTYPE_FROM_NUMPY:
                data = np.ascontiguousarray(data, dtype=np.float64)
            indices = np.ascontiguousarray(csr.indices, dtype=np.int64)
            indptr = np.ascontiguousarray(csr.indptr, dtype=np.int64)

            h_data = _array_to_hala(data)
            h_idx = _array_to_hala(indices)
            h_ptr = _array_to_hala(indptr)
            h_sparse = lib.hala_sparse_csr(
                h_data,
                h_idx,
                h_ptr,
                _ctypes.c_int64(int(csr.shape[0])),
                _ctypes.c_int64(int(csr.shape[1])),
            )
            if not h_sparse:
                _hala_array_free(h_data)
                _hala_array_free(h_idx)
                _hala_array_free(h_ptr)
                raise RuntimeError("failed to create hala_sparse_t")
            return csr, h_sparse, (h_data, h_idx, h_ptr)
        raise RuntimeError("HaLa C backend is unavailable")

    def _hala_sparse_to_csr(handle):
        sparse_view = handle.contents
        data = _hala_to_array(sparse_view.data)
        indices = np.asarray(_hala_to_array(sparse_view.indices), dtype=np.int64)
        indptr = np.asarray(_hala_to_array(sparse_view.indptr), dtype=np.int64)
        shape = (int(sparse_view.nrows), int(sparse_view.ncols))
        return CSRMatrix(data, indices, indptr, shape=shape, dtype=data.dtype)

    def _native_dense_to_sparse(matrix, tol=0.0):
        lib = _get_c_lib()
        if lib is None:
            return None

        dense = np.asarray(getattr(matrix, "data", matrix))
        if dense.ndim != 2:
            return None

        h_dense = None
        h_sparse = None
        try:
            h_dense = _array_to_hala(dense)
            h_sparse = lib.hala_dense_to_csr(h_dense, _ctypes.c_double(float(tol)))
            if not h_sparse:
                return None
            return _hala_sparse_to_csr(h_sparse)
        except Exception:
            return None
        finally:
            _hala_sparse_free(h_sparse)
            _hala_array_free(h_dense)

    def _native_sparse_to_dense(matrix):
        lib = _get_c_lib()
        if lib is None:
            return None

        h_sparse = None
        sparse_handles = ()
        h_out = None
        try:
            _, h_sparse, sparse_handles = _csr_to_hala_sparse(matrix)
            h_out = lib.hala_sparse_to_dense(h_sparse)
            if not h_out:
                return None
            return _hala_to_array(h_out)
        except Exception:
            return None
        finally:
            _hala_array_free(h_out)
            _hala_sparse_free(h_sparse)
            for handle in sparse_handles:
                _hala_array_free(handle)

    def _native_spmv(matrix, vector):
        lib = _get_c_lib()
        if lib is None:
            return None

        vector_array = np.ascontiguousarray(np.asarray(getattr(vector, "data", vector)))
        if vector_array.ndim != 1:
            return None

        h_sparse = None
        sparse_handles = ()
        h_vector = None
        h_out = None
        try:
            _, h_sparse, sparse_handles = _csr_to_hala_sparse(matrix)
            h_vector = _array_to_hala(vector_array)
            h_out = lib.hala_spmv(h_sparse, h_vector)
            if not h_out:
                return None
            return _hala_to_array(h_out)
        except Exception:
            return None
        finally:
            _hala_array_free(h_out)
            _hala_array_free(h_vector)
            _hala_sparse_free(h_sparse)
            for handle in sparse_handles:
                _hala_array_free(handle)

    def _native_spmm(matrix, other):
        lib = _get_c_lib()
        if lib is None:
            return None

        dense_other = np.ascontiguousarray(np.asarray(getattr(other, "data", other)))
        if dense_other.ndim != 2:
            return None

        h_sparse = None
        sparse_handles = ()
        h_other = None
        h_out = None
        try:
            _, h_sparse, sparse_handles = _csr_to_hala_sparse(matrix)
            h_other = _array_to_hala(dense_other)
            h_out = lib.hala_spmm(h_sparse, h_other)
            if not h_out:
                return None
            return _hala_to_array(h_out)
        except Exception:
            return None
        finally:
            _hala_array_free(h_out)
            _hala_array_free(h_other)
            _hala_sparse_free(h_sparse)
            for handle in sparse_handles:
                _hala_array_free(handle)

    def _native_iterative_solve(method, A, b, *, tol, maxiter, restart=None, return_result=False):
        lib = _get_c_lib()
        if lib is None:
            return None

        rhs = np.ascontiguousarray(np.asarray(getattr(b, "data", b), dtype=np.float64))
        if rhs.ndim != 1:
            return None

        h_sparse = None
        sparse_handles = ()
        h_rhs = None
        result = None
        try:
            _, h_sparse, sparse_handles = _csr_to_hala_sparse(A)
            h_rhs = _array_to_hala(rhs)
            if method == "cg":
                result = lib.hala_sparse_cg(
                    h_sparse,
                    h_rhs,
                    _ctypes.c_double(float(tol)),
                    _ctypes.c_int32(int(maxiter)),
                )
            elif method == "gmres":
                result = lib.hala_sparse_gmres(
                    h_sparse,
                    h_rhs,
                    _ctypes.c_int32(int(restart)),
                    _ctypes.c_double(float(tol)),
                    _ctypes.c_int32(int(maxiter)),
                )
            elif method == "bicgstab":
                result = lib.hala_sparse_bicgstab(
                    h_sparse,
                    h_rhs,
                    _ctypes.c_double(float(tol)),
                    _ctypes.c_int32(int(maxiter)),
                )
            else:
                raise ValueError(f"unsupported sparse solver: {method}")

            if result is None or not result.x:
                return None

            payload = build_iterative_solve_result(
                method=method,
                solution=_hala_to_array(result.x),
                iterations=int(result.n_iter),
                residual_norm=float(result.residual),
                converged=bool(result.converged),
                tolerance=tol,
                maxiter=maxiter,
                backend="c_ctypes",
            )
            if return_result:
                return payload
            return payload.to_legacy()
        except Exception:
            return None
        finally:
            if result is not None and getattr(result, "x", None):
                _hala_array_free(result.x)
            _hala_array_free(h_rhs)
            _hala_sparse_free(h_sparse)
            for handle in sparse_handles:
                _hala_array_free(handle)

    def dense_to_sparse(matrix, tol=0.0):
        native = _native_dense_to_sparse(matrix, tol=tol)
        if native is not None:
            return native
        return _py_dense_to_sparse(matrix)

    def sparse_to_dense(matrix):
        native = _native_sparse_to_dense(matrix)
        if native is not None:
            return native
        if hasattr(matrix, "toarray"):
            return matrix.toarray()
        raise TypeError("expected a HaLa sparse matrix")

    def to_dense(matrix):
        return sparse_to_dense(matrix)

    def spmv(A, x):
        native = _native_spmv(A, x)
        if native is not None:
            return native
        return A @ np.asarray(getattr(x, "data", x))

    def spmm(A, B):
        if getattr(B, "_is_sparse", False):
            return A @ B
        native = _native_spmm(A, B)
        if native is not None:
            return native
        return A @ np.asarray(getattr(B, "data", B))

    @classmethod
    def _c_csr_from_dense(cls, arr, tol=0.0):
        native = _native_dense_to_sparse(arr, tol=tol)
        if native is not None:
            return cls(native.data, native.indices, native.indptr, shape=native.shape, dtype=native.dtype)
        return _py_csr_from_dense(arr)

    def _c_csr_toarray(self):
        native = _native_sparse_to_dense(self)
        if native is not None:
            return native
        return _py_csr_toarray(self)

    def _c_sparse_spmv(self, x):
        native = _native_spmv(self, x)
        if native is not None:
            return native
        return _py_sparse_spmv(self, x)

    def _c_sparse_spmm_dense(self, B):
        native = _native_spmm(self, B)
        if native is not None:
            return native
        return _py_sparse_spmm_dense(self, B)

    CSRMatrix.from_dense = _c_csr_from_dense
    CSRMatrix.toarray = _c_csr_toarray
    SparseMatrix._spmv = _c_sparse_spmv
    SparseMatrix._spmm_dense = _c_sparse_spmm_dense

    def _c_cg(A, b, x0=None, tol=1e-6, maxiter=1000, return_result=False, **kwargs):
        native = _native_iterative_solve(
            "cg",
            A,
            b,
            tol=tol,
            maxiter=maxiter,
            return_result=return_result,
        )
        if native is not None:
            return native
        return _py_cg(
            A,
            b,
            x0=x0,
            tol=tol,
            maxiter=maxiter,
            return_result=return_result,
            **kwargs,
        )

    cg = _c_cg

    def _c_gmres(A, b, x0=None, tol=1e-6, maxiter=1000, restart=30, return_result=False, **kwargs):
        native = _native_iterative_solve(
            "gmres",
            A,
            b,
            tol=tol,
            maxiter=maxiter,
            restart=restart,
            return_result=return_result,
        )
        if native is not None:
            return native
        return _py_gmres(
            A,
            b,
            x0=x0,
            tol=tol,
            maxiter=maxiter,
            restart=restart,
            return_result=return_result,
            **kwargs,
        )

    gmres = _c_gmres

    def _c_bicgstab(A, b, x0=None, tol=1e-6, maxiter=1000, return_result=False, **kwargs):
        native = _native_iterative_solve(
            "bicgstab",
            A,
            b,
            tol=tol,
            maxiter=maxiter,
            return_result=return_result,
        )
        if native is not None:
            return native
        return _py_bicgstab(
            A,
            b,
            x0=x0,
            tol=tol,
            maxiter=maxiter,
            return_result=return_result,
            **kwargs,
        )

    bicgstab = _c_bicgstab

except Exception:
    pass
