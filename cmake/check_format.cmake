find_program(CLANG_FORMAT clang-format REQUIRED)

get_filename_component(root "${CMAKE_CURRENT_LIST_DIR}/.." ABSOLUTE)
file(GLOB_RECURSE sources
    "${root}/core/*.hpp" "${root}/core/*.cpp"
    "${root}/cli/*.cpp" "${root}/bench/*.cpp" "${root}/match/*.cpp" "${root}/bindings/*.cpp"
    "${root}/tests/*.hpp" "${root}/tests/*.cpp"
)

execute_process(
    COMMAND "${CLANG_FORMAT}" --dry-run --Werror ${sources}
    RESULT_VARIABLE result
)
if(result)
    message(FATAL_ERROR "Some files are not formatted. Run clang-format -i on the files listed above.")
endif()
