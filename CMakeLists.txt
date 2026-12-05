cmake_minimum_required(VERSION 4.0)
project(InterestCalculator)

set(CMAKE_CXX_STANDARD 20)

# =====================================================
# GLFW
# =====================================================

include(FetchContent)

set(GLFW_BUILD_DOCS OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)

FetchContent_Declare(
        glfw
        GIT_REPOSITORY https://github.com/glfw/glfw.git
        GIT_TAG 3.4
        GIT_SHALLOW TRUE
)

FetchContent_MakeAvailable(glfw)

# =====================================================
# OpenGL
# =====================================================

find_package(OpenGL REQUIRED)

# =====================================================
# Dear ImGui
# =====================================================

set(IMGUI_DIR ${CMAKE_CURRENT_SOURCE_DIR}/ImGUI/imgui)

if(NOT EXISTS "${IMGUI_DIR}/imgui.cpp")
    message(FATAL_ERROR "Dear ImGui introuvable dans ${IMGUI_DIR}")
endif()

add_library(imgui STATIC

        # ImGui Core
        ${IMGUI_DIR}/imgui.cpp
        ${IMGUI_DIR}/imgui_draw.cpp
        ${IMGUI_DIR}/imgui_tables.cpp
        ${IMGUI_DIR}/imgui_widgets.cpp
        ${IMGUI_DIR}/imgui_demo.cpp

        # ImGui Backends
        ${IMGUI_DIR}/backends/imgui_impl_glfw.cpp
        ${IMGUI_DIR}/backends/imgui_impl_opengl3.cpp
)

target_include_directories(imgui PUBLIC
        ${IMGUI_DIR}
        ${IMGUI_DIR}/backends
)

target_link_libraries(imgui PUBLIC
        glfw
        OpenGL::GL
)

# =====================================================
# ImPlot
# =====================================================

FetchContent_Declare(
        implot
        GIT_REPOSITORY https://github.com/epezent/implot.git
        GIT_TAG v1.1
        GIT_SHALLOW TRUE
)

FetchContent_MakeAvailable(implot)

add_library(implot STATIC
        ${implot_SOURCE_DIR}/implot.cpp
        ${implot_SOURCE_DIR}/implot_items.cpp
)

target_include_directories(implot PUBLIC
        ${implot_SOURCE_DIR}
)

target_link_libraries(implot PUBLIC imgui)

# =====================================================
# Application
# =====================================================

add_executable(InterestCalculator
        interestCalculator.cpp
        Simulations/Invest.cpp
        Simulations/Pret.cpp
        Simulations/InvestAndPret.cpp
        WindowUtils/CreateWindow.cpp
        WindowUtils/InvestDashboard.cpp
)
target_link_libraries(InterestCalculator PRIVATE
        imgui
        implot
)