cmake_minimum_required(VERSION 3.15)

# NLG模块
add_library(hala_nlg STATIC
    nlg_core.cpp
    text_generation.cpp
    dialogue_generation.cpp
)

target_include_directories(hala_nlg PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}/..
)

target_link_libraries(hala_nlg PUBLIC
    hala_core
)

# 安装头文件
install(FILES
    nlg_core.h
    text_generation.h
    dialogue_generation.h
    summarization.h
    machine_translation.h
    creative_writing.h
    DESTINATION include/hala/nlg
)

# 安装库
install(TARGETS hala_nlg
    ARCHIVE DESTINATION lib
    LIBRARY DESTINATION lib
)
