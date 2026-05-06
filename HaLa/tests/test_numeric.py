"""
HaLa 数值计算模块测试
"""

import pytest
import numpy as np


class TestMatrix:
    """Matrix 类测试"""

    def test_create_from_list(self):
        """从列表创建矩阵"""
        from hala.numeric import Matrix, array

        A = array([[1, 2], [3, 4]])
        assert A.shape == (2, 2)
        assert A[0, 0] == 1
        assert A[1, 1] == 4

    def test_create_zeros(self):
        """创建全零矩阵"""
        from hala.numeric import zeros

        A = zeros((3, 4))
        assert A.shape == (3, 4)
        assert A.sum() == 0

    def test_create_ones(self):
        """创建全一矩阵"""
        from hala.numeric import ones

        A = ones((2, 3))
        assert A.shape == (2, 3)
        assert A.sum() == 6

    def test_create_eye(self):
        """创建单位矩阵"""
        from hala.numeric import eye

        I = eye(3)
        assert I.shape == (3, 3)
        assert I[0, 0] == 1
        assert I[0, 1] == 0
        assert I.sum() == 3

    def test_arithmetic(self):
        """算术运算"""
        from hala.numeric import array

        A = array([[1, 2], [3, 4]])
        B = array([[5, 6], [7, 8]])

        # 加法
        C = A + B
        assert C[0, 0] == 6
        assert C[1, 1] == 12

        # 减法
        D = B - A
        assert D[0, 0] == 4

        # 标量乘法
        E = A * 2
        assert E[0, 0] == 2
        assert E[1, 1] == 8

        # 矩阵乘法
        F = A @ B
        assert F[0, 0] == 19
        assert F[1, 1] == 50

    def test_transpose(self):
        """转置"""
        from hala.numeric import array

        A = array([[1, 2, 3], [4, 5, 6]])
        B = A.T
        assert B.shape == (3, 2)
        assert B[0, 1] == 4

    def test_numpy_compatibility(self):
        """NumPy 兼容性"""
        from hala.numeric import array

        A = array([[1, 2], [3, 4]])

        # 转换为 NumPy
        np_array = np.array(A)
        assert isinstance(np_array, np.ndarray)

        # NumPy 函数应该可以直接使用
        result = np.sum(A)
        assert result == 10

    def test_numpy_array_copy_contract(self):
        """NumPy 2 copy 语义应与底层 ndarray 对齐"""
        from hala.numeric import array

        A = array([[1.0, 2.0], [3.0, 4.0]])

        shared = np.array(A, copy=False)
        copied = np.array(A, copy=True)

        assert isinstance(shared, np.ndarray)
        assert np.shares_memory(shared, A.data)
        assert not np.shares_memory(copied, A.data)

    def test_numpy_array_copy_false_rejects_dtype_conversion(self):
        """copy=False 下不应隐式做 dtype 复制"""
        from hala.numeric import array

        A = array([[1.0, 2.0], [3.0, 4.0]])

        with pytest.raises(ValueError, match="copy=False"):
            np.array(A, dtype=np.float32, copy=False)


class TestLinearAlgebra:
    """线性代数测试"""

    def test_determinant(self):
        """行列式"""
        from hala.numeric import array, det

        A = array([[1, 2], [3, 4]])
        d = det(A)
        assert abs(d - (-2)) < 1e-10

    def test_inverse(self):
        """矩阵逆"""
        from hala.numeric import array, inv, eye

        A = array([[1, 2], [3, 4]])
        A_inv = A @ inv(A)

        # 应该接近单位矩阵
        I = eye(2)
        diff = (A_inv - I).data
        assert np.allclose(diff, 0, atol=1e-10)

    def test_eigenvalues(self):
        """特征值"""
        from hala.numeric import array, eig

        A = array([[1, 2], [2, 1]])
        vals, vecs = eig(A)

        # 特征值应该是 3 和 -1
        vals_sorted = sorted(vals.data.real)
        assert abs(vals_sorted[0] - (-1)) < 1e-10
        assert abs(vals_sorted[1] - 3) < 1e-10

    def test_eigenvectors(self):
        """特征向量正确性：A @ v = λ * v"""
        from hala.numeric import array, eig

        A = array([[1, 2], [2, 1]])
        vals, vecs = eig(A)

        # 验证 A @ v_i = λ_i * v_i
        for i in range(2):
            lam = vals.data[i]
            v = vecs.data[:, i]
            Av = A.data @ v
            lv = lam * v
            assert np.allclose(Av, lv, atol=1e-8), (
                f"Eigenvector {i} failed: A@v={Av}, λv={lv}"
            )

    def test_eigenvectors_3x3(self):
        """3x3 对称矩阵特征向量"""
        from hala.numeric import array, eig

        A = array([[4, -2, 0], [-2, 4, -2], [0, -2, 4]])
        vals, vecs = eig(A)

        for i in range(3):
            lam = vals.data[i]
            v = vecs.data[:, i]
            Av = A.data @ v
            lv = lam * v
            assert np.allclose(Av, lv, atol=1e-6), (
                f"Eigenvector {i} failed for 3x3 matrix"
            )

    def test_eigh(self):
        """对称矩阵特征值分解"""
        from hala.numeric import array, eigh

        A = array([[2, 1], [1, 3]])
        vals, vecs = eigh(A)

        # eigh 返回升序特征值
        assert vals.data[0] <= vals.data[1]

        # 验证 A @ v = λ * v
        for i in range(2):
            lam = vals.data[i]
            v = vecs.data[:, i]
            Av = A.data @ v
            lv = lam * v
            assert np.allclose(Av, lv, atol=1e-8)

        # 对称矩阵的特征向量应正交
        dot = np.dot(vecs.data[:, 0], vecs.data[:, 1])
        assert abs(dot) < 1e-8, "Eigenvectors should be orthogonal"

    def test_svd(self):
        """奇异值分解"""
        from hala.numeric import array, svd

        A = array([[1, 2], [3, 4], [5, 6]])
        U, S, Vh = svd(A)

        # 重构应该等于原矩阵
        reconstructed = U.data @ np.diag(S.data) @ Vh.data
        assert np.allclose(reconstructed, A.data, atol=1e-10)

    def test_solve(self):
        """求解线性方程组"""
        from hala.numeric import array, solve

        A = array([[3, 1], [1, 2]])
        b = array([9, 8])
        x = solve(A, b)

        # 验证解
        assert abs(x[0] - 2) < 1e-10
        assert abs(x[1] - 3) < 1e-10

    def test_qr(self):
        """QR 分解"""
        from hala.numeric import array, qr

        A = array([[1, 2], [3, 4], [5, 6]])
        Q, R = qr(A)

        # Q 应该是正交的
        QtQ = Q.T @ Q
        assert np.allclose(QtQ.data, np.eye(2), atol=1e-10)

        # 重构应该等于原矩阵
        reconstructed = Q @ R
        assert np.allclose(reconstructed.data, A.data, atol=1e-10)

    def test_norm(self):
        """范数"""
        from hala.numeric import array, norm

        v = array([3, 4])
        assert abs(norm(v) - 5) < 1e-10

        A = array([[1, 2], [3, 4]])
        fro_norm = norm(A, 'fro')
        expected = np.sqrt(1 + 4 + 9 + 16)
        assert abs(fro_norm - expected) < 1e-10


class TestBlas1Surface:
    """BLAS1 public numeric surface tests."""

    def test_dense_vector_entrypoints_are_public_and_reported(self):
        from hala.numeric import (
            dense_vector_axpy,
            dense_vector_copy,
            dense_vector_scal,
            numeric_backend_report,
        )

        assert callable(dense_vector_copy)
        assert callable(dense_vector_scal)
        assert callable(dense_vector_axpy)

        report = numeric_backend_report()
        blas1 = report["pending_native_surfaces"]["blas1"]
        assert blas1["connected"] is True
        assert blas1["python_entrypoints"] == (
            "hala.numeric.dense_vector_copy",
            "hala.numeric.dense_vector_scal",
            "hala.numeric.dense_vector_axpy",
        )
        assert blas1["overlap_contract"] == "exact_alias_ok_partial_overlap_rejected"
        assert blas1["simd_modes"] == ("auto", "force_scalar")

    def test_dense_vector_copy_scal_axpy_match_numpy(self):
        from hala.numeric import dense_vector_axpy, dense_vector_copy, dense_vector_scal

        x = np.array([1.0, -2.0, 3.5], dtype=np.float64)
        y = np.array([4.0, 5.0, 6.0], dtype=np.float64)

        copied = dense_vector_copy(x)
        scaled = dense_vector_scal(-2.0, x)
        axpy = dense_vector_axpy(0.5, x, y)

        assert np.allclose(copied.data, x)
        assert np.allclose(scaled.data, -2.0 * x)
        assert np.allclose(axpy.data, y + (0.5 * x))

    def test_dense_vector_out_buffers_and_overlap_contract(self):
        from hala.numeric import dense_vector_axpy, dense_vector_copy, dense_vector_scal

        x = np.array([1.0, 2.0, 3.0, 4.0], dtype=np.float64)
        y = np.array([4.0, 5.0, 6.0, 7.0], dtype=np.float64)

        copy_out = np.zeros_like(x)
        scal_out = np.zeros_like(x)
        axpy_out = np.zeros_like(y)

        dense_vector_copy(x, out=copy_out)
        dense_vector_scal(-3.0, x, out=scal_out)
        dense_vector_axpy(0.5, x, y, out=axpy_out)

        assert np.allclose(copy_out, x)
        assert np.allclose(scal_out, -3.0 * x)
        assert np.allclose(axpy_out, y + (0.5 * x))

        alias_copy = np.array([1.0, 2.0, 3.0], dtype=np.float64)
        dense_vector_copy(alias_copy, out=alias_copy)
        assert np.allclose(alias_copy, np.array([1.0, 2.0, 3.0], dtype=np.float64))

        alias_axpy = np.array([1.0, 2.0, 3.0], dtype=np.float64)
        dense_vector_axpy(2.0, alias_axpy, alias_axpy, out=alias_axpy)
        assert np.allclose(alias_axpy, np.array([3.0, 6.0, 9.0], dtype=np.float64))

        overlap_copy = np.array([1.0, 2.0, 3.0, 4.0], dtype=np.float64)
        with pytest.raises(ValueError, match="partial overlap"):
            dense_vector_copy(overlap_copy[:3], out=overlap_copy[1:4])

        overlap_axpy = np.array([1.0, 2.0, 3.0, 4.0], dtype=np.float64)
        with pytest.raises(ValueError, match="partial overlap"):
            dense_vector_axpy(1.0, overlap_axpy[:3], np.zeros(3, dtype=np.float64), out=overlap_axpy[1:4])


class TestReductionSurface:
    """Reduction public numeric surface tests."""

    def test_reduction_entrypoints_are_reported(self):
        from hala.numeric import numeric_backend_report

        report = numeric_backend_report()
        reduction = report["pending_native_surfaces"]["reduction"]

        assert reduction["connected"] is True
        assert reduction["python_entrypoints"] == (
            "hala.numeric.Matrix.sum",
            "hala.numeric.Matrix.mean",
        )
        assert reduction["native_lane"] == "csrc/numeric/reduction.cpp"
        assert isinstance(reduction["native_library_loaded"], bool)
        assert "hala_dense_vector_sum" in reduction["bridge_contract"]

    def test_matrix_sum_and_mean_delegate_to_shared_bridge_for_1d(self, monkeypatch):
        import hala.numeric as numeric

        calls = []

        def fake_sum(array_value, *, axis=None, keepdims=False):
            calls.append(("sum", array_value.copy(), axis, keepdims))
            if keepdims:
                return numeric.Matrix(np.asarray([6.0], dtype=np.float64), copy=False)
            return 6.0

        def fake_mean(array_value, *, axis=None, keepdims=False):
            calls.append(("mean", array_value.copy(), axis, keepdims))
            if keepdims:
                return numeric.Matrix(np.asarray([2.0], dtype=np.float64), copy=False)
            return 2.0

        monkeypatch.setattr(numeric, "_matrix_sum_via_shared_bridge", fake_sum)
        monkeypatch.setattr(numeric, "_matrix_mean_via_shared_bridge", fake_mean)

        vector = numeric.array(np.asarray([1.0, 2.0, 3.0], dtype=np.float64))
        expected = np.asarray([1.0, 2.0, 3.0], dtype=np.float64)

        assert vector.sum() == 6.0
        assert np.allclose(vector.sum(keepdims=True).data, np.asarray([6.0], dtype=np.float64))
        assert vector.mean() == 2.0
        assert np.allclose(vector.mean(keepdims=True).data, np.asarray([2.0], dtype=np.float64))
        assert len(calls) == 4
        assert [(name, axis, keepdims) for name, _, axis, keepdims in calls] == [
            ("sum", None, False),
            ("sum", None, True),
            ("mean", None, False),
            ("mean", None, True),
        ]
        for _, array_value, _, _ in calls:
            assert np.allclose(array_value, expected)

    def test_matrix_axis_reduction_keeps_numpy_fallback(self):
        from hala.numeric import array

        matrix = array(np.asarray([[1.0, 2.0], [3.0, 4.0]], dtype=np.float64))

        assert np.allclose(matrix.sum(axis=0).data, np.asarray([4.0, 6.0], dtype=np.float64))
        assert np.allclose(matrix.mean(axis=1).data, np.asarray([1.5, 3.5], dtype=np.float64))


if __name__ == '__main__':
    pytest.main([__file__, '-v'])
