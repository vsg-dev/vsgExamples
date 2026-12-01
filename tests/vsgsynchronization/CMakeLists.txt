set(SOURCES vsgsynchronization.cpp)

add_executable(vsgsynchronization ${SOURCES})
target_link_libraries(vsgsynchronization vsg::vsg)

install(TARGETS vsgsynchronization RUNTIME DESTINATION bin)
