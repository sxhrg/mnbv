# HaLa NLP - Information Retrieval CMake Configuration

cmake_minimum_required(VERSION 3.15)

# 信息检索库
add_library(hala_nlp_retrieval_advanced INTERFACE)

target_include_directories(hala_nlp_retrieval_advanced INTERFACE
    ${CMAKE_CURRENT_SOURCE_DIR}
)

# 头文件
set(RETRIEVAL_ADVANCED_HEADERS
    information_retrieval.h
)

# 安装头文件
install(FILES ${RETRIEVAL_ADVANCED_HEADERS}
    DESTINATION include/hala/nlp/retrieval
)
