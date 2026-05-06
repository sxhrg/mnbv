add_library(hola_security STATIC
    hash.h hash.cpp
    permissions.h permissions.cpp
    runtime_policy.h runtime_policy.cpp
    audit.h audit.cpp
    integrity.h integrity.cpp
    sandbox.h sandbox.cpp
    crypto.h crypto.cpp
    signature.h signature.cpp
    secure_storage.h secure_storage.cpp
    permission_model.h permission_model.cpp
    log_sanitizer.h log_sanitizer.cpp
    offline_policy.h offline_policy.cpp
)
target_include_directories(hola_security PUBLIC ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(hola_security PUBLIC hola_core)
target_compile_features(hola_security PUBLIC cxx_std_20)
