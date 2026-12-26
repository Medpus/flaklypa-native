# A separate component keeps the portable layout out of a normal system install.
install(TARGETS flaklypa
    RUNTIME DESTINATION . COMPONENT Portable EXCLUDE_FROM_ALL
    BUNDLE DESTINATION . COMPONENT Portable EXCLUDE_FROM_ALL)
install(FILES docs/third-party.md DESTINATION docs COMPONENT Portable EXCLUDE_FROM_ALL)
install(FILES assets/OFL.txt DESTINATION assets COMPONENT Portable EXCLUDE_FROM_ALL)
if(sdl3_SOURCE_DIR)
    install(FILES ${sdl3_SOURCE_DIR}/LICENSE.txt
        DESTINATION licenses COMPONENT Portable RENAME SDL3.txt EXCLUDE_FROM_ALL)
endif()
if(freetype_SOURCE_DIR)
    install(FILES ${freetype_SOURCE_DIR}/docs/FTL.TXT
        DESTINATION licenses COMPONENT Portable RENAME FreeType.txt EXCLUDE_FROM_ALL)
endif()
install(FILES ${libarchive_SOURCE_DIR}/COPYING
    DESTINATION licenses COMPONENT Portable RENAME libarchive.txt EXCLUDE_FROM_ALL)
install(FILES ${zlib_SOURCE_DIR}/LICENSE
    DESTINATION licenses COMPONENT Portable RENAME zlib.txt EXCLUDE_FROM_ALL)
install(FILES ${xz_SOURCE_DIR}/COPYING.0BSD
    DESTINATION licenses COMPONENT Portable RENAME liblzma.txt EXCLUDE_FROM_ALL)
