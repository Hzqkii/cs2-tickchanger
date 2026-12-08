cmake_minimum_required(VERSION 3.20)
project(tickchanger LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_C_STANDARD 11)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE "Release" CACHE STRING "" FORCE)
endif()

set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")
set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib")

find_package(jsoncpp CONFIG QUIET)
if(TARGET JsonCpp::JsonCpp)
  set(JSONCPP_LIB JsonCpp::JsonCpp)
elseif(TARGET jsoncpp_static)
  set(JSONCPP_LIB jsoncpp_static)
else()
  set(JSONCPP_LIB jsoncpp)
endif()

include(FetchContent)

FetchContent_Declare(
  minhook
  GIT_REPOSITORY https://github.com/TsudaKageyu/minhook.git
  GIT_TAG v1.3.4
)
FetchContent_MakeAvailable(minhook)

set(CORE_SRC
  src/vn/log.cpp
  src/vn/mem.cpp
  src/vn/offsets.cpp
  src/vn/patch_engine.cpp
  src/vn/patch_server.cpp
)

add_library(tickchanger SHARED
  ${CORE_SRC}
  src/vn/dllmain.cpp
  src/vn/main.cpp
  src/vn/patch_client.cpp
  src/vn/interp_hook.cpp
)
target_include_directories(tickchanger PRIVATE src/vn)
target_compile_definitions(tickchanger PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX $<$<BOOL:${MSVC}>:_CRT_SECURE_NO_WARNINGS>)
target_link_libraries(tickchanger PRIVATE user32 shell32 minhook ${JSONCPP_LIB})
set_target_properties(tickchanger PROPERTIES PREFIX "")

add_library(cs2_tickchanger SHARED
  ${CORE_SRC}
  src/mm/plugin.cpp
)
target_include_directories(cs2_tickchanger PRIVATE src/vn)
target_compile_definitions(cs2_tickchanger PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX $<$<BOOL:${MSVC}>:_CRT_SECURE_NO_WARNINGS>)
target_link_libraries(cs2_tickchanger PRIVATE shell32 ${JSONCPP_LIB})
set_target_properties(cs2_tickchanger PROPERTIES PREFIX "")

add_executable(launcher WIN32
  src/launcher/main.cpp
  src/launcher/paths.cpp
  src/launcher/inject.cpp
  src/launcher/ui.cpp
  src/launcher/launcher.rc
)
target_include_directories(launcher PRIVATE src/launcher)
target_compile_definitions(launcher PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX $<$<BOOL:${MSVC}>:_CRT_SECURE_NO_WARNINGS>)
target_link_libraries(launcher PRIVATE user32 gdi32 comdlg32 comctl32 advapi32 shell32)

if(EXISTS "${CMAKE_SOURCE_DIR}/offsets.json")
  add_custom_command(TARGET tickchanger POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
      "${CMAKE_SOURCE_DIR}/offsets.json"
      "$<TARGET_FILE_DIR:tickchanger>/offsets.json"
  )
  add_custom_command(TARGET cs2_tickchanger POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
      "${CMAKE_SOURCE_DIR}/offsets.json"
      "$<TARGET_FILE_DIR:cs2_tickchanger>/offsets.json"
  )
endif()

if(MSVC)
  target_link_options(launcher PRIVATE /MANIFEST:NO)
endif()

if(MINGW)
  target_link_options(tickchanger PRIVATE -static)
  target_link_options(cs2_tickchanger PRIVATE -static)
  target_link_options(launcher PRIVATE -static -municode)
endif()
