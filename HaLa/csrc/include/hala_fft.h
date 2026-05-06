/**
 * hala_fft.h - Fast Fourier Transform library
 */
#ifndef HALA_FFT_H
#define HALA_FFT_H

#include "hala_array.h"

#ifdef __cplusplus
extern "C" {
#endif

/** 1D FFT (complex-to-complex) */
HALA_EXPORT hala_array_t* hala_fft(const hala_array_t* x);
HALA_EXPORT hala_array_t* hala_ifft(const hala_array_t* x);

/** 1D real FFT */
HALA_EXPORT hala_array_t* hala_rfft(const hala_array_t* x);
HALA_EXPORT hala_array_t* hala_irfft(const hala_array_t* x, int64_t n);

/** 2D FFT */
HALA_EXPORT hala_array_t* hala_fft2(const hala_array_t* x);
HALA_EXPORT hala_array_t* hala_ifft2(const hala_array_t* x);

/** N-D FFT */
HALA_EXPORT hala_array_t* hala_fftn(const hala_array_t* x, const int32_t* axes, int32_t n_axes);

/** FFT frequency bins */
HALA_EXPORT hala_array_t* hala_fftfreq(int64_t n, double d);
HALA_EXPORT hala_array_t* hala_rfftfreq(int64_t n, double d);

#ifdef __cplusplus
}
#endif

#endif /* HALA_FFT_H */
