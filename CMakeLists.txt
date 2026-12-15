cmake_minimum_required(VERSION 3.16)

project(SudokuSolver VERSION 0.1 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

find_package(Qt6 REQUIRED COMPONENTS Quick QuickControls2)

qt_standard_project_setup()
qt_policy(SET QTP0001 NEW)
qt_policy(SET QTP0004 NEW)

set(QT_QML_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}")

# QML 모듈 + 백엔드 로직 정적 라이브러리로 분리 (앱/테스트 공유)
qt_add_library(SudokuCore STATIC)

qt_add_qml_module(SudokuCore
    URI SudokuSolver
    QML_FILES
        qml/Main.qml
        qml/ResultDialog.qml
        qml/SudokuCell.qml
        qml/SudokuGrid.qml
        qml/StepInfoBar.qml
        qml/VisualizationSettings.qml
        qml/VisualizationOptionsDialog.qml
        qml/ControlBar.qml
    SOURCES sudoku_backend.h sudoku_backend.cpp
    SOURCES sudoku_board_state.h sudoku_board_state.cpp
    SOURCES sudoku_solver.h sudoku_solver.cpp
    SOURCES solver_worker.h solver_worker.cpp
    SOURCES sudoku_constants.h
)

target_include_directories(SudokuCore PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(SudokuCore PUBLIC Qt6::Quick Qt6::QuickControls2)

qt_add_executable(appSudokuSolver main.cpp)

# Qt for iOS sets MACOSX_BUNDLE_GUI_IDENTIFIER automatically since Qt 6.1.
# If you are developing for iOS or macOS you should consider setting an
# explicit, fixed bundle identifier manually though.
set_target_properties(appSudokuSolver PROPERTIES
    #    MACOSX_BUNDLE_GUI_IDENTIFIER com.example.appSudokuSolver
    MACOSX_BUNDLE_BUNDLE_VERSION ${PROJECT_VERSION}
    MACOSX_BUNDLE_SHORT_VERSION_STRING ${PROJECT_VERSION_MAJOR}.${PROJECT_VERSION_MINOR}
    MACOSX_BUNDLE TRUE
    WIN32_EXECUTABLE $<NOT:$<CONFIG:Debug>>
)

target_link_libraries(appSudokuSolver
    PRIVATE
        Qt6::Quick
        SudokuCore
        SudokuCoreplugin    # 정적 QML 플러그인(타입 등록/리소스 초기화)
)

# CMake 표준 테스트 모듈 (BUILD_TESTING 옵션을 자동 생성하며 기본값은 ON)
include(CTest)
if(BUILD_TESTING)
    add_subdirectory(tests)
endif()

include(GNUInstallDirs)
install(TARGETS appSudokuSolver
    BUNDLE DESTINATION .
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)
