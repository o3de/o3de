/*
 * Copyright (c) Contributors to the Open 3D Engine Project.
 * For complete copyright and license terms please see the LICENSE at the root of this distribution.
 *
 * SPDX-License-Identifier: Apache-2.0 OR MIT
 *
 */

#include <Atom/RHI.Edit/ShaderPlatformInterface.h>
#include <AzCore/IO/Path/Path.h>
#include <AzCore/IO/SystemFile.h>
#include <AzCore/Utils/TypeHash.h>

namespace AZ::RHI
{
    AZStd::string ShaderPlatformInterface::ShaderCompileContext::GetStageProductStem(
        AZStd::string_view profile,
        AZStd::string_view entryPoint) const
    {
        AZStd::string stem(m_generatedHlslPath.Stem().Native());
        stem.append(".").append(profile);
        if (!entryPoint.empty())
        {
            stem.append(".").append(entryPoint);
        }
        // AP lowercases product filenames. Hash the original spelling before shortening the readable prefix.
        const auto hash = TypeHash64(reinterpret_cast<const uint8_t*>(stem.data()), stem.size());
        if (stem.size() > MaxReadableStemLength)
        {
            stem.assign(profile);
        }
        stem.append(AZStd::string::format(".%016llx", static_cast<unsigned long long>(hash)));
        return stem;
    }

    void ShaderPlatformInterface::ByProducts::AddFile(
        AZStd::string path,
        AZStd::string_view logicalName)
    {
        if (logicalName.empty())
        {
            logicalName = AZ::IO::PathView(path).Filename().Native();
        }
        AZStd::string key(logicalName);
        m_files.emplace(AZStd::move(key), AZStd::move(path));
    }

    bool ShaderPlatformInterface::ByProducts::PublishListing(
        const AZStd::string& scratchFile,
        const ShaderCompileContext& context,
        AZStd::string_view productName)
    {
        // DXC opens short scratch paths. Asset Processor publishes debug products by basename.
        AZ::IO::Path productPath(context.m_compilerInputPath.ParentPath());
        productPath /= productName;
        if (!AZ::IO::SystemFile::Rename(scratchFile.c_str(), productPath.c_str(), true))
        {
            AZ_Error("ShaderPlatformInterface", false, "Could not publish shader listing %s", productPath.c_str());
            return false;
        }
        AddFile(AZStd::move(productPath.Native()));
        return true;
    }
} // namespace AZ::RHI
