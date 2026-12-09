set(SOURCES vsgprint.cpp)

add_executable(vsgprint ${SOURCES})

target_link_libraries(vsgprint vsg::vsg)

if (vsgXchange_FOUND)
    target_compile_definitions(vsgprint PRIVATE vsgXchange_FOUND)
    target_link_libraries(vsgprint vsgXchange::vsgXchange)
endif()

install(TARGETS vsgprint RUNTIME DESTINATION bin)
