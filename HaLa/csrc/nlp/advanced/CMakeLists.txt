# HaLa NLP - Advanced NLP Tasks CMake Configuration

cmake_minimum_required(VERSION 3.15)

# 高级NLP任务库
add_library(hala_nlp_advanced INTERFACE)

target_include_directories(hala_nlp_advanced INTERFACE
    ${CMAKE_CURRENT_SOURCE_DIR}
)

# 头文件
set(ADVANCED_HEADERS
    ner.h
    extraction.h
)

# 安装头文件
install(FILES ${ADVANCED_HEADERS}
    DESTINATION include/hala/nlp/advanced
)
