/*
 * Copyright (c) Contributors to the Open 3D Engine Project.
 * For complete copyright and license terms please see the LICENSE at the root of this distribution.
 *
 * SPDX-License-Identifier: Apache-2.0 OR MIT
 *
 */


#include <AzCore/Debug/Trace.h>
#include <AzCore/Math/MathUtils.h>
#include <AzCore/std/limits.h>
#include <AzCore/std/smart_ptr/unique_ptr.h>

#include <AzFramework/StringFunc/StringFunc.h>

#include <ImageLoader/ImageLoaders.h>
#include <Atom/ImageProcessing/ImageObject.h>
#include <Processing/PixelFormatInfo.h>
#include <Processing/DDSHeader.h>
#include <Processing/ImageFlags.h>

#include <QString>

namespace ImageProcessingAtom
{
    namespace DdsLoader
    {
        bool IsExtensionSupported(const char* extension)
        {
            QString ext = QString(extension).toLower();
            // This is the list of file extensions supported by this loader
            return ext == "dds";
        }

        // Create an image object from standard dds header
        IImageObject* CreateImageFromHeader(const DDS_HEADER& header, const DDS_HEADER_DXT10& exthead)
        {
            if ((header.dwCaps & DDS_SURFACE_FLAGS_TEXTURE) != DDS_SURFACE_FLAGS_TEXTURE ||
                (header.dwFlags & DDS_HEADER_FLAGS_TEXTURE) != DDS_HEADER_FLAGS_TEXTURE)
            {
                AZ_Error("Image Processing", false, "This dds file is not a valid texture");
                return nullptr;
            }

            EPixelFormat format = ePixelFormat_Unknown;
            uint32_t imageFlags = 0;

            uint32_t width = header.dwWidth;
            uint32_t height = header.dwHeight;
            uint32_t depth = AZStd::max(header.dwDepth, 1u);
            uint32_t mips = 1;

            if (header.dwFlags & DDS_HEADER_FLAGS_MIPMAP)
            {
                mips = header.GetMipCount(); // a count of 0 means 1
            }
            if (width == 0 || height == 0 || mips > AZStd::numeric_limits<uint32_t>::digits)
            {
                AZ_Error("Image Processing", false, "Invalid DDS dimensions (%u x %u) or mip count (%u)", width, height, mips);
                return nullptr;
            }
            if ((header.dwCaps & DDS_SURFACE_FLAGS_CUBEMAP) && (header.dwCaps_2 & DDS_CUBEMAP))
            {
                if ((header.dwCaps_2 & DDS_CUBEMAP_ALLFACES) != DDS_CUBEMAP_ALLFACES)
                {
                    AZ_Error("Image Processing", false, "Only support cubemap in dds file with all faces");
                    return nullptr;
                }
                imageFlags |= EIF_Cubemap;
                height *= 6;
            }
            else if (depth > 1)
            {
                AZ_Warning("Image Processing", header.dwCaps_2 & DDS_FLAGS_VOLUME,
                    "Got a 3D image wih depth=%u, but it doesn't claim to be a volume texture. We'll treat it as volume texture.", depth);
                imageFlags |= EIF_Volumetexture;
            }

            // Get pixel format
            if (header.ddspf.dwFlags & DDS_FOURCC)
            {
                // dx10 formats
                if (header.ddspf.dwFourCC == FOURCC_DX10)
                {
                    uint32_t dxgiFormat = exthead.dxgiFormat;

                    //remove the SRGB from dxgi format and add sRGB to image flag
                    if (dxgiFormat == DXGI_FORMAT_R8G8B8A8_UNORM_SRGB)
                    {
                        dxgiFormat = DXGI_FORMAT_R8G8B8A8_UNORM;
                    }
                    else if (dxgiFormat == DXGI_FORMAT_BC1_UNORM_SRGB)
                    {
                        dxgiFormat = DXGI_FORMAT_BC1_UNORM;
                    }
                    else if (dxgiFormat == DXGI_FORMAT_BC2_UNORM_SRGB)
                    {
                        dxgiFormat = DXGI_FORMAT_BC2_UNORM;
                    }
                    else if (dxgiFormat == DXGI_FORMAT_BC3_UNORM_SRGB)
                    {
                        dxgiFormat = DXGI_FORMAT_BC3_UNORM;
                    }
                    else if (dxgiFormat == DXGI_FORMAT_BC7_UNORM_SRGB)
                    {
                        dxgiFormat = DXGI_FORMAT_BC7_UNORM;
                    }

                    //add rgb flag if the dxgiformat was changed (which means it was sRGB format) above
                    if (dxgiFormat != exthead.dxgiFormat)
                    {
                        imageFlags |= EIF_SRGBRead;
                    }

                    //check all the pixel formats and find matching one
                    if (dxgiFormat != DXGI_FORMAT_UNKNOWN)
                    {
                        uint32_t i = 0;
                        for (; i < ePixelFormat_Count; i++)
                        {
                            const PixelFormatInfo* info = CPixelFormats::GetInstance().GetPixelFormatInfo((EPixelFormat)i);
                            if (static_cast<uint32_t>(info->d3d10Format) == dxgiFormat)
                            {
                                format = (EPixelFormat)i;
                                break;
                            }
                        }
                        if (i == ePixelFormat_Count)
                        {
                            AZ_Error("Image Processing", false, "Unhandled d3d10 format: %d", dxgiFormat);
                            return nullptr;
                        }
                    }
                }
                else if (header.ddspf.dwFourCC == FOURCC_DXT1)
                {
                    format = ePixelFormat_BC1;
                }
                else if (header.ddspf.dwFourCC == FOURCC_DXT5)
                {
                    format = ePixelFormat_BC3;
                }
                else if (header.ddspf.dwFourCC == FOURCC_3DCP)
                {
                    format = ePixelFormat_BC4;
                }
                else if (header.ddspf.dwFourCC == FOURCC_3DC)
                {
                    format = ePixelFormat_BC5;
                }
                else if (header.ddspf.dwFourCC == DDS_FOURCC_R32F)
                {
                    format = ePixelFormat_R32F;
                }
                else if (header.ddspf.dwFourCC == DDS_FOURCC_G32R32F)
                {
                    format = ePixelFormat_R32G32F;
                }
                else if (header.ddspf.dwFourCC == DDS_FOURCC_A32B32G32R32F)
                {
                    format = ePixelFormat_R32G32B32A32F;
                }
                else if (header.ddspf.dwFourCC == DDS_FOURCC_R16F)
                {
                    format = ePixelFormat_R16F;
                }
                else if (header.ddspf.dwFourCC == DDS_FOURCC_G16R16F)
                {
                    format = ePixelFormat_R16G16F;
                }
                else if (header.ddspf.dwFourCC == DDS_FOURCC_A16B16G16R16F)
                {
                    format = ePixelFormat_R16G16B16A16F;
                }
                else if (header.ddspf.dwFourCC == DDS_FOURCC_A16B16G16R16)
                {
                    format = ePixelFormat_R16G16B16A16;
                }
            }
            else
            {
                const auto& pixelFormat = header.ddspf;
                if ((pixelFormat.dwFlags == DDS_RGBA || pixelFormat.dwFlags == DDS_RGB)
                    && pixelFormat.dwGBitMask == 0x0000ff00)
                {
                    const bool rgb = pixelFormat.dwRBitMask == 0x000000ff && pixelFormat.dwBBitMask == 0x00ff0000;
                    const bool bgr = pixelFormat.dwRBitMask == 0x00ff0000 && pixelFormat.dwBBitMask == 0x000000ff;
                    if (pixelFormat.dwRGBBitCount == 32)
                    {
                        if (rgb)
                        {
                            format = ePixelFormat_R8G8B8A8;
                        }
                        else if (bgr)
                        {
                            format = ePixelFormat_B8G8R8A8;
                        }
                    }
                    else if (pixelFormat.dwRGBBitCount == 24)
                    {
                        if (rgb)
                        {
                            format = ePixelFormat_R8G8B8;
                        }
                        else if (bgr)
                        {
                            format = ePixelFormat_B8G8R8;
                        }
                    }
                }
                else if (header.ddspf.dwFlags == DDS_LUMINANCEA
                    && header.ddspf.dwRGBBitCount == 8)
                {
                    format = ePixelFormat_R8G8;
                }
                else if (header.ddspf.dwFlags == DDS_LUMINANCE
                    && header.ddspf.dwRGBBitCount == 8)
                {
                    format = ePixelFormat_A8;
                }
                else if ((header.ddspf.dwFlags == DDS_A || header.ddspf.dwFlags == DDS_A_ONLY || header.ddspf.dwFlags == (DDS_A | DDS_A_ONLY))
                    && header.ddspf.dwRGBBitCount == 8)
                {
                    format = ePixelFormat_A8;
                }
            }

            if (format == ePixelFormat_Unknown)
            {
                AZ_Error("Image Processing", false, "Unhandled dds pixel format fourCC: %d, flags: %d",
                    header.ddspf.dwFourCC, header.ddspf.dwFlags);
                return nullptr;
            }

            // Resize to block size for compressed format. This could happened to those 1x1 bc1 dds files
            const PixelFormatInfo* const pFormatInfo = CPixelFormats::GetInstance().GetPixelFormatInfo(format);
            if (width < pFormatInfo->blockWidth && height < pFormatInfo->blockHeight)
            {
                width = pFormatInfo->blockWidth;
                height = pFormatInfo->blockHeight;
            }

            // Make sure we aren't about to overflow newImage's maximum size.
            AZ::u64 bytesPerSlice = 0;
            if (imageFlags & EIF_Volumetexture)
            {
                // Volume textures remain in their own format, which has a different size calculation,
                // except for 24-bit formats, which get expanded to 32 bits during processing.
                const bool is24Bit = (format == ePixelFormat_R8G8B8 || format == ePixelFormat_B8G8R8);
                const AZ::u32 bitsPerBlock = is24Bit ? 32 : pFormatInfo->bitsPerBlock;
                bytesPerSlice = static_cast<AZ::u64>(
                    AZ::DivideAndRoundUp(width, pFormatInfo->blockWidth)) *
                    AZ::DivideAndRoundUp(height, pFormatInfo->blockHeight) * bitsPerBlock / 8;
            }
            else
            {
                // Everything else is RGBA32F, 16 bytes per pixel
                // We need to round width and height up to the nearest block size.
                uint32_t roundedWidth = AZ::RoundUpToMultiple(width, pFormatInfo->blockWidth);
                uint32_t roundedHeight = AZ::RoundUpToMultiple(height, pFormatInfo->blockHeight);
                bytesPerSlice = static_cast<AZ::u64>(roundedWidth) * roundedHeight * 16;
            }

            const AZ::u64 bytesTotal = bytesPerSlice * depth;
            if (bytesTotal >= AZStd::numeric_limits<AZ::u32>::max())
            {
                // We can raise the limit later, if necessary, but for now, there are a lot of places that store
                // the size of the memory in 32 bits, which limits the total memory size to about 4gb.  So if it's not going to fit in 32 bits, reject it.
                AZ_Error("Image Processing", false, "DDS Image is too large to process (%d x %d)", width, height);
                return nullptr;
            }

            IImageObject* newImage = IImageObject::CreateImage(width, height, depth, mips, format);

            //set properties
            newImage->SetImageFlags(imageFlags);

            return newImage;
        }

        IImageObject* LoadImageFromFile(const AZStd::string& filename)
        {
            AZ::IO::SystemFileStream fileLoadStream(filename.c_str(), AZ::IO::OpenMode::ModeRead);
            if (!fileLoadStream.IsOpen())
            {
                AZ_Warning("Image Processing", false, "%s: failed to open file %s", __FUNCTION__, filename.c_str());
                return nullptr;
            }

            DDS_FILE_DESC desc{};
            DDS_HEADER_DXT10 exthead{};

            if (fileLoadStream.Read(sizeof(desc), &desc) != sizeof(desc) || desc.dwMagic != FOURCC_DDS || !desc.IsValid())
            {
                AZ_Error("Image Processing", false, "Invalid DDS header in %s", filename.c_str());
                return nullptr;
            }

            const DDS_HEADER& header = desc.header;
            if (header.IsDX10Ext() && fileLoadStream.Read(sizeof(exthead), &exthead) != sizeof(exthead))
            {
                AZ_Error("Image Processing", false, "Incomplete DDS DX10 header in %s", filename.c_str());
                return nullptr;
            }

            AZStd::unique_ptr<IImageObject> outImage(CreateImageFromHeader(header, exthead));
            if (!outImage)
            {
                return nullptr;
            }

            AZ::u32 faces = 1;
            size_t skippedBytes = 0;
            if (outImage->HasImageFlags(EIF_Cubemap))
            {
                faces = 6;

                // A DDS cubemap stores all the mips of one face, then all the mips of the next face, and so on.
                // The image object can drop compressed mips for a few reasons (not aligned, too small, etc),
                // so work out how many bytes to skip at the end of each face.
                if (header.dwFlags & DDS_HEADER_FLAGS_MIPMAP)
                {
                    const PixelFormatInfo* const formatInfo =
                        CPixelFormats::GetInstance().GetPixelFormatInfo(outImage->GetPixelFormat());
                    for (AZ::u32 mip = outImage->GetMipCount(); mip < header.GetMipCount(); ++mip)
                    {
                        const size_t mipWidth = AZStd::max(1u, header.dwWidth >> mip);
                        const size_t mipHeight = AZStd::max(1u, header.dwHeight >> mip);
                        const size_t blocksX = (mipWidth + formatInfo->blockWidth - 1) / formatInfo->blockWidth;
                        const size_t blocksY = (mipHeight + formatInfo->blockHeight - 1) / formatInfo->blockHeight;
                        skippedBytes += blocksX * blocksY * (formatInfo->bitsPerBlock / 8);
                    }
                }
            }

            for (AZ::u32 face = 0; face < faces; face++)
            {
                for (AZ::u32 mip = 0; mip < outImage->GetMipCount(); ++mip)
                {
                    AZ::u32 pitch;
                    AZ::u8* mem;
                    outImage->GetImagePointer(mip, mem, pitch);
                    const size_t faceBufSize = outImage->GetMipBufSize(mip) / faces;

                    if (fileLoadStream.Read(faceBufSize, mem + faceBufSize * face) != faceBufSize)
                    {
                        AZ_Error("Image Processing", false, "Incomplete DDS mip data in %s", filename.c_str());
                        return nullptr;
                    }
                }

                if (skippedBytes > 0)
                {
                    if (fileLoadStream.GetLength() - fileLoadStream.GetCurPos() < skippedBytes)
                    {
                        AZ_Error("Image Processing", false, "Incomplete DDS cubemap in %s", filename.c_str());
                        return nullptr;
                    }
                    fileLoadStream.Seek(aznumeric_cast<AZ::IO::OffsetType>(skippedBytes), AZ::IO::GenericStream::ST_SEEK_CUR);
                }
            }

            return outImage.release();
        }
    }// namespace ImageDDS
} //namespace ImageProcessingAtom
