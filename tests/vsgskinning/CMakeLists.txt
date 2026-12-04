set(SOURCES vsgskinning.cpp)

add_executable(vsgskinning ${SOURCES})
target_link_libraries(vsgskinning vsg::vsg vsgXchange::vsgXchange)

install(TARGETS vsgskinning RUNTIME DESTINATION bin)
