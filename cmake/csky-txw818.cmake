# CMake cross-compilation toolchain for Taixin TXW81x (C-SKY CK803S, ABI v2).
# Run `source ./activate` first, or let find_program fall back to .venv/.

set(CMAKE_SYSTEM_NAME Generic)
set(CMAKE_SYSTEM_PROCESSOR csky)
set(CMAKE_TRY_COMPILE_TARGET_TYPE STATIC_LIBRARY)

set(_csky_hints "${CMAKE_CURRENT_LIST_DIR}/../.venv/csky-elfabiv2/bin")

find_program(CSKY_GCC csky-elfabiv2-gcc HINTS "${_csky_hints}" REQUIRED)
find_program(CSKY_OBJCOPY csky-elfabiv2-objcopy HINTS "${_csky_hints}" REQUIRED)
find_program(CSKY_OBJDUMP csky-elfabiv2-objdump HINTS "${_csky_hints}" REQUIRED)
find_program(CSKY_SIZE csky-elfabiv2-size HINTS "${_csky_hints}" REQUIRED)

set(CMAKE_C_COMPILER "${CSKY_GCC}")
set(CMAKE_ASM_COMPILER "${CSKY_GCC}")

set(_csky_flags "-march=ck803 -mcpu=ck803s -Os -ffreestanding -fno-builtin -fno-pic -fno-common -ffunction-sections -fdata-sections")
set(CMAKE_C_FLAGS_INIT "${_csky_flags}")
set(CMAKE_ASM_FLAGS_INIT "${_csky_flags}")

set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)
