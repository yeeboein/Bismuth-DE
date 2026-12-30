add_executable(coretest coretest.cpp)
target_link_libraries(coretest PRIVATE bismuthcore Qt6::Test Qt6::Gui)
add_test(NAME core COMMAND coretest)
set_tests_properties(core PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
