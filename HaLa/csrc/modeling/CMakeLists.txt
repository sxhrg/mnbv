cmake_minimum_required(VERSION 3.15)

# Modeling library
set(MODELING_SOURCES
    modeling.cpp
    language/model_parser.cpp
    components/mechanical.cpp
    components/electrical.cpp
    components/thermal.cpp
    components/fluid.cpp
    simulation/simulation_engine.cpp
    digital_twin/digital_twin.cpp
    multiphysics/multiphysics.cpp
)

set(MODELING_HEADERS
    modeling.h
    language/model_parser.h
    components/mechanical.h
    components/electrical.h
    components/thermal.h
    components/fluid.h
    simulation/simulation_engine.h
    digital_twin/digital_twin.h
    multiphysics/multiphysics.h
)

add_library(hala_modeling STATIC ${MODELING_SOURCES})

target_include_directories(hala_modeling PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/..
)

target_link_libraries(hala_modeling
    hala_core
    hala_ode
    hala_optim
)

# Install headers
install(FILES ${MODELING_HEADERS} DESTINATION include/hala/modeling)

# Install library
install(TARGETS hala_modeling
    ARCHIVE DESTINATION lib
    LIBRARY DESTINATION lib
)
