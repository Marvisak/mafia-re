# Loaded through CMAKE_USER_MAKE_RULES_OVERRIDE, after CMake's own MSVC defaults.
# Those defaults (/DWIN32 /D_WINDOWS /EHsc, /Ob2 /DNDEBUG, /machine:X86, a list of default import
# libraries) would change the generated code and the link inputs, so start from nothing and let
# every target state its flags.

# Release is the byte-exact build. RelWithDebInfo is the same code plus a PDB for reccmp, /Zi
# comes from CMAKE_MSVC_DEBUG_INFORMATION_FORMAT. Only .rdata addresses differ between the two
# (the debug directory), so RelWithDebInfo output never matches the original file.
foreach(lang C CXX)
    set(CMAKE_${lang}_FLAGS_INIT "")
    set(CMAKE_${lang}_FLAGS_RELEASE_INIT "/O2")
    set(CMAKE_${lang}_FLAGS_RELWITHDEBINFO_INIT "/O2")
    set(CMAKE_${lang}_STANDARD_LIBRARIES_INIT "")
endforeach()

# /MAP doesn't change the image, the map file is what rebuilt functions are compared by.
# /DEBUG switches LINK to /OPT:NOREF and incremental linking, so put the release defaults back.
foreach(type EXE SHARED MODULE)
    set(CMAKE_${type}_LINKER_FLAGS_INIT "/MAP")
    set(CMAKE_${type}_LINKER_FLAGS_RELEASE_INIT "")
    set(CMAKE_${type}_LINKER_FLAGS_RELWITHDEBINFO_INIT "/DEBUG /OPT:REF /INCREMENTAL:NO")
endforeach()

# VC6 has no /FS: two compiles writing one PDB at the same time fail with C1033. So in the PDB build each object
# gets a compiler PDB of its own, which LINK merges into the target's, and the compiles run in parallel (the code is
# the same as with one PDB per target). The /Fd comes before the flags, where a source's own /Fd overrides it (the
# last one wins, with warning D4025): a precompiled header made with /Yc is used (/Yu) only with the PDB it was made
# with (C2858), so such a group names one (ls3df/CMakeLists.txt).
if (MSVC_VERSION EQUAL 1200 AND CMAKE_BUILD_TYPE STREQUAL "RelWithDebInfo")
    foreach(lang C CXX)
        if (DEFINED CMAKE_${lang}_COMPILE_OBJECT)
            string(REPLACE " <FLAGS> /Fo<OBJECT> /Fd<TARGET_COMPILE_PDB>" " /Fd<OBJECT>.pdb <FLAGS> /Fo<OBJECT>"
                CMAKE_${lang}_COMPILE_OBJECT "${CMAKE_${lang}_COMPILE_OBJECT}")
            if (NOT CMAKE_${lang}_COMPILE_OBJECT MATCHES "/Fd<OBJECT>\\.pdb")
                message(FATAL_ERROR "CMake's ${lang} compile rule has changed: give each object its own PDB anew")
            endif()
        endif()
    endforeach()
endif()
