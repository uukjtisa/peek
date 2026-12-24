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

add_library(core STATIC src/common/log.cpp src/common/text.cpp src/browser/address.cpp src/browser/crx.cpp src/browser/site_access.cpp src/net/verdict.cpp src/net/standards.cpp src/net/release.cpp src/vault/crypto.cpp src/vault/accounts.cpp src/vault/sync.cpp src/shield/rules.cpp src/shield/hosts.cpp src/pilot/rules.cpp src/app/command_line.cpp src/profile/profiles.cpp src/app/store.cpp src/places/places.cpp src/ui/bar_layout.cpp)
target_include_directories(core PUBLIC src)
target_compile_definitions(core PUBLIC UNICODE _UNICODE NOMINMAX WIN32_LEAN_AND_MEAN)
target_compile_options(core PUBLIC /W4 /utf-8 /permissive- /guard:cf)
target_link_libraries(core PUBLIC shlwapi propsys bcrypt)

# The resource compiler doesn't report what a .rc file pulls in, so a changed page would not reach the exe.
file(GLOB PAGES CONFIGURE_DEPENDS ${CMAKE_SOURCE_DIR}/res/pages/* ${CMAKE_SOURCE_DIR}/res/marks/* ${CMAKE_SOURCE_DIR}/res/view/* ${CMAKE_SOURCE_DIR}/res/view/lib/* ${CMAKE_SOURCE_DIR}/res/builtin/* ${CMAKE_SOURCE_DIR}/res/fonts/* ${CMAKE_SOURCE_DIR}/res/pilot/*)
set_source_files_properties(res/peek.rc PROPERTIES OBJECT_DEPENDS "${PAGES}")
add_executable(peek WIN32 src/app/main.cpp src/app/shared.cpp src/app/window.cpp src/app/split.cpp src/app/split_pick.cpp src/app/extension_page.cpp src/app/tab_drag.cpp src/app/icons.cpp src/app/monitor.cpp src/app/updater.cpp src/app/keeper.cpp src/app/memory.cpp src/app/permissions.cpp src/app/shield.cpp src/app/shield_learn.cpp src/app/settings.cpp src/app/people.cpp src/app/google.cpp src/app/backgrounds.cpp src/app/pilot.cpp src/app/pilot_job.cpp src/app/pilot_client.cpp src/app/skills.cpp src/app/launch.cpp src/app/start_window.cpp src/app/owner.cpp src/app/thumbs.cpp src/app/file_types.cpp src/app/viewer.cpp src/net/http.cpp src/net/network.cpp src/browser/engine.cpp src/browser/extensions.cpp
  src/ui/theme.cpp src/ui/canvas.cpp src/ui/face.cpp src/ui/snip.cpp src/ui/agent_mark.cpp src/ui/agent_pill.cpp src/ui/flyout.cpp src/ui/group_card.cpp src/ui/tab_list.cpp src/ui/marks_bar.cpp src/ui/side_tabs.cpp src/ui/shield_panel.cpp src/ui/bar.cpp res/peek.rc)
target_include_directories(peek SYSTEM PRIVATE "${WEBVIEW2}/include")
target_link_libraries(peek PRIVATE core "${WEBVIEW2}/x64/WebView2LoaderStatic.lib" propsys d2d1 dwrite windowscodecs dwmapi comctl32 ole32 shell32 user32 gdi32 advapi32 version urlmon wininet uxtheme ws2_32 iphlpapi dnsapi winhttp credui crypt32 comdlg32 runtimeobject wtsapi32)
target_compile_options(peek PRIVATE $<$<COMPILE_LANGUAGE:CXX>:/GL /Gy>)
target_link_options(peek PRIVATE /LTCG /OPT:REF /OPT:ICF /guard:cf /MANIFEST:NO)

enable_testing()
add_executable(tests tests/tests.cpp)
target_link_libraries(tests PRIVATE core)
add_test(NAME tests COMMAND tests)
# Only for the hidden-window tests: skips the Windows PIN, which nobody could type there. Never ship a build made with it.
option(PEEK_TESTING "Build for the automated tests" OFF)
if(PEEK_TESTING)
  target_compile_definitions(peek PRIVATE PEEK_TESTING)
endif()
