cmake_minimum_required(VERSION 3.24)
project(JavanBrowser LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# مسیر باینری CEF (توسط GitHub Actions دانلود و در پوشه cef قرار می‌گیرد)
set(CEF_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/cef")
set(CMAKE_MODULE_PATH ${CMAKE_MODULE_PATH} "${CEF_ROOT}/cmake")

set(USE_SANDBOX ON CACHE BOOL "Require Chromium sandbox" FORCE)
find_package(CEF REQUIRED)

# Register the real CEF import library for Debug and Release.
if(NOT TARGET libcef_lib)
    ADD_LOGICAL_TARGET("libcef_lib" "${CEF_LIB_DEBUG}" "${CEF_LIB_RELEASE}")
endif()

# ساخت کتابخانه Wrapper مربوط به CEF
add_subdirectory(${CEF_LIBCEF_DLL_WRAPPER_PATH} libcef_dll_wrapper)

set(JAVAN_SOURCES
    src/app/main.cpp
    src/app/javan_app.h
    src/app/javan_app.cpp
    src/browser/javan_client.h
    src/browser/javan_client.cpp
    src/browser/page_capture.cpp
    src/browser/extension_window.cpp
    src/profiles/session_manager.h
    src/profiles/session_manager.cpp
    src/security/dpapi_crypto.h
    src/security/dpapi_crypto.cpp
    src/database/db_manager.h
    src/database/db_manager.cpp
    src/autofill/autofill_engine.h
    src/autofill/autofill_engine.cpp
    third_party/sqlite/sqlite3.c
)

add_library(JavanBrowser SHARED ${JAVAN_SOURCES})

target_include_directories(JavanBrowser PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/src"
    "${CMAKE_CURRENT_SOURCE_DIR}/third_party/sqlite"
    "${CEF_ROOT}"
)

# اعمال تنظیمات استاندارد ویندوز و Runtime Library منطبق با CEF
SET_LIBRARY_TARGET_PROPERTIES(JavanBrowser)
target_compile_options(JavanBrowser PRIVATE /utf-8)
add_dependencies(JavanBrowser libcef_dll_wrapper)

target_link_libraries(JavanBrowser PRIVATE
    libcef_lib
    libcef_dll_wrapper
    crypt32
    ole32
    user32
    gdi32
    ${CEF_STANDARD_LIBS}
)

# CEF M138+ sandbox bootstrap loads the same-named client DLL.
add_custom_command(TARGET JavanBrowser POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
    "${CEF_BINARY_DIR}/bootstrap.exe"
    "${CMAKE_CURRENT_BINARY_DIR}/JavanBrowser.exe"
)

# کپی خودکار فایل‌های DLL و Resources کرومیوم در کنار JavanBrowser.exe
COPY_FILES("JavanBrowser" "${CEF_BINARY_FILES}" "${CEF_BINARY_DIR}" "${CMAKE_CURRENT_BINARY_DIR}")
COPY_FILES("JavanBrowser" "${CEF_RESOURCE_FILES}" "${CEF_RESOURCE_DIR}" "${CMAKE_CURRENT_BINARY_DIR}")

# کپی خودکار پوشه رابط کاربری (داشبورد و سایدبار)
add_custom_command(TARGET JavanBrowser POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
    "${CMAKE_CURRENT_SOURCE_DIR}/ui"
    "${CMAKE_CURRENT_BINARY_DIR}/ui"
)


# No encoder, filesystem picker or network client on Chromium's UI thread.
add_executable(JavanCapture WIN32 tools/capture/main.cpp tools/capture/video.cpp)
target_compile_definitions(JavanCapture PRIVATE UNICODE _UNICODE _WIN32_WINNT=0x0A00)
target_compile_options(JavanCapture PRIVATE /utf-8 /EHsc)
set_property(TARGET JavanCapture PROPERTY MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
target_link_libraries(JavanCapture PRIVATE gdiplus comdlg32 shell32 user32 gdi32 ole32
    mfplat mfreadwrite mfuuid)
set(CSC "$ENV{SystemRoot}/Microsoft.NET/Framework64/v4.0.30319/csc.exe")
configure_file(tools/update/JavanUpdate.cs JavanUpdate.cs COPYONLY)
add_custom_command(OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/JavanUpdate.exe"
    COMMAND "${CSC}" /nologo /target:winexe /platform:x64 /optimize+ /codepage:65001
        /reference:System.Web.Extensions.dll /reference:System.Windows.Forms.dll
        /out:JavanUpdate.exe JavanUpdate.cs
    DEPENDS "${CMAKE_CURRENT_BINARY_DIR}/JavanUpdate.cs"
    VERBATIM)
add_custom_target(UpdateTool DEPENDS "${CMAKE_CURRENT_BINARY_DIR}/JavanUpdate.exe")
add_dependencies(JavanBrowser JavanCapture UpdateTool)
