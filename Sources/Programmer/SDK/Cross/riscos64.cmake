# riscos64.cmake: a CMake toolchain file for the RiscOS-64 SDK on Linux
# (Docs.18-PortingLinuxApps).
#
#   export RISCOS64_SDK=$HOME/RiscOS64SDK
#   cmake -S . -B build -DCMAKE_TOOLCHAIN_FILE=$RISCOS64_SDK/Cross/riscos64.cmake
#
# The target is a musl Linux on aarch64 (what CLib is), and the compilers
# are the SDK's.  A test program cannot run on this machine, so CMake's
# compiler checks link a static library only.
if(NOT DEFINED ENV{RISCOS64_SDK})
  message(FATAL_ERROR "set RISCOS64_SDK to the SDK's folder")
endif()
set(RISCOS64_SDK "$ENV{RISCOS64_SDK}")

set(CMAKE_SYSTEM_NAME Linux)
set(CMAKE_SYSTEM_PROCESSOR aarch64)
set(CMAKE_C_COMPILER   "${RISCOS64_SDK}/Bin/riscos64-cc")
set(CMAKE_CXX_COMPILER "${RISCOS64_SDK}/Bin/riscos64-c++")
set(CMAKE_AR           "${RISCOS64_SDK}/Bin/riscos64-ar" CACHE FILEPATH "")
set(CMAKE_RANLIB       "${RISCOS64_SDK}/Bin/riscos64-ranlib" CACHE FILEPATH "")
set(CMAKE_STRIP        "${RISCOS64_SDK}/Bin/riscos64-strip" CACHE FILEPATH "")
set(CMAKE_NM           "${RISCOS64_SDK}/Bin/riscos64-nm" CACHE FILEPATH "")
set(CMAKE_OBJDUMP      "${RISCOS64_SDK}/Bin/riscos64-objdump" CACHE FILEPATH "")

# Programs are static (the SDK makes nothing else) and carry their RISC OS
# file type as a suffix when copied by a share or card.
set(CMAKE_EXE_LINKER_FLAGS_INIT "-static")
set(CMAKE_TRY_COMPILE_TARGET_TYPE STATIC_LIBRARY)

# Libraries and headers are the SDK's: Lib, and a folder in Include.Libraries
# for each (zlib, png, jpeg, freetype2, harfbuzz, curl, openssl, libxml2).
file(GLOB _riscos64_inc "${RISCOS64_SDK}/Include/Libraries/*")
set(CMAKE_FIND_ROOT_PATH "${RISCOS64_SDK}")
set(CMAKE_LIBRARY_PATH "${RISCOS64_SDK}/Lib")
set(CMAKE_INCLUDE_PATH ${_riscos64_inc})
set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY BOTH)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE BOTH)
set(CMAKE_FIND_ROOT_PATH_MODE_PACKAGE BOTH)

# pkg-config looks only in the SDK's own folder.
set(ENV{PKG_CONFIG_LIBDIR} "${RISCOS64_SDK}/Lib/pkgconfig")
set(ENV{PKG_CONFIG_PATH} "")
