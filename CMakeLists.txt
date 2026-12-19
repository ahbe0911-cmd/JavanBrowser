cmake_minimum_required(VERSION 3.24)
project(JavanBrowser VERSION 2.0.1 LANGUAGES C CXX)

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
    src/licensing/hwid.h
    src/licensing/hwid.cpp
    src/licensing/license_manager.h
    src/licensing/license_manager.cpp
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

set(CEF_TARGET_OUT_DIR "${CMAKE_CURRENT_BINARY_DIR}")
if(JAVAN_USE_SANDBOX AND EXISTS "${CEF_ROOT}/Release/bootstrap.exe")
    add_library(JavanBrowser SHARED ${JAVAN_SOURCES})
    SET_LIBRARY_TARGET_PROPERTIES(JavanBrowser)
    COPY_SINGLE_FILE(JavanBrowser "${CEF_BINARY_DIR}/bootstrap.exe" "${CEF_TARGET_OUT_DIR}/JavanBrowser.exe")
    SET_LPAC_ACLS(JavanBrowser)
    message(STATUS "Windows sandbox enabled via CEF bootstrap")
else()
    add_executable(JavanBrowser WIN32 ${JAVAN_SOURCES})
    SET_EXECUTABLE_TARGET_PROPERTIES(JavanBrowser)
    if(JAVAN_USE_SANDBOX)
        find_library(JAVAN_SANDBOX_RELEASE NAMES cef_sandbox PATHS "${CEF_ROOT}/Release" NO_DEFAULT_PATH REQUIRED)
        target_link_libraries(JavanBrowser PRIVATE "${JAVAN_SANDBOX_RELEASE}" ${CEF_SANDBOX_STANDARD_LIBS})
        target_compile_definitions(JavanBrowser PRIVATE JAVAN_USE_SANDBOX=1)
    else()
        message(WARNING "Explicit development build without sandbox")
    endif()
endif()

set(JAVAN_PUBLIC_KEY "$ENV{JAVAN_PUBLIC_KEY}" CACHE STRING "ECDSA P-256 public X and Y in hex")
if(JAVAN_PUBLIC_KEY)
    string(LENGTH "${JAVAN_PUBLIC_KEY}" key_length)
    if(NOT key_length EQUAL 128 OR NOT JAVAN_PUBLIC_KEY MATCHES "^[0-9a-fA-F]+$")
        message(FATAL_ERROR "Invalid JAVAN_PUBLIC_KEY")
    endif()
else()
    message(STATUS "Trial build: no issuer public key configured")
endif()
target_compile_definitions(JavanBrowser PRIVATE JAVAN_PUBLIC_KEY="${JAVAN_PUBLIC_KEY}" JAVAN_VERSION="${PROJECT_VERSION}")
target_include_directories(JavanBrowser PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/src"
    "${CMAKE_CURRENT_SOURCE_DIR}/third_party/sqlite"
    "${CEF_ROOT}"
)

# اعمال تنظیمات استاندارد ویندوز و Runtime Library منطبق با CEF
if(MSVC)
    target_compile_options(JavanBrowser PRIVATE $<$<COMPILE_LANGUAGE:CXX>:/EHsc>)
endif()
add_dependencies(JavanBrowser libcef_dll_wrapper)

target_link_libraries(JavanBrowser PRIVATE
    libcef_lib
    libcef_dll_wrapper
    bcrypt
    dbghelp
    advapi32
    shell32
    ole32
    crypt32
    gdi32
    ${CEF_STANDARD_LIBS}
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
add_custom_command(TARGET JavanBrowser POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${CMAKE_CURRENT_SOURCE_DIR}/LICENSE"
        "${CMAKE_CURRENT_SOURCE_DIR}/THIRD_PARTY_NOTICES.txt"
        "${CMAKE_CURRENT_SOURCE_DIR}/installer/CHROMIUM-LICENSE.txt"
        "${CMAKE_CURRENT_BINARY_DIR}"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${CEF_ROOT}/LICENSE.txt" "${CMAKE_CURRENT_BINARY_DIR}/CEF-LICENSE.txt"
    VERBATIM
)
