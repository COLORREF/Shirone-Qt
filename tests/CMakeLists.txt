find_package(Qt6 REQUIRED COMPONENTS Test)

function(shirone_test name source)
    add_executable(${name} "qt/${source}.cpp")
    target_include_directories(${name} PRIVATE "${PROJECT_SOURCE_DIR}/src/Widgets/Markdown")
    target_link_libraries(${name} PRIVATE shirone_objects Qt6::Test)
    add_test(NAME ${name} COMMAND ${name} -platform offscreen)
    set_tests_properties(${name} PROPERTIES
            WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}"
            ENVIRONMENT "QT_QUICK_BACKEND=software;QT_FORCE_STDERR_LOGGING=1"
            ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
            TIMEOUT 90)
endfunction()

shirone_test(markdown_contract Contract)
shirone_test(markdown_media MediaTests)
shirone_test(display_settings DisplayTests)
shirone_test(controls ControlsTests)
