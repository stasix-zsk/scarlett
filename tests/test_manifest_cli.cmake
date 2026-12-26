if(NOT DEFINED SCARLETT_CLI OR NOT DEFINED SOURCE_DIR OR NOT DEFINED TEST_DIR)
    message(FATAL_ERROR "SCARLETT_CLI, SOURCE_DIR, and TEST_DIR are required")
endif()

file(REMOVE_RECURSE "${TEST_DIR}")
file(MAKE_DIRECTORY "${TEST_DIR}/sources")
file(WRITE "${TEST_DIR}/sources/demo.cpp" [=[
int add(int a, int b) { return a + b; }
int mul(int a, int b) { return a * b; }
int main() { return add(2, 3); }
]=])
file(WRITE "${TEST_DIR}/sources/more.cpp" [=[
int inc(int n) { return n + 1; }
int square(int n) { return n * n; }
]=])
file(WRITE "${TEST_DIR}/project.json" [=[
{
  "version": 1,
  "inputs": [
    { "path": "sources/demo.cpp", "protect": ["mul"] },
    { "path": "sources/more.cpp", "protect": ["inc"] }
  ],
  "seed": { "mode": "fixed", "value": 42 },
  "output": { "directory": "generated" }
}
]=])

execute_process(
    COMMAND "${SCARLETT_CLI}" --manifest "${TEST_DIR}/project.json"
    RESULT_VARIABLE result
    OUTPUT_VARIABLE output
    ERROR_VARIABLE error
)
if(NOT result EQUAL 0)
    message(FATAL_ERROR "valid manifest failed: ${error}")
endif()
foreach(input IN ITEMS demo more)
    foreach(suffix IN ITEMS "protected.cpp" "scarlett" "meta")
        if(NOT EXISTS "${TEST_DIR}/generated/${input}.${suffix}")
            message(FATAL_ERROR "manifest did not generate ${input}.${suffix}")
        endif()
    endforeach()
endforeach()
file(READ "${TEST_DIR}/generated/demo.meta" metadata)
if(NOT metadata MATCHES "\"seed\": 42" OR
   NOT metadata MATCHES "\"name\": \"mul\", \"protected\": true")
    message(FATAL_ERROR "manifest seed or protected functions were not applied")
endif()
file(READ "${TEST_DIR}/generated/more.meta" metadata)
if(NOT metadata MATCHES "\"name\": \"inc\", \"protected\": true")
    message(FATAL_ERROR "manifest did not apply protection to the second input")
endif()

execute_process(
    COMMAND "${SCARLETT_CLI}" --manifest "${TEST_DIR}/project.json"
            --input "${SOURCE_DIR}/examples/demo.cpp" --protect add
            --seed 19 --outdir "${TEST_DIR}/overridden"
    RESULT_VARIABLE result
    OUTPUT_VARIABLE output
    ERROR_VARIABLE error
)
if(NOT result EQUAL 0)
    message(FATAL_ERROR "CLI overrides failed: ${error}")
endif()
file(READ "${TEST_DIR}/overridden/demo.meta" metadata)
if(NOT metadata MATCHES "\"seed\": 19" OR
   NOT metadata MATCHES "\"name\": \"add\", \"protected\": true")
    message(FATAL_ERROR "explicit CLI values did not override the manifest")
endif()

execute_process(
    COMMAND "${SCARLETT_CLI}" --manifest "${TEST_DIR}/project.json" --protect absent
    RESULT_VARIABLE result
    OUTPUT_VARIABLE output
    ERROR_VARIABLE error
)
if(result EQUAL 0 OR NOT error MATCHES "protected function 'absent' was not found")
    message(FATAL_ERROR "unknown protected function did not fail clearly: ${error}")
endif()

file(WRITE "${TEST_DIR}/invalid.json" [=[
{"version":2,"inputs":[{"path":"sources/demo.cpp"}],
 "seed":{"mode":"random"},"output":{"directory":"out"}}
]=])
execute_process(
    COMMAND "${SCARLETT_CLI}" --manifest "${TEST_DIR}/invalid.json"
    RESULT_VARIABLE result
    OUTPUT_VARIABLE output
    ERROR_VARIABLE error
)
if(result EQUAL 0 OR NOT error MATCHES "version")
    message(FATAL_ERROR "unsupported schema version did not fail clearly: ${error}")
endif()

execute_process(
    COMMAND "${SCARLETT_CLI}" --manifest
    RESULT_VARIABLE result
    OUTPUT_VARIABLE output
    ERROR_VARIABLE error
)
if(result EQUAL 0 OR NOT error MATCHES "requires a value")
    message(FATAL_ERROR "missing CLI value did not fail clearly: ${error}")
endif()
