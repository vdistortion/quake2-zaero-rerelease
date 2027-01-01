if(MINGW AND NOT CMAKE_C_COMPILER)
    string(REPLACE "clang++" "clang" CMAKE_C_COMPILER "${CMAKE_CXX_COMPILER}")
endif()
enable_language(C)
set(ZAERO_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../zaero-master" CACHE PATH "Yamagi Zaero source")
set(z "${ZAERO_ROOT}/src")
file(GLOB_RECURSE gameplay CONFIGURE_DEPENDS "${z}/*.c")
list(REMOVE_ITEM gameplay "${z}/savegame/savegame.c" "${z}/g_main.c")
if(NOT EXISTS "${z}/header/local.h")
    message(FATAL_ERROR "Set ZAERO_ROOT to the Zaero source tree")
endif()

# Isolate the C headers (including their preprocessor constants) from the SDK.
set(cleanup "")
foreach(header shared game anim local)
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${z}/header/${header}.h")
    file(READ "${z}/header/${header}.h" data)
    string(REGEX MATCHALL "#[ \t]*define[ \t]+[a-zA-Z_0-9]+" macros "${data}")
    foreach(line IN LISTS macros)
        string(REGEX MATCH "define[ \t]+([a-zA-Z_0-9]+)" matched "${line}")
        if(NOT CMAKE_MATCH_1 STREQUAL "NULL")
            string(APPEND cleanup "#undef ${CMAKE_MATCH_1}\n")
        endif()
    endforeach()
endforeach()
file(CONFIGURE OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/cleanup.h" CONTENT "${cleanup}" @ONLY)
set(fixes "")
foreach(map zdef4 ztomb3 zwaste1)
    set(ent "${ZAERO_ROOT}/stuff/mapfixes/${map}.ent")
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${ent}")
    file(READ "${ent}" text)
    string(APPEND fixes "if (!strcmp(map, \"${map}\")) return R\"ENT(${text})ENT\";\n")
endforeach()
file(CONFIGURE OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/fixes.inc" CONTENT "${fixes}" @ONLY)

file(READ "${sdk_upstream}/q_std.cpp" shared)
string(REPLACE "#include \"g_local.h\"" "#include \"bg_local.h\"" shared "${shared}")
string(REPLACE "gi.Com_PrintFmt" "cgi.Com_PrintFmt" shared "${shared}")
string(REPLACE "cgi.Com_PrintFmt(\"Token exceeded {} chars, discarded.\\n\", buffer_size);" "(void)buffer_size;" shared "${shared}")
file(CONFIGURE OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/shared.cpp" CONTENT "${shared}" @ONLY)
add_library(game_x64 SHARED ${gameplay} src/classic.c src/enhanced.cpp
    "${sdk_upstream}/cg_main.cpp" "${sdk_upstream}/cg_screen.cpp"
    "${sdk_upstream}/p_move.cpp" "${CMAKE_CURRENT_BINARY_DIR}/shared.cpp"
    "${fmt9_SOURCE_DIR}/src/format.cc")
set_target_properties(game_x64 PROPERTIES PREFIX "" CXX_STANDARD 17 C_STANDARD 11)
target_include_directories(game_x64 PRIVATE "${z}" "${sdk_upstream}"
    "${CMAKE_CURRENT_BINARY_DIR}" "${fmt9_SOURCE_DIR}/include")
target_compile_definitions(game_x64 PRIVATE KEX_Q2_GAME KEX_Q2GAME_EXPORTS KEX_Q2GAME_DYNAMIC
    NO_FMT_SOURCE _CRT_SECURE_NO_WARNINGS NOMINMAX YQ2OSTYPE="Windows" YQ2ARCH="x86_64")
if(MINGW)
    target_compile_options(game_x64 PRIVATE -fms-extensions -fno-strict-aliasing -fwrapv)
    target_link_options(game_x64 PRIVATE -static)
endif()
install(TARGETS game_x64 RUNTIME DESTINATION .)
install(FILES menu/mapdb.json menu/autoexec.cfg DESTINATION .)

# Enhanced looks up wheel icons separately from the classic HUD.
set(ZAERO_DATA "${CMAKE_CURRENT_SOURCE_DIR}/../zaero" CACHE PATH "Original game assets")
if(EXISTS "${ZAERO_DATA}/pak0.pak")
    find_package(Python3 REQUIRED COMPONENTS Interpreter)
    add_custom_command(OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/wheel.stamp"
        COMMAND Python3::Interpreter "${CMAKE_CURRENT_SOURCE_DIR}/wheel.py"
            "${ZAERO_DATA}/pak0.pak" "${CMAKE_CURRENT_BINARY_DIR}/pics/wheel"
        COMMAND "${CMAKE_COMMAND}" -E touch "${CMAKE_CURRENT_BINARY_DIR}/wheel.stamp"
        DEPENDS wheel.py "${ZAERO_DATA}/pak0.pak" VERBATIM)
    add_custom_target(wheel_icons ALL DEPENDS "${CMAKE_CURRENT_BINARY_DIR}/wheel.stamp")
    install(DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/pics/wheel" DESTINATION pics)
endif()
