set(hola_cv_sources
    features.h
    features.cpp
    tracker.h
    tracker.cpp
    segmentation.h
    segmentation.cpp
    descriptors.h
    descriptors.cpp
    morphology.h
    morphology.cpp
    contour.h
    contour.cpp
    feature_detect.h
    feature_detect.cpp
    pose_keypoints.h
    pose_keypoints.cpp
    ocr_region.h
    ocr_region.cpp
)

if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/mask_bridge.h AND
   EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/mask_bridge.cpp)
    list(APPEND hola_cv_sources
        mask_bridge.h
        mask_bridge.cpp
    )
endif()

add_library(hola_cv STATIC
    ${hola_cv_sources}
)

target_include_directories(hola_cv PUBLIC ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(hola_cv PUBLIC hola_core hola_algo hola_img hola_geo)
target_compile_features(hola_cv PUBLIC cxx_std_20)
