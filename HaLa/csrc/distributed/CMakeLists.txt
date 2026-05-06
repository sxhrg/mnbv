cmake_minimum_required(VERSION 3.15)

# Distributed Training Module
set(DISTRIBUTED_SOURCES
    backend.cpp
    mpi_backend.cpp
    nccl_backend.cpp
    gloo_backend.cpp
    parallel.cpp
    gradient_sync.cpp
    optimizer.cpp
    fault_tolerance.cpp
    performance.cpp
    trainer.cpp
)

set(DISTRIBUTED_HEADERS
    backend.h
    mpi_backend.h
    nccl_backend.h
    gloo_backend.h
    parallel.h
    gradient_sync.h
    optimizer.h
    fault_tolerance.h
    performance.h
    trainer.h
)

# Find MPI
find_package(MPI)
if(MPI_FOUND)
    include_directories(${MPI_INCLUDE_PATH})
    set(DISTRIBUTED_LIBS ${DISTRIBUTED_LIBS} ${MPI_LIBRARIES})
    add_definitions(-DHALA_USE_MPI)
endif()

# Find NCCL (for GPU support)
find_package(CUDA)
if(CUDA_FOUND)
    find_library(NCCL_LIBRARY nccl HINTS ${CUDA_TOOLKIT_ROOT_DIR}/lib64)
    if(NCCL_LIBRARY)
        include_directories(${CUDA_INCLUDE_DIRS})
        set(DISTRIBUTED_LIBS ${DISTRIBUTED_LIBS} ${NCCL_LIBRARY} ${CUDA_LIBRARIES})
        add_definitions(-DHALA_USE_NCCL)
    endif()
endif()

# Create distributed library
add_library(hala_distributed STATIC ${DISTRIBUTED_SOURCES})
target_link_libraries(hala_distributed ${DISTRIBUTED_LIBS})

# Install headers
install(FILES ${DISTRIBUTED_HEADERS} DESTINATION include/hala/distributed)
install(TARGETS hala_distributed DESTINATION lib)
