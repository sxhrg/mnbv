// hola/gpu/device_caps.cpp - GPU device capability query
#include "hola/gpu/device_caps.h"
#include "hola/simd/cpu_info.h"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <sstream>

#ifdef _WIN32
#include <windows.h>
#endif

namespace hola {

namespace {

GpuDeviceInfo::Tier tier_from_vram(u64 vram_bytes) {
    constexpr u64 kGiB = 1024ULL * 1024ULL * 1024ULL;
    if (vram_bytes >= 16 * kGiB) return GpuDeviceInfo::Tier::Ultra;
    if (vram_bytes >= 8 * kGiB) return GpuDeviceInfo::Tier::High;
    if (vram_bytes >= 4 * kGiB) return GpuDeviceInfo::Tier::Standard;
    if (vram_bytes >= 1 * kGiB) return GpuDeviceInfo::Tier::Basic;
    return GpuDeviceInfo::Tier::Unsupported;
}

} // namespace

// ============================================================
// CPU fallback device
// ============================================================

GpuDeviceInfo get_cpu_device() {
    GpuDeviceInfo info;
    info.name = "CPU Fallback";
    info.backend = GpuBackend::None;
    info.api = "CPU";

    auto& cpu = simd::detect_cpu();
    info.vendor = cpu.vendor;
    if (!cpu.brand.empty()) {
        info.name = cpu.brand;
    }

    // Estimate shared memory from OS
#ifdef _WIN32
    MEMORYSTATUSEX mem_status{};
    mem_status.dwLength = sizeof(mem_status);
    if (GlobalMemoryStatusEx(&mem_status)) {
        info.shared_memory_bytes = static_cast<u64>(mem_status.ullTotalPhys);
    }
#endif

    // Capabilities based on SIMD detection
    info.supports_compute = true;
    info.supports_f16 = cpu.f16c;
    info.supports_f64 = true;
    info.supports_int64_atomics = true;
    info.supports_bc_compression = false;
    info.supports_astc_compression = false;

    info.max_texture_size = 16384;
    info.max_compute_work_group_size = 1;
    info.max_compute_work_groups = cpu.logical_cores > 0 ? cpu.logical_cores : 1;

    info.compute_units = cpu.logical_cores > 0 ? cpu.logical_cores : 1;

    // Rough TFLOPS estimate: cores * clock * ops_per_cycle
    // AVX2 = 16 SP FLOP/cycle, AVX512 = 32 SP FLOP/cycle, SSE2 = 8
    f64 ops_per_cycle = 4.0;
    if (cpu.avx512f) ops_per_cycle = 32.0;
    else if (cpu.avx2 && cpu.fma) ops_per_cycle = 32.0;
    else if (cpu.avx2) ops_per_cycle = 16.0;
    else if (cpu.avx) ops_per_cycle = 8.0;
    else if (cpu.sse2) ops_per_cycle = 8.0;

    // We don't know clock speed from CPUID alone; use a conservative estimate
    info.clock_mhz = 3000; // assume ~3 GHz
    info.estimated_tflops = static_cast<f64>(info.compute_units) * info.clock_mhz * 1e6 * ops_per_cycle / 1e12;

    // Tier based on SIMD level
    if (cpu.avx512f) info.tier = GpuDeviceInfo::Tier::Standard;
    else if (cpu.avx2) info.tier = GpuDeviceInfo::Tier::Basic;
    else info.tier = GpuDeviceInfo::Tier::Unsupported;

    return info;
}

// ============================================================
// Enumerate devices
// ============================================================

Result<std::vector<GpuDeviceInfo>> enumerate_devices() {
    std::vector<GpuDeviceInfo> devices;

    // Always include CPU fallback
    devices.push_back(get_cpu_device());

    // On Windows, try DXGI enumeration via LoadLibrary to avoid hard link dependency
#ifdef _WIN32
    {
        using CreateDXGIFactory1Fn = HRESULT(WINAPI*)(REFIID, void**);
        HMODULE dxgi_dll = LoadLibraryA("dxgi.dll");
        if (dxgi_dll) {
            auto create_factory = reinterpret_cast<CreateDXGIFactory1Fn>(
                GetProcAddress(dxgi_dll, "CreateDXGIFactory1"));
            if (create_factory) {
                // IDXGIFactory1 IID: {770aae78-f26f-4dba-a829-253c83d1b387}
                static const GUID IID_IDXGIFactory1 =
                    {0x770aae78, 0xf26f, 0x4dba, {0xa8, 0x29, 0x25, 0x3c, 0x83, 0xd1, 0xb3, 0x87}};

                struct IDXGIAdapter1;
                struct IDXGIFactory1;

                // We use raw COM pointers via void* to avoid including dxgi.h
                void* factory_ptr = nullptr;
                HRESULT hr = create_factory(IID_IDXGIFactory1, &factory_ptr);
                if (SUCCEEDED(hr) && factory_ptr) {
                    // Use vtable offsets to call EnumAdapters1
                    // IDXGIFactory1 vtable: [QueryInterface, AddRef, Release, ..., EnumAdapters1(index=7)]
                    struct VTable {
                        void* methods[8];
                    };
                    auto vtable = *reinterpret_cast<VTable**>(factory_ptr);

                    using EnumAdapters1Fn = HRESULT(WINAPI*)(void*, UINT, void**);
                    auto enum_adapters = reinterpret_cast<EnumAdapters1Fn>(vtable->methods[7]);

                    for (UINT i = 0; ; ++i) {
                        void* adapter_ptr = nullptr;
                        hr = enum_adapters(factory_ptr, i, &adapter_ptr);
                        if (FAILED(hr) || !adapter_ptr) break;

                        // IDXGIAdapter1::GetDesc1 is at vtable index 8
                        struct AdapterVTable {
                            void* methods[9];
                        };
                        auto adapter_vt = *reinterpret_cast<AdapterVTable**>(adapter_ptr);

                        // DXGI_ADAPTER_DESC1 structure (manually defined)
                        struct DXGI_ADAPTER_DESC1_Manual {
                            wchar_t Description[128];
                            UINT VendorId;
                            UINT DeviceId;
                            UINT SubSysId;
                            UINT Revision;
                            SIZE_T DedicatedVideoMemory;
                            SIZE_T DedicatedSystemMemory;
                            SIZE_T SharedSystemMemory;
                            LUID AdapterLuid;
                            UINT Flags;
                        };

                        using GetDesc1Fn = HRESULT(WINAPI*)(void*, DXGI_ADAPTER_DESC1_Manual*);
                        auto get_desc = reinterpret_cast<GetDesc1Fn>(adapter_vt->methods[8]);

                        DXGI_ADAPTER_DESC1_Manual desc{};
                        hr = get_desc(adapter_ptr, &desc);
                        if (SUCCEEDED(hr)) {
                            // Skip software adapters (Flags & DXGI_ADAPTER_FLAG_SOFTWARE == 2)
                            if (!(desc.Flags & 2) && desc.DedicatedVideoMemory > 0) {
                                GpuDeviceInfo gpu_info;

                                // Convert wide string to narrow
                                char name_buf[256] = {};
                                WideCharToMultiByte(CP_UTF8, 0, desc.Description, -1,
                                                    name_buf, sizeof(name_buf), nullptr, nullptr);
                                gpu_info.name = name_buf;
                                gpu_info.backend = GpuBackend::D3D12;
                                gpu_info.api = "D3D12";
                                gpu_info.vram_bytes = static_cast<u64>(desc.DedicatedVideoMemory);
                                gpu_info.shared_memory_bytes = static_cast<u64>(desc.SharedSystemMemory);

                                // Vendor identification
                                switch (desc.VendorId) {
                                    case 0x10DE: gpu_info.vendor = "NVIDIA"; break;
                                    case 0x1002: gpu_info.vendor = "AMD"; break;
                                    case 0x8086: gpu_info.vendor = "Intel"; break;
                                    case 0x106B: gpu_info.vendor = "Apple"; break;
                                    default:     gpu_info.vendor = "Unknown"; break;
                                }

                                gpu_info.supports_compute = true;
                                gpu_info.max_texture_size = 16384;
                                gpu_info.max_compute_work_group_size = 1024;
                                gpu_info.max_compute_work_groups = 65535;
                                gpu_info.supports_bc_compression = true;
                                gpu_info.supports_f16 = true;
                                gpu_info.tier = tier_from_vram(gpu_info.vram_bytes);

                                devices.push_back(std::move(gpu_info));
                            }
                        }

                        // Release adapter
                        using ReleaseFn = ULONG(WINAPI*)(void*);
                        auto release = reinterpret_cast<ReleaseFn>(adapter_vt->methods[2]);
                        release(adapter_ptr);
                    }

                    // Release factory
                    auto factory_vt = *reinterpret_cast<VTable**>(factory_ptr);
                    using ReleaseFn = ULONG(WINAPI*)(void*);
                    auto release = reinterpret_cast<ReleaseFn>(factory_vt->methods[2]);
                    release(factory_ptr);
                }
            }
            FreeLibrary(dxgi_dll);
        }
    }
#endif

    return devices;
}

// ============================================================
// Best device selection
// ============================================================

Result<GpuDeviceInfo> get_best_device() {
    auto result = enumerate_devices();
    if (!result.ok()) return result.error();

    auto& devices = result.value();
    if (devices.empty()) {
        return Status::not_found("No GPU devices found", "gpu");
    }

    // Return first non-CPU device, or CPU fallback
    for (auto& dev : devices) {
        if (dev.api != "CPU") return dev;
    }
    return devices.front();
}

// ============================================================
// GPU availability check
// ============================================================

bool is_gpu_available() {
    auto result = enumerate_devices();
    if (!result.ok()) return false;
    for (auto& dev : result.value()) {
        if (dev.api != "CPU") return true;
    }
    return false;
}

// ============================================================
// Format VRAM for display
// ============================================================

std::string format_vram(i64 bytes) {
    if (bytes <= 0) return "0 B";

    constexpr i64 KB = 1024;
    constexpr i64 MB = 1024 * KB;
    constexpr i64 GB = 1024 * MB;
    constexpr i64 TB = 1024 * GB;

    char buf[64];
    if (bytes >= TB) {
        std::snprintf(buf, sizeof(buf), "%.1f TB", static_cast<f64>(bytes) / TB);
    } else if (bytes >= GB) {
        std::snprintf(buf, sizeof(buf), "%.1f GB", static_cast<f64>(bytes) / GB);
    } else if (bytes >= MB) {
        std::snprintf(buf, sizeof(buf), "%.0f MB", static_cast<f64>(bytes) / MB);
    } else if (bytes >= KB) {
        std::snprintf(buf, sizeof(buf), "%.0f KB", static_cast<f64>(bytes) / KB);
    } else {
        std::snprintf(buf, sizeof(buf), "%lld B", static_cast<long long>(bytes));
    }
    return buf;
}

} // namespace hola
