add_library(stengine STATIC
    src/StLexer.cpp
    src/StParser.cpp
    src/StCodegen.cpp
    src/StEngine.cpp
)

target_include_directories(stengine PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/include
)

target_link_libraries(stengine PUBLIC common)
