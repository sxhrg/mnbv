# HaLa R Package
# R bindings for HaLa scientific computing library

#' @useDynLib hala_c
#' @importFrom Rcpp evalCpp
NULL

# Load shared library
.onLoad <- function(libname, pkgname) {
  library.dynam("hala_c", pkgname, libname)
  .Call("hala_c_init")
}

.onUnload <- function(libpath) {
  .Call("hala_c_finalize")
  library.dynam.unload("hala_c", libpath)
}

#' Get HaLa version
#'
#' @return Version string
#' @export
hala_version <- function() {
  .Call("hala_c_version")
}

#' Get SIMD instruction set name
#'
#' @return SIMD name string
#' @export
hala_simd_name <- function() {
  .Call("hala_c_simd_name")
}

# ══════════════════════════════════════════════════════════════════
#  Array Creation
# ══════════════════════════════════════════════════════════════════

#' Create HaLa array from R matrix/array
#'
#' @param data R matrix or array
#' @return HaLa array handle (external pointer)
#' @export
hala_array <- function(data) {
  if (!is.numeric(data) && !is.complex(data)) {
    stop("Data must be numeric or complex")
  }

  dims <- dim(data)
  if (is.null(dims)) {
    dims <- length(data)
  }

  dtype <- if (is.double(data)) {
    1L  # Float64
  } else if (is.integer(data)) {
    4L  # Int32
  } else if (is.complex(data)) {
    12L  # ComplexF64
  } else {
    stop("Unsupported data type")
  }

  .Call("hala_c_array_create", data, as.integer(dims), dtype)
}

#' Create array of zeros
#'
#' @param dims Dimensions
#' @param dtype Data type (default: "double")
#' @return HaLa array handle
#' @export
hala_zeros <- function(dims, dtype = "double") {
  dtype_code <- switch(dtype,
    "double" = 1L,
    "float" = 0L,
    "integer" = 4L,
    "int32" = 4L,
    "int64" = 5L,
    stop("Unknown dtype: ", dtype)
  )

  .Call("hala_c_array_zeros", as.integer(dims), dtype_code)
}

#' Create array of ones
#'
#' @param dims Dimensions
#' @param dtype Data type (default: "double")
#' @return HaLa array handle
#' @export
hala_ones <- function(dims, dtype = "double") {
  dtype_code <- switch(dtype,
    "double" = 1L,
    "float" = 0L,
    "integer" = 4L,
    "int32" = 4L,
    "int64" = 5L,
    stop("Unknown dtype: ", dtype)
  )

  .Call("hala_c_array_ones", as.integer(dims), dtype_code)
}

#' Create identity matrix
#'
#' @param n Matrix size
#' @param dtype Data type (default: "double")
#' @return HaLa array handle
#' @export
hala_eye <- function(n, dtype = "double") {
  dtype_code <- switch(dtype,
    "double" = 1L,
    "float" = 0L,
    stop("Unknown dtype: ", dtype)
  )

  .Call("hala_c_array_eye", as.integer(n), dtype_code)
}

#' Create array with evenly spaced values
#'
#' @param start Start value
#' @param stop Stop value
#' @param step Step size (default: 1)
#' @param dtype Data type (default: "double")
#' @return HaLa array handle
#' @export
hala_arange <- function(start, stop, step = 1, dtype = "double") {
  dtype_code <- switch(dtype,
    "double" = 1L,
    "float" = 0L,
    stop("Unknown dtype: ", dtype)
  )

  .Call("hala_c_array_arange", as.double(start), as.double(stop),
        as.double(step), dtype_code)
}

#' Create array with linearly spaced values
#'
#' @param start Start value
#' @param stop Stop value
#' @param num Number of samples (default: 50)
#' @param dtype Data type (default: "double")
#' @return HaLa array handle
#' @export
hala_linspace <- function(start, stop, num = 50, dtype = "double") {
  dtype_code <- switch(dtype,
    "double" = 1L,
    "float" = 0L,
    stop("Unknown dtype: ", dtype)
  )

  .Call("hala_c_array_linspace", as.double(start), as.double(stop),
        as.integer(num), dtype_code)
}

#' Convert HaLa array to R array
#'
#' @param arr HaLa array handle
#' @return R matrix or array
#' @export
hala_to_r <- function(arr) {
  .Call("hala_c_array_to_r", arr)
}

# ══════════════════════════════════════════════════════════════════
#  Array Operations
# ══════════════════════════════════════════════════════════════════

#' Copy array
#'
#' @param arr HaLa array handle
#' @return New HaLa array handle
#' @export
hala_copy <- function(arr) {
  .Call("hala_c_array_copy", arr)
}

#' Reshape array
#'
#' @param arr HaLa array handle
#' @param dims New dimensions
#' @return Reshaped HaLa array handle
#' @export
hala_reshape <- function(arr, dims) {
  .Call("hala_c_array_reshape", arr, as.integer(dims))
}

#' Transpose array
#'
#' @param arr HaLa array handle
#' @return Transposed HaLa array handle
#' @export
hala_transpose <- function(arr) {
  .Call("hala_c_array_transpose", arr, NULL)
}

#' Flatten array to 1D
#'
#' @param arr HaLa array handle
#' @return Flattened HaLa array handle
#' @export
hala_flatten <- function(arr) {
  .Call("hala_c_array_flatten", arr)
}

# ══════════════════════════════════════════════════════════════════
#  Arithmetic Operations
# ══════════════════════════════════════════════════════════════════

#' Add two arrays
#'
#' @param a First array
#' @param b Second array
#' @return Result array
#' @export
hala_add <- function(a, b) {
  .Call("hala_c_add", a, b)
}

#' Subtract two arrays
#'
#' @param a First array
#' @param b Second array
#' @return Result array
#' @export
hala_sub <- function(a, b) {
  .Call("hala_c_sub", a, b)
}

#' Multiply two arrays element-wise
#'
#' @param a First array
#' @param b Second array
#' @return Result array
#' @export
hala_mul <- function(a, b) {
  .Call("hala_c_mul", a, b)
}

#' Divide two arrays element-wise
#'
#' @param a First array
#' @param b Second array
#' @return Result array
#' @export
hala_div <- function(a, b) {
  .Call("hala_c_div", a, b)
}

#' Matrix multiplication
#'
#' @param a First matrix
#' @param b Second matrix
#' @return Result matrix
#' @export
hala_matmul <- function(a, b) {
  .Call("hala_c_matmul", a, b)
}

# ══════════════════════════════════════════════════════════════════
#  Unary Operations
# ══════════════════════════════════════════════════════════════════

#' Square root
#'
#' @param arr Array
#' @return Result array
#' @export
hala_sqrt <- function(arr) {
  .Call("hala_c_sqrt", arr)
}

#' Exponential
#'
#' @param arr Array
#' @return Result array
#' @export
hala_exp <- function(arr) {
  .Call("hala_c_exp", arr)
}

#' Natural logarithm
#'
#' @param arr Array
#' @return Result array
#' @export
hala_log <- function(arr) {
  .Call("hala_c_log", arr)
}

#' Sine
#'
#' @param arr Array
#' @return Result array
#' @export
hala_sin <- function(arr) {
  .Call("hala_c_sin", arr)
}

#' Cosine
#'
#' @param arr Array
#' @return Result array
#' @export
hala_cos <- function(arr) {
  .Call("hala_c_cos", arr)
}

# ══════════════════════════════════════════════════════════════════
#  Reduction Operations
# ══════════════════════════════════════════════════════════════════

#' Sum of all elements
#'
#' @param arr Array
#' @return Sum value
#' @export
hala_sum <- function(arr) {
  .Call("hala_c_sum_all", arr)
}

#' Mean of all elements
#'
#' @param arr Array
#' @return Mean value
#' @export
hala_mean <- function(arr) {
  .Call("hala_c_mean_all", arr)
}

#' Minimum of all elements
#'
#' @param arr Array
#' @return Minimum value
#' @export
hala_min <- function(arr) {
  .Call("hala_c_min_all", arr)
}

#' Maximum of all elements
#'
#' @param arr Array
#' @return Maximum value
#' @export
hala_max <- function(arr) {
  .Call("hala_c_max_all", arr)
}

# ══════════════════════════════════════════════════════════════════
#  Linear Algebra
# ══════════════════════════════════════════════════════════════════

#' Solve linear system Ax = b
#'
#' @param A Coefficient matrix
#' @param b Right-hand side vector
#' @return Solution vector x
#' @export
hala_solve <- function(A, b) {
  .Call("hala_c_solve", A, b)
}

#' Matrix inverse
#'
#' @param A Matrix
#' @return Inverse matrix
#' @export
hala_inv <- function(A) {
  .Call("hala_c_inv", A)
}

#' Matrix determinant
#'
#' @param A Matrix
#' @return Determinant value
#' @export
hala_det <- function(A) {
  .Call("hala_c_det", A)
}

#' Cholesky decomposition
#'
#' @param A Positive definite matrix
#' @return Lower triangular matrix L such that A = L * L^T
#' @export
hala_cholesky <- function(A) {
  .Call("hala_c_cholesky", A)
}

#' QR decomposition
#'
#' @param A Matrix
#' @return List with Q and R matrices
#' @export
hala_qr <- function(A) {
  result <- .Call("hala_c_qr", A)
  list(Q = result[[1]], R = result[[2]])
}

#' Singular value decomposition
#'
#' @param A Matrix
#' @return List with U, S, and Vt matrices
#' @export
hala_svd <- function(A) {
  result <- .Call("hala_c_svd", A)
  list(U = result[[1]], S = result[[2]], Vt = result[[3]])
}

#' Eigenvalue decomposition
#'
#' @param A Matrix
#' @return List with eigenvalues and eigenvectors
#' @export
hala_eig <- function(A) {
  result <- .Call("hala_c_eig", A)
  list(values = result[[1]], vectors = result[[2]])
}

#' Least squares solution
#'
#' @param A Coefficient matrix
#' @param b Right-hand side
#' @return Least squares solution
#' @export
hala_lstsq <- function(A, b) {
  .Call("hala_c_lstsq", A, b)
}

# ══════════════════════════════════════════════════════════════════
#  Memory Management
# ══════════════════════════════════════════════════════════════════

#' Get current memory usage
#'
#' @return Memory usage in bytes
#' @export
hala_memory_usage <- function() {
  .Call("hala_c_memory_usage")
}

#' Get peak memory usage
#'
#' @return Peak memory usage in bytes
#' @export
hala_peak_memory_usage <- function() {
  .Call("hala_c_peak_memory_usage")
}

#' Reset peak memory counter
#'
#' @export
hala_reset_peak_memory <- function() {
  invisible(.Call("hala_c_reset_peak_memory"))
}
