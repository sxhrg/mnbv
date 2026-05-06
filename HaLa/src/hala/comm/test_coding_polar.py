import numpy as np
import pytest

from hala.comm.coding import polar_decode, polar_encode


def test_polar_sc_and_scl_round_trip_on_clean_llr():
    data = np.array([1, 0, 1, 1, 0, 1, 0, 0], dtype=int)
    codeword = polar_encode(data, N=16, K=8)
    llr = 24.0 * (1.0 - 2.0 * codeword)

    sc = polar_decode(llr, N=16, K=8, method="sc")
    scl = polar_decode(llr, N=16, K=8, method="scl", list_size=8)

    assert np.array_equal(sc, data)
    assert np.array_equal(scl, data)


def test_polar_scl_recovers_known_case_where_sc_fails():
    frozen_bits = np.array([0, 1, 2, 4], dtype=int)
    data = np.array([1, 1, 1, 1], dtype=int)
    llr = np.array(
        [0.888002, 0.712762, -8.239217, -0.895343, -5.411571, 1.24376, 0.643012, -2.822492],
        dtype=float,
    )

    sc = polar_decode(llr, N=8, K=4, frozen_bits=frozen_bits, method="sc")
    scl = polar_decode(
        llr,
        N=8,
        K=4,
        frozen_bits=frozen_bits,
        method="scl",
        list_size=8,
    )

    assert not np.array_equal(sc, data)
    assert np.array_equal(scl, data)


def test_polar_decode_rejects_unknown_method():
    llr = np.ones(8, dtype=float)

    with pytest.raises(ValueError, match="method must be 'sc' or 'scl'"):
        polar_decode(llr, N=8, K=4, method="map")


def test_polar_scl_requires_positive_list_size():
    llr = np.ones(8, dtype=float)

    with pytest.raises(ValueError, match="list_size must be a positive integer"):
        polar_decode(llr, N=8, K=4, method="scl", list_size=0)
