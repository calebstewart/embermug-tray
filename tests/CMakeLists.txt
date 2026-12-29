find_package(Qt6 REQUIRED COMPONENTS Test)

# Test for types utilities
add_executable(test_types test_types.cpp)
target_link_libraries(test_types PRIVATE Ember::ember Qt6::Test)
add_test(NAME test_types COMMAND test_types)

# Test for Mug static methods
add_executable(test_mug test_mug.cpp)
target_link_libraries(test_mug PRIVATE Ember::ember Qt6::Test)
add_test(NAME test_mug COMMAND test_mug)

# Notification rules, presets and formatting (app core)
add_executable(test_transitions test_transitions.cpp)
target_link_libraries(test_transitions PRIVATE embermug-app-core Qt6::Test)
add_test(NAME test_transitions COMMAND test_transitions)

# Strata tile dictionary (app core)
add_executable(test_tilestate test_tilestate.cpp)
target_link_libraries(test_tilestate PRIVATE embermug-app-core Qt6::Test)
add_test(NAME test_tilestate COMMAND test_tilestate)

# Portal notification payload (app core)
add_executable(test_portalnotice test_portalnotice.cpp)
target_link_libraries(test_portalnotice PRIVATE embermug-app-core Qt6::Test)
add_test(NAME test_portalnotice COMMAND test_portalnotice)
