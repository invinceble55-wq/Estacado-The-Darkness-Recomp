cmake_minimum_required(VERSION 3.25)
execute_process(COMMAND "${NM}" -u -C "${OBJECT}" OUTPUT_VARIABLE symbols
                COMMAND_ERROR_IS_FATAL ANY)
string(REPLACE "\n" ";" lines "${symbols}")
set(imports)
set(missing_hooks)
foreach(line IN LISTS lines)
    if(line MATCHES "__imp__([A-Za-z0-9_]+)")
        list(APPEND imports "${CMAKE_MATCH_1}")
    elseif(line MATCHES " (Runtime|GetGuest|Guest|PPC|g_runtime)")
        list(APPEND missing_hooks "${line}")
    endif()
endforeach()
list(REMOVE_DUPLICATES imports)
list(SORT imports)
list(LENGTH imports count)
string(JOIN "\n" report ${imports})
file(WRITE "${REPORT}" "${report}\n")
message(STATUS "Unresolved guest imports = ${count}. See ${REPORT}")
if(missing_hooks)
    message(FATAL_ERROR "Unresolved host hooks = ${missing_hooks}")
endif()

# The offline game never mounts a raw console cache partition. As on
# Windows, keep those services and unsupported exception paths fail-closed.
# See docs/WHOLE_GAME_AUDIT.md. Do not silently stub new game services.
set(unsupported
    IoDismountVolume IoDismountVolumeByFileHandle KeLockL2 KeUnlockL2
    NtDeviceIoControlFile RtlUnwind StfsControlDevice StfsCreateDevice
    XamTaskCloseHandle XamTaskSchedule XamTaskShouldExit
    XeKeysConsolePrivateKeySign XeKeysConsoleSignatureVerification
    __C_specific_handler)
foreach(name IN LISTS imports)
    if(NOT "${name}" IN_LIST unsupported)
        message(FATAL_ERROR "Missing Linux implementation of ${name}")
    endif()
endforeach()
