# Copy the third-party licenses that Portable.cmake ships next to desktop builds into Android APK assets.
if(ANDROID_ASSETS_DIR)
    foreach(license
            ${CMAKE_SOURCE_DIR}/docs/third-party.md=third-party.md
            ${CMAKE_SOURCE_DIR}/assets/OFL.txt=NotoSans.txt
            ${sdl3_SOURCE_DIR}/LICENSE.txt=SDL3.txt
            ${freetype_SOURCE_DIR}/docs/FTL.TXT=FreeType.txt
            ${libarchive_SOURCE_DIR}/COPYING=libarchive.txt
            ${zlib_SOURCE_DIR}/LICENSE=zlib.txt
            ${xz_SOURCE_DIR}/COPYING.0BSD=liblzma.txt)
        string(REPLACE "=" ";" license ${license})
        list(GET license 0 input)
        list(GET license 1 name)
        configure_file(${input} ${ANDROID_ASSETS_DIR}/licenses/${name} COPYONLY)
    endforeach()
endif()
