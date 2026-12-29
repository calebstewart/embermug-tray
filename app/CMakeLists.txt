qt_add_resources(APP_RESOURCES resources/resources.qrc)

# Frontend-independent state and rules, shared with the tests
add_library(embermug-app-core STATIC
    src/mugstate.cpp
    src/portalnotice.cpp
    src/tilestate.cpp
)
target_include_directories(embermug-app-core PUBLIC src)
target_link_libraries(embermug-app-core PUBLIC Ember::ember Qt6::Core Qt6::DBus)

add_executable(embermug-tray
    src/main.cpp
    src/background.cpp
    src/devicemonitor.cpp
    src/connectionmanager.cpp
    src/mugsession.cpp
    src/notifier.cpp
    src/stratatile.cpp
    src/trayfrontend.cpp
    ${APP_RESOURCES}
)

target_link_libraries(embermug-tray
    PRIVATE
        embermug-app-core
        Ember::ember
        Qt6::DBus
        Qt6::Widgets
        Qt6::Svg
)

install(TARGETS embermug-tray RUNTIME DESTINATION bin)
