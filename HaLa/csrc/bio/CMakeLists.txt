# HaLa Bioinformatics Module

cmake_minimum_required(VERSION 3.15)

# 序列分析模块
set(BIO_SEQUENCE_SOURCES
    sequence/fasta.c
    sequence/fastq.c
    sequence/kmer.c
    sequence/alignment.c
)

set(BIO_SEQUENCE_HEADERS
    sequence/fasta.h
    sequence/fastq.h
    sequence/kmer.h
    sequence/alignment.h
)

# 组学分析模块
set(BIO_OMICS_SOURCES
    omics/expression.c
    omics/diff_expr.c
    omics/clustering.c
)

set(BIO_OMICS_HEADERS
    omics/expression.h
    omics/diff_expr.h
    omics/clustering.h
)

# 系统生物学模块
set(BIO_SYSTEMS_SOURCES
    systems/network.c
)

set(BIO_SYSTEMS_HEADERS
    systems/network.h
)

# 医学影像模块
set(BIO_MEDICAL_SOURCES
    medical/dicom.c
    medical/segmentation.c
    medical/registration.c
    medical/reconstruction.c
)

set(BIO_MEDICAL_HEADERS
    medical/dicom.h
    medical/segmentation.h
    medical/registration.h
    medical/reconstruction.h
)

# 所有源文件
set(BIO_SOURCES
    ${BIO_SEQUENCE_SOURCES}
    ${BIO_OMICS_SOURCES}
    ${BIO_SYSTEMS_SOURCES}
    ${BIO_MEDICAL_SOURCES}
)

set(BIO_HEADERS
    bio_types.h
    ${BIO_SEQUENCE_HEADERS}
    ${BIO_OMICS_HEADERS}
    ${BIO_SYSTEMS_HEADERS}
    ${BIO_MEDICAL_HEADERS}
)

# 创建生物信息学库
add_library(hala_bio STATIC ${BIO_SOURCES})

target_include_directories(hala_bio PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}/..
)

# 链接数学库
target_link_libraries(hala_bio PUBLIC m)

# 编译选项
target_compile_options(hala_bio PRIVATE
    -Wall
    -Wextra
    -O3
    -march=native
)

# C11标准
set_target_properties(hala_bio PROPERTIES
    C_STANDARD 11
    C_STANDARD_REQUIRED ON
)

# 安装头文件
install(FILES ${BIO_HEADERS} DESTINATION include/hala/bio)
install(TARGETS hala_bio DESTINATION lib)

# 测试（可选）
if(BUILD_TESTING)
    enable_testing()
    # 添加测试
endif()
