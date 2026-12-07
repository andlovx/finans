# Plays computer players against each other and reports how often each wins.
qt_add_executable(finans-arena main.cpp)
target_link_libraries(finans-arena PRIVATE finans_ai finans_core)
