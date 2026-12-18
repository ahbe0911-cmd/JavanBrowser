cmake_minimum_required(VERSION 3.24)
project(JavanBrowser VERSION 2.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# مسیر باینری CEF (توسط GitHub Actions دانلود و در پوشه cef قرار می‌گیرد)
set(CEF_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/cef")
set(CMAKE_MODULE_PATH ${CMAKE_MODULE_PATH} "${CEF_ROOT}/cmake")

option(JAVAN_USE_SANDBOX "Enable Chromium sandbox" ON)
set(USE_SANDBOX ${JAVAN_USE_SANDBOX} CACHE BOOL "CEF sandbox" FORCE)
find_package(CEF REQUIRED)

# Register the real CEF import library for Debug and Release.
if(NOT TARGET libcef_lib)
    ADD_LOGICAL_TARGET("libcef_lib" "${CEF_LIB_DEBUG}" "${CEF_LIB_RELEASE}")
endif()

# ساخت کتابخانه Wrapper مربوط به CEF
add_subdirectory(${CEF_LIBCEF_DLL_WRAPPER_PATH} libcef_dll_wrapper)

set(JAVAN_SOURCES
    src/core/paths.h
    src/core/paths.cpp
    src/core/crash_handler.h
    src/core/crash_handler.cpp
    src/app/main.cpp
    src/app/javan_app.h
    src/app/javan_app.cpp
    src/browser/download_manager.h
    src/browser/download_manager.cpp
    src/browser/tab_manager.h
    src/browser/tab_manager.cpp
    src/browser/javan_client.h
    src/browser/javan_client.cpp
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

add_executable(JavanBrowser WIN32 ${JAVAN_SOURCES})

target_compile_definitions(JavanBrowser PRIVATE JAVAN_VERSION="${PROJECT_VERSION}")
target_include_directories(JavanBrowser PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/src"
    "${CMAKE_CURRENT_SOURCE_DIR}/third_party/sqlite"
    "${CEF_ROOT}"
)

# اعمال تنظیمات استاندارد ویندوز و Runtime Library منطبق با CEF
SET_EXECUTABLE_TARGET_PROPERTIES(JavanBrowser)
if(MSVC)
    target_compile_options(JavanBrowser PRIVATE $<$<COMPILE_LANGUAGE:CXX>:/EHsc>)
endif()
add_dependencies(JavanBrowser libcef_dll_wrapper)

target_link_libraries(JavanBrowser PRIVATE
    libcef_lib
    libcef_dll_wrapper
    dbghelp
    advapi32
    shell32
    ole32
    crypt32
    gdi32
    ${CEF_STANDARD_LIBS}
)

if(JAVAN_USE_SANDBOX)
    find_library(JAVAN_SANDBOX_RELEASE NAMES cef_sandbox PATHS "${CEF_ROOT}/Release" NO_DEFAULT_PATH)
    find_library(JAVAN_SANDBOX_DEBUG NAMES cef_sandbox PATHS "${CEF_ROOT}/Debug" NO_DEFAULT_PATH)
    if(NOT JAVAN_SANDBOX_RELEASE)
        file(GLOB_RECURSE JAVAN_SANDBOX_CANDIDATES "${CEF_ROOT}/*cef_sandbox.lib")
        list(FILTER JAVAN_SANDBOX_CANDIDATES EXCLUDE REGEX "/Debug/")
        if(JAVAN_SANDBOX_CANDIDATES)
            list(GET JAVAN_SANDBOX_CANDIDATES 0 JAVAN_SANDBOX_RELEASE)
        endif()
    endif()
    if(NOT JAVAN_SANDBOX_RELEASE)
        message(WARNING "CEF distribution has no sandbox library; development build only, sandbox disabled")
        set(JAVAN_USE_SANDBOX OFF)
    endif()
endif()
if(JAVAN_USE_SANDBOX)
    if(NOT JAVAN_SANDBOX_DEBUG)
        set(JAVAN_SANDBOX_DEBUG "${JAVAN_SANDBOX_RELEASE}")
    endif()
    if(NOT TARGET cef_sandbox_lib)
        ADD_LOGICAL_TARGET("cef_sandbox_lib" "${JAVAN_SANDBOX_DEBUG}" "${JAVAN_SANDBOX_RELEASE}")
    endif()
    target_link_libraries(JavanBrowser PRIVATE cef_sandbox_lib ${CEF_SANDBOX_STANDARD_LIBS})
    target_compile_definitions(JavanBrowser PRIVATE JAVAN_USE_SANDBOX=1)
endif()

# کپی خودکار فایل‌های DLL و Resources کرومیوم در کنار JavanBrowser.exe
COPY_FILES("JavanBrowser" "${CEF_BINARY_FILES}" "${CEF_BINARY_DIR}" "${CMAKE_CURRENT_BINARY_DIR}")
COPY_FILES("JavanBrowser" "${CEF_RESOURCE_FILES}" "${CEF_RESOURCE_DIR}" "${CMAKE_CURRENT_BINARY_DIR}")

# کپی خودکار پوشه رابط کاربری (داشبورد و سایدبار)
add_custom_command(TARGET JavanBrowser POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
    "${CMAKE_CURRENT_SOURCE_DIR}/ui"
    "${CMAKE_CURRENT_BINARY_DIR}/ui"
)
