# HaLa NLP - Dialogue System CMake Configuration

cmake_minimum_required(VERSION 3.15)

# 对话系统库
add_library(hala_nlp_dialogue INTERFACE)

target_include_directories(hala_nlp_dialogue INTERFACE
    ${CMAKE_CURRENT_SOURCE_DIR}
)

# 头文件
set(DIALOGUE_HEADERS
    dialogue_system.h
)

# 安装头文件
install(FILES ${DIALOGUE_HEADERS}
    DESTINATION include/hala/nlp/dialogue
)
