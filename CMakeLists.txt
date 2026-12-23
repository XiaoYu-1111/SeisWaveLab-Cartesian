# ==========================================
# 1. 基础环境配置 (必须在 project 之前)
# ==========================================
cmake_minimum_required(VERSION 3.26) # native CUDA architectures and resource synchronization

# 直接在 VS 中打开本目录时，也使用外层 out 存放编译产物。
include("${CMAKE_CURRENT_LIST_DIR}/cmake/BuildLayout.cmake")

# [核心修复] 针对 MSVC + Ninja 环境下的 NVCC 路径转义 Bug
if(POLICY CMP0141)
    cmake_policy(SET CMP0141 NEW)
endif()
set(CMAKE_MSVC_DEBUG_INFORMATION_FORMAT Embedded) # 强制 /Z7 嵌入调试信息
set(CMAKE_CUDA_COMPILE_OPTIONS_MSVC_PDB_OUTPUT_PATH "" CACHE STRING "" FORCE) # 彻底禁用 -Fd 参数

# Respect a caller-selected architecture list; local builds default to the installed GPU.
if(NOT DEFINED CMAKE_CUDA_ARCHITECTURES)
    set(CMAKE_CUDA_ARCHITECTURES native CACHE STRING "CUDA architectures for SeisWave Lab")
endif()

set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/VERSION")
file(STRINGS "${CMAKE_CURRENT_SOURCE_DIR}/VERSION" SEISWAVE_VERSION LIMIT_COUNT 1)
if(NOT SEISWAVE_VERSION MATCHES "^[0-9]+[.][0-9]+[.][0-9]+$")
    message(FATAL_ERROR "VERSION must be major.minor.patch")
endif()
project(SeisWaveLab_Cartesian VERSION ${SEISWAVE_VERSION} LANGUAGES CXX C CUDA)
include("${CMAKE_CURRENT_LIST_DIR}/cmake/MsvcDependencies.cmake")
# Use the native SDK finder; CUDA language detection alone does not create CUDA:: library targets.
find_package(CUDAToolkit REQUIRED MODULE)
if(NOT TARGET CUDA::cudart)
    # Some locally edited toolchains intercept find_package without forwarding it.
    # Recover through the installed CMake module, without modifying the user's shared toolchain.
    message(WARNING "The toolchain did not create the CUDA library targets. Loading CMake's native FindCUDAToolkit module directly.")
    set(CUDAToolkit_FIND_REQUIRED TRUE)
    include("${CMAKE_ROOT}/Modules/FindCUDAToolkit.cmake")
    unset(CUDAToolkit_FIND_REQUIRED)
endif()
if(NOT TARGET CUDA::cudart)
    message(FATAL_ERROR "CUDA Toolkit discovery did not provide CUDA::cudart. Check CUDAToolkit_ROOT and the selected toolchain.")
endif()
option(SEISSIM_BUILD_SOLVER_TESTS "Build 2D record and CUDA solver regression checks" OFF)
enable_testing()
find_package(OpenMP REQUIRED COMPONENTS CXX)
if(NOT TARGET OpenMP::OpenMP_CXX)
    set(OpenMP_FIND_COMPONENTS CXX)
    include("${CMAKE_ROOT}/Modules/FindOpenMP.cmake")
endif()

set(TARGET_NAME "SeisWaveLab")

# Public product metadata has one version source; generated files stay in the outer build tree.
configure_file("include/SeisCommon/AppInfo.h.in" "${CMAKE_CURRENT_BINARY_DIR}/generated/AppInfo.h" @ONLY)
if(WIN32)
    enable_language(RC)
    configure_file("resources/SeisWaveLab.rc.in" "${CMAKE_CURRENT_BINARY_DIR}/generated/SeisWaveLab.rc" @ONLY)
    set_source_files_properties("${CMAKE_CURRENT_BINARY_DIR}/generated/SeisWaveLab.rc" PROPERTIES
        OBJECT_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/resources/icons/SeisWaveLab.ico")
endif()

# ==========================================
# 2. External dependencies (caller-configurable, legacy layout retained as a default)
# ==========================================
set(LIB_ROOT "D:/CPP_lib" CACHE PATH "Root containing the external OpenGL dependencies")
set(OPENGL_ROOT "${LIB_ROOT}/OpenGL")
set(SEISWAVE_GLM_ROOT "${OPENGL_ROOT}/glm-master/glm-master" CACHE PATH "Directory containing glm/glm.hpp")
set(SEISWAVE_GLEW_ROOT "${OPENGL_ROOT}/glew-2.1.0-win32/glew-2.1.0" CACHE PATH "GLEW Windows SDK directory")
set(SEISWAVE_GLFW_ROOT "${OPENGL_ROOT}/glfw-3.4.bin.WIN64/glfw-3.4.bin.WIN64" CACHE PATH "GLFW Windows SDK directory")
foreach(seisWaveHeader IN ITEMS "${SEISWAVE_GLM_ROOT}/glm/glm.hpp" "${SEISWAVE_GLEW_ROOT}/include/GL/glew.h" "${SEISWAVE_GLFW_ROOT}/include/GLFW/glfw3.h")
    if(NOT EXISTS "${seisWaveHeader}")
        message(FATAL_ERROR "Missing dependency: ${seisWaveHeader}. Set LIB_ROOT or SEISWAVE_GLM_ROOT / SEISWAVE_GLEW_ROOT / SEISWAVE_GLFW_ROOT.")
    endif()
endforeach()

# ==========================================
# 3. 收集源文件
# ==========================================
# 主程序和工作区测试共用图形库。
file(GLOB IMGUI_SOURCES CONFIGURE_DEPENDS "third_party/imgui/*.cpp" "third_party/implot/*.cpp")
add_library(SeisGui STATIC ${IMGUI_SOURCES})
target_include_directories(SeisGui PUBLIC third_party/imgui third_party/implot PRIVATE "${SEISWAVE_GLFW_ROOT}/include")
target_compile_features(SeisGui PRIVATE cxx_std_20)
target_compile_options(SeisGui PRIVATE /utf-8)

# 项目主源文件
set(PROJECT_SRCS "src/common/SeisWaveLab.cpp" "src/common/DocumentationCapture3D.h")

# STB Image (仅头文件)
set(STB_SRCS "third_party/stb/stb_image_write.h")

# ==========================================
# 4. 创建可执行文件
# ==========================================
add_executable(${TARGET_NAME}
    ${STB_SRCS}
    ${PROJECT_SRCS}
    "include/SeisCommon/Common.h" "include/SeisCommon/AppShortcuts.h"
    "include/SeisCommon/ResourcePaths.h"
    "src/common/ResourcePaths.cpp"
    "src/common/SeismicIO.cpp"
    "include/SeisCommon/TraceProcessing.h" "include/Seis2D/SeismicViewer2D.h" "include/SeisCommon/WavePalettes.h" "include/SeisCommon/RecordVisuals.h"
    "src/two_d/Simulation2D.cpp" "src/two_d/RecordData2D.cpp" "src/two_d/RecordViewer2D.cpp" "src/two_d/ShotExport2D.cpp" "include/Seis2D/ShotExport2D.h" "include/Seis2D/ExternalDomain2D.h"
    "src/two_d/State2D.inc" "src/two_d/Material2D.inc" "src/two_d/Canvas2D.inc" "src/two_d/Numerics2D.inc" "src/two_d/ModelPresets2D.inc" "src/two_d/ModelIo2D.inc"
    "src/two_d/Acquisition2D.inc" "src/two_d/Workflow2D.inc" "src/two_d/Workspace2D.inc" "src/two_d/DockWorkspace2D.inc" "src/two_d/ExportPanel2D.inc" "src/two_d/ParameterGroups2D.inc" "src/two_d/ParameterPanel2D.inc" "src/two_d/Performance2D.inc")
source_group("Seis2D\\Core" FILES "src/two_d/Simulation2D.cpp" "src/two_d/State2D.inc" "src/two_d/Numerics2D.inc" "src/two_d/Material2D.inc" "src/two_d/ModelPresets2D.inc" "src/two_d/Workflow2D.inc")
source_group("Seis2D\\IO" FILES "src/two_d/ModelIo2D.inc" "src/two_d/Acquisition2D.inc" "src/two_d/RecordData2D.cpp" "src/two_d/ShotExport2D.cpp" "src/two_d/ExportPanel2D.inc")
source_group("Seis2D\\UI" FILES "src/two_d/Workspace2D.inc" "src/two_d/Canvas2D.inc" "src/two_d/RecordViewer2D.cpp" "include/Seis2D/SeismicViewer2D.h" "src/two_d/DockWorkspace2D.inc")
if(WIN32)
    target_sources(${TARGET_NAME} PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/generated/SeisWaveLab.rc")
    target_link_libraries(${TARGET_NAME} PRIVATE bcrypt.lib ole32.lib uuid.lib comdlg32.lib)
endif()

# ==========================================
# 5. 编译选项与标准设置
# ==========================================
set_target_properties(${TARGET_NAME} PROPERTIES
    OUTPUT_NAME "SeisWaveLab_Cartesian"
    CXX_STANDARD 20
    CXX_STANDARD_REQUIRED ON
    CUDA_STANDARD 17
    CUDA_RUNTIME_LIBRARY Shared
    MSVC_DEBUG_INFORMATION_FORMAT Embedded
)

# 分发文件的调试目录只保留符号文件名。
if (MSVC)
    target_link_options(${TARGET_NAME} PRIVATE "/PDBALTPATH:%_PDB%")
    target_compile_options(${TARGET_NAME} PRIVATE
        $<$<COMPILE_LANGUAGE:CXX>:/FS>
        $<$<COMPILE_LANGUAGE:CXX>:/utf-8>
    )
endif()

# 两个维度的着色器分开部署，字体由系统提供。
set(SHADER_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/shaders")
file(GLOB_RECURSE RESOURCE_FILES CONFIGURE_DEPENDS "${SHADER_ROOT}/*")
set(APP_ICON "${CMAKE_CURRENT_SOURCE_DIR}/resources/icons/SeisWaveLab.png")
add_custom_command(TARGET ${TARGET_NAME} POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory_if_different "${SHADER_ROOT}/two_d" "$<TARGET_FILE_DIR:${TARGET_NAME}>/resource_CUDA_V1/shader"
    COMMAND ${CMAKE_COMMAND} -E copy_directory_if_different "${SHADER_ROOT}/three_d" "$<TARGET_FILE_DIR:${TARGET_NAME}>/resource_Seis3D"
    COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:${TARGET_NAME}>/resource_CUDA_V1/images"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different "${APP_ICON}" "$<TARGET_FILE_DIR:${TARGET_NAME}>/resource_CUDA_V1/images/icon_Seis.png"
    VERBATIM)
set_property(TARGET ${TARGET_NAME} APPEND PROPERTY LINK_DEPENDS ${RESOURCE_FILES} "${APP_ICON}")

# ==========================================
# 7. 配置头文件路径 (Include)
# ==========================================
target_include_directories(${TARGET_NAME} PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/include/SeisCommon"
    "${CMAKE_CURRENT_SOURCE_DIR}/include/Seis2D"
    "${CMAKE_CURRENT_SOURCE_DIR}/include/Seis3D"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/two_d"
    "${CMAKE_CURRENT_SOURCE_DIR}/third_party/imgui"
    "${CMAKE_CURRENT_SOURCE_DIR}/third_party/implot"
    "${CMAKE_CURRENT_SOURCE_DIR}/third_party/stb"

    # 第三方库
    "${SEISWAVE_GLM_ROOT}"
    "${SEISWAVE_GLEW_ROOT}/include"
    "${SEISWAVE_GLFW_ROOT}/include"
    ${CUDAToolkit_INCLUDE_DIRS}
)

# ==========================================
# 8. 配置库路径 (Link Directories)
# ==========================================
target_link_directories(${TARGET_NAME} PRIVATE
    "${SEISWAVE_GLFW_ROOT}/lib-vc2022"
    "${SEISWAVE_GLEW_ROOT}/lib/Release/x64"
)

# ==========================================
# 9. 链接库与定义
# ==========================================
target_compile_definitions(${TARGET_NAME} PRIVATE GLEW_STATIC)

target_link_libraries(${TARGET_NAME} PRIVATE
    OpenMP::OpenMP_CXX
    # OpenGL
    glfw3.lib
    glew32s.lib
    opengl32.lib
    user32.lib
    gdi32.lib
    shell32.lib

    CUDA::cudart
    SeisGui
)

# 二维内核独立编译，测试与基准复用完全相同的 CPU / CUDA 对象。
get_target_property(SEIS_SHARED_INCLUDE_DIRS ${TARGET_NAME} INCLUDE_DIRECTORIES)
get_target_property(SEIS_SHARED_LINK_DIRS ${TARGET_NAME} LINK_DIRECTORIES)
add_library(Seis2D STATIC src/two_d/CpuSolver2D.cpp src/two_d/CpuSolver2D.h
    src/two_d/SolverCells2D.h src/two_d/cuda/Cuda_Check.cu include/Seis2D/Cuda_Check.cuh)
target_include_directories(Seis2D PUBLIC ${SEIS_SHARED_INCLUDE_DIRS})
target_compile_definitions(Seis2D PUBLIC GLEW_STATIC)
target_link_libraries(Seis2D PUBLIC CUDA::cudart OpenMP::OpenMP_CXX)
set_target_properties(Seis2D PROPERTIES CXX_STANDARD 20 CUDA_STANDARD 17 CUDA_RUNTIME_LIBRARY Shared)
target_compile_options(Seis2D PRIVATE
    $<$<COMPILE_LANGUAGE:CXX>:/utf-8>
    $<$<COMPILE_LANGUAGE:CUDA>:--use_fast_math;-Xcompiler=/wd4819;-Xcompiler=/utf-8;-Xcompiler=/Z7>)
target_link_libraries(${TARGET_NAME} PRIVATE Seis2D)

add_library(ModelIO STATIC "src/common/VtiModelIO.cpp" "src/common/VtkXmlModel.h" "include/SeisCommon/VtiModelIO.h")
target_include_directories(ModelIO PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/include/SeisCommon")
set_target_properties(ModelIO PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON MSVC_DEBUG_INFORMATION_FORMAT Embedded)
if(MSVC)
    target_compile_options(ModelIO PRIVATE /utf-8)
endif()

# 三维求解与渲染拥有独立编译目标，不复用二维上下文或快速数学编译选项。
add_library(Seis3D STATIC
    "src/three_d/CpuSolver3D.cpp"
    "include/Seis3D/Common3D.h" "include/Seis3D/Seis3D_Sim.h"
    "include/Seis3D/Cuda_Seis3D.cuh" "src/three_d/cuda/Cuda_Seis3D.cu" "src/three_d/Simulation3D.cpp"
    "src/three_d/Renderer3D.cpp" "src/three_d/Workspace3D.cpp" "src/three_d/SliceView3D.cpp" "src/three_d/TraceView3D.cpp"
    "src/three_d/ModelIo3D.cpp" "src/three_d/ModelImportTask3D.h" "src/three_d/VtsModelIo3D.cpp" "src/three_d/VtsModelIo3D.h" "src/three_d/VtiExport3D.cpp" "src/three_d/Acquisition3D.cpp" "src/three_d/ModelPresets3D.cpp" "src/three_d/ShotRecordIo3D.cpp" "src/three_d/FileDialogs3D.cpp"
    "src/three_d/Internal3D.h" "src/three_d/Visual3D.h")
add_library(AppUi STATIC "include/SeisCommon/AppTheme.h" "src/common/AppTheme.cpp"
    "include/SeisCommon/GlassMaterial.h" "src/common/GlassBackdrop.cpp"
    "include/SeisCommon/AppLanguage.h" "include/SeisCommon/AppWidgets.h" "src/common/AppLanguage.cpp" "src/common/AppTranslations.inc"
    "include/SeisCommon/HomeScreen.h" "src/common/HomeScreen.cpp" "src/common/OperationManual.cpp" "include/SeisCommon/AppInfo.h.in")
target_include_directories(AppUi PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/include/SeisCommon" "${CMAKE_CURRENT_BINARY_DIR}/generated" PRIVATE ${SEIS_SHARED_INCLUDE_DIRS})
target_compile_definitions(AppUi PRIVATE GLEW_STATIC)
set_target_properties(AppUi PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON MSVC_DEBUG_INFORMATION_FORMAT Embedded)
if(MSVC)
    target_compile_options(AppUi PRIVATE /utf-8)
endif()
target_include_directories(Seis3D PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/include/Seis3D" "${CMAKE_CURRENT_SOURCE_DIR}/src/three_d")
target_include_directories(Seis3D PRIVATE ${SEIS_SHARED_INCLUDE_DIRS})
target_link_directories(Seis3D PRIVATE ${SEIS_SHARED_LINK_DIRS})
target_compile_definitions(Seis3D PRIVATE GLEW_STATIC)
set_target_properties(Seis3D PROPERTIES CXX_STANDARD 20 CXX_STANDARD_REQUIRED ON
    CUDA_STANDARD 17 CUDA_RUNTIME_LIBRARY Shared MSVC_DEBUG_INFORMATION_FORMAT Embedded)
if(MSVC)
    target_compile_options(Seis3D PRIVATE $<$<COMPILE_LANGUAGE:CXX>:/utf-8>
        $<$<COMPILE_LANGUAGE:CUDA>:-Xcompiler=/utf-8>)
endif()
target_link_libraries(Seis3D PRIVATE ModelIO OpenMP::OpenMP_CXX AppUi CUDA::cudart glew32s.lib opengl32.lib)
if(WIN32)
    target_link_libraries(Seis3D PRIVATE comdlg32.lib ole32.lib uuid.lib shell32.lib)
endif()
target_link_libraries(${TARGET_NAME} PRIVATE ModelIO AppUi Seis3D)
source_group("Seis3D\\Workspace" FILES "src/three_d/Workspace3D.cpp" "src/three_d/SliceView3D.cpp" "src/three_d/TraceView3D.cpp" "src/three_d/Visual3D.h")
source_group("Seis3D\\Rendering" FILES "src/three_d/Renderer3D.cpp")
source_group("Seis3D\\Models" FILES "src/three_d/ModelPresets3D.cpp")
source_group("Seis3D\\IO" FILES "src/three_d/ModelIo3D.cpp" "src/three_d/VtiExport3D.cpp" "src/three_d/ShotRecordIo3D.cpp" "src/three_d/FileDialogs3D.cpp")
source_group("Seis3D\\Data IO" FILES "src/three_d/ModelIo3D.cpp" "src/three_d/Acquisition3D.cpp")
add_test(NAME ApplicationVersion COMMAND ${TARGET_NAME} --version)
set_tests_properties(ApplicationVersion PROPERTIES PASS_REGULAR_EXPRESSION "Cartesian v${PROJECT_VERSION}")

# Optional focused graphics regression; runs without displaying an application window.
option(SEIS3D_BUILD_BOUNDARY_CHECKS "Build headless CUDA boundary diagnostics" OFF)
if(SEIS3D_BUILD_BOUNDARY_CHECKS)
    add_executable(Seis3DBoundaryRegression "tests/Seis3DBoundaryRegression.cpp")
    target_include_directories(Seis3DBoundaryRegression PRIVATE ${SEIS_SHARED_INCLUDE_DIRS})
    target_link_directories(Seis3DBoundaryRegression PRIVATE ${SEIS_SHARED_LINK_DIRS})
    target_link_libraries(Seis3DBoundaryRegression PRIVATE Seis3D CUDA::cudart)
    set_target_properties(Seis3DBoundaryRegression PROPERTIES CXX_STANDARD 20 MSVC_DEBUG_INFORMATION_FORMAT Embedded)
    add_test(NAME Seis3DBoundaryRegression COMMAND Seis3DBoundaryRegression)
    set_tests_properties(Seis3DBoundaryRegression PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 240)
endif()

option(SEIS3D_BUILD_WORKSPACE_CHECKS "Build CUDA/GL workspace regression" OFF)
if(SEIS3D_BUILD_WORKSPACE_CHECKS)
    add_executable(Seis3DWorkspaceRegression "tests/Seis3DWorkspaceRegression.cpp"
        "src/common/ResourcePaths.cpp")
    target_include_directories(Seis3DWorkspaceRegression PRIVATE ${SEIS_SHARED_INCLUDE_DIRS} "${CMAKE_CURRENT_SOURCE_DIR}/src")
    target_link_directories(Seis3DWorkspaceRegression PRIVATE ${SEIS_SHARED_LINK_DIRS})
    target_compile_definitions(Seis3DWorkspaceRegression PRIVATE GLEW_STATIC)
    set_target_properties(Seis3DWorkspaceRegression PROPERTIES CXX_STANDARD 20 MSVC_DEBUG_INFORMATION_FORMAT Embedded)
    if(MSVC)
        target_compile_options(Seis3DWorkspaceRegression PRIVATE /utf-8)
    endif()
    target_link_libraries(Seis3DWorkspaceRegression PRIVATE Seis3D SeisGui glfw3.lib glew32s.lib opengl32.lib CUDA::cudart user32.lib gdi32.lib shell32.lib)
    add_dependencies(Seis3DWorkspaceRegression ${TARGET_NAME})
    add_test(NAME Seis3DWorkspaceRegression COMMAND Seis3DWorkspaceRegression)
    set_tests_properties(Seis3DWorkspaceRegression PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 90)
endif()

# 无图形窗口的二维数值回归程序，直接调用生产 CUDA 求解器。
if(SEISSIM_BUILD_SOLVER_TESTS)
    add_executable(SeisVtiModelRegression "tests/VtiModelRegression.cpp")
    if(WIN32)
        add_executable(SeisNativeFileDialogRegression "tests/NativeFileDialogRegression.cpp" "include/SeisCommon/NativeFileDialog.h")
        target_include_directories(SeisNativeFileDialogRegression PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/include/SeisCommon")
        target_link_libraries(SeisNativeFileDialogRegression PRIVATE comdlg32.lib user32.lib)
        if(MSVC)
            target_compile_options(SeisNativeFileDialogRegression PRIVATE /utf-8)
        endif()
        set_target_properties(SeisNativeFileDialogRegression PROPERTIES CXX_STANDARD 20 MSVC_DEBUG_INFORMATION_FORMAT Embedded)
        add_test(NAME NativeFileDialogRegression COMMAND SeisNativeFileDialogRegression)
        set_tests_properties(NativeFileDialogRegression PROPERTIES TIMEOUT 30)
    endif()
    target_link_libraries(SeisVtiModelRegression PRIVATE ModelIO)
    set_target_properties(SeisVtiModelRegression PROPERTIES CXX_STANDARD 20 MSVC_DEBUG_INFORMATION_FORMAT Embedded)
    if(MSVC)
        target_compile_options(SeisVtiModelRegression PRIVATE /utf-8)
    endif()
    add_test(NAME VtiModelRegression COMMAND SeisVtiModelRegression)
    set_tests_properties(VtiModelRegression PROPERTIES TIMEOUT 120)
    add_executable(SeisVtsModelRegression "tests/VtsModelRegression.cpp")
    target_include_directories(SeisVtsModelRegression PRIVATE ${SEIS_SHARED_INCLUDE_DIRS})
    target_link_directories(SeisVtsModelRegression PRIVATE ${SEIS_SHARED_LINK_DIRS})
    target_link_libraries(SeisVtsModelRegression PRIVATE Seis3D CUDA::cudart)
    set_target_properties(SeisVtsModelRegression PROPERTIES CXX_STANDARD 20 MSVC_DEBUG_INFORMATION_FORMAT Embedded)
    if(MSVC)
        target_compile_options(SeisVtsModelRegression PRIVATE /utf-8)
    endif()
    add_test(NAME VtsModelRegression COMMAND SeisVtsModelRegression)
    set_tests_properties(VtsModelRegression PROPERTIES TIMEOUT 180)
    add_executable(SeisBackend3DRegression "tests/Backend3DRegression.cpp")
    target_include_directories(SeisBackend3DRegression PRIVATE ${SEIS_SHARED_INCLUDE_DIRS})
    target_link_directories(SeisBackend3DRegression PRIVATE ${SEIS_SHARED_LINK_DIRS})
    target_link_libraries(SeisBackend3DRegression PRIVATE Seis3D CUDA::cudart)
    set_target_properties(SeisBackend3DRegression PROPERTIES CXX_STANDARD 20 MSVC_DEBUG_INFORMATION_FORMAT Embedded)
    add_test(NAME Backend3DRegression COMMAND SeisBackend3DRegression)
    set_tests_properties(Backend3DRegression PROPERTIES TIMEOUT 180)
    add_executable(Seis2DRecordRegression "tests/Seis2DRecordRegression.cpp" "src/two_d/RecordData2D.cpp" "src/two_d/ShotExport2D.cpp" "src/common/SeismicIO.cpp")
    if(WIN32)
        target_link_libraries(Seis2DRecordRegression PRIVATE bcrypt.lib)
    endif()
    target_include_directories(Seis2DRecordRegression PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/include/SeisCommon" "${CMAKE_CURRENT_SOURCE_DIR}/include/Seis2D")
    set_target_properties(Seis2DRecordRegression PROPERTIES CXX_STANDARD 20 MSVC_DEBUG_INFORMATION_FORMAT Embedded)
    if(MSVC)
        target_compile_options(Seis2DRecordRegression PRIVATE /utf-8)
    endif()
    add_test(NAME Seis2DRecordRegression COMMAND Seis2DRecordRegression)
    add_executable(SeisSimSolverRegression tests/SolverRegression.cpp)
    target_compile_features(SeisSimSolverRegression PRIVATE cxx_std_20)
    target_compile_options(SeisSimSolverRegression PRIVATE /utf-8)
    target_link_libraries(SeisSimSolverRegression PRIVATE Seis2D)
    add_test(NAME SolverRegression COMMAND SeisSimSolverRegression)
    set_tests_properties(SolverRegression PROPERTIES TIMEOUT 120 SKIP_RETURN_CODE 77)
endif()

# Ship the CUDA runtime so CPU fallback also starts on machines without a CUDA Toolkit installation.
if(WIN32)
    file(GLOB SEISWAVE_CUDART_DLL "${CUDAToolkit_BIN_DIR}/cudart64*.dll")
    foreach(runtime IN LISTS SEISWAVE_CUDART_DLL)
        add_custom_command(TARGET ${TARGET_NAME} POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_if_different "${runtime}" "$<TARGET_FILE_DIR:${TARGET_NAME}>" VERBATIM)
    endforeach()
endif()

# Deploy the compiler's redistributable runtime, including OpenMP, beside the program.
if(MSVC)
    set(CMAKE_INSTALL_SYSTEM_RUNTIME_LIBS_SKIP TRUE)
    set(CMAKE_INSTALL_OPENMP_LIBRARIES TRUE)
    include(InstallRequiredSystemLibraries)
    foreach(runtime IN LISTS CMAKE_INSTALL_SYSTEM_RUNTIME_LIBS)
        add_custom_command(TARGET ${TARGET_NAME} POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_if_different "${runtime}" "$<TARGET_FILE_DIR:${TARGET_NAME}>" VERBATIM)
    endforeach()
endif()

# Optional, reproducible production-solver performance suite (outside automated correctness ctest).
option(SEISWAVE_BUILD_BENCHMARKS "Build CPU/OpenMP and CUDA performance suite" OFF)
if(SEISWAVE_BUILD_BENCHMARKS)
    add_executable(SeisComputeBenchmark benchmarks/ComputeBenchmark.cpp)
    target_compile_features(SeisComputeBenchmark PRIVATE cxx_std_20)
    target_compile_options(SeisComputeBenchmark PRIVATE /utf-8)
    target_link_directories(SeisComputeBenchmark PRIVATE ${SEIS_SHARED_LINK_DIRS})
    target_link_libraries(SeisComputeBenchmark PRIVATE Seis2D Seis3D)
endif()
