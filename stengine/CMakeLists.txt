add_library(stengine STATIC
    src/StLexer.cpp
    src/StParser.cpp
    src/StCodegen.cpp
    src/StEngine.cpp
    src/StTypeLeaves.cpp   # 声明类型 -> 叶子槽清单（OPC UA 结构化符号与符号页共用）
)

target_include_directories(stengine PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/include
)

target_link_libraries(stengine PUBLIC common)
