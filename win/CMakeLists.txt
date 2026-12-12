# The Windows layer: xinput1_4.dll and ow2ds_tool.exe. Both land directly in
# the build directory because packaging picks them up from there.

# Self-contained binaries: the DLL goes beside a game on machines that may
# lack any compiler runtime, so it may depend only on system DLLs.
set(OW2DS_MSVC_RUNTIME "MultiThreaded$<$<CONFIG:Debug>:Debug>")
if(MSVC)
  set_property(TARGET ow2ds_core PROPERTY MSVC_RUNTIME_LIBRARY ${OW2DS_MSVC_RUNTIME})
endif()

function(ow2ds_win_target target)
  target_compile_definitions(${target} PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN UNICODE _UNICODE)
  set_target_properties(${target} PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}
    LIBRARY_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}
    MSVC_RUNTIME_LIBRARY ${OW2DS_MSVC_RUNTIME})
  if(MINGW)
    target_link_options(${target} PRIVATE -static -static-libgcc -static-libstdc++)
  endif()
endfunction()

add_library(ow2ds_win STATIC hid_transport.cpp log.cpp win_util.cpp haptics.cpp audio_capture.cpp
  wwise_api.cpp bus_probe.cpp)
target_link_libraries(ow2ds_win PUBLIC ow2ds_core hid setupapi user32 ole32)
ow2ds_win_target(ow2ds_win)

add_library(ow2ds_xinput SHARED proxy.cpp runtime.cpp pipe_server.cpp xinput1_4.def)
target_link_libraries(ow2ds_xinput PRIVATE ow2ds_win)
set_target_properties(ow2ds_xinput PROPERTIES OUTPUT_NAME xinput1_4 PREFIX "")
ow2ds_win_target(ow2ds_xinput)

add_executable(ow2ds_tool tool.cpp tool_config.cpp)
target_link_libraries(ow2ds_tool PRIVATE ow2ds_win)
ow2ds_win_target(ow2ds_tool)
