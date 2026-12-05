# Task 70: i386 Linux toolchain for the 32-bit dedicated server.
#
# The engine is 32-bit so the wire format and struct layout match the 32-bit
# Windows client. The flags must be set before project() so CMake's compiler and
# library probes also build 32-bit and pick i386-linux-gnu libraries.
set(CMAKE_SYSTEM_NAME Linux)
set(CMAKE_SYSTEM_PROCESSOR i686)
set(CMAKE_C_FLAGS_INIT "-m32")
set(CMAKE_CXX_FLAGS_INIT "-m32")
set(CMAKE_EXE_LINKER_FLAGS_INIT "-m32")
set(CMAKE_SHARED_LINKER_FLAGS_INIT "-m32")
set(CMAKE_MODULE_LINKER_FLAGS_INIT "-m32")
