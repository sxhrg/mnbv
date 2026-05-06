cmake_minimum_required(VERSION 3.14)

# Medical AI模块
set(MEDICAL_AI_SOURCES
    medical_imaging.cpp
    disease_diagnosis.cpp
    genomics.cpp
    clinical_decision_support.cpp
    medical_applications.cpp
)

set(MEDICAL_AI_HEADERS
    medical_imaging.hpp
    disease_diagnosis.hpp
    genomics.hpp
    clinical_decision_support.hpp
    medical_applications.hpp
)

# 创建医疗AI库
add_library(hala_medical_ai STATIC ${MEDICAL_AI_SOURCES})

target_include_directories(hala_medical_ai PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}/..
)

# 链接依赖
target_link_libraries(hala_medical_ai PUBLIC
    hala_core
    hala_ml
    hala_image
    hala_nlp
)

# 设置编译选项
target_compile_features(hala_medical_ai PUBLIC cxx_std_17)

if(MSVC)
    target_compile_options(hala_medical_ai PRIVATE /W4)
else()
    target_compile_options(hala_medical_ai PRIVATE -Wall -Wextra -pedantic)
endif()

# 安装
install(TARGETS hala_medical_ai
    ARCHIVE DESTINATION lib
    LIBRARY DESTINATION lib
    RUNTIME DESTINATION bin
)

install(FILES ${MEDICAL_AI_HEADERS}
    DESTINATION include/hala/medical_ai
)
