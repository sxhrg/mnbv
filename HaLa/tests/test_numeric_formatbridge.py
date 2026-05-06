import numpy as np
import pytest

from hala.numeric import formatbridge


def test_formatbridge_csv_roundtrip_preserves_shape_and_values():
    matrix = np.array([[1.25, -2.5, 3.75], [4.0, 5.5, -6.25]], dtype=np.float64)

    text = formatbridge.formatbridge_write_csv(matrix)
    shape = formatbridge.formatbridge_probe_csv_shape(text)
    restored = formatbridge.formatbridge_read_csv(text)

    assert shape == (2, 3)
    assert restored.shape == (2, 3)
    assert np.allclose(restored, matrix)


def test_formatbridge_tsv_roundtrip_preserves_shape_and_values():
    matrix = np.array([[-1.0, 2.0], [3.125, 4.5], [-5.75, 6.875]], dtype=np.float64)

    text = formatbridge.formatbridge_write_tsv(matrix)
    shape = formatbridge.formatbridge_probe_tsv_shape(text)
    restored = formatbridge.formatbridge_read_tsv(text)

    assert shape == (3, 2)
    assert restored.shape == (3, 2)
    assert np.allclose(restored, matrix)


def test_formatbridge_header_and_comments_roundtrip():
    header = formatbridge.formatbridge_write_header(2, 2, "demo case")
    payload = "\ufeff" + header + "\n 1.0 , 2.5 \n# ignored comment\n 3.5 , 4.75 \n"

    parsed = formatbridge.formatbridge_parse_header(payload)
    restored = formatbridge.formatbridge_read_csv(payload, shape=(2, 2))

    assert parsed.rows == 2
    assert parsed.cols == 2
    assert parsed.label == "demo case"
    assert np.allclose(restored, np.array([[1.0, 2.5], [3.5, 4.75]], dtype=np.float64))


def test_formatbridge_binary_envelopes_roundtrip():
    matrix = np.array([[1.0, 0.0], [2.5, -4.0]], dtype=np.float64)
    vector = np.array([3.14, 2.72, 1.41], dtype=np.float64)

    matrix_payload = formatbridge.formatbridge_write_binary_matrix(matrix)
    vector_payload = formatbridge.formatbridge_write_binary_vector(vector)

    assert len(matrix_payload) == formatbridge.formatbridge_matrix_binary_size(2, 2)
    assert len(vector_payload) == formatbridge.formatbridge_vector_binary_size(3)
    assert np.allclose(formatbridge.formatbridge_read_binary_matrix(matrix_payload), matrix)
    assert np.allclose(formatbridge.formatbridge_read_binary_vector(vector_payload), vector)


def test_formatbridge_error_paths_raise_value_error():
    with pytest.raises(ValueError):
        formatbridge.formatbridge_probe_csv_shape("1,2\n3\n")

    with pytest.raises(ValueError):
        formatbridge.formatbridge_probe_tsv_shape("1\t\t2\n")

    with pytest.raises(ValueError):
        formatbridge.formatbridge_parse_header("# label: missing shape\n")

    with pytest.raises(ValueError):
        formatbridge.formatbridge_read_binary_matrix(b"\x01\x02\x03")

    with pytest.raises(ValueError):
        formatbridge.formatbridge_write_binary_vector(np.ones((1, 2), dtype=np.float64))


def test_formatbridge_uses_native_path_when_available(monkeypatch):
    if not formatbridge.formatbridge_native_available():
        pytest.skip("native format bridge is unavailable")

    matrix = np.array([[1.0, 2.0], [3.0, 4.0]], dtype=np.float64)
    payload = "1.0,2.0\n3.0,4.0\n"

    def _unexpected(*_args, **_kwargs):
        raise AssertionError("python fallback should not run when native format bridge is available")

    monkeypatch.setattr(formatbridge, "_write_delimited_py", _unexpected)
    monkeypatch.setattr(formatbridge, "_parse_delimited_shape", _unexpected)
    monkeypatch.setattr(formatbridge, "_read_delimited_py", _unexpected)
    monkeypatch.setattr(formatbridge, "_matrix_binary_size_py", _unexpected)

    text = formatbridge.formatbridge_write_csv(matrix)
    restored = formatbridge.formatbridge_read_csv(payload)
    size = formatbridge.formatbridge_matrix_binary_size(2, 2)

    assert "1.000000000000000e+00" in text
    assert restored.shape == (2, 2)
    assert np.allclose(restored, matrix)
    assert size == 48
