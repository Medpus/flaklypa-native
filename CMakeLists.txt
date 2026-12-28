cmake_minimum_required(VERSION 3.28)
project(flaklypa VERSION 1.4.0 LANGUAGES C)

if(MSVC)
    message(FATAL_ERROR "Visual Studio's compiler cannot build this. Use Clang or GCC, for example from MSYS2.")
endif()
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release)
endif()

include(cmake/Libraries.cmake)

foreach(font Regular Bold)
    string(TOLOWER ${font} name)
    set(input ${CMAKE_SOURCE_DIR}/assets/NotoSans-${font}.ttf)
    set(output ${CMAKE_BINARY_DIR}/fonts/${name}.c)
    add_custom_command(OUTPUT ${output}
        COMMAND ${CMAKE_COMMAND} -D INPUT=${input} -D OUTPUT=${output} -D NAME=FONTDATA_${name}
            -P ${CMAKE_SOURCE_DIR}/cmake/EmbedFile.cmake
        DEPENDS ${input} ${CMAKE_SOURCE_DIR}/cmake/EmbedFile.cmake)
    list(APPEND fonts ${output})
endforeach()

set(icon ${CMAKE_BINARY_DIR}/icon.c)
add_custom_command(OUTPUT ${icon}
    COMMAND ${CMAKE_COMMAND} -D INPUT=${CMAKE_SOURCE_DIR}/assets/icon.png -D OUTPUT=${icon} -D NAME=ICON_png
        -P ${CMAKE_SOURCE_DIR}/cmake/EmbedFile.cmake
    DEPENDS assets/icon.png cmake/EmbedFile.cmake)

option(FLAKLYPA_TOUCH "Enable on-screen touch controls" ${ANDROID})

file(GLOB_RECURSE sources CONFIGURE_DEPENDS src/*.c src/*.h)
if(NOT ANDROID)
    list(FILTER sources EXCLUDE REGEX "/src/platform/android\\.c$")
endif()
if(NOT FLAKLYPA_TOUCH)
    list(FILTER sources EXCLUDE REGEX "/src/platform/touch\\.c$")
endif()
if(ANDROID)
    add_library(flaklypa SHARED ${sources} ${fonts} ${icon})
else()
    add_executable(flaklypa WIN32 MACOSX_BUNDLE ${sources} ${fonts} ${icon})
endif()
set_target_properties(flaklypa PROPERTIES C_STANDARD 11 C_EXTENSIONS ON)
if(NOT APPLE AND NOT ANDROID)
    set_target_properties(flaklypa PROPERTIES OUTPUT_NAME "flaklypa-native")
endif()
target_include_directories(flaklypa PRIVATE src)
target_include_directories(flaklypa SYSTEM PRIVATE third_party)
target_compile_definitions(flaklypa PRIVATE FLAKLYPA_VERSION="${PROJECT_VERSION}")
if(FLAKLYPA_TOUCH)
    target_compile_definitions(flaklypa PRIVATE FLAKLYPA_TOUCH=1)
endif()
target_link_libraries(flaklypa PRIVATE SDL3::SDL3 Freetype::Freetype archive_static)
if(NOT WIN32)
    target_link_libraries(flaklypa PRIVATE m)
endif()

# The game counts on what Visual C++ 6.0 does with memory, numbers that become too large, and plain chars.
set(game_options -fno-strict-aliasing -fwrapv -fsigned-char -ffp-contract=off "SHELL:-include platform/crt.h")

# The original keeps intermediate float results in x87 registers with 53 bits of precision.
include(CheckCCompilerFlag)
check_c_compiler_flag("-ffp-eval-method=double" HAVE_FP_EVAL_DOUBLE)
if(HAVE_FP_EVAL_DOUBLE)
    list(APPEND game_options -ffp-eval-method=double)
endif()
target_compile_options(flaklypa PRIVATE ${game_options})

if(WIN32)
    enable_language(RC)
    configure_file(cmake/flaklypa.rc.in ${CMAKE_BINARY_DIR}/flaklypa.rc @ONLY)
    target_sources(flaklypa PRIVATE ${CMAKE_BINARY_DIR}/flaklypa.rc)
    set_property(SOURCE ${CMAKE_BINARY_DIR}/flaklypa.rc PROPERTY OBJECT_DEPENDS ${CMAKE_SOURCE_DIR}/assets/icon.ico)
    target_link_options(flaklypa PRIVATE -static)
elseif(APPLE)
    set(icon ${CMAKE_SOURCE_DIR}/assets/icon.icns)
    target_sources(flaklypa PRIVATE ${icon})
    set_source_files_properties(${icon} PROPERTIES MACOSX_PACKAGE_LOCATION Resources)
    set_target_properties(flaklypa PROPERTIES
        OUTPUT_NAME "Flåklypa Grand Prix"
        MACOSX_BUNDLE_BUNDLE_NAME "Flåklypa Grand Prix"
        MACOSX_BUNDLE_GUI_IDENTIFIER no.flaklypa-native.flaklypa
        MACOSX_BUNDLE_BUNDLE_VERSION ${PROJECT_VERSION}
        MACOSX_BUNDLE_SHORT_VERSION_STRING ${PROJECT_VERSION}
        MACOSX_BUNDLE_ICON_FILE icon.icns)
elseif(ANDROID)
    include(cmake/AndroidLicenses.cmake)
    return()
else()
    include(GNUInstallDirs)
    install(TARGETS flaklypa)
    install(FILES assets/flaklypa.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications RENAME flaklypa-native.desktop)
    install(FILES assets/icon.png DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/256x256/apps RENAME flaklypa-native.png)
endif()

include(cmake/Portable.cmake)
