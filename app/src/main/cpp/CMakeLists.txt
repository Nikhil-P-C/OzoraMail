# Ozora Mail - native build (Android via Gradle, or desktop: cmake -S app/src/main/cpp -B build)
cmake_minimum_required(VERSION 3.22.1)
project(ozoramail LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# ---- where things live --------------------------------------------------------------------------------------------
# The Ozora 2D framework ships inside this repository (./framework). SDL3 + SDL3_ttf are expected in
#   app/src/main/cpp/vendor/{SDL3,SDL_ttf}      (same layout as the Ozora game project - copy or symlink it), or
# installed on the system / CMAKE_PREFIX_PATH for desktop builds.
set(OZORA_FRAMEWORK_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../../../../framework" CACHE PATH "Ozora 2D framework")
set(OZORA_VENDOR_DIR "${CMAKE_CURRENT_SOURCE_DIR}/vendor" CACHE PATH "Vendored SDL sources")

if(EXISTS "${OZORA_VENDOR_DIR}/SDL3/CMakeLists.txt")
    message(STATUS "OzoraMail: building vendored SDL from ${OZORA_VENDOR_DIR}")
    if(ANDROID)
        set(SDL_STATIC OFF CACHE BOOL "" FORCE)
        set(SDL_SHARED ON CACHE BOOL "" FORCE)
    endif()
    add_subdirectory(${OZORA_VENDOR_DIR}/SDL3 sdl3 EXCLUDE_FROM_ALL)

    set(SDL_DISABLE_VERSIONING ON)
    set(SDLTTF_VENDORED ON)
    add_subdirectory(${OZORA_VENDOR_DIR}/SDL_ttf sdl3_ttf EXCLUDE_FROM_ALL)
else()
    find_package(SDL3 REQUIRED CONFIG)
    find_package(SDL3_ttf REQUIRED CONFIG)
endif()

# ---- TLS (mbedTLS): IMAPS 993 + SMTP STARTTLS 587 with certificate verification ---------------------------------------
# Order: vendor/mbedtls (copy of github.com/Mbed-TLS/mbedtls, tag v3.6.x, with its submodules) -> system package ->
# downloaded automatically from GitHub at configure time.
if(EXISTS "${OZORA_VENDOR_DIR}/mbedtls/CMakeLists.txt")
    set(ENABLE_PROGRAMS OFF CACHE BOOL "" FORCE)
    set(ENABLE_TESTING OFF CACHE BOOL "" FORCE)
    set(MBEDTLS_FATAL_WARNINGS OFF CACHE BOOL "" FORCE)
    add_subdirectory(${OZORA_VENDOR_DIR}/mbedtls mbedtls EXCLUDE_FROM_ALL)
else()
    find_package(MbedTLS 3.6 QUIET CONFIG)
    if(NOT MbedTLS_FOUND)
        include(FetchContent)
        set(ENABLE_PROGRAMS OFF CACHE BOOL "" FORCE)
        set(ENABLE_TESTING OFF CACHE BOOL "" FORCE)
        set(MBEDTLS_FATAL_WARNINGS OFF CACHE BOOL "" FORCE)
        FetchContent_Declare(mbedtls GIT_REPOSITORY https://github.com/Mbed-TLS/mbedtls.git GIT_TAG v3.6.2 GIT_SHALLOW TRUE)
        FetchContent_MakeAvailable(mbedtls)
    endif()
endif()
if(NOT TARGET MbedTLS::mbedtls)
    add_library(MbedTLS::mbedtls ALIAS mbedtls)
    add_library(MbedTLS::mbedx509 ALIAS mbedx509)
    add_library(MbedTLS::mbedcrypto ALIAS mbedcrypto)
endif()

# A mail client plays no audio and shows no bitmaps: build the framework with TrueType only.
set(FW_WITH_MIXER OFF CACHE BOOL "" FORCE)
set(FW_WITH_IMAGE OFF CACHE BOOL "" FORCE)
add_subdirectory(${OZORA_FRAMEWORK_DIR} ${CMAKE_CURRENT_BINARY_DIR}/fw)

set(OZORAMAIL_SOURCES
    main.cpp MailApp.cpp
    core/Time.cpp core/Store.cpp core/Files.cpp platform/Notify.cpp core/Watcher.cpp
    net/Conn.cpp mail/Mime.cpp mail/Imap.cpp mail/Smtp.cpp
    backend/MockBackend.cpp backend/ImapBackend.cpp
    ui/Painter.cpp ui/Look.cpp ui/Gui.cpp ui/TextEdit.cpp
    screens/Toast.cpp screens/Banner.cpp screens/MailboxState.cpp screens/ThreadState.cpp screens/ComposeState.cpp screens/LoginState.cpp screens/AccountsState.cpp)

if(ANDROID)
    add_library(main SHARED ${OZORAMAIL_SOURCES})      # SDLActivity loads libmain.so
    set(OZORAMAIL_TARGET main)
else()
    add_executable(ozoramail ${OZORAMAIL_SOURCES})
    set(OZORAMAIL_TARGET ozoramail)
endif()
target_include_directories(${OZORAMAIL_TARGET} PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_definitions(${OZORAMAIL_TARGET} PRIVATE SDL_DISABLE_HIDAPI)
target_link_libraries(${OZORAMAIL_TARGET} PRIVATE fw SDL3::SDL3 SDL3_ttf::SDL3_ttf MbedTLS::mbedtls MbedTLS::mbedx509 MbedTLS::mbedcrypto)
if(ANDROID)
    target_link_libraries(${OZORAMAIL_TARGET} PRIVATE log android)
else()
    # desktop: fonts live next to the executable (on Android they are read from the APK's assets/)
    add_custom_command(TARGET ${OZORAMAIL_TARGET} POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_directory ${CMAKE_CURRENT_SOURCE_DIR}/../assets $<TARGET_FILE_DIR:${OZORAMAIL_TARGET}>/assets)
endif()
