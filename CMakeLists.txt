cmake_minimum_required(VERSION 3.21)
project(SlacLauncher LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)  # resources/resources.qrc (логотип внутри exe)
if(WIN32)
    enable_language(RC)  # иконка exe (resources/app.rc)
endif()

find_package(CURL REQUIRED)
find_package(OpenSSL REQUIRED)
find_package(nlohmann_json CONFIG REQUIRED)
find_package(Qt6 REQUIRED COMPONENTS Widgets)
# WebP: у Qt нет встроенного декодера, а иконки Modrinth часто в .webp
find_package(WebP CONFIG QUIET)

# ---- ядро (без GUI): аккаунты, версии, сборки, моды ----
add_library(slac_core STATIC
    src/util.cpp
    src/i18n.cpp
    src/accounts.cpp
    src/launcher.cpp
    src/mods.cpp
    src/modrinth.cpp
    src/versions.cpp
    src/updater.cpp
    src/translations.cpp
    src/modconfig.cpp
)
# Версия лаунчера и репозиторий для обновлений задаются в src/updater.hpp

# API-ключ CurseForge, вшиваемый в лаунчер. В код и в git его не кладём:
#  - на GitHub Actions он берётся из секрета CURSEFORGE_API_KEY (переменная окружения SLAC_CURSEFORGE_KEY);
#  - локально — из переменной окружения SLAC_CURSEFORGE_KEY или -DSLAC_CURSEFORGE_KEY=...
# Без ключа лаунчер тоже собирается — тогда ключ CurseForge вводится в настройках.
set(SLAC_CURSEFORGE_KEY "" CACHE STRING "API-ключ CurseForge, вшиваемый в лаунчер (не коммитить)")
set(_slac_cf_key "${SLAC_CURSEFORGE_KEY}")
if(NOT _slac_cf_key AND DEFINED ENV{SLAC_CURSEFORGE_KEY})
    set(_slac_cf_key "$ENV{SLAC_CURSEFORGE_KEY}")
endif()
# убираем пробелы, переносы строк и кавычки, случайно попавшие в секрет при копировании
string(REGEX REPLACE "[ \t\r\n]" "" _slac_cf_key "${_slac_cf_key}")
string(REGEX REPLACE "^[\"']+" "" _slac_cf_key "${_slac_cf_key}")
string(REGEX REPLACE "[\"']+$" "" _slac_cf_key "${_slac_cf_key}")
if(_slac_cf_key)
    string(LENGTH "${_slac_cf_key}" _slac_cf_len)
    message(STATUS "CurseForge: длина ключа ${_slac_cf_len}")
    # ключ передаётся через сгенерированный заголовок, а не командной строкой (в нём есть символы $)
    file(CONFIGURE OUTPUT "${CMAKE_BINARY_DIR}/generated/slac_secrets.h"
         CONTENT "#pragma once\n#define SLAC_CURSEFORGE_KEY \"@_slac_cf_key@\"\n" @ONLY)
    target_include_directories(slac_core PUBLIC "${CMAKE_BINARY_DIR}/generated")
    target_compile_definitions(slac_core PUBLIC SLAC_HAS_SECRETS)
    message(STATUS "CurseForge: встроенный API-ключ будет вшит в лаунчер")
else()
    file(REMOVE "${CMAKE_BINARY_DIR}/generated/slac_secrets.h")
    message(STATUS "CurseForge: встроенного API-ключа нет (SLAC_CURSEFORGE_KEY не задан)")
endif()
target_include_directories(slac_core PUBLIC src)
target_link_libraries(slac_core PUBLIC
    CURL::libcurl
    OpenSSL::Crypto
    nlohmann_json::nlohmann_json
)

# ---- графический лаунчер ----
add_executable(SlacLauncher WIN32
    src/gui/main.cpp
    src/gui/MainWindow.cpp
    src/gui/MainWindow.h
    src/gui/CreateInstanceDialog.cpp
    src/gui/CreateInstanceDialog.h
    src/gui/AccountsDialog.cpp
    src/gui/AccountsDialog.h
    src/gui/SettingsDialog.cpp
    src/gui/SettingsDialog.h
    src/gui/InstanceDialog.cpp
    src/gui/InstanceDialog.h
    src/gui/ImageUtil.h
    src/gui/QtTranslation.h
    src/gui/GameLog.h
    src/gui/JavaDialog.cpp
    src/gui/ModVersionDialog.cpp
    src/gui/ModVersionDialog.h
    src/gui/ConfigPage.cpp
    src/gui/ConfigPage.h
    src/gui/ToggleSwitch.h
    src/gui/UpdateDialog.cpp
    src/gui/UpdateDialog.h
    src/gui/JavaDialog.h
    src/gui/ModsDialog.cpp
    src/gui/ModsDialog.h
    src/gui/ProgressDialog.cpp
    src/gui/ProgressDialog.h
    src/gui/Skins.h
    src/gui/Async.h
    src/gui/Common.h
    src/gui/Theme.h
    resources/resources.qrc
)
if(WIN32)
    target_sources(SlacLauncher PRIVATE resources/app.rc)
endif()
target_link_libraries(SlacLauncher PRIVATE slac_core Qt6::Widgets)
if(WebP_FOUND)
    target_link_libraries(SlacLauncher PRIVATE WebP::webp)
    target_compile_definitions(SlacLauncher PRIVATE SLAC_HAS_WEBP)
else()
    message(WARNING "libwebp не найден: иконки модов в формате WebP показываться не будут")
endif()

# Copy Qt runtime DLLs and the Windows platform plugin beside SlacLauncher.exe.
if(WIN32)
    get_filename_component(_qt_install_prefix "${Qt6_DIR}/../../.." ABSOLUTE)
    find_program(WINDEPLOYQT_EXECUTABLE
        NAMES windeployqt.exe windeployqt
        HINTS "${_qt_install_prefix}/bin"
        NO_DEFAULT_PATH
    )

    if(WINDEPLOYQT_EXECUTABLE)
        add_custom_command(TARGET SlacLauncher POST_BUILD
            COMMAND "${WINDEPLOYQT_EXECUTABLE}"
                    "$<IF:$<CONFIG:Debug>,--debug,--release>"
                    --compiler-runtime
                    --no-translations
                    "$<TARGET_FILE:SlacLauncher>"
            COMMENT "Deploying Qt runtime dependencies for SlacLauncher"
            VERBATIM
        )
        # Переводы стандартных диалогов Qt (русский и украинский), если они есть в этой сборке Qt
        if(EXISTS "${_qt_install_prefix}/translations/qtbase_ru.qm" AND EXISTS "${_qt_install_prefix}/translations/qtbase_uk.qm")
        add_custom_command(TARGET SlacLauncher POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:SlacLauncher>/translations"
            COMMAND ${CMAKE_COMMAND} -E copy_if_different
                    "${_qt_install_prefix}/translations/qtbase_ru.qm"
                    "${_qt_install_prefix}/translations/qtbase_uk.qm"
                    "$<TARGET_FILE_DIR:SlacLauncher>/translations"
            VERBATIM
        )
        else()
            message(WARNING "В Qt нет qtbase_ru.qm / qtbase_uk.qm — стандартные кнопки Qt будут на английском")
        endif()
    else()
        message(WARNING "windeployqt was not found in ${_qt_install_prefix}/bin. Qt DLLs must be deployed manually.")
    endif()
endif()

# ---- консольная версия ----
add_executable(slac-cli src/main.cpp)
target_link_libraries(slac-cli PRIVATE slac_core)

if(MSVC)
    target_compile_options(slac_core PRIVATE /utf-8)
    target_compile_options(SlacLauncher PRIVATE /utf-8)
    target_compile_options(slac-cli PRIVATE /utf-8)
endif()