/*
 * Copyright (c) Contributors to the Open 3D Engine Project.
 * For complete copyright and license terms please see the LICENSE at the root of this distribution.
 *
 * SPDX-License-Identifier: Apache-2.0 OR MIT
 *
 */


#include <Compressors/ISPCTextureCompressor.h>

#include <ispc_texcomp.h>

namespace ImageProcessingAtom
{
    bool ISPCCompressor::IsCompressedPixelFormatSupported(EPixelFormat fmt)
    {
        // Even though the ISPC compressor support ASTC formats. But it has restrictions
        //      1. Only supports LDR color profile
        //      2. Only supports a subset of 2D block sizes
        // Also it has overall lower quality compare to astc-encoder
        // So we won't add ASTC as part of supported formats here
        // Ref: https://solidpixel.github.io/2020/03/02/astc-compared.html
        switch (fmt)
        {
        case ePixelFormat_BC3:
        case ePixelFormat_BC6UH:
        case ePixelFormat_BC7:
        case ePixelFormat_BC7t:
            return true;
        default:
            return false;
        }
    }

    bool ISPCCompressor::IsUncompressedPixelFormatSupported(EPixelFormat fmt)
    {
        return (fmt == ePixelFormat_R16G16B16A16F || fmt == ePixelFormat_R8G8B8A8);
    }

    bool ISPCCompressor::DoesSupportDecompress([[maybe_unused]] EPixelFormat fmtDst)
    {
        return false;
    }

    bool ISPCCompressor::IsSourceColorSpaceSupported(ColorSpace colorSpace, EPixelFormat destinationFormat)
    {
        switch (destinationFormat)
        {
        case ePixelFormat_BC3:
            return !(colorSpace == ColorSpace::linear);
        case ePixelFormat_BC6UH:
        case ePixelFormat_BC7:
        case ePixelFormat_BC7t:
            return true;
        }

        AZ_Warning("ISPC Texture Compressor", false, "Destination format is not supported");
        return false;
    }

    ColorSpace ISPCCompressor::GetSupportedColorSpace(EPixelFormat compressFormat) const
    {
        switch (compressFormat)
        {
        case ePixelFormat_BC3:
            return ColorSpace::sRGB;
        case ePixelFormat_BC6UH:
        case ePixelFormat_BC7:
        case ePixelFormat_BC7t:
            return ColorSpace::autoSelect;
        }

        AZ_Warning("ISPC Texture Compressor", false, "Compression format is not supported.");
        return ColorSpace::autoSelect;
    }

    const char* ISPCCompressor::GetName() const
    {
        return "ISPCCompressor";
    }

    IImageObjectPtr ISPCCompressor::CompressImage(IImageObjectPtr sourceImage, EPixelFormat destinationFormat, const CompressOption* compressOption) const
    {
        EPixelFormat sourceFormat = sourceImage->GetPixelFormat();

        // Get suggested uncompressed format provides correspond uncompressed formats, 
        // this is just to validate format again here
        AZ_Assert(sourceFormat == GetSuggestedUncompressedFormat(destinationFormat, sourceFormat), "GetSuggestedUncompressedFormat need to be called to get the proper uncompress format as input");

        // Source format need to be uncompressed and destination format need to compressed.
        if (!IsUncompressedPixelFormatSupported(sourceFormat) || !IsCompressedPixelFormatSupported(destinationFormat))
        {
            return nullptr;
        }

        // ISPC processes one 2D slice per mip.
        if (sourceImage->GetDepth(0) > 1)
        {
            AZ_Error("ISPCCompressor", false, "ISPCCompressor::CompressImage can't operate on volume textures");
            return nullptr;
        }

        struct CompressionProfile final
        {
            void (*m_bc6h)(bc6h_enc_settings*);
            void (*m_bc7)(bc7_enc_settings*);
            void (*m_bc7Alpha)(bc7_enc_settings*);
        };

        CompressionProfile profile{
            GetProfile_BC6H_Basic,
            GetProfile_Basic,
            GetProfile_Alpha_Basic,
        };
        if (compressOption)
        {
            if (compressOption->compressQuality == eQuality_Preview)
            {
                profile = {
                    GetProfile_BC6H_VeryFast,
                    GetProfile_UltraFast,
                    GetProfile_Alpha_UltraFast,
                };
            }
            else if (compressOption->compressQuality == eQuality_Fast)
            {
                profile = {
                    GetProfile_BC6H_Fast,
                    GetProfile_Fast,
                    GetProfile_Alpha_Fast,
                };
            }
        }

        bc6h_enc_settings bc6hSettings{};
        bc7_enc_settings bc7Settings{};
        if (destinationFormat == ePixelFormat_BC6UH)
        {
            profile.m_bc6h(&bc6hSettings);
        }
        else if (destinationFormat == ePixelFormat_BC7 || destinationFormat == ePixelFormat_BC7t)
        {
            if (compressOption && compressOption->discardAlpha)
            {
                profile.m_bc7(&bc7Settings);
            }
            else
            {
                profile.m_bc7Alpha(&bc7Settings);
            }
        }

        // Allocate the destination image
        IImageObjectPtr destinationImage(sourceImage->AllocateImage(destinationFormat));

        // Compress the images per mip
        const AZ::u32 mipCount = destinationImage->GetMipCount();
        for (AZ::u32 mip = 0; mip < mipCount; mip++)
        {
            AZ::u32 sourcePitch = 0;
            AZ::u8* sourceImageData = nullptr;
            sourceImage->GetImagePointer(mip, sourceImageData, sourcePitch);
            const rgba_surface sourceSurface{
                .pixels = sourceImageData,
                .width = static_cast<AZ::s32>(sourceImage->GetWidth(mip)),
                .height = static_cast<AZ::s32>(sourceImage->GetHeight(mip)),
                .stride = static_cast<AZ::s32>(sourcePitch)
            };

            // Get the mip image destination pointer
            AZ::u32 destinationPitch = 0;
            AZ::u8* destinationImageData = nullptr;
            destinationImage->GetImagePointer(mip, destinationImageData, destinationPitch);

            // Compress with the correct function, depending on the destination format
            switch (destinationFormat)
            {
            case ePixelFormat_BC3:
                CompressBlocks_BC3(&sourceSurface, destinationImageData);
                break;
            case ePixelFormat_BC6UH:
                CompressBlocks_BC6H(&sourceSurface, destinationImageData, &bc6hSettings);
                break;
            case ePixelFormat_BC7:
            case ePixelFormat_BC7t:
                CompressBlocks_BC7(&sourceSurface, destinationImageData, &bc7Settings);
                break;
            default:
                AZ_Assert(false, "Unhandled pixel format %d", destinationFormat);
                return nullptr;
            }
        }

        return destinationImage;
    }

    IImageObjectPtr ISPCCompressor::DecompressImage([[maybe_unused]] IImageObjectPtr sourceImage, [[maybe_unused]] EPixelFormat destinationFormat) const
    {
        return nullptr;
    }

    EPixelFormat ISPCCompressor::GetSuggestedUncompressedFormat(EPixelFormat compressedfmt, [[maybe_unused]] EPixelFormat uncompressedfmt) const
    {
        if (compressedfmt == ePixelFormat_BC6UH)
        {
            return ePixelFormat_R16G16B16A16F;
        }

        return ePixelFormat_R8G8B8A8;
    }
}; // namespace ImageProcessingAtom
