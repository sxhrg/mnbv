# Changelog

All notable changes to HaLa will be documented in this file.

The format is based on [Keep a Changelog](https://keepachangelog.com/en/1.0.0/),
and this project adheres to [Semantic Versioning](https://semver.org/spec/v2.0.0.html).

## [Unreleased]

### Added
- Complete CI/CD system with GitHub Actions
- Multi-platform build scripts (Linux, Windows, macOS)
- Automated testing and code coverage
- Static analysis integration (clang-tidy, cppcheck)
- Performance benchmark suite
- Sanitizer tests (AddressSanitizer, UndefinedBehaviorSanitizer, ThreadSanitizer)
- Python wheel packaging for multiple platforms
- Windows NSIS installer
- Automated release workflow
- PyPI publishing automation
- Comprehensive build documentation

### Changed
- Improved CMake configuration for better cross-platform support
- Enhanced build parallelization
- Optimized incremental compilation

## [0.2.0] - 2024-04-17

### Added
- C core engine (hala_core) with array operations
- C++ algorithm libraries (linalg, FFT, ODE, optimization)
- Rust workspace with 23 crates
- Zig GPU/parallel modules
- Python bindings via pybind11
- Legacy C domain modules
- Audio DSP kernels
- Shell workspace system
- Task scheduler
- Comprehensive test suite

### Changed
- Unified DLL architecture for Windows
- Improved memory pool management
- Enhanced SIMD support (AVX2/AVX512)

### Fixed
- Windows MinGW build stability
- Python artifact layout issues
- Cross-platform compatibility issues

## [0.1.0] - 2024-01-15

### Added
- Initial project structure
- Basic CMake build system
- Core array operations
- Linear algebra foundations
- FFT implementation
- Basic Python bindings

[Unreleased]: https://github.com/yourusername/hala/compare/v0.2.0...HEAD
[0.2.0]: https://github.com/yourusername/hala/compare/v0.1.0...v0.2.0
[0.1.0]: https://github.com/yourusername/hala/releases/tag/v0.1.0
