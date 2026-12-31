# Verify a synthetic ring with an unsatisfied WAIT_REG_MEM at shutdown.
# Require both a successful process exit and a cancellation marker, so an
# empty ring, skipped presentation or a process failure cannot pass.
if(POLICY_NAME STREQUAL "yield")
    set(delay 0)
elseif(POLICY_NAME STREQUAL "sleep")
    set(delay 256)
else()
    message(FATAL_ERROR "Unexpected shutdown probe")
endif()
set(ENV{ESTACADO_TEST_SHUTDOWN_WAIT} "${POLICY_NAME}")
execute_process(COMMAND "${PROBE}" "${REX_BIN}" --presentation
    RESULT_VARIABLE status OUTPUT_VARIABLE log ERROR_VARIABLE log TIMEOUT 25)
message("${log}")
if(NOT "${status}" STREQUAL "0" OR
   NOT log MATCHES "Shutdown probe held at word [1-9][0-9]* delay ${delay}([\r\n]|$)" OR
   NOT log MATCHES "REX_EMBEDDED_WAIT_CANCELLED shutdown=1 wait=${delay}([\r\n]|$)")
    message(FATAL_ERROR "Could not verify the ${POLICY_NAME} shutdown path (${status})")
endif()
