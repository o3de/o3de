#
# Copyright (c) Contributors to the Open 3D Engine Project.
# For complete copyright and license terms please see the LICENSE at the root of this distribution.
#
# SPDX-License-Identifier: Apache-2.0 OR MIT
#
#

set(FILES
    Include/AzCore/PlatformId/PlatformId_Platform.h
    Include/AzCore/PlatformId/PlatformId_Android.h
    ../Common/Include/UnixLike/AzCore/std/parallel/internal/condition_variable_UnixLike.h
    ../Common/Include/UnixLike/AzCore/std/parallel/internal/mutex_UnixLike.h
    ../Common/Include/UnixLike/AzCore/std/parallel/internal/semaphore_UnixLike.h
    ../Common/Source/UnixLike/AzCore/std/parallel/internal/thread_UnixLike.cpp
    ../Common/Include/UnixLike/AzCore/std/parallel/internal/thread_UnixLike.h
    ../Common/Include/UnixLike/AzCore/std/parallel/internal/time_UnixLike.h
    Include/AzCore/std/parallel/internal/condition_variable_Platform.h
    Include/AzCore/std/parallel/internal/mutex_Platform.h
    Include/AzCore/std/parallel/internal/semaphore_Platform.h
    Source/AzCore/std/parallel/internal/thread_Android.cpp
    Include/AzCore/std/parallel/internal/thread_Platform.h
    Include/AzCore/std/parallel/config_Android.h
    Include/AzCore/std/parallel/config_Platform.h
    Include/AzCore/std/string/fixed_string_Platform.inl
    ../Common/Include/Clang/AzCore/std/string/fixed_string_Clang.inl
    ../Common/Include/Unimplemented/AzCore/PlatformIncl_Unimplemented.h
    ../Common/Source/UnixLike/AzCore/Platform_UnixLike.cpp
    Include/AzCore/PlatformIncl_Platform.h
    Include/AzCore/Serialization/Locale_Platform.h
    Include/AzCore/Settings/CommandLineParser_Platform.h
    ../Common/Include/UnixLike/AzCore/Serialization/Locale_UnixLike.h
    ../Common/Source/UnixLike/AzCore/Serialization/Locale_UnixLike.cpp
    ../Common/Source/UnixLike/AzCore/Process/ProcessInfo_UnixLike.cpp
    ../Common/Source/Unimplemented/AzCore/Debug/StackTracer_Unimplemented.cpp
    ../Common/Source/UnixLike/AzCore/Debug/Trace_UnixLike.cpp
    Source/AzCore/Debug/Trace_Android.cpp
    ../Common/Source/Default/AzCore/IO/Streamer/StreamerConfiguration_Default.cpp
    ../Common/Source/Default/AzCore/IO/Streamer/StreamerContext_Default.cpp
    ../Common/Include/Default/AzCore/IO/Streamer/StreamerContext_Default.h
    ../Common/Source/UnixLike/AzCore/IO/AnsiTerminalUtils_UnixLike.cpp
    ../Common/Source/UnixLike/AzCore/IO/FileIO_UnixLike.cpp
    ../Common/Source/UnixLike/AzCore/IO/SystemFile_UnixLike.cpp
    ../Common/Include/UnixLike/AzCore/IO/Internal/SystemFileUtils_UnixLike.h
    ../Common/Source/UnixLike/AzCore/IO/Internal/SystemFileUtils_UnixLike.cpp
    Include/AzCore/IO/Streamer/StreamerContext_Platform.h
    Source/AzCore/IO/SystemFile_Android.cpp
    Include/AzCore/IO/SystemFile_Android.h
    Include/AzCore/IO/SystemFile_Platform.h
    Include/AzCore/IPC/SharedMemory_Platform.h
    ../Common/Include/UnixLike/AzCore/Memory/OSAllocator_UnixLike.h
    Include/AzCore/Memory/OSAllocator_Platform.h
    ../Common/Source/Default/AzCore/Module/Internal/ModuleManagerSearchPathTool_Default.cpp
    Include/AzCore/Math/Internal/MathTypes_Android.h
    Include/AzCore/Math/Random_Platform.h
    ../Common/Source/UnixLike/AzCore/Math/Random_UnixLike.cpp
    ../Common/Include/UnixLike/AzCore/Math/Random_UnixLike.h
    ../Common/Source/UnixLike/AzCore/Module/DynamicModuleHandle_UnixLike.cpp
    Source/AzCore/Module/DynamicModuleHandle_Android.cpp
    Source/AzCore/NativeUI/NativeUISystemComponent_Android.cpp
    ../Common/Source/UnixLike/AzCore/Settings/CommandLineParser_UnixLike.cpp
    ../Common/Include/UnixLike/AzCore/Settings/CommandLineParser_UnixLike.h
    ../Common/Include/UnixLike/AzCore/Socket/AzSocket_fwd_UnixLike.h
    ../Common/Source/UnixLike/AzCore/Socket/AzSocket_UnixLike.cpp
    ../Common/Include/UnixLike/AzCore/Socket/AzSocket_UnixLike.h
    Include/AzCore/Socket/AzSocket_fwd_Platform.h
    Include/AzCore/Socket/AzSocket_Platform.h
    ../Common/Source/UnixLike/AzCore/std/time_UnixLike.cpp
    Source/AzCore/Utils/Utils_Android.cpp
    Source/AzCore/Android/AndroidEnv.cpp
    Include/AzCore/Android/AndroidEnv.h
    Source/AzCore/Android/APKFileHandler.cpp
    Include/AzCore/Android/APKFileHandler.h
    Include/AzCore/Android/ApiLevel.h
    Source/AzCore/Android/Utils.cpp
    Include/AzCore/Android/Utils.h
    Source/AzCore/Android/JNI/JNI.cpp
    Include/AzCore/Android/JNI/JNI.h
    Include/AzCore/Android/JNI/Object.h
    Include/AzCore/Android/JNI/Object_fwd.h
    Include/AzCore/Android/JNI/scoped_ref.h
    Include/AzCore/Android/JNI/shared_ref.h
    Include/AzCore/Android/JNI/Signature.h
    Include/AzCore/Android/JNI/Internal/ClassName.h
    Include/AzCore/Android/JNI/Internal/JStringUtils.h
    Include/AzCore/Android/JNI/Internal/JStringUtils_impl.h
    Include/AzCore/Android/JNI/Internal/Object_impl.h
    Include/AzCore/Android/JNI/Internal/Signature_impl.h
    Include/AzCore/Debug/Profiler_Platform.inl
    Include/AzCore/Debug/Profiler_Android.inl
)
if (LY_TEST_PROJECT)
    ly_add_source_properties(
        SOURCES ${CMAKE_CURRENT_LIST_DIR}/Source/AzCore/Android/Utils.cpp
        PROPERTY COMPILE_DEFINITIONS
        VALUES LY_NO_ASSETS
    )
endif()

# Disabling -ffast-math for 'IntersectSegment.cpp' file only.
# It has an implementation of the "Watertight Ray/Triangle Intersection"
# algorithm, which gets broken by the fast-math optimizations.
ly_add_source_properties(
    SOURCES ${CMAKE_CURRENT_LIST_DIR}/../../Source/AzCore/Math/IntersectSegment.cpp
    PROPERTY COMPILE_OPTIONS
    VALUES -fno-fast-math -Wno-overriding-t-option
)
