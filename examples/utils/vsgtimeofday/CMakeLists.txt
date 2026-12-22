set(SOURCES
    vsgtimeofday.cpp
)

add_executable(vsgtimeofday ${SOURCES})

target_link_libraries(vsgtimeofday vsg::vsg)

if (vsgXchange_FOUND)
    target_compile_definitions(vsgtimeofday PRIVATE vsgXchange_FOUND)
    target_link_libraries(vsgtimeofday vsgXchange::vsgXchange)
endif()

install(TARGETS vsgtimeofday RUNTIME DESTINATION bin)
