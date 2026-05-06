cmake_minimum_required(VERSION 3.15)

# I/O模块
set(IO_SOURCES
    io_base.cpp
    hdf5_io.cpp
    netcdf_io.cpp
    text_formats.cpp
    compression.cpp
    binary_formats.cpp
    async_io.cpp
)

set(IO_HEADERS
    io_base.hpp
    hdf5_io.hpp
    netcdf_io.hpp
    text_formats.hpp
    compression.hpp
    binary_formats.hpp
    async_io.hpp
)

# 创建I/O库
add_library(hala_io STATIC ${IO_SOURCES})

target_include_directories(hala_io PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_SOURCE_DIR}/include
)

# 链接依赖库（可选）
# 如果系统安装了这些库，可以取消注释

# HDF5支持
# find_package(HDF5 COMPONENTS CXX)
# if(HDF5_FOUND)
#     target_link_libraries(hala_io PUBLIC ${HDF5_LIBRARIES})
#     target_include_directories(hala_io PUBLIC ${HDF5_INCLUDE_DIRS})
#     target_compile_definitions(hala_io PUBLIC HALA_HAS_HDF5)
# endif()

# NetCDF支持
# find_package(netCDF)
# if(netCDF_FOUND)
#     target_link_libraries(hala_io PUBLIC netCDF::netcdf)
#     target_compile_definitions(hala_io PUBLIC HALA_HAS_NETCDF)
# endif()

# 压缩库支持
# find_package(ZLIB)
# if(ZLIB_FOUND)
#     target_link_libraries(hala_io PUBLIC ZLIB::ZLIB)
#     target_compile_definitions(hala_io PUBLIC HALA_HAS_ZLIB)
# endif()

# find_package(zstd)
# if(zstd_FOUND)
#     target_link_libraries(hala_io PUBLIC zstd::libzstd_static)
#     target_compile_definitions(hala_io PUBLIC HALA_HAS_ZSTD)
# endif()

# find_package(lz4)
# if(lz4_FOUND)
#     target_link_libraries(hala_io PUBLIC lz4::lz4)
#     target_compile_definitions(hala_io PUBLIC HALA_HAS_LZ4)
# endif()

# Protocol Buffers支持
# find_package(Protobuf)
# if(Protobuf_FOUND)
#     target_link_libraries(hala_io PUBLIC protobuf::libprotobuf)
#     target_compile_definitions(hala_io PUBLIC HALA_HAS_PROTOBUF)
# endif()

# 线程支持
find_package(Threads REQUIRED)
target_link_libraries(hala_io PUBLIC Threads::Threads)

# 编译选项
target_compile_features(hala_io PUBLIC cxx_std_17)

if(MSVC)
    target_compile_options(hala_io PRIVATE /W4)
else()
    target_compile_options(hala_io PRIVATE -Wall -Wextra -Wpedantic)
endif()

# 安装
install(TARGETS hala_io
    ARCHIVE DESTINATION lib
    LIBRARY DESTINATION lib
    RUNTIME DESTINATION bin
)

install(FILES ${IO_HEADERS}
    DESTINATION include/hala/io
)

# 测试
if(BUILD_TESTING)
    add_subdirectory(tests)
endif()
