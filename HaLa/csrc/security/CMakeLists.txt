cmake_minimum_required(VERSION 3.15)

# Security module
set(SECURITY_SOURCES
    security_common.cpp
    crypto/symmetric.cpp
    crypto/hash.cpp
    crypto/kdf.cpp
    crypto/asymmetric.cpp
    tls/tls.cpp
    auth/auth.cpp
    protection/protection.cpp
)

set(SECURITY_HEADERS
    security_common.hpp
    crypto/symmetric.hpp
    crypto/hash.hpp
    crypto/kdf.hpp
    crypto/asymmetric.hpp
    tls/tls.hpp
    auth/auth.hpp
    protection/protection.hpp
)

# Find OpenSSL
find_package(OpenSSL REQUIRED)

# Create security library
add_library(hala_security STATIC ${SECURITY_SOURCES})

target_include_directories(hala_security
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/..
        ${OPENSSL_INCLUDE_DIR}
)

target_link_libraries(hala_security
    PUBLIC
        OpenSSL::SSL
        OpenSSL::Crypto
)

# Compiler options
target_compile_features(hala_security PUBLIC cxx_std_17)

if(MSVC)
    target_compile_options(hala_security PRIVATE /W4)
else()
    target_compile_options(hala_security PRIVATE -Wall -Wextra -Wpedantic)
endif()

# Install
install(TARGETS hala_security
    ARCHIVE DESTINATION lib
    LIBRARY DESTINATION lib
)

install(FILES ${SECURITY_HEADERS}
    DESTINATION include/hala/security
)
