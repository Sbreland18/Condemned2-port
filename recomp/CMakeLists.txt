# Condemned2Recomp: static library built from XenonRecomp's output in recomp/generated/.
# The generated sources are git-ignored (translated game code). Produce them locally with
# tools/recomp.ps1 before configuring. Flags follow UnleashedRecompLib.

set(CONDEMNED2_PPC_DIR "${CONDEMNED2_RECOMP_DIR}")

file(GLOB CONDEMNED2_PPC_SOURCES CONFIGURE_DEPENDS "${CONDEMNED2_PPC_DIR}/ppc_recomp.*.cpp")

if(NOT CONDEMNED2_PPC_SOURCES)
    message(WARNING "recomp/generated is empty: run tools/recomp.ps1 first. Skipping Condemned2Recomp.")
    return()
endif()

list(LENGTH CONDEMNED2_PPC_SOURCES CONDEMNED2_PPC_COUNT)
message(STATUS "Condemned2Recomp: ${CONDEMNED2_PPC_COUNT} generated translation units")

add_library(Condemned2Recomp STATIC
    ${CONDEMNED2_PPC_SOURCES}
    "${CONDEMNED2_PPC_DIR}/ppc_func_mapping.cpp"
)

# simde is PUBLIC: ppc_context.h includes it, and the runtime includes ppc_context.h.
target_include_directories(Condemned2Recomp PUBLIC
    "${CONDEMNED2_PPC_DIR}"
    "${PROJECT_SOURCE_DIR}/tools/XenonRecomp/thirdparty/simde")

target_compile_options(Condemned2Recomp PRIVATE -fno-strict-aliasing)
if(MSVC) # clang-cl
    target_compile_options(Condemned2Recomp PRIVATE /fp:strict /arch:AVX)
else()
    target_compile_options(Condemned2Recomp PRIVATE -ffp-model=strict -march=sandybridge)
endif()

# indirect_call.h replaces PPC_CALL_INDIRECT_FUNC with a range-checked version; it must come
# after ppc_recomp_shared.h (which defines PPC_CODE_BASE / PPC_CODE_SIZE).
target_precompile_headers(Condemned2Recomp PRIVATE
    "${CONDEMNED2_PPC_DIR}/ppc_recomp_shared.h"
    "${CMAKE_CURRENT_SOURCE_DIR}/indirect_call.h")
