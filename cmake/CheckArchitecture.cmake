# The core may include standard headers or headers under the public quantlab/
# namespace. It may not name concrete application adapters or other local paths.
file(GLOB_RECURSE core_files LIST_DIRECTORIES false
    "${PROJECT_ROOT}/src/*.cpp" "${PROJECT_ROOT}/include/*.hpp")
foreach(path IN LISTS core_files)
    if(path STREQUAL "${PROJECT_ROOT}/src/main.cpp")
        continue() # First-assignment demo is an application, not part of the core.
    endif()
    file(STRINGS "${path}" includes REGEX "^[ \t]*#[ \t]*include[ \t]*[<\"]")
    foreach(line IN LISTS includes)
        if(NOT line MATCHES "^[ \t]*#[ \t]*include[ \t]*(<([A-Za-z0-9_]+|quantlab/[A-Za-z0-9_]+\\.hpp)>|\"quantlab/[A-Za-z0-9_]+\\.hpp\")")
            message(FATAL_ERROR "Core dependency rule: ${path}: ${line}")
        endif()
    endforeach()
endforeach()
