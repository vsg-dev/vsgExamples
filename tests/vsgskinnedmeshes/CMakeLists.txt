set(SOURCES vsgskinnedmeshes.cpp)

add_executable(vsgskinnedmeshes ${SOURCES})
target_link_libraries(vsgskinnedmeshes vsg::vsg vsgXchange::vsgXchange)

install(TARGETS vsgskinnedmeshes RUNTIME DESTINATION bin)
