cmake_minimum_required(VERSION 3.15)
project(Boids LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(IncludePath ./include)
set(glfw ./external/glfw-3.4)
set(glad ./external/glad)
set(imgui ./external/imgui)

file(GLOB SOURCE ${glad}/src/gl.c ${imgui}/src/*.cpp)

add_subdirectory(external/glm)
add_subdirectory(external/stb_image)
if(WIN32 AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/test/CMakeLists.txt")
    add_subdirectory(test EXCLUDE_FROM_ALL)
endif()

add_library(BoidCore OBJECT ${SOURCE}
    src/bird.cpp src/funcThread.cpp src/info.cpp src/key.cpp
    src/mouse.cpp src/render.cpp src/timer.cpp)
add_executable(Boid src/main.cpp)
target_link_libraries(Boid PRIVATE BoidCore)
add_executable(BoidMotion EXCLUDE_FROM_ALL tests/motion.cpp)
target_link_libraries(BoidMotion PRIVATE BoidCore)

target_include_directories(BoidCore PUBLIC ${IncludePath} ${glad}/include ${imgui}/include)
if(WIN32 AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/${glfw}/bin/libglfw3.a")
    target_include_directories(BoidCore PUBLIC ${glfw}/include)
    target_link_libraries(BoidCore PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/${glfw}/bin/libglfw3.a")
else()
    find_package(glfw3 3.4 CONFIG QUIET)
    if(NOT TARGET glfw)
        include(FetchContent)
        if(POLICY CMP0135)
            cmake_policy(SET CMP0135 NEW)
        endif()
        set(GLFW_BUILD_DOCS OFF)
        set(GLFW_BUILD_EXAMPLES OFF)
        set(GLFW_BUILD_TESTS OFF)
        set(GLFW_INSTALL OFF)
        FetchContent_Declare(glfw
            URL https://codeload.github.com/glfw/glfw/zip/refs/tags/3.4
            URL_HASH SHA256=a133ddc3d3c66143eba9035621db8e0bcf34dba1ee9514a9e23e96afd39fd57a)
        FetchContent_MakeAvailable(glfw)
    endif()
    target_link_libraries(BoidCore PUBLIC glfw)
endif()
target_link_libraries(BoidCore PUBLIC glm stb_image)

configure_file(bin/config.json config.json COPYONLY)
foreach(shader boids.vs boids.fs)
    configure_file(shader/${shader} shader/${shader} COPYONLY)
endforeach()

# Use the compiler's own runtime, never a same-named DLL from PATH.
if(MINGW AND CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
    get_filename_component(toolchain_bin "${CMAKE_CXX_COMPILER}" DIRECTORY)
    foreach(dll libgcc_s_seh-1.dll libstdc++-6.dll libwinpthread-1.dll)
        configure_file("${toolchain_bin}/${dll}" "${dll}" COPYONLY)
        install(FILES "${toolchain_bin}/${dll}" DESTINATION .)
    endforeach()
endif()
