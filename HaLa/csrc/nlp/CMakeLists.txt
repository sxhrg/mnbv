# NLP Module CMakeLists.txt

set(NLP_SOURCES
    text/encoding.c
    text/tokenizer.c
    semantic/similarity.c
    retrieval/bm25.c
    knowledge/knowledge_graph.c
)

add_library(hala_nlp STATIC ${NLP_SOURCES})

target_include_directories(hala_nlp PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/../include
)

target_link_libraries(hala_nlp
    hala_core
)

# Add subdirectories for extended NLP modules
add_subdirectory(pretrained)
add_subdirectory(advanced)
add_subdirectory(generation)
add_subdirectory(dialogue)
add_subdirectory(classification)
add_subdirectory(retrieval)

# Install headers
install(FILES
    ${CMAKE_CURRENT_SOURCE_DIR}/../include/hala_nlp.h
    DESTINATION include
)

# Install library
install(TARGETS hala_nlp
    ARCHIVE DESTINATION lib
    LIBRARY DESTINATION lib
)
