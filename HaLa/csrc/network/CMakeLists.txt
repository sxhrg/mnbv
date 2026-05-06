cmake_minimum_required(VERSION 3.15)

# Network module
set(NETWORK_SOURCES
    socket.cpp
    http.cpp
    websocket.cpp
    distributed.cpp
    rpc.cpp
    async_io.cpp
    serialization.cpp
)

set(NETWORK_HEADERS
    socket.hpp
    http.hpp
    websocket.hpp
    distributed.hpp
    rpc.hpp
    async_io.hpp
    serialization.hpp
)

# Create network library
add_library(hala_network STATIC ${NETWORK_SOURCES})

target_include_directories(hala_network PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_SOURCE_DIR}/include
)

# Platform-specific libraries
if(WIN32)
    target_link_libraries(hala_network PUBLIC ws2_32 mswsock)
else()
    target_link_libraries(hala_network PUBLIC pthread)
endif()

# Set C++ standard
target_compile_features(hala_network PUBLIC cxx_std_17)

# Compiler warnings
if(MSVC)
    target_compile_options(hala_network PRIVATE /W4)
else()
    target_compile_options(hala_network PRIVATE -Wall -Wextra -Wpedantic)
endif()

# Install targets
install(TARGETS hala_network
    ARCHIVE DESTINATION lib
    LIBRARY DESTINATION lib
    RUNTIME DESTINATION bin
)

install(FILES ${NETWORK_HEADERS}
    DESTINATION include/hala/network
)
