import unittest

import numpy as np

from hala.core import (
    DeviceKind,
    build_lu_factorization_result,
    build_truncated_svd_result,
    capture_global_fragmentation_stats,
    create_dense_array_from_device_buffer,
    create_native_device_buffer,
    create_native_device_buffer_from_array,
    describe_device_buffer,
    native_device_buffer_to_array,
)
from hala.numeric import Matrix
from hala.linalg import Tensor


class CoreDeviceBufferTests(unittest.TestCase):
    def test_native_device_buffer_roundtrip_and_descriptor(self):
        try:
            buffer = create_native_device_buffer(64, device_kind=DeviceKind.CUDA, device_id=2)
        except RuntimeError:
            self.skipTest("native device-buffer ABI is unavailable in this workspace")

        with buffer:
            handle = buffer.describe(name="cuda_stage")
            self.assertEqual(handle.storage_kind, "device_buffer")
            self.assertEqual(handle.device_kind, DeviceKind.CUDA)
            self.assertEqual(handle.device_id, 2)
            self.assertEqual(handle.nbytes, 64)
            self.assertTrue(handle.lease_id > 0)
            self.assertGreaterEqual(handle.ref_count, 1)
            self.assertEqual(handle.route_kind, "staging_fallback")
            self.assertEqual(handle.backend_name, "host-staging-fallback")
            self.assertTrue(handle.cpu_fallback_active)
            self.assertTrue(handle.host_accessible)
            self.assertIn("staging", handle.flags)
            self.assertIn("cpu_fallback", handle.flags)

            payload = np.arange(64, dtype=np.uint8)
            buffer.upload(payload)
            restored = buffer.download(dtype=np.uint8, shape=(64,))
            np.testing.assert_array_equal(restored, payload)

            mirrored = describe_device_buffer(buffer, name="mirrored")
            self.assertEqual(mirrored.handle_id, handle.handle_id)
            self.assertEqual(mirrored.lease_id, handle.lease_id)
            self.assertEqual(mirrored.memory_class, "staging")
            self.assertEqual(mirrored.route_kind, "staging_fallback")
            self.assertEqual(mirrored.backend_name, "host-staging-fallback")

    def test_native_device_buffer_copy_from_uses_handle_copy_path(self):
        try:
            source = create_native_device_buffer(32, device_kind=DeviceKind.CPU, device_id=-1)
            target = create_native_device_buffer(32, device_kind=DeviceKind.CUDA, device_id=1)
        except RuntimeError:
            self.skipTest("native device-buffer ABI is unavailable in this workspace")

        with source, target:
            payload = np.arange(32, dtype=np.uint8)
            source.upload(payload)
            target.copy_from(source)
            restored = target.download(dtype=np.uint8, shape=(32,))
            np.testing.assert_array_equal(restored, payload)

    def test_native_device_buffer_close_releases_lease_without_explicit_runtime_init(self):
        try:
            before = capture_global_fragmentation_stats().lease_active_count
            buffer = create_native_device_buffer(24, device_kind=DeviceKind.CUDA, device_id=0)
        except RuntimeError:
            self.skipTest("native device-buffer ABI is unavailable in this workspace")

        during = capture_global_fragmentation_stats().lease_active_count
        self.assertGreaterEqual(during, before + 1)

        buffer.close()
        after = capture_global_fragmentation_stats().lease_active_count
        self.assertEqual(after, before)

        buffer.close()
        self.assertEqual(capture_global_fragmentation_stats().lease_active_count, before)

    def test_matrix_and_core_array_helpers_roundtrip_through_native_device_buffer(self):
        payload = np.array([[1.0, 2.0], [3.0, 4.0]], dtype=float)
        try:
            buffer = create_native_device_buffer_from_array(
                payload,
                device_kind=DeviceKind.CUDA,
                device_id=0,
            )
        except RuntimeError:
            self.skipTest("native device-buffer ABI is unavailable in this workspace")

        with buffer:
            restored = native_device_buffer_to_array(buffer, dtype=float, shape=(2, 2))
            np.testing.assert_allclose(restored, payload)
            restored_via_public_bridge = create_dense_array_from_device_buffer(
                buffer,
                dtype=float,
                shape=(2, 2),
            )
            np.testing.assert_allclose(restored_via_public_bridge, payload)

            matrix = Matrix(payload)
            matrix_buffer = matrix.to_native_device_buffer(device_kind=DeviceKind.CUDA, device_id=0)
            with matrix_buffer:
                matrix_roundtrip = Matrix.from_native_device_buffer(
                    matrix_buffer,
                    shape=(2, 2),
                    dtype=float,
                )
                np.testing.assert_allclose(matrix_roundtrip.data, payload)

    def test_non_contiguous_matrix_view_roundtrips_through_native_array_bridge(self):
        base = np.arange(12.0, dtype=float).reshape(3, 4)
        view = base[:, ::2]
        self.assertFalse(view.flags.c_contiguous)

        try:
            buffer = create_native_device_buffer_from_array(
                view,
                device_kind=DeviceKind.CPU,
                device_id=-1,
            )
        except RuntimeError:
            self.skipTest("native device-buffer ABI is unavailable in this workspace")

        with buffer:
            restored = native_device_buffer_to_array(
                buffer,
                dtype=float,
                shape=view.shape,
            )
            np.testing.assert_allclose(restored, view)

            matrix = Matrix(view, copy=False)
            matrix_roundtrip = Matrix.from_native_device_buffer(
                buffer,
                shape=view.shape,
                dtype=float,
            )
            np.testing.assert_allclose(matrix_roundtrip.data, matrix.data)

    def test_matrix_and_tensor_can_reuse_existing_native_device_buffers_in_place(self):
        source_matrix = Matrix(np.arange(6.0, dtype=float).reshape(2, 3), copy=False)
        target_matrix = Matrix(np.zeros((2, 3), dtype=float), copy=False)
        source_tensor = Tensor(np.arange(8.0, dtype=float).reshape(2, 2, 2))
        target_tensor = Tensor(np.zeros((2, 2, 2), dtype=float))

        try:
            matrix_buffer = create_native_device_buffer_from_array(
                source_matrix.data,
                device_kind=DeviceKind.CPU,
                device_id=-1,
            )
            tensor_buffer = create_native_device_buffer_from_array(
                source_tensor.data,
                device_kind=DeviceKind.CPU,
                device_id=-1,
            )
        except RuntimeError:
            self.skipTest("native device-buffer ABI is unavailable in this workspace")

        with matrix_buffer, tensor_buffer:
            target_matrix.download_from_native_device_buffer(matrix_buffer)
            np.testing.assert_allclose(target_matrix.data, source_matrix.data)

            replacement = Matrix(np.full((2, 3), 9.0, dtype=float), copy=False)
            replacement.upload_to_native_device_buffer(matrix_buffer)
            np.testing.assert_allclose(
                native_device_buffer_to_array(matrix_buffer, dtype=float, shape=(2, 3)),
                replacement.data,
            )

            target_tensor.download_from_native_device_buffer(tensor_buffer)
            np.testing.assert_allclose(target_tensor.data, source_tensor.data)

            source_tensor.data[:] = -1.0
            source_tensor.upload_to_native_device_buffer(tensor_buffer)
            np.testing.assert_allclose(
                native_device_buffer_to_array(tensor_buffer, dtype=float, shape=(2, 2, 2)),
                source_tensor.data,
            )

    def test_multi_component_result_objects_materialize_named_native_buffers(self):
        lu = build_lu_factorization_result(
            method="lu",
            permutation=np.eye(2),
            lower=np.array([[1.0, 0.0], [2.0, 1.0]], dtype=float),
            upper=np.array([[3.0, 4.0], [0.0, 5.0]], dtype=float),
        )
        svd = build_truncated_svd_result(
            method="svd",
            u=np.eye(2),
            s=np.array([7.0, 3.0], dtype=float),
            vt=np.array([[1.0, 0.0], [0.0, 1.0]], dtype=float),
        )

        try:
            p_buffer = lu.native_device_buffer("P", device_kind=DeviceKind.CPU, device_id=-1)
            s_buffer = svd.native_device_buffer("s", device_kind=DeviceKind.CPU, device_id=-1)
        except RuntimeError:
            self.skipTest("native device-buffer ABI is unavailable in this workspace")

        with p_buffer, s_buffer:
            permutation = native_device_buffer_to_array(p_buffer, dtype=float, shape=(2, 2))
            singular_values = native_device_buffer_to_array(s_buffer, dtype=float, shape=(2,))
            np.testing.assert_allclose(permutation, lu.permutation)
            np.testing.assert_allclose(singular_values, svd.s)

    def test_native_device_buffer_restore_rejects_shape_capacity_mismatch(self):
        payload = np.array([1.0, 2.0, 3.0, 4.0], dtype=float)
        try:
            buffer = create_native_device_buffer_from_array(
                payload,
                device_kind=DeviceKind.CPU,
                device_id=-1,
            )
        except RuntimeError:
            self.skipTest("native device-buffer ABI is unavailable in this workspace")

        with buffer:
            with self.assertRaises(ValueError):
                native_device_buffer_to_array(buffer, dtype=float, shape=(3,))
            with self.assertRaises(ValueError):
                Matrix.from_native_device_buffer(buffer, shape=(3,), dtype=float)


if __name__ == "__main__":
    unittest.main()
