cmake_minimum_required(VERSION 3.15)

# 数据集模块
add_library(hala_datasets INTERFACE)

target_include_directories(hala_datasets INTERFACE
    ${CMAKE_CURRENT_SOURCE_DIR}
)

# 查找依赖库
find_package(CURL REQUIRED)
find_package(OpenSSL REQUIRED)
find_package(HDF5 COMPONENTS CXX REQUIRED)

target_link_libraries(hala_datasets INTERFACE
    CURL::libcurl
    OpenSSL::SSL
    OpenSSL::Crypto
    ${HDF5_CXX_LIBRARIES}
)

target_include_directories(hala_datasets INTERFACE
    ${HDF5_INCLUDE_DIRS}
)

# 编译选项
target_compile_features(hala_datasets INTERFACE cxx_std_20)

# 测试可执行文件
if(BUILD_TESTS)
    add_executable(test_datasets test_datasets.cpp)

    target_link_libraries(test_datasets
        hala_datasets
        hala_core
    )

    # 添加测试
    add_test(NAME DatasetTests COMMAND test_datasets)

    # 设置测试属性
    set_tests_properties(DatasetTests PROPERTIES
        TIMEOUT 300
        LABELS "datasets"
    )
endif()

# 安装头文件
install(FILES
    dataset_base.h
    dataset_loader.h
    dataset_cache.h
    preprocessing.h
    augmentation.h
    splitter.h
    io.h
    standard_datasets.h
    DESTINATION include/hala/datasets
)
