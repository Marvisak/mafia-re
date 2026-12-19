cmake_minimum_required(VERSION 3.25)

project(ls3df)

# The engine of patch 1.2 (V3.95.1, ENGINE_VERSION 3951, ls3df.h) as target ls3df. The top-level CMakeLists.txt adds
# this directory a second time with LS3DF_1_1 set, for patch 1.1's (V3.93.4, 3934) as target ls3df_1_1: the sources
# keep 1.1's differences behind ENGINE_VERSION. Both have the same objects, libraries, imports and Rich header. A third
# time with LS3DF_3_93_2 set too, for the engine V3.93.2 (3932; target/LS3DF.3.93.2.dll, 2003-01-22) as target
# ls3df_3_93_2: 1.1's code two weeks earlier but for its version line and load4ds.cpp under /YX, with an earlier
# rw_data.lib (imports/rw_data.c) and its link time.
if (LS3DF_3_93_2)
    set(engine ls3df_3_93_2)
elseif (LS3DF_1_1)
    set(engine ls3df_1_1)
else()
    set(engine ls3df)
endif()

# The engine. The original has 61 C++ objects and one C object of its own, the sources in the original's order, by file
# name within each group. The names are those of the objects in the 3.76 engine's CodeView (target/LS3D.dll), but
# for clipper.cpp's split (3.76 had one clipping.obj) and clipping2.cpp. The top folders follow C:\MyProjects\engine8,
# where the original was built: I3D and IGraph are in its __FILE__ strings, the sound files' folder is named here.
# I3D's subfolders are ours: the original's I3D was flat (C:\MyProjects\engine8\I3D\IBManager.cpp).
add_library(${engine} SHARED
    I3D/render/clipper.cpp
    I3D/render/clipper2.cpp
    I3D/render/clipping.cpp
    I3D/render/clipping2.cpp
    I3D/anim/I3d_animation.cpp
    I3D/frames/I3d_area.cpp
    I3D/visuals/I3d_billboard.cpp
    I3D/frames/I3d_camera.cpp
    I3D/i3d_collision.cpp
    I3D/I3d_driver.cpp
    I3D/frames/I3d_dummy.cpp
    I3D/frames/I3d_frame.cpp
    I3D/anim/I3d_interpolator.cpp
    I3D/frames/I3d_joint.cpp
    I3D/visuals/I3d_landscape.cpp
    I3D/frames/I3d_light.cpp
    I3D/visuals/I3d_lit_object.cpp
    I3D/mesh/I3d_material.cpp
    I3D/I3d_math.cpp
    I3D/mesh/I3d_mesh.cpp
    I3D/visuals/I3d_mirror.cpp
    I3D/frames/I3d_model.cpp
    I3D/visuals/I3d_morph.cpp
    I3D/visuals/I3d_object.cpp
    I3D/frames/I3d_occluder.cpp
    I3D/visuals/I3d_particle.cpp
    I3D/frames/I3d_portal.cpp
    I3D/anim/I3d_pose.cpp
    I3D/visuals/I3d_projector.cpp
    I3D/I3d_scene.cpp
    I3D/frames/I3d_sector.cpp
    I3D/visuals/I3d_shadow.cpp
    I3D/visuals/I3d_singlemesh.cpp
    I3D/visuals/I3d_singlemorph.cpp
    I3D/frames/I3d_sound.cpp
    I3D/frames/I3d_target.cpp
    I3D/frames/I3d_user.cpp
    I3D/visuals/I3d_visual.cpp
    I3D/frames/I3d_volume.cpp
    I3D/render/IBManager.cpp
    I3D/mesh/lightmap.cpp
    I3D/load/Load.cpp
    I3D/load/Load3ds.cpp
    I3D/load/load4ds.cpp
    I3D/load/Load5ds.cpp
    I3D/mesh/Mesh.cpp
    I3D/render/RADIX_S.cpp
    I3D/render/render.cpp
    I3D/render/T_l.cpp
    I3D/render/VBManager.cpp
    IGraph/cpuid.c
    IGraph/Globals.cpp
    IGraph/IGraph.cpp
    IGraph/IShow.cpp
    IGraph/IShowAC3.cpp
    IGraph/ITexture.cpp
    IGraph/mmgr.cpp
    ISound/IS_3Dlistener.cpp
    ISound/IS_3Dsound.cpp
    ISound/IS_driver.cpp
    ISound/IS_sound.cpp
    ISound/IS_source.cpp
)
# The engine's own copy of the headers the game includes too: LS3DF_ENGINE in both targets for CMake's default, each
# target's own (ls3df_EXPORTS, ls3df_1_1_EXPORTS). The game was compiled against the engine's interface as it
# shipped, which differs from the engine's own in a few inline functions and lacks the statics and accessors that
# give every engine file its zero vector and identity matrix: the headers (I3D/I3D.h's) keep both behind it.
set_target_properties(${engine} PROPERTIES DEFINE_SYMBOL LS3DF_ENGINE)
# The export directory names the DLL
set_target_properties(${engine} PROPERTIES OUTPUT_NAME LS3DF)
# Every file includes ls3df.h, and a header from another folder by its folder (I3D/I3D.h); rw_data.h is rw_data's own
target_include_directories(${engine} PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_SOURCE_DIR}/rw_data)

# The DirectX 8.1 SDK: its d3d8.lib, dinput8.lib and dsound.lib import objects (Implib700 9210) and its dxguid.lib
# and dinput8.lib data objects (Utc13 9178) are in the Rich header. Its headers come before the compiler's own, which
# are DirectX 6's. The SDK ships an old basetsd.h, so newer compilers need the Windows SDK's headers first.
if (MSVC_VERSION GREATER 1500)
    target_include_directories(${engine} PRIVATE $ENV{WindowsSdkDir}/Include/$ENV{WindowsSDKVersion}/shared)
endif()
target_include_directories(${engine} PRIVATE ${CMAKE_SOURCE_DIR}/3rdparty/dx81sdk/include)
target_link_directories(${engine} PRIVATE ${CMAKE_SOURCE_DIR}/3rdparty/dx81sdk/lib)

# S3's S3TC library, which ITexture.cpp's CompressTexture calls. The original links it prebuilt, compiled by S3 with VC6
# SP3 (the Rich header's Utc12_C 8447 x2), so the build links the same objects, cut out of the original; newer linkers
# take them too.
set(s3tc ${CMAKE_CURRENT_SOURCE_DIR}/S3TC/s3tc.lib)
# Creative's eaxguid.lib, which the EAX GUIDs come from (the Rich header's Utc12_CPP 8799, VC6 SP4): its one object,
# the original's GUIDs laid out as Creative's (eax.h)
set(eaxguid ${CMAKE_CURRENT_SOURCE_DIR}/ISound/eaxguid.lib)

if (MSVC_VERSION EQUAL 1200)
    # Original compile flags (/O2 comes from cmake/vc6-flags.cmake)
    # /MT - static multithreaded CRT (LIBCMT.LIB): TLS functions among the imports
    # /GX - C++ exception handling: the unwind funclets after the CRT
    # /Gr - __fastcall: free functions take their first two arguments in ecx and edx (LoadAnimation5ds, dbgPrintGuid,
    #       ErrorHandler); the API is declared __stdcall (the exported math) or __cdecl (the undecorated exports)
    # /G6 - Pentium Pro scheduling: npad alignment inside functions and imul by constants
    # /Ob2 - inline any suitable function, not only inline ones: ISND_3Dlistener::Release inlines the destructor, a
    #        plain function of the same file (I3D code calls it out of line)
    target_compile_options(${engine} PRIVATE /MT /GX /G6 /Ob2)
    # NDEBUG - a VC6 release configuration: the render-state helpers' asserts compile to nothing but count for the
    #          inline budget (I3D/render/render_state.h)
    target_compile_definitions(${engine} PRIVATE NDEBUG)
    # /Gr is a per-file option: IShow.cpp is __cdecl by default (/Gd), as its helpers take their arguments on the stack,
    # and so do vorbisfile's callbacks, which libvorbis' header declares without a calling convention
    get_target_property(ls3df_sources ${engine} SOURCES)
    list(REMOVE_ITEM ls3df_sources IGraph/IShow.cpp)
    set_source_files_properties(${ls3df_sources} PROPERTIES COMPILE_OPTIONS /Gr)
    set_source_files_properties(IGraph/IShow.cpp PROPERTIES COMPILE_OPTIONS /Gd)
    # /YX - automatic precompiled headers, the default of a VC6 DLL project. They decide where the engine header's zero
    #       vector's $E and the out-of-line copies of the headers' inline functions go (see tools/autopch.py).
    set_target_properties(${engine} PROPERTIES CXX_COMPILER_LAUNCHER "${MAFIA_PYTHON};${CMAKE_SOURCE_DIR}/tools/autopch.py")
    # I3d_particle.cpp used the precompiled header of a file with the same include lines (the source itself stands for
    # it): only a compile that uses an existing header puts its in-class SetOn and the zero vector's $E in the
    # original's order, in both engines.
    set_property(SOURCE I3D/visuals/I3d_particle.cpp APPEND PROPERTY COMPILE_OPTIONS
        "-autopch-header-of=${CMAKE_CURRENT_SOURCE_DIR}/I3D/visuals/I3d_particle.cpp")
    # I3d_sound.cpp likewise: compiled as using such a header, its zero vector's $E comes before Duplicate and
    # m_SetState, and GetFileName's copy before SetOn's, as in both originals.
    set_property(SOURCE I3D/frames/I3d_sound.cpp APPEND PROPERTY COMPILE_OPTIONS
        "-autopch-header-of=${CMAKE_CURRENT_SOURCE_DIR}/I3D/frames/I3d_sound.cpp")
    # Except clipper2.cpp, which used clipper.cpp's precompiled header (/Yu): the original's object has no $E for the
    # zero vector, and the vector isn't in its .bss. clipper.cpp creates it (/Yc), which gives its own object the
    # layout /YX does.
    file(TO_NATIVE_PATH ${CMAKE_CURRENT_BINARY_DIR}/clipper.pch clipper_pch)
    set_property(SOURCE I3D/render/clipper.cpp APPEND PROPERTY COMPILE_OPTIONS /YcI3D/render/clipper.h /Fp${clipper_pch})
    set_property(SOURCE I3D/render/clipper.cpp APPEND PROPERTY OBJECT_OUTPUTS ${CMAKE_CURRENT_BINARY_DIR}/clipper.pch)
    set_property(SOURCE I3D/render/clipper2.cpp APPEND PROPERTY COMPILE_OPTIONS /YuI3D/render/clipper.h /Fp${clipper_pch})
    set_property(SOURCE I3D/render/clipper2.cpp APPEND PROPERTY OBJECT_DEPENDS ${CMAKE_CURRENT_BINARY_DIR}/clipper.pch)
    # In the PDB build both compile into one PDB, the header's (cmake/vc6-flags.cmake)
    file(TO_NATIVE_PATH ${CMAKE_CURRENT_BINARY_DIR}/clipper.pdb clipper_pdb)
    set_property(SOURCE I3D/render/clipper.cpp I3D/render/clipper2.cpp APPEND PROPERTY COMPILE_OPTIONS
        $<$<CONFIG:RelWithDebInfo>:/Fd${clipper_pdb}>)

    # The original's order. Its import directory lists the libraries in the order they were searched: KERNEL32, USER32,
    # GDI32, ole32, d3d8, DINPUT8, DSOUND, WINMM and vorbisfile from the command line, then rw_data and binkw32, which
    # rw_data.h and IShow.cpp ask for. Its code after the engine has d3d8's thunk, dxerr8, dinput8's thunk and data formats,
    # S3TC, dsound's thunk, the base classes, then vorbisfile's thunks; its constant data dinput8's data formats,
    # dxguid's GUIDs, S3TC's literals, eaxguid's GUIDs, then strmiids'. oleaut32 is for the base classes' wxutil object,
    # whose BSTR helpers nothing calls: /OPT:REF drops them and the import (LNK4089), as in the original, which doesn't
    # import OLEAUT32. The base classes come before winmm: the hint/name entries list the imports in the order LINK
    # pulls them, and the original has the base classes' timeSetEvent, timeKillEvent, timeBeginPeriod and
    # timeEndPeriod right after the engine's timeGetTime (after winmm, LINK pulls them last). Each DLL's IAT order is
    # then the qsort of the msvcrt.dll LINK runs on, as IJoy's, and so is the copy that survives of each group of
    # identical COMDATs LINK folds (the engine's functions, the CRT's exception filters, the base classes' vtables):
    # VC6's, which Windows 2000's msvcrt.dll has, gives the original's import table, filters and vtables in both
    # builds, the current one doesn't. So both link with the copy of LINK.EXE that imports VC6's qsort (VC6Q, the
    # top-level CMakeLists.txt). uuid comes after oleaut32, as in VC6's default project libraries: the Rich header lists
    # the tools in reverse order of first use, and the original's has uuid.lib's three GUID objects (no tool id)
    # between d3d8's import objects and ole32's; searched only as the default library the OLE headers ask for, after
    # LIBCMT, uuid puts them second. strmiids comes before the base classes: its one object has every DirectShow
    # GUID, the engine's and the base classes', and the original has them in front of the base classes' vtables.
    set_target_properties(${engine} PROPERTIES LINKER_TYPE VC6Q)
    target_link_libraries(${engine} PRIVATE kernel32 user32 gdi32 ole32 oleaut32 uuid d3d8 dxerr8 dinput8 dxguid
        ${s3tc} ${eaxguid} dsound strmiids strmbase winmm vorbisfile)
    # The original's link time (2003-06-24; 1.1's 2003-02-04, V3.93.2's 2003-01-22), in the PE header and the export
    # directory, and two things that follow from functions the original's linker dropped, which the source can't all
    # have: the copy it kept of each group of identical functions (folds.txt, folds_1_1.txt; the top-level
    # CMakeLists.txt) and .reloc's VirtualSize, its count of the relocations of everything it loaded (ours has one
    # more). V3.93.2 has 1.1's: its code is 1.1's, load4ds.cpp's functions 0x20 bytes lower.
    if (LS3DF_1_1)
        fold_table(${engine} ${CMAKE_CURRENT_SOURCE_DIR}/folds_1_1.txt)
        set(reloc_size 0xd084)
        if (LS3DF_3_93_2)
            set(timestamp 0x3e2e8c34)
        else()
            set(timestamp 0x3e3ff12d)
        endif()
    else()
        fold_table(${engine} ${CMAKE_CURRENT_SOURCE_DIR}/folds.txt)
        set(reloc_size 0xd74e)
        set(timestamp 0x3ef851b2)
    endif()
    if (MAFIA_FOLD_TABLES)
        postlink(${engine} --timestamp ${timestamp} --reloc-size ${reloc_size})
    else()
        postlink(${engine} --timestamp ${timestamp})
    endif()
else()
    # dxerr8.lib uses the CRT's old swprintf
    target_link_libraries(${engine} PRIVATE user32 winmm ole32 oleaut32 d3d8 dsound dinput8 ${s3tc} ${eaxguid} dxguid dxerr8
        strmiids strmbase vorbisfile legacy_stdio_definitions)
endif()

# The engine's version (ls3df.h, whose default is 1.2's)
if (LS3DF_3_93_2)
    target_compile_definitions(${engine} PRIVATE ENGINE_VERSION=3932)
elseif (LS3DF_1_1)
    target_compile_definitions(${engine} PRIVATE ENGINE_VERSION=3934)
endif()

# The resources, the same in both versions: the scene's icons, the driver's font and the window's menu. Added here,
# after the sources above got /Gr. The script depends on headers only (vc6_header_dependencies), not on the files it
# loads, so a changed bitmap wouldn't rebuild them.
target_sources(${engine} PRIVATE res/ls3df.rc)
file(GLOB ls3df_bitmaps CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/res/*.bmp")
set_property(SOURCE res/ls3df.rc APPEND PROPERTY OBJECT_DEPENDS ${ls3df_bitmaps})

# rw_data.lib, which rw_data.h names, is the import library of a later rw_data.dll than the game's (the rw_data_engine
# target below; V3.93.2's rw_data_engine_3_93_2), and binkw32.lib, which IShow.cpp names, the binkw32 target's
if (LS3DF_3_93_2)
    set(rw_data_lib rw_data_engine_3_93_2)
else()
    set(rw_data_lib rw_data_engine)
endif()
add_dependencies(${engine} ${rw_data_lib} binkw32)
target_link_directories(${engine} PRIVATE $<TARGET_LINKER_FILE_DIR:${rw_data_lib}> $<TARGET_LINKER_FILE_DIR:binkw32>)

vc6_header_dependencies(${engine})

# IShow.cpp includes the base classes' streams.h (below)
set_property(SOURCE IGraph/IShow.cpp APPEND PROPERTY INCLUDE_DIRECTORIES ${CMAKE_CURRENT_SOURCE_DIR}/BaseClasses)
if (NOT MSVC_VERSION EQUAL 1200)
    # A declaration without a type in the 2001 code (ctlutil.h's operator=)
    set_property(SOURCE IGraph/IShow.cpp APPEND PROPERTY COMPILE_OPTIONS /wd4430)
endif()

# The libraries below are built once, with patch 1.2's engine
if (LS3DF_1_1)
    return()
endif()

# The import libraries of binkw32.dll and vorbisfile.dll, which nobody has, from DLLs of stubs with their exports.
# The original's binkw32.lib was made by VS.NET 2002's LIB: the Rich header has its import descriptor and null thunk
# as Implib700 9466, first among the tools (the last library searched), and vorbisfile.lib's as LINK 6.00 8447's,
# which ours are. Both make the same objects, so binkw32.lib's get that tool's id (tools/compid.py).
foreach(dll binkw32 vorbisfile)
    add_library(${dll} SHARED imports/${dll}.c)
    target_link_options(${dll} PRIVATE /NOENTRY /NODEFAULTLIB)
endforeach()
add_custom_command(TARGET binkw32 POST_BUILD
    COMMAND "${MAFIA_PYTHON}" "${CMAKE_SOURCE_DIR}/tools/compid.py" "$<TARGET_LINKER_FILE:binkw32>" 001924fa VERBATIM)

# The engine's rw_data.lib: its imports' hints are those of an rw_data.dll with 18 exports (imports/rw_data.c), not
# of the game's, and V3.93.2's of one with 17. Each stub DLL has rw_data.dll's name, in a folder of its own.
foreach(lib rw_data_engine rw_data_engine_3_93_2)
    add_library(${lib} SHARED imports/rw_data.c)
    set_target_properties(${lib} PROPERTIES OUTPUT_NAME rw_data
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/${lib}
        ARCHIVE_OUTPUT_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/${lib})
    target_link_options(${lib} PRIVATE /NOENTRY /NODEFAULTLIB)
endforeach()
target_compile_definitions(rw_data_engine_3_93_2 PRIVATE ENGINE_VERSION=3932)

# DirectShow's base classes, which IShow.cpp's texture renderer derives from: the DirectX 8.1 SDK's
# samples\Multimedia\DirectShow\BaseClasses, unchanged, built as its own project builds its release STRMBASE.lib. The
# original links seven of its objects (renbase, amfilter, ctlutil, mtype, combase, wxutil and wxlist, from 0x10086a20 on),
# compiled with VC6 SP5 without the Processor Pack: the Rich header's Utc12_CPP 8966 x7, and every one of their
# functions in the original compiles to the same bytes with that code generator (C2.DLL 12.00.8966), where the
# Processor Pack's schedules half of them differently.
set(strmbase_sources amextra amfilter amvideo combase cprop ctlutil ddmm dllentry dllsetup mtype outputq pstream
    pullpin refclock renbase schedule seekpt source strmctl sysclock transfrm transip videoctl vtrans winctrl winutil
    wxdebug wxlist wxutil)
list(TRANSFORM strmbase_sources PREPEND BaseClasses/)
list(TRANSFORM strmbase_sources APPEND .cpp)
add_library(strmbase STATIC ${strmbase_sources})
set_target_properties(strmbase PROPERTIES OUTPUT_NAME STRMBASE)
target_include_directories(strmbase PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/BaseClasses)
if (MSVC_VERSION GREATER 1500)
    target_include_directories(strmbase PRIVATE $ENV{WindowsSdkDir}/Include/$ENV{WindowsSDKVersion}/shared)
endif()
target_include_directories(strmbase PRIVATE ${CMAKE_SOURCE_DIR}/3rdparty/dx81sdk/include)
if (MSVC_VERSION EQUAL 1200)
    # The project's release settings (/O2 comes from cmake/vc6-flags.cmake; /Gi and /FD change nothing in the code)
    target_compile_options(strmbase PRIVATE /MT /W3 /GX)
    target_compile_definitions(strmbase PRIVATE NDEBUG WIN32 _MBCS _LIB _WIN32_DCOM WINVER=0x400)
    # And its precompiled header: dllentry.cpp creates it, the others use it. In the PDB build they all compile into
    # one PDB, the header's (cmake/vc6-flags.cmake), so one at a time (C1033).
    set(strmbase_pch "${CMAKE_CURRENT_BINARY_DIR}/strmbase.pch")
    file(TO_NATIVE_PATH "${CMAKE_CURRENT_BINARY_DIR}/strmbase.pdb" strmbase_pdb)
    set(strmbase_pdb "$<$<CONFIG:RelWithDebInfo>:/Fd${strmbase_pdb}>")
    file(GLOB strmbase_headers CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/BaseClasses/*.h")
    set(strmbase_users ${strmbase_sources})
    list(REMOVE_ITEM strmbase_users BaseClasses/dllentry.cpp)
    set_source_files_properties(BaseClasses/dllentry.cpp PROPERTIES
        COMPILE_OPTIONS "/Ycstreams.h;/Fp${strmbase_pch};${strmbase_pdb}"
        OBJECT_OUTPUTS "${strmbase_pch}" OBJECT_DEPENDS "${strmbase_headers}")
    set_source_files_properties(${strmbase_users} PROPERTIES
        COMPILE_OPTIONS "/Yustreams.h;/Fp${strmbase_pch};${strmbase_pdb}"
        OBJECT_DEPENDS "${strmbase_pch};${strmbase_headers}")
    if (CMAKE_BUILD_TYPE STREQUAL "RelWithDebInfo")
        set_property(GLOBAL APPEND PROPERTY JOB_POOLS strmbase_compile=1)
        set_target_properties(strmbase PROPERTIES JOB_POOL_COMPILE strmbase_compile)
    endif()
    # SP5's driver and front end with SP5's own back end, run from a directory of their own (see ijoy/CMakeLists.txt);
    # autopch.py before it only deletes the precompiled header before dllentry.cpp makes it anew (tools/autopch.py)
    set(strmbase_cl "${CMAKE_CURRENT_BINARY_DIR}/strmbase_cl")
    file(COPY "${CMAKE_SOURCE_DIR}/3rdparty/msvc600_sp5_vcpp/VC98/Bin/CL.EXE"
        "${CMAKE_SOURCE_DIR}/3rdparty/msvc600_sp5_vcpp/VC98/Bin/C1.DLL"
        "${CMAKE_SOURCE_DIR}/3rdparty/msvc600_sp5_vcpp/VC98/Bin/C1XX.DLL"
        "${CMAKE_SOURCE_DIR}/3rdparty/msvc600_sp5_vcpp/Common/MSDev98/Bin/MSPDB60.DLL"
        "${CMAKE_SOURCE_DIR}/3rdparty/msvc600_sp5/VC98/Bin/C2.DLL" DESTINATION "${strmbase_cl}")
    set(strmbase_launcher "${MAFIA_PYTHON}" "${CMAKE_SOURCE_DIR}/tools/autopch.py"
        "${MAFIA_PYTHON}" "${CMAKE_SOURCE_DIR}/tools/clswap.py" "${strmbase_cl}")
    set_target_properties(strmbase PROPERTIES CXX_COMPILER_LAUNCHER "${strmbase_launcher}")
else()
    target_compile_definitions(strmbase PRIVATE NDEBUG WIN32 _LIB)
    # The 2001 code: VC6's for scope (outputq.cpp) and a declaration without a type (ctlutil.h's operator=, which
    # IShow.cpp gets through streams.h too)
    target_compile_options(strmbase PRIVATE /Zc:forScope- /wd4430)
endif()
