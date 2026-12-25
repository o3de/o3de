/*
 * Copyright (c) Contributors to the Open 3D Engine Project.
 * For complete copyright and license terms please see the LICENSE at the root of this distribution.
 *
 * SPDX-License-Identifier: Apache-2.0 OR MIT
 *
 */

#include <AzCore/JSON/rapidjson.h>
#include <AzCore/JSON/RapidJsonAllocator.h>

#if USING_AZCORE_RAPIDJSON_ALLOCATION_OVERRIDES
    namespace AZ::JSON
    {
        pointer_type do_malloc(
            size_type byteSize,
            size_type alignment,
            [[maybe_unused]] int flags,
            [[maybe_unused]] const char* name,
            [[maybe_unused]] const char* fileName,
            [[maybe_unused]] int lineNum,
            [[maybe_unused]] unsigned int suppressStackRecord)
        {
            return AllocatorInstance<RapidJSONAllocator>::Get().allocate(byteSize, alignment);
        }

        pointer_type do_realloc(pointer_type ptr, size_type newSize, size_type newAlignment)
        {
            return AllocatorInstance<RapidJSONAllocator>::Get().reallocate(ptr, newSize, newAlignment);
        }

        void do_free(pointer_type ptr)
        {
            AllocatorInstance<RapidJSONAllocator>::Get().deallocate(ptr);
        }
    } // namespace AZ::JSON

#endif // USING_AZCORE_RAPIDJSON_ALLOCATION_OVERRIDES

