# HaLa NLP - Pretrained Models CMake Configuration

cmake_minimum_required(VERSION 3.15)

# 预训练模型库
add_library(hala_nlp_pretrained INTERFACE)

target_include_directories(hala_nlp_pretrained INTERFACE
    ${CMAKE_CURRENT_SOURCE_DIR}
)

# 头文件
set(PRETRAINED_HEADERS
    transformer.h
    bert.h
    gpt.h
    t5_electra.h
)

# 安装头文件
install(FILES ${PRETRAINED_HEADERS}
    DESTINATION include/hala/nlp/pretrained
)

# 如果需要实现文件，可以添加源文件
# set(PRETRAINED_SOURCES
#     transformer.cpp
#     bert.cpp
#     gpt.cpp
#     t5_electra.cpp
# )
#
# add_library(hala_nlp_pretrained_impl ${PRETRAINED_SOURCES})
# target_link_libraries(hala_nlp_pretrained_impl PUBLIC hala_core)
