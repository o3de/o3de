#
# Copyright (c) Contributors to the Open 3D Engine Project.
# For complete copyright and license terms please see the LICENSE at the root of this distribution.
#
# SPDX-License-Identifier: Apache-2.0 OR MIT
#
#

include(cmake/Platform/Common/Configurations_common.cmake)

# Exceptions are disabled by default.  Use this to turn them on just for a specific target.
# MSVC-Clang uses MSVC compiler option syntax (so /EHsc instead of -fexceptions)
set(O3DE_COMPILE_OPTION_ENABLE_EXCEPTIONS PUBLIC /EHsc /U_HAS_EXCEPTIONS)

# O3DE Sets visibility to hidden by default, requiring explicit export on non-windows platforms
# But on MSVC or MS-Clang, these compilers use MSVC compiler options and behavior, which means
# it is not necessary to set visibility to hidden as on MSVC, things behave similar to if
# hidden by default.  As such, there is no need to change compile options for 3rd Party Libraries
# to cause them to export symbols.  This is thus blank
set(O3DE_COMPILE_OPTION_EXPORT_SYMBOLS "")

# By default, O3DE sets warning level 4 and sets warnings as errors.  If you're pulling in
# external code (from 3rd Party libraries) you can't really control whether they generate
# warnings or not, and its usually out of scope to fix them.  Add this compile option to 
# those 3rd Party targets ONLY.
set(O3DE_COMPILE_OPTION_DISABLE_WARNINGS PRIVATE /W0)

# C++20 no longer allows to implicitly convert between enum values of different types or enum values and integral types.
# This is problematic if 3rd-party libraries use such operations in header files.
# C++26 (P2864) makes it a hard error under -Wenum-enum-conversion, so silence both.
set(O3DE_COMPILE_OPTION_DISABLE_DEPRECATED_ENUM_ENUM_CONVERSION PRIVATE /Wv:18 -Wno-deprecated-enum-enum-conversion -Wno-enum-enum-conversion)

# If (USE_FAST_MATH) is set, then enable fast math optimizations.
# Some targets might need to disable fast math individually (likely 3rd Party libraries)
# so this flag is provided to use them in a platform independent manner
set(O3DE_COMPILE_OPTION_ENABLE_FAST_MATH /fp:fast)
set(O3DE_COMPILE_OPTION_DISABLE_FAST_MATH /fp:precise)
set(O3DE_COMPILE_OPTION_STRICT_MATH /fp:strict)

# Same as above, but to use inside set_target_properties for specific targets
set(O3DE_TARGET_COMPILE_OPTION_ENABLE_FAST_MATH PRIVATE ${O3DE_COMPILE_OPTION_ENABLE_FAST_MATH})
set(O3DE_TARGET_COMPILE_OPTION_DISABLE_FAST_MATH PRIVATE ${O3DE_COMPILE_OPTION_DISABLE_FAST_MATH})

ly_append_configurations_options(
    DEFINES_PROFILE
        _FORTIFY_SOURCE=2
    DEFINES_RELEASE
        _FORTIFY_SOURCE=2

    COMPILATION
        /nologo         # Suppress Copyright and version number message
        /Gd             # Use _cdecl calling convention for all functions
        /W4             # Warning level 4
        /WX             # Warnings as errors
        /permissive-    # Conformance with standard
        /GS             # Enable Buffer security check
        /sdl            # Enable additional security checks

        -Wno-cast-function-type-mismatch
        -Wno-deprecated-copy
        -Wno-dllexport-explicit-instantiation-decl
        -Wno-ignored-qualifiers
        -Wno-inconsistent-missing-override
        -Wno-logical-not-parentheses
        -Wno-logical-op-parentheses
        -Wno-macro-redefined
        -Wno-missing-field-initializers
        -Wno-parentheses
        -Wno-reorder-ctor
        -Wno-sign-compare
        -Wno-switch
        -Wno-undefined-var-template
        -Wno-unknown-argument # disable warning introduced by -fsized-deallocation, pybind11 used.
        -Wno-unknown-warning-option
        -Wno-unnecessary-virtual-specifier
        -Wno-unused-parameter
    COMPILATION_DEBUG
        /MDd            # defines _DEBUG, _MT, and _DLL and causes the application to use the debug multithread-specific and DLL-specific version of the run-time library.
                        # It also causes the compiler to place the library name MSVCRTD.lib into the .obj file.
        /Ob0            # Disables inline expansions
        /Od             # Disables optimization
    COMPILATION_PROFILE
        /GF             # Enable string pooling
        /Gy             # Function level linking
        /MD             # Causes the application to use the multithread-specific and DLL-specific version of the run-time library. Defines _MT and _DLL and causes the compiler
                        # to place the library name MSVCRT.lib into the .obj file.
        /O2             # Maximinize speed, equivalent to /Og /Oi /Ot /Oy /Ob2 /GF /Gy
        /Zc:inline      # Removes unreferenced functions or data that are COMDATs or only have internal linkage
        /Zc:wchar_t     # Use compiler native wchar_t
        /Zi             # Generate debugging information (no Edit/Continue)
    COMPILATION_RELEASE
        /Ox             # Full optimization
        /Ob2            # Inline any suitable function
        /Ot             # Favor fast code over small code
        /Oi             # Use Intrinsic Functions
        /Oy             # Omit the frame pointer

    LINK
        /nologo             # Suppress Copyright and version number message
        /ignore:4099        # 3rdParty linking produces noise with LNK4099
    LINK_NON_STATIC_PROFILE
        /opt:ref            # Eliminates functions and data that are never referenced
        /opt:icf            # Perform identical COMDAT folding. Redundant COMDATs can be removed from the linker output
        /incremental:no
        /debug              # Generate pdbs
    LINK_NON_STATIC_RELEASE
        /opt:ref            # Eliminates functions and data that are never referenced
        /opt:icf            # Perform identical COMDAT folding. Redundant COMDATs can be removed from the linker output
        /incremental:no
)

if(LY_BUILD_WITH_ADDRESS_SANITIZER)
    ly_append_configurations_options(
        COMPILATION_DEBUG
            -fsanitize=address
            -fno-omit-frame-pointer

        LINK_NON_STATIC_DEBUG
            -shared-libsan
            -fsanitize=address
    )
endif()

include(cmake/Platform/Common/TargetIncludeSystemDirectories_supported.cmake)
