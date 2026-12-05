qt_add_library(finans_ai STATIC
    aistrategy.h
    basicai.h basicai.cpp
    aidirector.h aidirector.cpp
)
target_include_directories(finans_ai PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/..")
target_link_libraries(finans_ai PUBLIC finans_core)
