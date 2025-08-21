cmake_minimum_required(VERSION 3.10)
project(Asteroid_Game)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Set include and library directories
set(INCLUDE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/include")
set(LIB_DIR "${CMAKE_CURRENT_SOURCE_DIR}/lib")

# Include directories
include_directories(${INCLUDE_DIR})

# Source files
set(SOURCES
        src/main.cpp
        src/glad.c
)

# Add executable
add_executable(${PROJECT_NAME} ${SOURCES})

# Handle platform-specific settings
if(WIN32)
    # Windows settings
    target_link_libraries(${PROJECT_NAME}
            "${LIB_DIR}/glfw3.lib"
            opengl32
    )
elseif(APPLE)
    # macOS settings
    find_library(COCOA_LIBRARY Cocoa)
    find_library(OPENGL_LIBRARY OpenGL)
    find_library(IOKIT_LIBRARY IOKit)
    find_library(COREVIDEO_LIBRARY CoreVideo)

    target_link_libraries(${PROJECT_NAME}
            "${LIB_DIR}/libglfw3.a"
            ${COCOA_LIBRARY}
            ${OPENGL_LIBRARY}
            ${IOKIT_LIBRARY}
            ${COREVIDEO_LIBRARY}
    )
else()
    # Linux settings
    target_link_libraries(${PROJECT_NAME}
            "${LIB_DIR}/libglfw3.a"
            GL
            X11
            pthread
            dl
    )
endif()