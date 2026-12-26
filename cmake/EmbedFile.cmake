# Writes a file as a C array: cmake -D INPUT=<file> -D OUTPUT=<file.c> -D NAME=<variable> -P EmbedFile.cmake
file(READ "${INPUT}" bytes HEX)
string(REGEX REPLACE "(................................)" "\\1\n" bytes "${bytes}")
string(REGEX REPLACE "([0-9a-f][0-9a-f])" "0x\\1," bytes "${bytes}")
file(WRITE "${OUTPUT}"
    "const unsigned char ${NAME}[] = {\n${bytes}\n};\nconst unsigned int ${NAME}Size = sizeof(${NAME});\n")
