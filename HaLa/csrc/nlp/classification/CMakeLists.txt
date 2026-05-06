# HaLa NLP - Classification CMake Configuration

cmake_minimum_required(VERSION 3.15)

# 文本分类库
add_library(hala_nlp_classification INTERFACE)

target_include_directories(hala_nlp_classification INTERFACE
    ${CMAKE_CURRENT_SOURCE_DIR}
)

# 头文件
set(CLASSIFICATION_HEADERS
    text_classification.h
)

# 安装头文件
install(FILES ${CLASSIFICATION_HEADERS}
    DESTINATION include/hala/nlp/classification
)
