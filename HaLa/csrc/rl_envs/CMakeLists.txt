cmake_minimum_required(VERSION 3.10)
project(hala_rl_envs C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)

# Compiler flags
if(MSVC)
    add_compile_options(/W4)
else()
    add_compile_options(-Wall -Wextra -O3)
endif()

# Include directories
include_directories(${CMAKE_CURRENT_SOURCE_DIR})

# Source files
set(CORE_SOURCES
    core/env_base.c
    core/env_wrappers.c
)

set(CLASSIC_SOURCES
    classic/cartpole.c
    classic/mountaincar.c
    classic/pendulum.c
    classic/acrobot.c
    classic/lunarlander.c
)

set(ROBOTICS_SOURCES
    robotics/reacher.c
    robotics/pusher.c
    robotics/humanoid.c
)

set(ATARI_SOURCES
    atari/pong.c
    atari/breakout.c
)

set(MULTI_AGENT_SOURCES
    multi_agent/cooperative_navigation.c
)

set(REGISTRY_SOURCES
    env_registry.c
)

# Library
add_library(hala_rl_envs STATIC
    ${CORE_SOURCES}
    ${CLASSIC_SOURCES}
    ${ROBOTICS_SOURCES}
    ${ATARI_SOURCES}
    ${MULTI_AGENT_SOURCES}
    ${REGISTRY_SOURCES}
)

# Link math library on Unix
if(UNIX)
    target_link_libraries(hala_rl_envs m)
endif()

# Install
install(TARGETS hala_rl_envs
    ARCHIVE DESTINATION lib
    LIBRARY DESTINATION lib
)

install(FILES hala_rl_envs.h DESTINATION include)
install(DIRECTORY core/ DESTINATION include/rl_envs/core FILES_MATCHING PATTERN "*.h")
install(DIRECTORY classic/ DESTINATION include/rl_envs/classic FILES_MATCHING PATTERN "*.h")
install(DIRECTORY robotics/ DESTINATION include/rl_envs/robotics FILES_MATCHING PATTERN "*.h")
install(DIRECTORY atari/ DESTINATION include/rl_envs/atari FILES_MATCHING PATTERN "*.h")
install(DIRECTORY multi_agent/ DESTINATION include/rl_envs/multi_agent FILES_MATCHING PATTERN "*.h")

# Examples
add_executable(test_cartpole examples/test_cartpole.c)
target_link_libraries(test_cartpole hala_rl_envs)

add_executable(test_reacher examples/test_reacher.c)
target_link_libraries(test_reacher hala_rl_envs)

add_executable(test_pong examples/test_pong.c)
target_link_libraries(test_pong hala_rl_envs)

add_executable(test_multi_agent examples/test_multi_agent.c)
target_link_libraries(test_multi_agent hala_rl_envs)
