cmake_minimum_required(VERSION 3.15)

# Model Zoo Library
set(MODEL_ZOO_SOURCES
    model_registry.cpp
    model_loader.cpp
    model_converter.cpp
    model_serving.cpp
    model_evaluation.cpp
    vision/vision_models.cpp
    nlp/nlp_models.cpp
    timeseries/timeseries_models.cpp
    gnn/gnn_models.cpp
    rl/rl_models.cpp
)

set(MODEL_ZOO_HEADERS
    model_registry.h
    model_loader.h
    model_converter.h
    model_serving.h
    model_evaluation.h
    vision/vision_models.h
    nlp/nlp_models.h
    timeseries/timeseries_models.h
    gnn/gnn_models.h
    rl/rl_models.h
)

add_library(hala_model_zoo STATIC ${MODEL_ZOO_SOURCES})

target_include_directories(hala_model_zoo
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/..
        ${CMAKE_CURRENT_SOURCE_DIR}
)

target_link_libraries(hala_model_zoo
    PUBLIC
        hala_core
)

# 安装
install(TARGETS hala_model_zoo
    ARCHIVE DESTINATION lib
    LIBRARY DESTINATION lib
)

install(FILES ${MODEL_ZOO_HEADERS}
    DESTINATION include/hala/model_zoo
)
