# Uses the SDL and FreeType of the system when they are there, and downloads them otherwise.
# Give FETCHCONTENT_TRY_FIND_PACKAGE_MODE=NEVER to build them into the program, which makes it run on its own.
include(FetchContent)

if(ANDROID)
    # The Java part of SDL loads the library by its name.
    set(SDL_SHARED ON)
    set(SDL_STATIC OFF)
    set(FETCHCONTENT_TRY_FIND_PACKAGE_MODE NEVER)
else()
    set(SDL_SHARED OFF)
    set(SDL_STATIC ON)
endif()
set(SDL_TEST_LIBRARY OFF)
FetchContent_Declare(SDL3
    URL https://github.com/libsdl-org/SDL/releases/download/release-3.4.22/SDL3-3.4.22.tar.gz
    URL_HASH SHA256=60311d7eb782ba4db8dcf29c01c25e04071973a464a31dd96016dcdbe3ec9427
    FIND_PACKAGE_ARGS 3.4 CONFIG)

set(FT_DISABLE_ZLIB ON)
set(FT_DISABLE_BZIP2 ON)
set(FT_DISABLE_PNG ON)
set(FT_DISABLE_HARFBUZZ ON)
set(FT_DISABLE_BROTLI ON)
FetchContent_Declare(Freetype
    URL https://download.savannah.gnu.org/releases/freetype/freetype-2.14.3.tar.xz
    URL_HASH SHA256=36bc4f1cc413335368ee656c42afca65c5a3987e8768cc28cf11ba775e785a5f
    EXCLUDE_FROM_ALL
    FIND_PACKAGE_ARGS)

FetchContent_MakeAvailable(SDL3 Freetype)
if(NOT TARGET Freetype::Freetype)
    add_library(Freetype::Freetype ALIAS freetype)
endif()

# Read ZIP, 7z and RAR without relying on unpacking tools or shared libraries on the user's machine.
block(PROPAGATE zlib_SOURCE_DIR xz_SOURCE_DIR libarchive_SOURCE_DIR)
    set(FETCHCONTENT_TRY_FIND_PACKAGE_MODE NEVER)
    set(BUILD_SHARED_LIBS OFF)
    set(BUILD_TESTING OFF)
    set(ZLIB_BUILD_SHARED OFF)
    set(ZLIB_BUILD_TESTING OFF)
    set(ZLIB_INSTALL OFF)
    FetchContent_Declare(zlib
        URL https://github.com/madler/zlib/releases/download/v1.4/zlib-1.4.tar.xz
        URL_HASH SHA256=4f11c512053d7bab8d9e9b89bde3575add3e4c50a383b42ef6cb837035fc5a7c
        EXCLUDE_FROM_ALL)

    set(XZ_NLS OFF)
    set(XZ_TOOL_XZ OFF)
    set(XZ_TOOL_XZDEC OFF)
    set(XZ_TOOL_LZMADEC OFF)
    set(XZ_TOOL_LZMAINFO OFF)
    set(XZ_DOC OFF)
    FetchContent_Declare(xz
        URL https://github.com/tukaani-project/xz/releases/download/v5.8.5/xz-5.8.5.tar.xz
        URL_HASH SHA256=753b33d20371fc0765e202763ef7771000b255fcb0b73951cf8c2baa86be47d2
        EXCLUDE_FROM_ALL)
    FetchContent_MakeAvailable(zlib xz)

    # Use the two libraries above instead of looking for system codecs.
    foreach(feature WERROR OPENSSL MD LIBB2 LZ4 LZMA ZSTD ZLIB BZip2 LIBXML2 BSDXML EXPAT WIN32_XMLLITE
            PCREPOSIX PCRE2POSIX CNG TAR CPIO CAT UNZIP XATTR ACL TEST INSTALL)
        set(ENABLE_${feature} OFF)
    endforeach()
    set(HAVE_ZLIB_H 1)
    set(HAVE_LIBZ 1)
    set(HAVE_LZMA_H 1)
    set(HAVE_LIBLZMA 1)
    FetchContent_Declare(libarchive
        URL https://github.com/libarchive/libarchive/releases/download/v3.8.12/libarchive-3.8.12.tar.xz
        URL_HASH SHA256=eee4c0cd98fd69ca77fa1d8aaca8fc5ecbb93551f3f577ab4fa81cee86faa950
        EXCLUDE_FROM_ALL)
    FetchContent_MakeAvailable(libarchive)
    target_link_libraries(archive_static zlibstatic liblzma)
    target_include_directories(archive_static PRIVATE ${xz_SOURCE_DIR}/src/liblzma/api)
    target_compile_definitions(archive_static PRIVATE LZMA_API_STATIC)
    target_compile_definitions(archive_static INTERFACE LIBARCHIVE_STATIC)
endblock()
