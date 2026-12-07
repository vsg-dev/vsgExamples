set(SOURCES vsgskeletonroots.cpp)

add_executable(vsgskeletonroots ${SOURCES})
target_link_libraries(vsgskeletonroots vsg::vsg vsgXchange::vsgXchange)

install(TARGETS vsgskeletonroots RUNTIME DESTINATION bin)
