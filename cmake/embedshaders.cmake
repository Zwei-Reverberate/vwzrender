include_guard(GLOBAL)

# 着色器构建链封装:GLSL -> glslc -> SPIR-V -> 嵌入头。
# 用法:
#   vwz_embed_shaders(<target>
#       SOURCES <GLSL 源文件的绝对路径...>
#   )
# 产物为 ${CMAKE_BINARY_DIR}/generated/shaders.h(namespace shaders 的
# constexpr uint32 字节数组,每个 shader 一对 k<Name> / k<Name>Size),
# 目标编译前自动重新生成,字节码直接编进可执行文件,运行时零文件依赖。
# 新增 shader 只需放入 assets/shader 并在 SOURCES 里加一行。
function(vwz_embed_shaders TARGET_NAME)
    if(NOT TARGET ${TARGET_NAME})
        message(FATAL_ERROR "vwz_embed_shaders: target '${TARGET_NAME}' does not exist.")
    endif()

    cmake_parse_arguments(ARG "" "" "SOURCES" ${ARGN})
    if(NOT ARG_SOURCES)
        message(FATAL_ERROR "vwz_embed_shaders: SOURCES must list at least one GLSL file.")
    endif()

    # glslc 随 Vulkan SDK 分发
    find_program(GLSLC_EXECUTABLE NAMES glslc HINTS "$ENV{VULKAN_SDK}/Bin")
    if(NOT GLSLC_EXECUTABLE)
        message(FATAL_ERROR "glslc not found under %VULKAN_SDK%/Bin; install/repair the Vulkan SDK")
    endif()

    set(ShaderSpvDir "${CMAKE_BINARY_DIR}/shaders")
    set(ShaderHeader "${CMAKE_BINARY_DIR}/generated/shaders.h")

    # 改一个 shader 只重编它自己(OUTPUT/DEPENDS 增量)
    set(ShaderSpvFiles "")
    foreach(ShaderSrc IN LISTS ARG_SOURCES)
        if(NOT EXISTS "${ShaderSrc}")
            message(FATAL_ERROR "vwz_embed_shaders: shader source '${ShaderSrc}' does not exist.")
        endif()
        get_filename_component(ShaderName "${ShaderSrc}" NAME)
        set(ShaderSpv "${ShaderSpvDir}/${ShaderName}.spv")
        add_custom_command(
            OUTPUT "${ShaderSpv}"
            COMMAND "${CMAKE_COMMAND}" -E make_directory "${ShaderSpvDir}"
            COMMAND "${GLSLC_EXECUTABLE}" --target-env=vulkan1.3 "${ShaderSrc}" -o "${ShaderSpv}"
            DEPENDS "${ShaderSrc}"
            COMMENT "Compiling shader ${ShaderName} to SPIR-V"
            VERBATIM
        )
        list(APPEND ShaderSpvFiles "${ShaderSpv}")
    endforeach()

    # 嵌入一步必须发生在构建期(.spv 刚生成),所以用 cmake -P 脚本模式执行
    add_custom_command(
        OUTPUT "${ShaderHeader}"
        COMMAND "${CMAKE_COMMAND}"
                -DInputDir=${ShaderSpvDir}
                -DOutputFile=${ShaderHeader}
                -P "${CMAKE_SOURCE_DIR}/cmake/embed-spirv.cmake"
        DEPENDS "${CMAKE_SOURCE_DIR}/cmake/embed-spirv.cmake" ${ShaderSpvFiles}
        COMMENT "Embedding SPIR-V bytecode into shaders.h"
        VERBATIM
    )

    # 专用目标锚定依赖,确保头文件在目标编译前就绪
    add_custom_target(${TARGET_NAME}_shaders DEPENDS "${ShaderHeader}")
    add_dependencies(${TARGET_NAME} ${TARGET_NAME}_shaders)
    target_include_directories(${TARGET_NAME} PRIVATE "${CMAKE_BINARY_DIR}/generated")
endfunction()
