# HaLa NLP - Text Generation CMake Configuration

cmake_minimum_required(VERSION 3.15)

# 文本生成库
add_library(hala_nlp_generation INTERFACE)

target_include_directories(hala_nlp_generation INTERFACE
    ${CMAKE_CURRENT_SOURCE_DIR}
)

# 头文件
set(GENERATION_HEADERS
    text_generation.h
)

# 安装头文件
install(FILES ${GENERATION_HEADERS}
    DESTINATION include/hala/nlp/generation
)
