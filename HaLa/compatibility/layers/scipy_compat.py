"""
HaLa SciPy Compatibility Layer
提供与SciPy API兼容的接口

SciPy Compatibility Layer for HaLa
Provides SciPy-compatible API interface
"""

import hala as hl
from typing import Optional, Union, Tuple, Callable
import warnings


# scipy.linalg compatibility
class linalg:
    """SciPy linear algebra module compatibility"""

    @staticmethod
    def inv(a):
        """Compute matrix inverse"""
        return hl.linalg.inv(a)

    @staticmethod
    def det(a):
        """Compute matrix determinant"""
        return hl.linalg.det(a)

    @staticmethod
    def eig(a):
        """Compute eigenvalues and eigenvectors"""
        return hl.linalg.eig(a)

    @staticmethod
    def eigvals(a):
        """Compute eigenvalues only"""
        return hl.linalg.eigvals(a)

    @staticmethod
    def svd(a, full_matrices=True, compute_uv=True):
        """Singular Value Decomposition"""
        return hl.linalg.svd(a, full_matrices=full_matrices, compute_uv=compute_uv)

    @staticmethod
    def qr(a, mode='full'):
        """QR decomposition"""
        return hl.linalg.qr(a, mode=mode)

    @staticmethod
    def cholesky(a, lower=False):
        """Cholesky decomposition"""
        return hl.linalg.cholesky(a, lower=lower)

    @staticmethod
    def lu(a):
        """LU decomposition"""
        return hl.linalg.lu(a)

    @staticmethod
    def solve(a, b):
        """Solve linear system Ax = b"""
        return hl.linalg.solve(a, b)

    @staticmethod
    def lstsq(a, b, rcond=None):
        """Least-squares solution"""
        return hl.linalg.lstsq(a, b, rcond=rcond)

    @staticmethod
    def norm(x, ord=None, axis=None):
        """Matrix or vector norm"""
        return hl.linalg.norm(x, ord=ord, axis=axis)

    @staticmethod
    def matrix_rank(M, tol=None):
        """Matrix rank"""
        return hl.linalg.matrix_rank(M, tol=tol)

    @staticmethod
    def pinv(a, rcond=1e-15):
        """Moore-Penrose pseudoinverse"""
        return hl.linalg.pinv(a, rcond=rcond)


# scipy.optimize compatibility
class optimize:
    """SciPy optimization module compatibility"""

    class OptimizeResult:
        """Optimization result object"""
        def __init__(self, x, fun, success, message, nit=None, nfev=None):
            self.x = x
            self.fun = fun
            self.success = success
            self.message = message
            self.nit = nit
            self.nfev = nfev

    @staticmethod
    def minimize(fun, x0, args=(), method=None, jac=None, hess=None,
                 bounds=None, constraints=(), tol=None, options=None):
        """Minimize scalar function"""
        result = hl.optimize.minimize(
            fun, x0, args=args, method=method, jac=jac,
            bounds=bounds, tol=tol, options=options
        )
        return optimize.OptimizeResult(
            x=result.x,
            fun=result.fun,
            success=result.success,
            message=result.message,
            nit=result.nit,
            nfev=result.nfev
        )

    @staticmethod
    def minimize_scalar(fun, bounds=None, method='brent', tol=None, options=None):
        """Minimize scalar function of one variable"""
        result = hl.optimize.minimize_scalar(
            fun, bounds=bounds, method=method, tol=tol, options=options
        )
        return optimize.OptimizeResult(
            x=result.x,
            fun=result.fun,
            success=result.success,
            message=result.message,
            nit=result.nit,
            nfev=result.nfev
        )

    @staticmethod
    def root(fun, x0, args=(), method='hybr', jac=None, tol=None, options=None):
        """Find root of vector function"""
        result = hl.optimize.root(
            fun, x0, args=args, method=method, jac=jac, tol=tol, options=options
        )
        return optimize.OptimizeResult(
            x=result.x,
            fun=result.fun,
            success=result.success,
            message=result.message
        )

    @staticmethod
    def curve_fit(f, xdata, ydata, p0=None, sigma=None, bounds=(-float('inf'), float('inf'))):
        """Curve fitting"""
        popt, pcov = hl.optimize.curve_fit(f, xdata, ydata, p0=p0, sigma=sigma, bounds=bounds)
        return popt, pcov

    @staticmethod
    def least_squares(fun, x0, jac='2-point', bounds=(-float('inf'), float('inf')),
                      method='trf', ftol=1e-8, xtol=1e-8, gtol=1e-8):
        """Nonlinear least squares"""
        result = hl.optimize.least_squares(
            fun, x0, jac=jac, bounds=bounds, method=method,
            ftol=ftol, xtol=xtol, gtol=gtol
        )
        return optimize.OptimizeResult(
            x=result.x,
            fun=result.fun,
            success=result.success,
            message=result.message
        )


# scipy.integrate compatibility
class integrate:
    """SciPy integration module compatibility"""

    @staticmethod
    def quad(func, a, b, args=(), full_output=0, epsabs=1.49e-8, epsrel=1.49e-8):
        """Numerical integration (quadrature)"""
        result, error = hl.integrate.quad(func, a, b, args=args, epsabs=epsabs, epsrel=epsrel)
        if full_output:
            return result, error, {'neval': 0}
        return result, error

    @staticmethod
    def dblquad(func, a, b, gfun, hfun, args=(), epsabs=1.49e-8, epsrel=1.49e-8):
        """Double integration"""
        result, error = hl.integrate.dblquad(func, a, b, gfun, hfun, args=args)
        return result, error

    @staticmethod
    def odeint(func, y0, t, args=(), Dfun=None, tfirst=False):
        """Integrate ODE system"""
        return hl.integrate.odeint(func, y0, t, args=args, Dfun=Dfun, tfirst=tfirst)

    @staticmethod
    def solve_ivp(fun, t_span, y0, method='RK45', t_eval=None, dense_output=False,
                  events=None, vectorized=False, args=None):
        """Solve initial value problem"""
        result = hl.integrate.solve_ivp(
            fun, t_span, y0, method=method, t_eval=t_eval,
            dense_output=dense_output, events=events, args=args
        )
        return result

    @staticmethod
    def cumtrapz(y, x=None, dx=1.0, axis=-1, initial=None):
        """Cumulative trapezoidal integration"""
        return hl.integrate.cumtrapz(y, x=x, dx=dx, axis=axis, initial=initial)

    @staticmethod
    def simps(y, x=None, dx=1, axis=-1, even='avg'):
        """Simpson's rule integration"""
        return hl.integrate.simps(y, x=x, dx=dx, axis=axis)


# scipy.interpolate compatibility
class interpolate:
    """SciPy interpolation module compatibility"""

    class interp1d:
        """1-D interpolation"""
        def __init__(self, x, y, kind='linear', axis=-1, copy=True,
                     bounds_error=None, fill_value=float('nan'), assume_sorted=False):
            self._interp = hl.interpolate.interp1d(
                x, y, kind=kind, axis=axis, bounds_error=bounds_error,
                fill_value=fill_value
            )

        def __call__(self, x):
            return self._interp(x)

    class interp2d:
        """2-D interpolation"""
        def __init__(self, x, y, z, kind='linear', copy=True, bounds_error=False,
                     fill_value=None):
            self._interp = hl.interpolate.interp2d(x, y, z, kind=kind)

        def __call__(self, x, y):
            return self._interp(x, y)

    @staticmethod
    def griddata(points, values, xi, method='linear', fill_value=float('nan')):
        """Interpolate unstructured data"""
        return hl.interpolate.griddata(points, values, xi, method=method, fill_value=fill_value)

    @staticmethod
    def splrep(x, y, w=None, xb=None, xe=None, k=3, s=None, t=None):
        """Spline representation"""
        return hl.interpolate.splrep(x, y, w=w, k=k, s=s, t=t)

    @staticmethod
    def splev(x, tck, der=0, ext=0):
        """Evaluate spline"""
        return hl.interpolate.splev(x, tck, der=der, ext=ext)


# scipy.fft compatibility
class fft:
    """SciPy FFT module compatibility"""

    @staticmethod
    def fft(x, n=None, axis=-1, norm=None):
        """1-D discrete Fourier Transform"""
        return hl.fft.fft(x, n=n, axis=axis, norm=norm)

    @staticmethod
    def ifft(x, n=None, axis=-1, norm=None):
        """1-D inverse discrete Fourier Transform"""
        return hl.fft.ifft(x, n=n, axis=axis, norm=norm)

    @staticmethod
    def fft2(x, s=None, axes=(-2, -1), norm=None):
        """2-D discrete Fourier Transform"""
        return hl.fft.fft2(x, s=s, axes=axes, norm=norm)

    @staticmethod
    def ifft2(x, s=None, axes=(-2, -1), norm=None):
        """2-D inverse discrete Fourier Transform"""
        return hl.fft.ifft2(x, s=s, axes=axes, norm=norm)

    @staticmethod
    def fftn(x, s=None, axes=None, norm=None):
        """N-D discrete Fourier Transform"""
        return hl.fft.fftn(x, s=s, axes=axes, norm=norm)

    @staticmethod
    def ifftn(x, s=None, axes=None, norm=None):
        """N-D inverse discrete Fourier Transform"""
        return hl.fft.ifftn(x, s=s, axes=axes, norm=norm)

    @staticmethod
    def rfft(x, n=None, axis=-1, norm=None):
        """Real FFT"""
        return hl.fft.rfft(x, n=n, axis=axis, norm=norm)

    @staticmethod
    def irfft(x, n=None, axis=-1, norm=None):
        """Inverse real FFT"""
        return hl.fft.irfft(x, n=n, axis=axis, norm=norm)

    @staticmethod
    def fftfreq(n, d=1.0):
        """FFT sample frequencies"""
        return hl.fft.fftfreq(n, d=d)


# scipy.sparse compatibility
class sparse:
    """SciPy sparse matrix module compatibility"""

    @staticmethod
    def csr_matrix(arg1, shape=None, dtype=None, copy=False):
        """Compressed Sparse Row matrix"""
        return hl.sparse.csr_matrix(arg1, shape=shape, dtype=dtype)

    @staticmethod
    def csc_matrix(arg1, shape=None, dtype=None, copy=False):
        """Compressed Sparse Column matrix"""
        return hl.sparse.csc_matrix(arg1, shape=shape, dtype=dtype)

    @staticmethod
    def coo_matrix(arg1, shape=None, dtype=None, copy=False):
        """Coordinate format sparse matrix"""
        return hl.sparse.coo_matrix(arg1, shape=shape, dtype=dtype)

    @staticmethod
    def eye(m, n=None, k=0, dtype=float, format=None):
        """Sparse identity matrix"""
        return hl.sparse.eye(m, n=n, k=k, dtype=dtype, format=format)

    @staticmethod
    def diags(diagonals, offsets=0, shape=None, format=None, dtype=None):
        """Sparse diagonal matrix"""
        return hl.sparse.diags(diagonals, offsets=offsets, shape=shape, format=format, dtype=dtype)


# scipy.signal compatibility
class signal:
    """SciPy signal processing module compatibility"""

    @staticmethod
    def convolve(in1, in2, mode='full', method='auto'):
        """Convolve two arrays"""
        return hl.signal.convolve(in1, in2, mode=mode, method=method)

    @staticmethod
    def correlate(in1, in2, mode='full', method='auto'):
        """Cross-correlate two arrays"""
        return hl.signal.correlate(in1, in2, mode=mode, method=method)

    @staticmethod
    def fftconvolve(in1, in2, mode='full', axes=None):
        """FFT-based convolution"""
        return hl.signal.fftconvolve(in1, in2, mode=mode, axes=axes)

    @staticmethod
    def butter(N, Wn, btype='low', analog=False, output='ba', fs=None):
        """Butterworth filter design"""
        return hl.signal.butter(N, Wn, btype=btype, analog=analog, output=output, fs=fs)

    @staticmethod
    def filtfilt(b, a, x, axis=-1, padtype='odd', padlen=None):
        """Zero-phase digital filtering"""
        return hl.signal.filtfilt(b, a, x, axis=axis, padtype=padtype, padlen=padlen)

    @staticmethod
    def welch(x, fs=1.0, window='hann', nperseg=None, noverlap=None):
        """Welch's method for power spectral density"""
        return hl.signal.welch(x, fs=fs, window=window, nperseg=nperseg, noverlap=noverlap)


# scipy.stats compatibility
class stats:
    """SciPy statistics module compatibility"""

    @staticmethod
    def norm(loc=0, scale=1):
        """Normal distribution"""
        return hl.stats.norm(loc=loc, scale=scale)

    @staticmethod
    def uniform(loc=0, scale=1):
        """Uniform distribution"""
        return hl.stats.uniform(loc=loc, scale=scale)

    @staticmethod
    def expon(loc=0, scale=1):
        """Exponential distribution"""
        return hl.stats.expon(loc=loc, scale=scale)

    @staticmethod
    def pearsonr(x, y):
        """Pearson correlation coefficient"""
        return hl.stats.pearsonr(x, y)

    @staticmethod
    def spearmanr(a, b=None, axis=0):
        """Spearman correlation coefficient"""
        return hl.stats.spearmanr(a, b=b, axis=axis)

    @staticmethod
    def ttest_ind(a, b, equal_var=True):
        """Independent t-test"""
        return hl.stats.ttest_ind(a, b, equal_var=equal_var)

    @staticmethod
    def kstest(rvs, cdf, args=(), N=20, alternative='two-sided', mode='auto'):
        """Kolmogorov-Smirnov test"""
        return hl.stats.kstest(rvs, cdf, args=args, alternative=alternative)


# Version info
__version__ = "1.11.0"  # Mimics SciPy version for compatibility


# Export all public APIs
__all__ = [
    'linalg', 'optimize', 'integrate', 'interpolate',
    'fft', 'sparse', 'signal', 'stats'
]
