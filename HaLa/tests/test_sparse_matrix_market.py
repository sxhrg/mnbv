from __future__ import annotations

import io
import sys
from pathlib import Path
import unittest

import numpy as np

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "src"))

from hala.sparse import (  # noqa: E402
    CSRMatrix,
    MatrixMarketError,
    MatrixMarketInfo,
    matrix_market_inspect,
    matrix_market_read,
    matrix_market_write,
    mmread,
    mmwrite,
)


class SparseMatrixMarketTests(unittest.TestCase):
    def test_sparse_matrix_market_coordinate_round_trip_preserves_values_and_report(self):
        matrix = CSRMatrix.from_dense(
            np.array(
                [
                    [3.0, 0.0, 1.5],
                    [0.0, 4.0, 0.0],
                    [2.0, 0.0, 5.0],
                ],
                dtype=np.float64,
            )
        )

        payload, write_report = mmwrite(
            None,
            matrix,
            comment=["hala sparse round-trip", "direction04.matrix_market"],
            return_report=True,
        )
        roundtrip, read_report = mmread(payload, return_report=True)

        self.assertIsInstance(payload, str)
        self.assertTrue(payload.startswith("%%MatrixMarket matrix coordinate real general"))
        self.assertIsInstance(write_report, MatrixMarketInfo)
        self.assertIsInstance(read_report, MatrixMarketInfo)
        self.assertEqual(write_report.object_kind, "sparse")
        self.assertEqual(write_report.storage, "coordinate")
        self.assertEqual(read_report.returned_format, "csr")
        self.assertEqual(
            tuple(write_report.comment_lines),
            ("hala sparse round-trip", "direction04.matrix_market"),
        )
        np.testing.assert_allclose(roundtrip.toarray(), matrix.toarray())

    def test_sparse_matrix_market_symmetric_write_uses_lower_triangle_contract(self):
        matrix = CSRMatrix.from_dense(
            np.array(
                [
                    [4.0, 1.0, 0.0],
                    [1.0, 5.0, 2.0],
                    [0.0, 2.0, 6.0],
                ],
                dtype=np.float64,
            )
        )

        payload, write_report = mmwrite(None, matrix, return_report=True)
        info = matrix_market_inspect(payload)
        roundtrip = mmread(payload)
        entry_lines = [
            line
            for line in payload.splitlines()
            if line and not line.startswith("%") and not line.startswith("%%")
        ]

        self.assertTrue(payload.startswith("%%MatrixMarket matrix coordinate real symmetric"))
        self.assertEqual(entry_lines[0], "3 3 5")
        self.assertEqual(write_report.symmetry, "symmetric")
        self.assertEqual(info.symmetry, "symmetric")
        self.assertEqual(info.storage, "coordinate")
        np.testing.assert_allclose(roundtrip.toarray(), matrix.toarray())

    def test_dense_matrix_market_array_round_trip_preserves_column_major_contract(self):
        matrix = np.array([[1.0, 2.0, 3.5], [4.0, 5.0, 6.5]], dtype=np.float64)
        buffer = io.StringIO()

        _written, write_report = matrix_market_write(buffer, matrix, return_report=True)
        payload = buffer.getvalue()
        roundtrip, read_report = matrix_market_read(payload, return_report=True)

        self.assertTrue(payload.startswith("%%MatrixMarket matrix array real general"))
        self.assertIsInstance(write_report, MatrixMarketInfo)
        self.assertIsInstance(read_report, MatrixMarketInfo)
        self.assertEqual(write_report.object_kind, "dense")
        self.assertEqual(read_report.returned_format, "dense")
        np.testing.assert_allclose(roundtrip, matrix)

    def test_matrix_market_dense_can_be_requested_as_sparse_csr(self):
        payload = "\n".join(
            [
                "%%MatrixMarket matrix array real general",
                "2 2",
                "1.0",
                "0.0",
                "2.0",
                "3.0",
                "",
            ]
        )

        matrix, report = mmread(payload, format="csr", return_report=True)

        self.assertIsInstance(matrix, CSRMatrix)
        self.assertEqual(report.object_kind, "sparse")
        self.assertEqual(report.returned_format, "csr")
        np.testing.assert_allclose(matrix.toarray(), np.array([[1.0, 2.0], [0.0, 3.0]]))

    def test_matrix_market_invalid_payload_raises_domain_error(self):
        with self.assertRaisesRegex(MatrixMarketError, "invalid Matrix Market header"):
            mmread("not-a-matrix-market-payload")

        bad_coordinate = "\n".join(
            [
                "%%MatrixMarket matrix coordinate real general",
                "2 2 2",
                "1 1 1.0",
                "",
            ]
        )
        with self.assertRaisesRegex(MatrixMarketError, "entry count does not match"):
            mmread(bad_coordinate)

    def test_matrix_market_requested_symmetry_must_match_actual_values(self):
        matrix = np.array([[1.0, 2.0], [3.0, 4.0]], dtype=np.float64)

        with self.assertRaisesRegex(
            MatrixMarketError,
            "does not satisfy the requested Matrix Market symmetry",
        ):
            mmwrite(None, matrix, symmetry="symmetric")


if __name__ == "__main__":
    unittest.main()
