cmake_minimum_required(VERSION 3.24)
project(Peek LANGUAGES CXX RC)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_MSVC_RUNTIME_LIBRARY MultiThreaded)   # one exe, nothing to install beside it

set(WEBVIEW2 "${CMAKE_SOURCE_DIR}/third_party/webview2" CACHE PATH "WebView2 SDK (scripts/get-webview2.ps1)")
if(NOT EXISTS "${WEBVIEW2}/include/WebView2.h")
  message(FATAL_ERROR "WebView2 SDK missing. Run scripts/get-webview2.ps1 first.")
endif()

add_library(core STATIC src/common/log.cpp src/common/text.cpp src/browser/address.cpp src/browser/crx.cpp src/app/command_line.cpp src/ui/bar_layout.cpp)
target_include_directories(core PUBLIC src)
target_compile_definitions(core PUBLIC UNICODE _UNICODE NOMINMAX WIN32_LEAN_AND_MEAN)
target_compile_options(core PUBLIC /W4 /utf-8 /permissive- /guard:cf)
target_link_libraries(core PUBLIC shlwapi bcrypt)

add_executable(peek WIN32 src/app/main.cpp src/app/shared.cpp src/app/window.cpp src/app/tab_drag.cpp src/app/store.cpp src/browser/engine.cpp src/browser/extensions.cpp
  src/ui/theme.cpp src/ui/canvas.cpp src/ui/flyout.cpp src/ui/bar.cpp res/peek.rc)
target_include_directories(peek SYSTEM PRIVATE "${WEBVIEW2}/include")
target_link_libraries(peek PRIVATE core "${WEBVIEW2}/x64/WebView2LoaderStatic.lib" d2d1 dwrite windowscodecs dwmapi comctl32 ole32 shell32 user32 gdi32 advapi32 version urlmon wininet uxtheme)
target_compile_options(peek PRIVATE $<$<COMPILE_LANGUAGE:CXX>:/GL /Gy>)
target_link_options(peek PRIVATE /LTCG /OPT:REF /OPT:ICF /guard:cf /MANIFEST:NO)

enable_testing()
add_executable(tests tests/tests.cpp)
target_link_libraries(tests PRIVATE core)
add_test(NAME tests COMMAND tests)
