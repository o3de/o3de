/*
 * Copyright (c) Contributors to the Open 3D Engine Project.
 * For complete copyright and license terms please see the LICENSE at the root of this distribution.
 *
 * SPDX-License-Identifier: Apache-2.0 OR MIT
 *
 */


#include <AzTest/AzTest.h>
#include <AzTest/Utils.h>

#include <AzQtComponents/Utilities/QtPluginPaths.h>

#include <AzCore/AzCore_Traits_Platform.h>

#include <AzCore/Asset/AssetManager.h>
#include <AzCore/Asset/AssetManagerComponent.h>
#include <AzCore/IO/SystemFile.h>
#include <AzCore/Jobs/JobContext.h>
#include <AzCore/Jobs/JobFunction.h>
#include <AzCore/Jobs/JobManager.h>
#include <AzCore/Memory/Memory.h>
#include <AzCore/Memory/PoolAllocator.h>
#include <AzCore/Name/NameDictionary.h>
#include <AzCore/RTTI/ReflectionManager.h>
#include <AzCore/Serialization/DataPatch.h>
#include <AzCore/Serialization/Json/JsonSystemComponent.h>
#include <AzCore/Serialization/Json/RegistrationContext.h>
#include <AzCore/Serialization/ObjectStream.h>
#include <AzCore/Serialization/SerializeContext.h>
#include <AzCore/Serialization/Utils.h>
#include <AzCore/Settings/SettingsRegistryImpl.h>
#include <AzCore/Settings/SettingsRegistryMergeUtils.h>
#include <AzCore/std/algorithm.h>
#include <AzCore/Utils/Utils.h>

#include <AzFramework/IO/LocalFileIO.h>
#include <AzToolsFramework/Asset/AssetUtils.h>

#include <Atom/ImageProcessing/ImageObject.h>
#include <Atom/ImageProcessing/ImageProcessingDefines.h>
#include <Processing/DDSHeader.h>
#include <Processing/PixelFormatInfo.h>
#include <Processing/ImageConvert.h>
#include <Processing/ImageToProcess.h>
#include <Processing/ImageAssetProducer.h>
#include <Processing/ImageFlags.h>
#include <Processing/Utils.h>
#include <ImageLoader/ImageLoaders.h>

#include <Compressors/Compressor.h>

#include <Converters/Cubemap.h>
#include <Converters/PixelOperation.h>

#include <BuilderSettings/BuilderSettingManager.h>
#include <BuilderSettings/CubemapSettings.h>
#include <BuilderSettings/PresetSettings.h>

#include <Editor/EditorCommon.h>

#include <Atom/RPI.Reflect/Asset/AssetHandler.h>
#include <Atom/RPI.Reflect/Image/StreamingImageAssetHandler.h>
#include <Atom/RHI.Reflect/ReflectSystemComponent.h>

#include <QFileInfo>
#include <QDir>
#include <QDirIterator>
#include <QIODevice>

#include <OpenEXR/ImfChannelList.h>
#include <OpenEXR/ImfFrameBuffer.h>
#include <OpenEXR/ImfHeader.h>
#include <OpenEXR/ImfOutputFile.h>

#include <array>
#include <initializer_list>
#include <utility>

//Enable generate image files for result of some tests.
//This is slow and only useful for debugging. This should be disabled for unit test
//#define DEBUG_OUTPUT_IMAGES

//There are some test functions in this test which are DISABLED. They were mainly for programming tests.
//It's only recommended to enable them for programming test purpose.

#include <AzCore/UnitTest/TestTypes.h>
#include <ImageBuilderComponent.h>

using namespace ImageProcessingAtom;

namespace UnitTest
{
    namespace
    {
        struct ExrChannel final
        {
            const char* m_name;
            float m_value;
        };

        void WriteExr(const char* path, std::initializer_list<ExrChannel> channels)
        {
            constexpr int width = 2;
            constexpr int height = 2;
            constexpr size_t pixelCount = width * height;

            Imf::Header header(width, height);
            for (const ExrChannel& channel : channels)
            {
                header.channels().insert(channel.m_name, Imf::Channel(Imf::FLOAT));
            }

            Imf::OutputFile output(path, header);
            AZStd::vector<float> pixels(pixelCount * channels.size());
            Imf::FrameBuffer frameBuffer;
            size_t channelIndex = 0;
            for (const ExrChannel& channel : channels)
            {
                float* channelPixels = pixels.data() + pixelCount * channelIndex++;
                AZStd::fill_n(channelPixels, pixelCount, channel.m_value);
                frameBuffer.insert(
                    channel.m_name,
                    Imf::Slice(Imf::FLOAT, reinterpret_cast<char*>(channelPixels), sizeof(float), sizeof(float) * width));
            }

            output.setFrameBuffer(frameBuffer);
            output.writePixels(height);
        }
    }

    // Expose AZ::AssetManagerComponent::Reflect function for testing
    class MyAssetManagerComponent
        : public AZ::AssetManagerComponent
    {
    public:
        static void Reflect(ReflectContext* reflection)
        {
            AZ::AssetManagerComponent::Reflect(reflection);
        };
    };

    class ImageProcessingTest
        : public LeakDetectionFixture
        , public AZ::ComponentApplicationBus::Handler
    {
    public:
        //////////////////////////////////////////////////////////////////////////
        // ComponentApplicationMessages.
        AZ::ComponentApplication* GetApplication() override { return nullptr; }
        void RegisterComponentDescriptor(const AZ::ComponentDescriptor*) override { }
        void UnregisterComponentDescriptor(const AZ::ComponentDescriptor*) override { }
        void RegisterEntityAddedEventHandler(AZ::EntityAddedEvent::Handler&) override { }
        void RegisterEntityRemovedEventHandler(AZ::EntityRemovedEvent::Handler&) override { }
        void RegisterEntityActivatedEventHandler(AZ::EntityActivatedEvent::Handler&) override { }
        void RegisterEntityDeactivatedEventHandler(AZ::EntityDeactivatedEvent::Handler&) override { }
        void SignalEntityActivated(AZ::Entity*) override { }
        void SignalEntityDeactivated(AZ::Entity*) override { }
        bool AddEntity(AZ::Entity*) override { return false; }
        bool RemoveEntity(AZ::Entity*) override { return false; }
        bool DeleteEntity(const AZ::EntityId&) override { return false; }
        Entity* FindEntity(const AZ::EntityId&) override { return nullptr; }
        AZ::SerializeContext* GetSerializeContext() override { return m_context.get(); }
        AZ::BehaviorContext*  GetBehaviorContext() override { return nullptr; }
        AZ::JsonRegistrationContext* GetJsonRegistrationContext() override { return m_jsonRegistrationContext.get(); }
        const char* GetEngineRoot() const override { return nullptr; }
        const char* GetExecutableFolder() const override { return nullptr; }
        void EnumerateEntities(const AZ::ComponentApplicationRequests::EntityCallback& /*callback*/) override {}
        void QueryApplicationType(AZ::ApplicationTypeQuery& /*appType*/) const override {}
        //////////////////////////////////////////////////////////////////////////

    protected:

        AZStd::unique_ptr<AZ::SerializeContext> m_context;
        AZStd::unique_ptr<AZ::JsonRegistrationContext> m_jsonRegistrationContext;
        AZStd::unique_ptr<AZ::JsonSystemComponent> m_jsonSystemComponent;
        AZStd::vector<AZStd::unique_ptr<AZ::Data::AssetHandler>> m_assetHandlers;
        AZStd::unique_ptr<AZ::SettingsRegistryImpl> m_settingsRegistry;
        AZ::IO::Path m_gemFolder;
        AZ::IO::Path m_outputRootFolder;
        AZ::IO::Path m_outputFolder;

        AZStd::unique_ptr<AZ::JobManager> m_jobManager;
        AZStd::unique_ptr<AZ::JobContext> m_jobContext;

        void SetUp() override
        {
            // Adding this handler to allow utility functions access the serialize context
            ComponentApplicationBus::Handler::BusConnect();
            AZ::Interface<AZ::ComponentApplicationRequests>::Register(this);

            // AssetManager required to generate image assets
            AZ::Data::AssetManager::Descriptor desc;
            AZ::Data::AssetManager::Create(desc);

            AZ::NameDictionary::Create();

            m_assetHandlers.emplace_back(AZ::RPI::MakeAssetHandler<AZ::RPI::ImageMipChainAssetHandler>());
            m_assetHandlers.emplace_back(AZ::RPI::MakeAssetHandler<AZ::RPI::StreamingImageAssetHandler>());
            m_assetHandlers.emplace_back(AZ::RPI::MakeAssetHandler<AZ::RPI::StreamingImagePoolAssetHandler>());

            BuilderSettingManager::CreateInstance();

            //prepare reflection
            m_context = AZStd::make_unique<AZ::SerializeContext>();
            AZ::Name::Reflect(m_context.get());
            BuilderPluginComponent::Reflect(m_context.get());
            AZ::DataPatch::Reflect(m_context.get());
            AZ::RHI::ReflectSystemComponent::Reflect(m_context.get());
            AZ::RPI::ImageMipChainAsset::Reflect(m_context.get());
            AZ::RPI::ImageAsset::Reflect(m_context.get());
            AZ::RPI::StreamingImageAsset::Reflect(m_context.get());
            MyAssetManagerComponent::Reflect(m_context.get());

            m_jsonRegistrationContext = AZStd::make_unique<AZ::JsonRegistrationContext>();
            m_jsonSystemComponent = AZStd::make_unique<AZ::JsonSystemComponent>();
            m_jsonSystemComponent->Reflect(m_jsonRegistrationContext.get());
            AZ::Name::Reflect(m_jsonRegistrationContext.get());
            BuilderPluginComponent::Reflect(m_jsonRegistrationContext.get());

            // Setup job context for job system
            JobManagerDesc jobManagerDesc;
            JobManagerThreadDesc threadDesc;
#if AZ_TRAIT_SET_JOB_PROCESSOR_ID
            threadDesc.m_cpuId = 0; // Don't set processors IDs on windows
#endif 

            uint32_t numWorkerThreads = jobManagerDesc.GetWorkerThreadCount(AZStd::thread::hardware_concurrency());

            for (unsigned int i = 0; i < numWorkerThreads; ++i)
            {
                jobManagerDesc.m_workerThreads.push_back(threadDesc);
#if AZ_TRAIT_SET_JOB_PROCESSOR_ID
                threadDesc.m_cpuId++;
#endif 
            }

            m_jobManager = AZStd::make_unique<JobManager>(jobManagerDesc);
            m_jobContext = AZStd::make_unique<JobContext>(*m_jobManager);
            JobContext::SetGlobalContext(m_jobContext.get());

            // Startup default local FileIO (hits OSAllocator) if not already setup.
            if (AZ::IO::FileIOBase::GetInstance() == nullptr)
            {
                AZ::IO::FileIOBase::SetInstance(aznew AZ::IO::LocalFileIO());
            }

            //load qt plug-ins for some image file formats support
            AzQtComponents::PrepareQtPaths();

            using FixedValueString = AZ::SettingsRegistryInterface::FixedValueString;
            AZ::SettingsRegistryImpl localRegistry;
            localRegistry.Set(AZ::SettingsRegistryMergeUtils::FilePathKey_EngineRootFolder, AZ::Test::GetEngineRootPath());

            // Merge in the o3de manifest files gem root paths to the Settings Registry
            // and set the ImageProcessingAtom gem as an active gem which will add it to the active gem
            // section of the Settings Registry as well as add a @gemroot@ alias for it
            AZ::SettingsRegistryMergeUtils::MergeSettingsToRegistry_ManifestGemsPaths(localRegistry);
            AZ::Test::AddActiveGem("ImageProcessingAtom", localRegistry, AZ::IO::FileIOBase::GetInstance());

            // Validate the path to the ImageProcessingAtom Gem root is registered in the Settings Registry
            ASSERT_TRUE(localRegistry.Get(m_gemFolder.Native(), FixedValueString::format("%s/ImageProcessingAtom/Path",
                AZ::SettingsRegistryMergeUtils::ManifestGemsRootKey)));

            // The supported image extensions come from this gem's registry file
            m_settingsRegistry = AZStd::make_unique<AZ::SettingsRegistryImpl>();
            AZ::SettingsRegistry::Register(m_settingsRegistry.get());
            ASSERT_TRUE(m_settingsRegistry->MergeSettingsFile(
                (m_gemFolder / "Registry/source_images.setreg").Native(), AZ::SettingsRegistryInterface::Format::JsonMergePatch));

            m_outputFolder = m_gemFolder/ "Code/Tests/TestAssets/temp/";

            m_defaultSettingFolder = m_gemFolder / "Assets/Config/";
            m_testFileFolder = m_gemFolder  /"Code/Tests/TestAssets/";

            InitialImageFilenames();

            ImageProcessingAtomEditor::EditorHelper::InitPixelFormatString();
        }

        void TearDown() override
        {
            if (m_settingsRegistry)
            {
                AZ::SettingsRegistry::Unregister(m_settingsRegistry.get());
                m_settingsRegistry.reset();
            }

            m_gemFolder = AZ::IO::Path{};
            m_outputFolder = AZ::IO::Path{};
            m_defaultSettingFolder = AZ::IO::Path{};
            m_testFileFolder = AZ::IO::Path{};

            m_imagFileNameMap = AZStd::map<ImageFeature, AZStd::string>();
            m_assetHandlers = AZStd::vector<AZStd::unique_ptr<AZ::Data::AssetHandler>>();

            delete AZ::IO::FileIOBase::GetInstance();
            AZ::IO::FileIOBase::SetInstance(nullptr);

            JobContext::SetGlobalContext(nullptr);
            m_jobContext = nullptr;
            m_jobManager = nullptr;

            m_jsonRegistrationContext->EnableRemoveReflection();
            m_jsonSystemComponent->Reflect(m_jsonRegistrationContext.get());
            BuilderPluginComponent::Reflect(m_jsonRegistrationContext.get());
            AZ::Name::Reflect(m_jsonRegistrationContext.get());
            m_jsonRegistrationContext->DisableRemoveReflection();
            m_jsonRegistrationContext.reset();
            m_jsonSystemComponent.reset();

            m_context.reset();
            BuilderSettingManager::DestroyInstance();

            CPixelFormats::DestroyInstance();

            AZ::NameDictionary::Destroy();

            AZ::Data::AssetManager::Destroy();

            AZ::Interface<AZ::ComponentApplicationRequests>::Unregister(this);
            ComponentApplicationBus::Handler::BusDisconnect();

            AZ::GetGlobalSerializeContextModule().Cleanup();
        }

        //enum names for Images with specific identification
        enum ImageFeature
        {
            Image_20X16_RGBA8_Png = 0,
            Image_32X32_16bit_F_Tif,
            Image_32X32_32bit_F_Tif,
            Image_32X32_checkerboard_png,
            Image_32X32_halfRedHalfTransparentGreen_png,
            Image_200X200_RGB8_Jpg,
            Image_512X288_RGB8_Tga,
            Image_1024X1024_RGB8_Tif,
            Image_UpperCase_Tga,
            Image_512x512_normal_tiff,
            Image_128x128_Transparent_Tga,
            Image_237x177_RGB_Jpg,
            Image_GreyScale_Png,
            Image_Alpha8_64x64_Mip7_Dds,
            Image_BGRA_64x64_Mip7_Dds,
            Image_Luminance8bpp_66x33_dds,
            Image_BGR_64x64_dds,
            Image_defaultprobe_cm_1536x256_64bits_tif,
            Image_workshop_iblskyboxcm_exr
        };

        //image file names for testing
        AZStd::map<ImageFeature, AZStd::string> m_imagFileNameMap;

        AZ::IO::Path m_defaultSettingFolder;
        AZ::IO::Path m_testFileFolder;

        //initialize image file names for testing
        void InitialImageFilenames()
        {
            m_imagFileNameMap[Image_20X16_RGBA8_Png] = (m_testFileFolder / "20x16_32bit.png").Native();
            m_imagFileNameMap[Image_32X32_16bit_F_Tif] = (m_testFileFolder / "32x32_16bit_f.tif").Native();
            m_imagFileNameMap[Image_32X32_32bit_F_Tif] = (m_testFileFolder / "32x32_32bit_f.tif").Native();
            m_imagFileNameMap[Image_32X32_checkerboard_png] = (m_testFileFolder / "32x32_checkerboard.png").Native();
            m_imagFileNameMap[Image_32X32_halfRedHalfTransparentGreen_png] = (m_testFileFolder / "32x32_halfRedHalfTransparentGreen.png").Native();
            m_imagFileNameMap[Image_200X200_RGB8_Jpg] = (m_testFileFolder / "200x200_24bit.jpg").Native();
            m_imagFileNameMap[Image_512X288_RGB8_Tga] = (m_testFileFolder / "512x288_24bit.tga").Native();
            m_imagFileNameMap[Image_1024X1024_RGB8_Tif] = (m_testFileFolder / "1024x1024_24bit.tif").Native();
            m_imagFileNameMap[Image_UpperCase_Tga] = (m_testFileFolder / "uppercase.TGA").Native();
            m_imagFileNameMap[Image_512x512_normal_tiff] = (m_testFileFolder / "512x512_normal.tiff").Native();
            m_imagFileNameMap[Image_128x128_Transparent_Tga] = (m_testFileFolder / "128x128_RGBA8.tga").Native();
            m_imagFileNameMap[Image_237x177_RGB_Jpg] = (m_testFileFolder / "237x177_RGB.jpg").Native();
            m_imagFileNameMap[Image_GreyScale_Png] = (m_testFileFolder / "greyscale.png").Native();
            m_imagFileNameMap[Image_Alpha8_64x64_Mip7_Dds] = (m_testFileFolder / "Alpha8_64x64_Mip7.dds").Native();
            m_imagFileNameMap[Image_BGRA_64x64_Mip7_Dds] = (m_testFileFolder / "BGRA_64x64_MIP7.dds").Native();
            m_imagFileNameMap[Image_Luminance8bpp_66x33_dds] = (m_testFileFolder / "Luminance8bpp_66x33.dds").Native();
            m_imagFileNameMap[Image_BGR_64x64_dds] = (m_testFileFolder / "RGBA_64x64.dds").Native();
            m_imagFileNameMap[Image_defaultprobe_cm_1536x256_64bits_tif] = (m_testFileFolder / "defaultProbe_cm.tif").Native();
            m_imagFileNameMap[Image_workshop_iblskyboxcm_exr] = (m_testFileFolder / "workshop_iblskyboxcm.exr").Native();
        }

    public:
        void SetOutputSubFolder(const char* subFolderName)
        {
            if (subFolderName)
            {
                m_outputFolder = m_outputRootFolder / subFolderName;
            }
            else
            {
                m_outputFolder  = m_outputRootFolder;
            }
        }

        //helper function to save an image object to a file through QtImage
        void SaveImageToFile([[maybe_unused]] const IImageObjectPtr imageObject, [[maybe_unused]] const AZStd::string imageName, [[maybe_unused]] AZ::u32 maxMipCnt = 100)
        {
    #ifndef DEBUG_OUTPUT_IMAGES
            return;
    #else
            if (imageObject == nullptr)
            {
                return;
            }

            // create dir if it doesn't exist
            QDir dir;
            QDir outputDir(m_outputFolder.c_str());
            if (!outputDir.exists())
            {
                dir.mkpath(m_outputFolder.c_str());
            }

            //save origin file pixel format so we could use it to generate name later
            EPixelFormat originPixelFormat = imageObject->GetPixelFormat();

            //convert to RGBA8 before can be exported.
            ImageToProcess imageToProcess(imageObject);
            imageToProcess.ConvertFormat(ePixelFormat_R8G8B8A8);

            IImageObjectPtr finalImage = imageToProcess.Get();

            //for each mipmap
            for (uint32 mip = 0; mip < finalImage->GetMipCount() && mip < maxMipCnt; mip++)
            {
                uint8* imageBuf;
                uint32 pitch;
                finalImage->GetImagePointer(mip, imageBuf, pitch);
                uint32 width = finalImage->GetWidth(mip);
                uint32 height = finalImage->GetHeight(mip);
                uint32 originalSize = imageObject->GetMipBufSize(mip);

                //generate file name
                char filePath[2048];
                azsprintf(filePath, "%s%s_%s_mip%d_%dx%d_%d.png", m_outputFolder.data(), imageName.c_str()
                    , CPixelFormats::GetInstance().GetPixelFormatInfo(originPixelFormat)->szName
                    , mip, width, height, originalSize);

                QImage qimage(imageBuf, width, height, pitch, QImage::Format_RGBA8888);
                qimage.save(filePath);
            }
    #endif
        }

        static bool GetComparisonResult(IImageObjectPtr image1, IImageObjectPtr image2, QString& output)
        {
            bool isImageLoaded = true;
            bool isDifferent = false;

            if (image1 == nullptr)
            {
                isImageLoaded = false;
                output += ",Image 1 does not exist. ";
            }

            if (image2 == nullptr)
            {
                isImageLoaded = false;
                output += ",Image 2 does not exist. ";
            }

            if (!isImageLoaded)
            {
                return (!image1 && !image2) ? false : true;
            }

            // Mip
            int mip1 = image1->GetMipCount();
            int mip2 = image2->GetMipCount();
            int mipDiff = abs(mip1 - mip2);

            isDifferent |= mipDiff != 0;

            // Format
            EPixelFormat format1 = image1->GetPixelFormat();
            EPixelFormat format2 = image2->GetPixelFormat();

            isDifferent |= (format1 != format2);

            // Flag
            AZ::u32 flag1 = image1->GetImageFlags();
            AZ::u32 flag2 = image2->GetImageFlags();

            isDifferent |= (flag1 != flag2);

            // Size
            int memSize1 = image1->GetTextureMemory();
            int memSize2 = image2->GetTextureMemory();
            int memDiff = abs(memSize1 - memSize2);

            isDifferent |= memDiff != 0;

            // Error
            float error = GetErrorBetweenImages(image1, image2);

            static float EPSILON = 0.000001f;
            isDifferent |= abs(error) >= EPSILON;

            output += QString(",%1/%2,%3,%4/%5,%6/%7,").arg(QString::number(mip1, 'f', 1), QString::number(mip2, 'f', 1), QString::number(mipDiff),
                QString(ImageProcessingAtomEditor::EditorHelper::s_PixelFormatString[format1]),
                QString(ImageProcessingAtomEditor::EditorHelper::s_PixelFormatString[format2]),
                QString::number(flag1, 16), QString::number(flag2, 16));

            output += QString("%1/%2,%3,%4").arg(QString(ImageProcessingAtomEditor::EditorHelper::GetFileSizeString(memSize1).c_str()),
                QString(ImageProcessingAtomEditor::EditorHelper::GetFileSizeString(memSize2).c_str()),
                QString(ImageProcessingAtomEditor::EditorHelper::GetFileSizeString(memDiff).c_str()),
                QString::number(error, 'f', 8));


            return isDifferent;
        }

    };

    // test CPixelFormats related functions
    TEST_F(ImageProcessingTest, TestPixelFormats)
    {
        CPixelFormats& pixelFormats = CPixelFormats::GetInstance();

        //for all the non-compressed textures, if there minimum required texture size is 1x1
        for (uint32 i = 0; i < ePixelFormat_Count; i++)
        {
            EPixelFormat pixelFormat = (EPixelFormat)i;
            if (pixelFormats.IsPixelFormatUncompressed(pixelFormat))
            {
                //square, power of 2 sizes for uncompressed format which minimum required size is 1x1
                ASSERT_TRUE(pixelFormats.ComputeMaxMipCount(pixelFormat, 128, 128) == 8);
                ASSERT_TRUE(pixelFormats.ComputeMaxMipCount(pixelFormat, 64, 64) == 7);
                ASSERT_TRUE(pixelFormats.ComputeMaxMipCount(pixelFormat, 4, 4) == 3);
                ASSERT_TRUE(pixelFormats.ComputeMaxMipCount(pixelFormat, 2, 2) == 2);
                ASSERT_TRUE(pixelFormats.ComputeMaxMipCount(pixelFormat, 1, 1) == 1);

                //non-square, power of 2 sizes for uncompressed format which minimum required size is 1x1
                ASSERT_TRUE(pixelFormats.ComputeMaxMipCount(pixelFormat, 128, 64) == 8);
                ASSERT_TRUE(pixelFormats.ComputeMaxMipCount(pixelFormat, 128, 32) == 8);
                ASSERT_TRUE(pixelFormats.ComputeMaxMipCount(pixelFormat, 32, 2) == 6);
                ASSERT_TRUE(pixelFormats.ComputeMaxMipCount(pixelFormat, 2, 1) == 2);

                //Non power of 2 sizes for uncompressed format which minimum required size is 1x1
                ASSERT_TRUE(pixelFormats.ComputeMaxMipCount(pixelFormat, 128, 64) == 8);
                ASSERT_TRUE(pixelFormats.ComputeMaxMipCount(pixelFormat, 128, 32) == 8);
                ASSERT_TRUE(pixelFormats.ComputeMaxMipCount(pixelFormat, 32, 2) == 6);
                ASSERT_TRUE(pixelFormats.ComputeMaxMipCount(pixelFormat, 2, 1) == 2);
            }
        }

        //check function IsImageSizeValid && EvaluateImageDataSize function
        ASSERT_TRUE(pixelFormats.IsImageSizeValid(ePixelFormat_BC1, 2, 1, false) == false);
        ASSERT_TRUE(pixelFormats.IsImageSizeValid(ePixelFormat_BC1, 16, 16, false) == true);
        ASSERT_TRUE(pixelFormats.IsImageSizeValid(ePixelFormat_BC1, 16, 32, false) == true);
        ASSERT_TRUE(pixelFormats.IsImageSizeValid(ePixelFormat_BC1, 34, 34, false) == false);
        ASSERT_TRUE(pixelFormats.IsImageSizeValid(ePixelFormat_BC1, 256, 256, false) == true);

        ASSERT_TRUE(pixelFormats.IsImageSizeValid(ePixelFormat_ASTC_4x4, 2, 1, false) == false);
        ASSERT_TRUE(pixelFormats.IsImageSizeValid(ePixelFormat_ASTC_4x4, 16, 16, false) == true);
        ASSERT_TRUE(pixelFormats.IsImageSizeValid(ePixelFormat_ASTC_4x4, 16, 32, false) == true);
        ASSERT_TRUE(pixelFormats.IsImageSizeValid(ePixelFormat_ASTC_4x4, 34, 34, false) == true);
        ASSERT_TRUE(pixelFormats.IsImageSizeValid(ePixelFormat_ASTC_4x4, 256, 256, false) == true);

        ASSERT_TRUE(pixelFormats.IsImageSizeValid(ePixelFormat_A8, 2, 1, false) == true);
        ASSERT_TRUE(pixelFormats.IsImageSizeValid(ePixelFormat_A8, 16, 16, false) == true);
        ASSERT_TRUE(pixelFormats.IsImageSizeValid(ePixelFormat_A8, 16, 32, false) == true);
        ASSERT_TRUE(pixelFormats.IsImageSizeValid(ePixelFormat_A8, 34, 34, false) == true);
        ASSERT_TRUE(pixelFormats.IsImageSizeValid(ePixelFormat_A8, 256, 256, false) == true);
    }

    TEST_F(ImageProcessingTest, TestCubemapLayouts)
    {
        {
            IImageObjectPtr srcImage(LoadImageFromFile(m_imagFileNameMap[Image_defaultprobe_cm_1536x256_64bits_tif]));
            ImageToProcess imageToProcess(srcImage);

            imageToProcess.ConvertCubemapLayout(CubemapLayoutVertical);
            ASSERT_TRUE(imageToProcess.Get()->GetWidth(0) * 6 == imageToProcess.Get()->GetHeight(0));
            SaveImageToFile(imageToProcess.Get(), "Vertical", 100);

            imageToProcess.ConvertCubemapLayout(CubemapLayoutHorizontalCross);
            ASSERT_TRUE(imageToProcess.Get()->GetWidth(0) * 3 == imageToProcess.Get()->GetHeight(0) * 4);
            SaveImageToFile(imageToProcess.Get(), "HorizontalCross", 100);

            imageToProcess.ConvertCubemapLayout(CubemapLayoutVerticalCross);
            ASSERT_TRUE(imageToProcess.Get()->GetWidth(0) * 4 == imageToProcess.Get()->GetHeight(0) * 3);
            SaveImageToFile(imageToProcess.Get(), "VerticalCross", 100);

            imageToProcess.ConvertCubemapLayout(CubemapLayoutHorizontal);
            ASSERT_TRUE(imageToProcess.Get()->GetWidth(0) == imageToProcess.Get()->GetHeight(0) * 6);
            SaveImageToFile(imageToProcess.Get(), "VerticalHorizontal", 100);
        }
    }

    // test image file loading
    TEST_F(ImageProcessingTest, TestImageLoaders)
    {
        //file extension support for different loader
        ASSERT_TRUE(IsExtensionSupported("jpg") == true);
        ASSERT_TRUE(IsExtensionSupported("JPG") == true);
        ASSERT_TRUE(IsExtensionSupported(".JPG") == false);
        ASSERT_TRUE(IsExtensionSupported("tga") == true);
        ASSERT_TRUE(IsExtensionSupported("TGA") == true);
        ASSERT_TRUE(IsExtensionSupported("tif") == true);
        ASSERT_TRUE(IsExtensionSupported("tiff") == true);

        IImageObjectPtr img;
        img = IImageObjectPtr(LoadImageFromFile(m_imagFileNameMap[Image_1024X1024_RGB8_Tif]));

        ASSERT_TRUE(img != nullptr);
        ASSERT_TRUE(img->GetWidth(0) == 1024);
        ASSERT_TRUE(img->GetHeight(0) == 1024);
        ASSERT_TRUE(img->GetMipCount() == 1);
        ASSERT_TRUE(img->GetPixelFormat() == ePixelFormat_R8G8B8X8);

        //load png
        img = IImageObjectPtr(LoadImageFromFile(m_imagFileNameMap[Image_20X16_RGBA8_Png]));
        ASSERT_TRUE(img != nullptr);
        ASSERT_TRUE(img->GetWidth(0) == 20);
        ASSERT_TRUE(img->GetHeight(0) == 16);
        ASSERT_TRUE(img->GetMipCount() == 1);
        ASSERT_TRUE(img->GetPixelFormat() == ePixelFormat_R8G8B8A8);

        //load jpg
        img = IImageObjectPtr(LoadImageFromFile(m_imagFileNameMap[Image_200X200_RGB8_Jpg]));
        ASSERT_TRUE(img != nullptr);
        ASSERT_TRUE(img->GetWidth(0) == 200);
        ASSERT_TRUE(img->GetHeight(0) == 200);
        ASSERT_TRUE(img->GetMipCount() == 1);
        ASSERT_TRUE(img->GetPixelFormat() == ePixelFormat_R8G8B8A8);

        //tga
        img = IImageObjectPtr(LoadImageFromFile(m_imagFileNameMap[Image_512X288_RGB8_Tga]));
        ASSERT_TRUE(img != nullptr);
        ASSERT_TRUE(img->GetWidth(0) == 512);
        ASSERT_TRUE(img->GetHeight(0) == 288);
        ASSERT_TRUE(img->GetMipCount() == 1);
        ASSERT_TRUE(img->GetPixelFormat() == ePixelFormat_R8G8B8);

        // tga with transparency
        img = IImageObjectPtr(LoadImageFromFile(m_imagFileNameMap[Image_128x128_Transparent_Tga]));
        ASSERT_TRUE(img != nullptr);
        ASSERT_TRUE(img->GetPixelFormat() == ePixelFormat_R8G8B8A8);

        //image with upper case extension
        img = IImageObjectPtr(LoadImageFromFile(m_imagFileNameMap[Image_UpperCase_Tga]));
        ASSERT_TRUE(img != nullptr);
        ASSERT_TRUE(img->GetPixelFormat() == ePixelFormat_R8G8B8);

        //16bits float tif
        img = IImageObjectPtr(LoadImageFromFile(m_imagFileNameMap[Image_32X32_16bit_F_Tif]));
        ASSERT_TRUE(img != nullptr);
        ASSERT_TRUE(img->GetPixelFormat() == ePixelFormat_R16G16B16A16F);

        //32bits float tif
        img = IImageObjectPtr(LoadImageFromFile(m_imagFileNameMap[Image_32X32_32bit_F_Tif]));
        ASSERT_TRUE(img != nullptr);
        ASSERT_TRUE(img->GetPixelFormat() == ePixelFormat_R32G32B32A32F);

        // DDS files
        img = IImageObjectPtr(LoadImageFromFile(m_imagFileNameMap[Image_Alpha8_64x64_Mip7_Dds]));
        ASSERT_TRUE(img != nullptr);
        ASSERT_TRUE(img->GetPixelFormat() == ePixelFormat_A8);
        ASSERT_TRUE(img->GetMipCount() == 7);
        EXPECT_TRUE(img->HasImageFlags(EIF_Volumetexture));
        EXPECT_EQ(img->GetDepth(0), 64);
        EXPECT_EQ(img->GetDepth(6), 1);
        EXPECT_EQ(img->GetMipBufSize(0), 64 * 64 * 64);
        img = IImageObjectPtr(LoadImageFromFile(m_imagFileNameMap[Image_BGRA_64x64_Mip7_Dds]));
        ASSERT_TRUE(img != nullptr);
        ASSERT_TRUE(img->GetPixelFormat() == ePixelFormat_B8G8R8A8);
        ASSERT_TRUE(img->GetMipCount() == 7);
        img = IImageObjectPtr(LoadImageFromFile(m_imagFileNameMap[Image_Luminance8bpp_66x33_dds]));
        ASSERT_TRUE(img != nullptr);
        ASSERT_TRUE(img->GetPixelFormat() == ePixelFormat_A8);
        img = IImageObjectPtr(LoadImageFromFile(m_imagFileNameMap[Image_BGR_64x64_dds]));
        ASSERT_TRUE(img != nullptr);
        ASSERT_TRUE(img->GetPixelFormat() == ePixelFormat_B8G8R8);

        // Exr file
        img = IImageObjectPtr(LoadImageFromFile(m_imagFileNameMap[Image_workshop_iblskyboxcm_exr]));
        ASSERT_TRUE(img != nullptr);
    }

    TEST_F(ImageProcessingTest, DdsPreservesCompressedCubemapFacesAndMips)
    {
        const AZ::Test::ScopedAutoTempDirectory directory;
        const auto path = directory.Resolve("cube.dds");
        const IImageObjectPtr source(IImageObject::CreateImage(16, 16 * 6, 3, ePixelFormat_BC1));
        source->AddImageFlags(EIF_Cubemap | EIF_SRGBRead);
        for (AZ::u32 mip = 0; mip < 3; ++mip)
        {
            AZ::u8* data = nullptr;
            AZ::u32 pitch = 0;
            source->GetImagePointer(mip, data, pitch);
            const size_t faceSize = source->GetMipBufSize(mip) / 6;
            for (int face = 0; face < 6; ++face)
            {
                memset(data + face * faceSize, face + mip * 6, faceSize);
            }
        }
        ASSERT_TRUE(ImageProcessingAtom::Utils::SaveImageToDdsFile(source, path.Native()));
        IImageObjectPtr image(LoadImageFromFile(path.Native()));
        ASSERT_TRUE(image);
        EXPECT_EQ(image->GetPixelFormat(), ePixelFormat_BC1);
        EXPECT_TRUE(image->HasImageFlags(EIF_Cubemap));
        EXPECT_TRUE(image->HasImageFlags(EIF_SRGBRead));
        ASSERT_EQ(image->GetMipCount(), 3);
        for (AZ::u32 mip = 0; mip < 3; ++mip)
        {
            AZ::u8* expected = nullptr;
            AZ::u8* actual = nullptr;
            AZ::u32 pitch = 0;
            source->GetImagePointer(mip, expected, pitch);
            image->GetImagePointer(mip, actual, pitch);
            ASSERT_EQ(image->GetMipBufSize(mip), source->GetMipBufSize(mip));
            EXPECT_EQ(memcmp(expected, actual, source->GetMipBufSize(mip)), 0);
        }
    }

    TEST_F(ImageProcessingTest, DdsCubemapAdvancesPastSubBlockMipsBetweenFaces)
    {
        // The file contains 8x8, 4x4, 2x2 and 1x1 levels per face. Atom retains the first two.
        const IImageObjectPtr image(LoadImageFromFile((m_testFileFolder / "full_cube_bc1.dds").Native()));
        ASSERT_TRUE(image);
        ASSERT_TRUE(image->HasImageFlags(EIF_Cubemap));
        ASSERT_EQ(image->GetMipCount(), 2);
        for (AZ::u32 mip = 0; mip < image->GetMipCount(); ++mip)
        {
            AZ::u8* data = nullptr;
            AZ::u32 pitch = 0;
            image->GetImagePointer(mip, data, pitch);
            const size_t faceBytes = image->GetMipBufSize(mip) / 6;
            for (size_t face = 0; face < 6; ++face)
            {
                EXPECT_EQ(data[face * faceBytes], 1 + face + 6 * mip);
            }
        }
    }

    TEST_F(ImageProcessingTest, PartialBc1BlocksPreserveLogicalDimensionsAndCropPadding)
    {
        const IImageObjectPtr source(LoadImageFromFile((m_testFileFolder / "partial_bc1.dds").Native()));
        ASSERT_TRUE(source);
        const IImageObjectPtr copy(source->Clone());
        ASSERT_TRUE(copy);
        EXPECT_TRUE(source->CompareImage(copy));
        ImageToProcess imageToProcess(copy);
        imageToProcess.ConvertFormat(ePixelFormat_R8G8B8A8);
        const auto image = imageToProcess.Get();
        ASSERT_TRUE(image);
        ASSERT_EQ(image->GetPixelFormat(), ePixelFormat_R8G8B8A8);
        ASSERT_EQ(image->GetWidth(0), 6);
        ASSERT_EQ(image->GetHeight(0), 3);
        AZ::u8* data = nullptr;
        AZ::u32 pitch = 0;
        image->GetImagePointer(0, data, pitch);
        // Four red pixels and two green pixels per row. The unused texels in the second block are blue.
        for (size_t y = 0; y < 3; ++y)
        {
            for (size_t x = 0; x < 6; ++x)
            {
                const AZ::u8* pixel = data + y * pitch + x * 4;
                EXPECT_EQ(pixel[0], 255 * (x < 4));
                EXPECT_EQ(pixel[1], 255 * (x >= 4));
                EXPECT_EQ(pixel[2], 0);
            }
        }
    }

    TEST_F(ImageProcessingTest, Bc1SmallerThanOneBlockPreservesLogicalDimensionsAndCropsPadding)
    {
        // Basically the same test as above, but with a tiny BC1 image that is smaller than a block, to validate
        // that dimensions are preserved.
        const IImageObjectPtr source(LoadImageFromFile((m_testFileFolder / "tiny_bc1.dds").Native()));
        ASSERT_TRUE(source);
        ASSERT_EQ(source->GetPixelFormat(), ePixelFormat_BC1);
        ASSERT_EQ(source->GetWidth(0), 2);
        ASSERT_EQ(source->GetHeight(0), 2);
        ImageToProcess imageToProcess(source);
        imageToProcess.ConvertFormat(ePixelFormat_R8G8B8A8);
        const auto image = imageToProcess.Get();
        ASSERT_TRUE(image);
        ASSERT_EQ(image->GetPixelFormat(), ePixelFormat_R8G8B8A8);
        ASSERT_EQ(image->GetWidth(0), 2);
        ASSERT_EQ(image->GetHeight(0), 2);
        AZ::u8* data = nullptr;
        AZ::u32 pitch = 0;
        image->GetImagePointer(0, data, pitch);
        // 2x2 Red and green checkerboard, with red at the top left. 
        // The rest of the block is orange, to make sure that
        // no orange shows up.
        for (size_t y = 0; y < 2; ++y)
        {
            for (size_t x = 0; x < 2; ++x)
            {
                const AZ::u8* pixel = data + y * pitch + x * 4;
                EXPECT_EQ(pixel[0], 255 * (x == y));
                EXPECT_EQ(pixel[1], 255 * (x != y));
                EXPECT_EQ(pixel[2], 0);
            }
        }
    }

    TEST_F(ImageProcessingTest, LegacyTextureChannelsPreserveStoredValues)
    {
        auto check = [this](const char* name, const EPixelFormat format, const auto& expected)
        {
            SCOPED_TRACE(name);
            IImageObjectPtr image(LoadImageFromFile((m_testFileFolder / name).Native()));
            ASSERT_TRUE(image);
            ASSERT_EQ(image->GetPixelFormat(), format);
            ASSERT_EQ(image->GetMipBufSize(0), sizeof(expected));
            AZ::u8* data = nullptr;
            AZ::u32 pitch = 0;
            image->GetImagePointer(0, data, pitch);
            EXPECT_EQ(memcmp(data, expected, sizeof(expected)), 0);
        };

        constexpr AZ::u8 rgb[] = { 10, 20, 30, 40, 50, 60 };
        constexpr AZ::u8 rgba[] = { 10, 20, 30, 0, 40, 50, 60, 128 };
        check("rgb24.dds", ePixelFormat_R8G8B8, rgb);
        check("rgba32.dds", ePixelFormat_R8G8B8A8, rgba);
    }

    TEST_F(ImageProcessingTest, Dds24Bit_WithPresetThatKeepsInputFormat_IsConvertedTo32Bit)
    {
        ASSERT_TRUE(BuilderSettingManager::Instance()->LoadConfigFromFolder(m_defaultSettingFolder.Native()).IsSuccess());

        // Having a _gsi suffix causes the preset to output same as input format.
        // We're going to take a rgb24.dds file and apply the prefix to it as a copy
        // that it gets that flag set.
        AZ::Test::ScopedAutoTempDirectory tempDirectory;
        const AZStd::string path = tempDirectory.Resolve("rgb24_gsi.dds").Native();
        const auto content = AZ::Utils::ReadFile<AZStd::string>((m_testFileFolder / "rgb24.dds").Native());
        ASSERT_TRUE(content.IsSuccess());
        ASSERT_TRUE(AZ::Utils::WriteFile(content.GetValue(), path).IsSuccess());

        // Now process it.
        AZStd::vector<AssetBuilderSDK::JobProduct> products;
        AZStd::unique_ptr<ImageConvertProcess> process(
            CreateImageConvertProcess(path, m_outputFolder.Native(), "pc", products, m_context.get()));
        ASSERT_TRUE(process);
        process->ProcessAll();
        ASSERT_TRUE(process->IsSucceed());

        // Now examine the outputs.  They should be in R8G8B8A8 format and have the same bytes as the original RGB24 data
        // but with Alpha set to opaque (255).
        const IImageObjectPtr image = process->GetOutputImage();
        ASSERT_TRUE(image);
        ASSERT_EQ(image->GetPixelFormat(), ePixelFormat_R8G8B8A8);

        constexpr AZ::u8 expected[] = { 10, 20, 30, 255, 40, 50, 60, 255 };
        ASSERT_EQ(image->GetMipBufSize(0), sizeof(expected));
        AZ::u8* data = nullptr;
        AZ::u32 pitch = 0;
        image->GetImagePointer(0, data, pitch);
        EXPECT_EQ(memcmp(data, expected, sizeof(expected)), 0);
    }

    // This is basically a copy of the above test, but checks that the 24 -> 32 bit expansion
    // happens on volume textures as well .
    TEST_F(ImageProcessingTest, Dds24Bit_VolumeTexture_IsConvertedTo32BitAndKeepsMipsAndSlices)
    {
        ASSERT_TRUE(BuilderSettingManager::Instance()->LoadConfigFromFolder(m_defaultSettingFolder.Native()).IsSuccess());

        // The file is a 2x1x2 RGB24 volume texture with 2 mips
        // Slice 0 contains the first 2x1 RGB24 pixels for mip 0
        // Slice 1 contains the next 2x1 RGB24 pixels for mip 0
        // mip 1 is just a single 1x1 pixel, for each slice:
        constexpr AZ::u8 mip0[] = { 10, 20, 30, 255, 40, 50, 60, 255, 70, 80, 90, 255, 100, 110, 120, 255 };
        constexpr AZ::u8 mip1[] = { 1, 2, 3, 255 };
        // Note that the values in mip1 are not derived from averaging mip0.
        // This is intentional - if they come out correctly, it means that
        // the image reader is reading the actual mip data, not generating it
        // from the previous mip level.
        const AZStd::string path = (m_testFileFolder / "rgb24_volume.dds").Native();

        AZStd::vector<AssetBuilderSDK::JobProduct> products;
        AZStd::unique_ptr<ImageConvertProcess> process(
            CreateImageConvertProcess(path, m_outputFolder.Native(), "pc", products, m_context.get()));
        ASSERT_TRUE(process);
        process->ProcessAll();
        ASSERT_TRUE(process->IsSucceed());

        const IImageObjectPtr image = process->GetOutputImage();
        ASSERT_TRUE(image);
        EXPECT_TRUE(image->HasImageFlags(EIF_Volumetexture));
        ASSERT_EQ(image->GetPixelFormat(), ePixelFormat_R8G8B8A8);
        ASSERT_EQ(image->GetDepth(0), 2);
        ASSERT_EQ(image->GetMipCount(), 2);

        auto checkMip = [&image](AZ::u32 mip, const auto& expected)
        {
            SCOPED_TRACE(mip);
            ASSERT_EQ(image->GetMipBufSize(mip), sizeof(expected));
            AZ::u8* data = nullptr;
            AZ::u32 pitch = 0;
            image->GetImagePointer(mip, data, pitch);
            EXPECT_EQ(memcmp(data, expected, sizeof(expected)), 0);
        };

        checkMip(0, mip0);
        checkMip(1, mip1);
    }

    TEST_F(ImageProcessingTest, GeoTiffHeightsAreNormalized)
    {
        // The source image is 4x1 with 1 channel ("Band")
        // Pixel values are:  -2.0 , 0.0 , 6.0, and FLOAT_MIN (meaning 'no data')
        // When these values are normalized between 0 - 1, they should be 0.0, 0.25, 1.0, and 0.0.
        // The "ModelPixelScale" in the image is [1, 1, 3.0]
      
        // The current loader multiplies each band by the Z scale and then normalizes the first band.
        // However, we only have 1 band in the test image, so the multiplication operation is hidden by the
        // normalization, and we end up with a single result between 0-1.
        const auto path = m_testFileFolder / "elevation.tif";
        IImageObjectPtr image(LoadImageFromFile(path.Native()));
        ASSERT_TRUE(image);
        ASSERT_EQ(image->GetPixelFormat(), ePixelFormat_R32F);
        ASSERT_EQ(image->GetPixelCount(0), 4);
        AZ::u8* data = nullptr;
        AZ::u32 pitch = 0;
        image->GetImagePointer(0, data, pitch);
        const auto* values = reinterpret_cast<const float*>(data);
        EXPECT_FLOAT_EQ(values[0], 0.0f);
        EXPECT_FLOAT_EQ(values[1], 0.25f);
        EXPECT_FLOAT_EQ(values[2], 1.0f);
        EXPECT_FLOAT_EQ(values[3], 0.0f);
    }

    TEST_F(ImageProcessingTest, GeoTiffMultiBandLoadsExpectedValues)
    {
        // The source image has 2 bands (channels, so red, and green technically) and is a 2x1 image.
        // Band 0:
        //   10.0  20.0
        // Band 1:
        //    5.0  25.0
        // The "ModelPixelScale" in the image is [1, 1, 2.0]
        // While all bands are multiplied by the Z scale (2.0), only the first band
        // is normalized between 0-1.  When normalizing, it uses the the min and max of all bands,
        // so in this case, the min would end up being band 1's min and max, not band 0.
        // This is why we end up with 0.25 and 0.75 being the results in the final image for band 0,
        // not 0.0 and 1.0

        const auto path = m_testFileFolder / "elevation_multiband.tif";
        IImageObjectPtr image(LoadImageFromFile(path.Native()));
        ASSERT_TRUE(image);
        ASSERT_EQ(image->GetPixelFormat(), ePixelFormat_R32G32B32A32F);
        ASSERT_EQ(image->GetPixelCount(0), 2);
        AZ::u8* data = nullptr;
        AZ::u32 pitch = 0;
        image->GetImagePointer(0, data, pitch);
        const auto* values = reinterpret_cast<const float*>(data);

        // The result is a 2x1 image with 4 channels per pixel, with each pixel being a full
        // R G B A (32bit float)
        //                            Band 0    Band 1   Default Default
        constexpr float expected[] = { 0.25f,   10.0f,     0.0f, 1.0f,    // Pixel 0 (R G B A)
                                       0.75f,   50.0f,     0.0f, 1.0f };  // Pixel 1 (R G B A)
       
        for (size_t i = 0; i < AZStd::size(expected); ++i)
        {
            EXPECT_FLOAT_EQ(values[i], expected[i]) << "index " << i;
        }
    }

    TEST_F(ImageProcessingTest, ExrLoader_LoadsSingleAndPartialRgbaChannelLayouts)
    {
        AZ::Test::ScopedAutoTempDirectory tempDirectory;

        const AZStd::string singleChannelPath = tempDirectory.Resolve("single-channel.exr").Native();
        WriteExr(singleChannelPath.c_str(), { { "Utility", 0.25f } });

        IImageObjectPtr image(LoadImageFromFile(singleChannelPath));
        ASSERT_TRUE(image);
        EXPECT_EQ(image->GetPixelFormat(), ePixelFormat_R32F);

        AZ::u8* imageData = nullptr;
        AZ::u32 pitch = 0;
        image->GetImagePointer(0, imageData, pitch);
        ASSERT_TRUE(imageData);
        EXPECT_FLOAT_EQ(reinterpret_cast<const float*>(imageData)[0], 0.25f);

        const AZStd::string rgbaPath = tempDirectory.Resolve("partial-rgba.exr").Native();
        WriteExr(rgbaPath.c_str(), { { "R", 0.25f }, { "G", 0.5f } });

        image = IImageObjectPtr(LoadImageFromFile(rgbaPath));
        ASSERT_TRUE(image);
        EXPECT_EQ(image->GetPixelFormat(), ePixelFormat_R32G32B32A32F);

        image->GetImagePointer(0, imageData, pitch);
        ASSERT_TRUE(imageData);
        const float* pixel = reinterpret_cast<const float*>(imageData);
        EXPECT_FLOAT_EQ(pixel[0], 0.25f);
        EXPECT_FLOAT_EQ(pixel[1], 0.5f);
        EXPECT_FLOAT_EQ(pixel[2], 0.0f);
        EXPECT_FLOAT_EQ(pixel[3], 1.0f);
    }

    TEST_F(ImageProcessingTest, ConvertPixelFormatReturnsExactFormatAndPreservesSource)
    {
        AZStd::unique_ptr<IImageObject> source(IImageObject::CreateImage(4, 4, 2, ePixelFormat_R8));
        source->ClearColor(1.f, 1.f, 1.f, 1.f);
        auto copy = source->ConvertPixelFormat(ePixelFormat_R8);
        ASSERT_TRUE(copy);
        EXPECT_NE(copy.get(), source.get());
        EXPECT_TRUE(source->CompareImage(copy));
        EXPECT_FALSE(source->ConvertPixelFormat(ePixelFormat_Unknown));
        EXPECT_FALSE(source->ConvertPixelFormat(ePixelFormat_R32));

        auto rgba = source->ConvertPixelFormat(ePixelFormat_R8G8B8A8);
        ASSERT_TRUE(rgba);
        EXPECT_EQ(source->GetPixelFormat(), ePixelFormat_R8);
        source.reset();
        EXPECT_EQ(ConvertImageForPreview(rgba), rgba);
        EXPECT_EQ(rgba->GetPixelFormat(), ePixelFormat_R8G8B8A8);
        ASSERT_EQ(rgba->GetMipCount(), 2);
        for (AZ::u32 mip = 0; mip < rgba->GetMipCount(); ++mip)
        {
            AZ::u8* pixels = nullptr;
            AZ::u32 pitch = 0;
            rgba->GetImagePointer(mip, pixels, pitch);
            EXPECT_EQ(pitch, rgba->GetWidth(mip) * 4);
            for (size_t i = 0; i < rgba->GetMipBufSize(mip); ++i)
            {
                EXPECT_EQ(pixels[i], 255);
            }
        }
    }

    TEST_F(ImageProcessingTest, ConvertPixelFormatPreservesFloatSourceWhenCompressingNormals)
    {
        const IImageObjectPtr source(IImageObject::CreateImage(4, 4, 1, ePixelFormat_R32G32B32A32F));
        source->ClearColor(0.25f, 0.5f, 1.f, 1.f);
        const IImageObjectPtr original(source->Clone());

        auto compressed = source->ConvertPixelFormat(ePixelFormat_BC5s);
        ASSERT_TRUE(compressed);
        EXPECT_EQ(compressed->GetPixelFormat(), ePixelFormat_BC5s);
        EXPECT_TRUE(source->CompareImage(original));
    }

    TEST_F(ImageProcessingTest, ConvertPixelFormatSkipsRowPaddingAcrossVolumeSlices)
    {
        const IImageObjectPtr source(IImageObject::CreateImage(2, 2, 2, 1, ePixelFormat_R8));
        AZ::u8* data = nullptr;
        AZ::u32 pitch = 0;
        source->GetImagePointer(0, data, pitch);
        auto* padded = new AZ::u8[16]{ 10, 20, 99, 99, 30, 40, 99, 99, 50, 60, 99, 99, 70, 80, 99, 99 };
        source->SetMipData(0, padded, 16, 4);
        delete[] data;

        const auto rgba = source->ConvertPixelFormat(ePixelFormat_R8G8B8A8);
        ASSERT_TRUE(rgba);
        ASSERT_EQ(rgba->GetDepth(0), 2);
        rgba->GetImagePointer(0, data, pitch);
        ASSERT_EQ(data[pitch], 30);
        EXPECT_EQ(data[2 * pitch], 50);
        EXPECT_EQ(data[3 * pitch + 4], 80);

        const auto copy = source->ConvertPixelFormat(ePixelFormat_R8);
        EXPECT_TRUE(source->CompareImage(copy));
    }

    TEST_F(ImageProcessingTest, ConvertPixelFormatRejectsBcVolumeCompressionAndDecompression)
    {
        const IImageObjectPtr rgba(IImageObject::CreateImage(4, 4, 2, 1, ePixelFormat_R8G8B8A8));
        rgba->ClearColor(0.25f, 0.5f, 0.75f, 1.f);
        const IImageObjectPtr bc(IImageObject::CreateImage(4, 4, 2, 1, ePixelFormat_BC1));
        AZ::u8* data = nullptr;
        AZ::u32 pitch = 0;
        bc->GetImagePointer(0, data, pitch);
        memset(data, 0, bc->GetMipBufSize(0));

        AZ_TEST_START_TRACE_SUPPRESSION;
        EXPECT_FALSE(rgba->ConvertPixelFormat(ePixelFormat_BC1));
        EXPECT_FALSE(bc->ConvertPixelFormat(ePixelFormat_R8G8B8A8));
        EXPECT_FALSE(rgba->ConvertPixelFormat(ePixelFormat_BC7));
        EXPECT_FALSE(rgba->ConvertPixelFormat(ePixelFormat_BC6UH));
        AZ_TEST_STOP_TRACE_SUPPRESSION(8);
    }

    TEST_F(ImageProcessingTest, ExrLoader_RejectsMultipleArbitraryChannels)
    {
        AZ::Test::ScopedAutoTempDirectory tempDirectory;
        const AZStd::string path = tempDirectory.Resolve("multiple-arbitrary-channels.exr").Native();
        WriteExr(path.c_str(), { { "Y", 0.25f }, { "Z", 0.75f } });

        AZ_TEST_START_TRACE_SUPPRESSION;
        IImageObjectPtr image(LoadImageFromFile(path));
        AZ_TEST_STOP_TRACE_SUPPRESSION(1);
        EXPECT_FALSE(image);
    }

    TEST_F(ImageProcessingTest, PresetSettingCopyAssignmentOperatorOverload_WithDynamicallyAllocatedSettings_ReturnsTwoSeparateAllocations)
    {
        PresetSettings presetSetting;
        presetSetting.m_mipmapSetting = AZStd::unique_ptr<MipmapSettings>(new MipmapSettings());
        presetSetting.m_cubemapSetting = AZStd::unique_ptr<CubemapSettings>(new CubemapSettings());

        // Explicit invoke assignment operator by splitting the operation into two lines.
        PresetSettings otherPresetSetting;
        otherPresetSetting = presetSetting;

        EXPECT_NE(otherPresetSetting.m_cubemapSetting, presetSetting.m_cubemapSetting);
        EXPECT_NE(otherPresetSetting.m_mipmapSetting, presetSetting.m_mipmapSetting);
    }

    TEST_F(ImageProcessingTest, PresetSettingCopyConstructor_WithDynamicallyAllocatedSettings_ReturnsTwoSeparateAllocations)
    {
        PresetSettings presetSetting;
        presetSetting.m_mipmapSetting = AZStd::unique_ptr<MipmapSettings>(new MipmapSettings());
        presetSetting.m_cubemapSetting = AZStd::unique_ptr<CubemapSettings>(new CubemapSettings());

        PresetSettings otherPresetSetting(presetSetting);

        EXPECT_NE(otherPresetSetting.m_cubemapSetting, presetSetting.m_cubemapSetting);
        EXPECT_NE(otherPresetSetting.m_mipmapSetting, presetSetting.m_mipmapSetting);
    }

    TEST_F(ImageProcessingTest, PresetSettingEqualityOperatorOverload_WithIdenticalSettings_ReturnsEquivalent)
    {
        PresetSettings presetSetting;
        PresetSettings otherPresetSetting(presetSetting);

        EXPECT_TRUE(otherPresetSetting == presetSetting);
    }

    TEST_F(ImageProcessingTest, PresetSettingEqualityOperatorOverload_WithDifferingDynamicallyAllocatedSettings_ReturnsUnequivalent)
    {
        PresetSettings presetSetting;
        presetSetting.m_mipmapSetting = AZStd::unique_ptr<MipmapSettings>(new MipmapSettings());
        presetSetting.m_mipmapSetting->m_type = MipGenType::gaussian;

        PresetSettings otherPresetSetting(presetSetting);
        otherPresetSetting.m_mipmapSetting = AZStd::unique_ptr<MipmapSettings>(new MipmapSettings());
        otherPresetSetting.m_mipmapSetting->m_type = MipGenType::blackmanHarris;

        EXPECT_FALSE(otherPresetSetting == presetSetting);
    }

    //this test is to test image data won't be lost between uncompressed formats (for low to high precision or same precision)
    TEST_F(ImageProcessingTest, TestConvertFormatUncompressed)
    {
        //source image
        IImageObjectPtr srcImage(LoadImageFromFile(m_imagFileNameMap[Image_200X200_RGB8_Jpg]));
        ImageToProcess imageToProcess(srcImage);

        //image pointers to hold precessed images for comparison
        IImageObjectPtr dstImage1, dstImage2, dstImage3, dstImage4, dstImage5;

        //compare four channels pixel formats
        //we will convert to target format then convert back to RGBX8 so they can compare to easy other
        imageToProcess.ConvertFormatUncompressed(ePixelFormat_R8G8B8A8);
        dstImage1 = imageToProcess.Get();

        imageToProcess.Set(srcImage);
        imageToProcess.ConvertFormatUncompressed(ePixelFormat_R16G16B16A16);
        ASSERT_FALSE(srcImage->CompareImage(imageToProcess.Get())); //this is different than source image
        imageToProcess.ConvertFormatUncompressed(ePixelFormat_R8G8B8A8);
        dstImage2 = imageToProcess.Get();

        imageToProcess.Set(srcImage);
        imageToProcess.ConvertFormatUncompressed(ePixelFormat_R16G16B16A16F);
        imageToProcess.ConvertFormatUncompressed(ePixelFormat_R8G8B8A8);
        dstImage3 = imageToProcess.Get();

        imageToProcess.Set(srcImage);
        imageToProcess.ConvertFormatUncompressed(ePixelFormat_R32G32B32A32F);
        imageToProcess.ConvertFormatUncompressed(ePixelFormat_R8G8B8A8);
        dstImage4 = imageToProcess.Get();

        ASSERT_TRUE(dstImage2->CompareImage(dstImage1));
        ASSERT_TRUE(dstImage3->CompareImage(dstImage1));
        ASSERT_TRUE(dstImage4->CompareImage(dstImage1));

        // three channels formats
        imageToProcess.Set(srcImage);
        imageToProcess.ConvertFormatUncompressed(ePixelFormat_R8G8B8X8);
        dstImage1 = imageToProcess.Get();

        imageToProcess.Set(srcImage);
        imageToProcess.ConvertFormatUncompressed(ePixelFormat_R9G9B9E5);
        imageToProcess.ConvertFormatUncompressed(ePixelFormat_R8G8B8X8);
        dstImage2 = imageToProcess.Get();

        ASSERT_TRUE(dstImage2->CompareImage(dstImage1));

        //convert image to all one channel formats then convert them back to RGBX8 for comparison
        imageToProcess.Set(srcImage);
        imageToProcess.ConvertFormatUncompressed(ePixelFormat_R8);
        imageToProcess.ConvertFormatUncompressed(ePixelFormat_R8G8B8X8);
        dstImage1 = imageToProcess.Get();

        imageToProcess.Set(srcImage);
        imageToProcess.ConvertFormatUncompressed(ePixelFormat_R16);
        imageToProcess.ConvertFormatUncompressed(ePixelFormat_R8G8B8X8);
        dstImage2 = imageToProcess.Get();

        imageToProcess.Set(srcImage);
        imageToProcess.ConvertFormatUncompressed(ePixelFormat_R16F);
        imageToProcess.ConvertFormatUncompressed(ePixelFormat_R8G8B8X8);
        dstImage3 = imageToProcess.Get();

        imageToProcess.Set(srcImage);
        imageToProcess.ConvertFormatUncompressed(ePixelFormat_R32F);
        imageToProcess.ConvertFormatUncompressed(ePixelFormat_R8G8B8X8);
        dstImage4 = imageToProcess.Get();

        ASSERT_TRUE(dstImage2->CompareImage(dstImage1));
        ASSERT_TRUE(dstImage3->CompareImage(dstImage1));
        ASSERT_TRUE(dstImage4->CompareImage(dstImage1));

        //convert image to all two channels formats then convert them back to RGBX8 for comparison
        imageToProcess.Set(srcImage);
        imageToProcess.ConvertFormatUncompressed(ePixelFormat_R8G8);
        imageToProcess.ConvertFormatUncompressed(ePixelFormat_R8G8B8X8);
        dstImage1 = imageToProcess.Get();

        imageToProcess.Set(srcImage);
        imageToProcess.ConvertFormatUncompressed(ePixelFormat_R16G16);
        imageToProcess.ConvertFormatUncompressed(ePixelFormat_R8G8B8X8);
        dstImage2 = imageToProcess.Get();

        imageToProcess.Set(srcImage);
        imageToProcess.ConvertFormatUncompressed(ePixelFormat_R16G16F);
        imageToProcess.ConvertFormatUncompressed(ePixelFormat_R8G8B8X8);
        dstImage3 = imageToProcess.Get();

        ASSERT_TRUE(dstImage2->CompareImage(dstImage1));
        ASSERT_TRUE(dstImage3->CompareImage(dstImage1));
    }

    TEST_F(ImageProcessingTest, TestConvertFormatCompressed)
    {
        IImageObjectPtr srcImage;

        //images to be tested
        static const int imageCount = 4;
        ImageFeature images[imageCount] = {
            Image_20X16_RGBA8_Png,
            Image_237x177_RGB_Jpg,
            Image_128x128_Transparent_Tga,
            Image_defaultprobe_cm_1536x256_64bits_tif};

        // collect all compressed pixel formats
        AZStd::vector<EPixelFormat> compressedFormats;
        for (uint32 i = 0; i < ePixelFormat_Count; i++)
        {
            EPixelFormat pixelFormat = (EPixelFormat)i;
            auto formatInfo = CPixelFormats::GetInstance().GetPixelFormatInfo(pixelFormat);
            if (formatInfo->bCompressed)
            {
                // skip ASTC formats which are tested in TestConvertASTCCompressor
                if (!IsASTCFormat(pixelFormat))
                {
                    compressedFormats.push_back(pixelFormat);
                }
            }
        }

        for (int imageIdx = 0; imageIdx < imageCount; imageIdx++)
        {
            //get image's name and it will be used for output file name
            QFileInfo fi(m_imagFileNameMap[images[imageIdx]].c_str());
            AZStd::string imageName = fi.baseName().toUtf8().constData();

            srcImage = IImageObjectPtr(LoadImageFromFile(m_imagFileNameMap[images[imageIdx]]));
            ImageToProcess imageToProcess(srcImage);

            //test ConvertFormat functions against all the pixel formats
            for (EPixelFormat pixelFormat : compressedFormats)
            {
                // 
                if (!CPixelFormats::GetInstance().IsImageSizeValid(pixelFormat, srcImage->GetWidth(0), srcImage->GetHeight(0), false))
                {
                    continue;
                }
#if defined(AZ_ENABLE_TRACING)
                auto formatInfo = CPixelFormats::GetInstance().GetPixelFormatInfo(pixelFormat);
#endif
                ColorSpace sourceColorSpace = srcImage->HasImageFlags(EIF_SRGBRead) ? ColorSpace::sRGB : ColorSpace::linear;
                ICompressorPtr compressor = ICompressor::FindCompressor(pixelFormat, sourceColorSpace, true);

                if (!compressor)
                {
                    AZ_Warning("test", false, "unsupported format: %s",  formatInfo->szName);
                    continue;
                }

                imageToProcess.Set(srcImage);
                imageToProcess.ConvertFormat(pixelFormat);

                ASSERT_TRUE(imageToProcess.Get());
                ASSERT_TRUE(imageToProcess.Get()->GetPixelFormat() == pixelFormat);

                //convert back to an uncompressed format and expect it will be successful
                imageToProcess.ConvertFormat(srcImage->GetPixelFormat());
                ASSERT_TRUE(imageToProcess.Get()->GetPixelFormat() == srcImage->GetPixelFormat());

                // Save the image to a file so we can check the visual result
                AZStd::string outputName = AZStd::string::format("%s_%s", imageName.c_str(), compressor->GetName());
                SaveImageToFile(imageToProcess.Get(), outputName, 1);
            }
        }
    }
        
    TEST_F(ImageProcessingTest, IspcCompressionPreservesColorAndAlphaAcrossMips)
    {
        constexpr EPixelFormat formats[] = {
            ePixelFormat_BC3,
            ePixelFormat_BC6UH,
            ePixelFormat_BC7,
            ePixelFormat_BC7t,
        };
        constexpr ICompressor::EQuality qualities[] = {
            ICompressor::eQuality_Preview,
            ICompressor::eQuality_Fast,
            ICompressor::eQuality_Normal,
            ICompressor::eQuality_Slow,
        };

        for (const auto format : formats)
        {
            SCOPED_TRACE(format);
            const auto compressor = ICompressor::FindCompressor(format, ColorSpace::sRGB, true);
            const auto decoder = ICompressor::FindCompressor(format, ColorSpace::sRGB, false);
            ASSERT_TRUE(compressor);
            ASSERT_STREQ(compressor->GetName(), "ISPCCompressor");
            ASSERT_TRUE(decoder);
            const auto inputFormat = compressor->GetSuggestedUncompressedFormat(format, ePixelFormat_R8G8B8A8);
            const auto outputFormat = decoder->GetSuggestedUncompressedFormat(format, inputFormat);
            const auto inputPixels = CreatePixelOperation(inputFormat);
            const auto outputPixels = CreatePixelOperation(outputFormat);
            ASSERT_TRUE(inputPixels);
            ASSERT_TRUE(outputPixels);
            IImageObjectPtr source(IImageObject::CreateImage(16, 8, 2, inputFormat));
            float redByMip[] = { 0.75f, 0.25f };
            if (format == ePixelFormat_BC6UH)
            {
                redByMip[0] = 4.0f;
            }
            for (AZ::u32 mip = 0; mip < source->GetMipCount(); ++mip)
            {
                AZ::u8* pixels{};
                AZ::u32 pitch{};
                source->GetImagePointer(mip, pixels, pitch);
                const AZ::u32 stride = pitch / source->GetWidth(mip);
                for (AZ::u32 offset = 0; offset < source->GetMipBufSize(mip); offset += stride)
                {
                    inputPixels->SetRGBA(pixels + offset, redByMip[mip], 0.5f, 0.125f, 0.25f);
                }
            }

            for (const auto quality : qualities)
            {
                SCOPED_TRACE(quality);
                ICompressor::CompressOption option;
                option.compressQuality = quality;
                option.discardAlpha = format == ePixelFormat_BC7;
                const auto compressed = compressor->CompressImage(source, format, &option);
                ASSERT_TRUE(compressed);
                const auto decoded = decoder->DecompressImage(compressed, outputFormat);
                ASSERT_TRUE(decoded);
                ASSERT_EQ(decoded->GetMipCount(), 2u);
                for (AZ::u32 mip = 0; mip < decoded->GetMipCount(); ++mip)
                {
                    SCOPED_TRACE(mip);
                    AZ::u8* pixels{};
                    AZ::u32 pitch{};
                    decoded->GetImagePointer(mip, pixels, pitch);
                    float r{}, g{}, b{}, a{};
                    outputPixels->GetRGBA(pixels, r, g, b, a);
                    EXPECT_NEAR(r, redByMip[mip], 0.04f);
                    EXPECT_NEAR(g, 0.5f, 0.02f);
                    EXPECT_NEAR(b, 0.125f, 0.02f);
                    if (format == ePixelFormat_BC3 || format == ePixelFormat_BC7t)
                    {
                        EXPECT_NEAR(a, 0.25f, 0.01f);
                    }
                    else if (format == ePixelFormat_BC7)
                    {
                        EXPECT_NEAR(a, 1.0f, 0.01f);
                    }
                }
            }
        }
    }

    TEST_F(ImageProcessingTest, Test_ConvertAllAstc_Success)
    {
        // Compress/Decompress to all astc formats (LDR)
        auto imageIdx = Image_237x177_RGB_Jpg;
        IImageObjectPtr srcImage = IImageObjectPtr(LoadImageFromFile(m_imagFileNameMap[imageIdx]));
        QFileInfo fi(m_imagFileNameMap[imageIdx].c_str());
        AZStd::string imageName = fi.baseName().toUtf8().constData();
        for (uint32 i = 0; i < ePixelFormat_Count; i++)
        {
            EPixelFormat pixelFormat = (EPixelFormat)i;
            if (IsASTCFormat(pixelFormat))
            {
                ImageToProcess imageToProcess(srcImage);
                imageToProcess.ConvertFormat(pixelFormat);

                ASSERT_TRUE(imageToProcess.Get());
                ASSERT_TRUE(imageToProcess.Get()->GetPixelFormat() == pixelFormat);
                ASSERT_TRUE(imageToProcess.Get()->GetWidth(0) == srcImage->GetWidth(0));
                ASSERT_TRUE(imageToProcess.Get()->GetHeight(0) == srcImage->GetHeight(0));
                const auto* format = CPixelFormats::GetInstance().GetPixelFormatInfo(pixelFormat);
                EXPECT_EQ(
                    imageToProcess.Get()->GetMipBufSize(0),
                    16 * AZ::DivideAndRoundUp(srcImage->GetWidth(0), format->blockWidth) * AZ::DivideAndRoundUp(srcImage->GetHeight(0), format->blockHeight));

                // convert back to an uncompressed format and expect it will be successful
                imageToProcess.ConvertFormat(srcImage->GetPixelFormat());
                ASSERT_TRUE(imageToProcess.Get()->GetPixelFormat() == srcImage->GetPixelFormat());

                // save the image to a file so we can check the visual result
                AZStd::string outputName = AZStd::string::format("ASTC_%s", imageName.c_str());
                SaveImageToFile(imageToProcess.Get(), outputName, 1);
            }
        }
    }
        
    TEST_F(ImageProcessingTest, Test_ConvertHdrToAstc_Success)
    {
        // Compress/Decompress HDR
        auto imageIdx = Image_defaultprobe_cm_1536x256_64bits_tif;
        IImageObjectPtr srcImage = IImageObjectPtr(LoadImageFromFile(m_imagFileNameMap[imageIdx]));

        EPixelFormat dstFormat = ePixelFormat_ASTC_4x4;
        ImageToProcess imageToProcess(srcImage);
        imageToProcess.ConvertFormat(ePixelFormat_ASTC_4x4);
                
        ASSERT_TRUE(imageToProcess.Get());
        ASSERT_TRUE(imageToProcess.Get()->GetPixelFormat() == dstFormat);
        ASSERT_TRUE(imageToProcess.Get()->GetWidth(0) == srcImage->GetWidth(0));
        ASSERT_TRUE(imageToProcess.Get()->GetHeight(0) == srcImage->GetHeight(0));
                                
        //convert back to an uncompressed format and expect it will be successful
        imageToProcess.ConvertFormat(srcImage->GetPixelFormat());
        ASSERT_TRUE(imageToProcess.Get()->GetPixelFormat() == srcImage->GetPixelFormat());
                                
        //save the image to a file so we can check the visual result
        SaveImageToFile(imageToProcess.Get(), "ASTC_HDR", 1);
    }
    
    TEST_F(ImageProcessingTest, Test_AstcMipColorsAndAlpha)
    {
        constexpr EPixelFormat rgba = ePixelFormat_R8G8B8A8;
        constexpr EPixelFormat astc = ePixelFormat_ASTC_4x4;
        for (uint32_t width : { 16u, 67u })
        {
            for (bool discardAlpha : { false, true })
            {
                SCOPED_TRACE(width);
                SCOPED_TRACE(discardAlpha);
                uint32_t height = 16;
                if (width > 16)
                {
                    height = 65;
                }
                IImageObjectPtr source(IImageObject::CreateImage(width, height, 6, rgba));
                ColorSpace colorSpace = ColorSpace::linear;
                if (discardAlpha)
                {
                    source->AddImageFlags(EIF_SRGBRead);
                    colorSpace = ColorSpace::sRGB;
                }
                for (uint32_t mip = 0; mip < source->GetMipCount(); ++mip)
                {
                    uint8_t* pixels{};
                    uint32_t pitch{};
                    source->GetImagePointer(mip, pixels, pitch);
                    for (uint32_t offset = 0; offset < source->GetMipBufSize(mip); offset += 4)
                    {
                        pixels[offset] = static_cast<uint8_t>(17 + 31 * mip);
                        pixels[offset + 1] = 92;
                        pixels[offset + 2] = 201;
                        pixels[offset + 3] = 63;
                    }
                }

                auto compressor = ICompressor::FindCompressor(astc, colorSpace, true);
                ASSERT_TRUE(compressor);
                ICompressor::CompressOption option;
                option.discardAlpha = discardAlpha;
                const ICompressor::CompressOption* compressOption = nullptr;
                if (discardAlpha)
                {
                    compressOption = &option;
                }

                const auto compressed = compressor->CompressImage(source, astc, compressOption);
                ASSERT_TRUE(compressed);
                const uint32_t maxMipCount = CPixelFormats::GetInstance().ComputeMaxMipCount(astc, width, height);
                ASSERT_EQ(compressed->GetMipCount(), maxMipCount);
                EXPECT_EQ(compressed->HasImageFlags(EIF_SRGBRead), discardAlpha);

                IImageObjectPtr compressedFromJob;
                AZStd::unique_ptr<AZ::Job> job(AZ::CreateJobFunction(
                    [&]
                    {
                        compressedFromJob = compressor->CompressImage(source, astc, &option);
                    },
                    false,
                    m_jobContext.get()));
                job->StartAndWaitForCompletion();
                ASSERT_TRUE(compressedFromJob);
                EXPECT_TRUE(compressed->CompareImage(compressedFromJob));

                auto decoded = compressor->DecompressImage(compressed, rgba);
                ASSERT_TRUE(decoded);
                ASSERT_EQ(decoded->GetMipCount(), maxMipCount);
                uint8_t expectedAlpha = 63;
                if (discardAlpha)
                {
                    expectedAlpha = 255;
                }
                for (uint32_t mip = 0; mip < decoded->GetMipCount(); ++mip)
                {
                    SCOPED_TRACE(mip);
                    ASSERT_EQ(decoded->GetWidth(mip), source->GetWidth(mip));
                    ASSERT_EQ(decoded->GetHeight(mip), source->GetHeight(mip));
                    uint8_t* pixels{};
                    uint32_t pitch{};
                    decoded->GetImagePointer(mip, pixels, pitch);
                    for (uint32_t offset = 0; offset < decoded->GetMipBufSize(mip); offset += 4)
                    {
                        EXPECT_NEAR(pixels[offset], 17 + 31 * mip, 1);
                        EXPECT_NEAR(pixels[offset + 1], 92, 1);
                        EXPECT_NEAR(pixels[offset + 2], 201, 1);
                        EXPECT_NEAR(pixels[offset + 3], expectedAlpha, 1);
                    }
                }
            }
        }
    }

    TEST_F(ImageProcessingTest, Test_AstcRejectsVolumeImages)
    {
        constexpr EPixelFormat rgba = ePixelFormat_R8G8B8A8;
        constexpr EPixelFormat astc = ePixelFormat_ASTC_4x4;
        auto compressor = ICompressor::FindCompressor(astc, ColorSpace::linear, true);
        ASSERT_TRUE(compressor);

        const IImageObjectPtr source(IImageObject::CreateImage(16, 16, 2, 1, rgba));
        const IImageObjectPtr compressed(IImageObject::CreateImage(16, 16, 2, 1, astc));
        ASSERT_EQ(source->GetDepth(0), 2);
        ASSERT_EQ(compressed->GetDepth(0), 2);

        AZ_TEST_START_TRACE_SUPPRESSION;
        EXPECT_FALSE(compressor->CompressImage(source, astc, nullptr));
        EXPECT_FALSE(compressor->DecompressImage(compressed, rgba));
        AZ_TEST_STOP_TRACE_SUPPRESSION(2);
    }

    TEST_F(ImageProcessingTest, Test_AstcVolumeConversionFailure)
    {
        const IImageObjectPtr volume(IImageObject::CreateImage(16, 16, 2, 1, ePixelFormat_ASTC_4x4));
        volume->AddImageFlags(EIF_SRGBRead);

        AZ::Test::ScopedAutoTempDirectory tempDirectory;
        const auto ddsPath = tempDirectory.Resolve("volume.dds");
        ImageToProcess imageToProcess(volume);

        AZ_TEST_START_TRACE_SUPPRESSION;
        // Each failed conversion logs once in the codec and once in ConvertFormat.
        EXPECT_FALSE(ConvertImageForPreview(volume));
        EXPECT_FALSE(ImageProcessingAtom::Utils::SaveImageToDdsFile(volume, ddsPath.Native()));
        EXPECT_FALSE(GetUncompressedLinearImage(volume));
        imageToProcess.ConvertFormat(ePixelFormat_R8);
        EXPECT_FALSE(imageToProcess.Get());
        AZ_TEST_STOP_TRACE_SUPPRESSION(8);

        EXPECT_FALSE(AZ::IO::SystemFile::Exists(ddsPath.c_str()));
    }

    TEST_F(ImageProcessingTest, Test_AstcHdrAndNormalPixels)
    {
        constexpr EPixelFormat astc = ePixelFormat_ASTC_4x4;
        auto compressor = ICompressor::FindCompressor(astc, ColorSpace::linear, true);
        ASSERT_TRUE(compressor);
        ICompressor::CompressOption option;
        for (const EPixelFormat format : { ePixelFormat_R16G16B16A16F, ePixelFormat_R32G32B32A32F, ePixelFormat_R8G8B8A8 })
        {
            SCOPED_TRACE(format);
            const bool isHdr = format != ePixelFormat_R8G8B8A8;
            constexpr uint32_t size = 16;
            IImageObjectPtr source(IImageObject::CreateImage(size, size, 1, format));
            AZ::Color expected(0.68f, 0.30f, 0.921f, 1.0f);
            if (isHdr)
            {
                source->AddImageFlags(EIF_HDR);
                expected = AZ::Color(4.0f, 2.0f, 0.5f, 0.25f);
            }
            else
            {
                source->AddImageFlags(EIF_RenormalizedTexture);
            }
            const auto pixelOperation = CreatePixelOperation(format);
            ASSERT_TRUE(pixelOperation);
            const uint32_t stride = source->GetMipBufSize(0) / (size * size);
            uint8_t* pixels{};
            uint32_t pitch{};
            source->GetImagePointer(0, pixels, pitch);
            for (uint32_t offset = 0; offset < source->GetMipBufSize(0); offset += stride)
            {
                pixelOperation->SetRGBA(pixels + offset, expected.GetR(), expected.GetG(), expected.GetB(), expected.GetA());
            }
            auto compressed = compressor->CompressImage(source, astc, &option);
            ASSERT_TRUE(compressed);
            if (isHdr)
            {
                compressed->RemoveImageFlags(EIF_HDR);
            }
            auto decoded = compressor->DecompressImage(compressed, format);
            ASSERT_TRUE(decoded);
            decoded->GetImagePointer(0, pixels, pitch);
            for (uint32_t offset = 0; offset < decoded->GetMipBufSize(0); offset += stride)
            {
                float r{}, g{}, b{}, a{};
                pixelOperation->GetRGBA(pixels + offset, r, g, b, a);
                EXPECT_NEAR(r, expected.GetR(), 0.015f);
                EXPECT_NEAR(g, expected.GetG(), 0.015f);
                EXPECT_NEAR(b, expected.GetB(), 0.015f);
                EXPECT_NEAR(a, expected.GetA(), 0.015f);
            }
        }
    }

    TEST_F(ImageProcessingTest, Test_AstcSrgbDecodePreservesLegacyHdrBlocks)
    {
        constexpr EPixelFormat astc = ePixelFormat_ASTC_4x4;
        constexpr uint32_t imageSize = 16;
        struct DecodeCase
        {
            const char* m_name;
            std::array<uint8_t, 16> m_block;
            float m_expectedRed;
            float m_expectedBlue;
            float m_tolerance;
        };
        const DecodeCase cases[] = {
            { "v3.2 constant FP16",
                { 0xFC, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0x00, 0x44, 0x00, 0x40, 0x00, 0x38, 0x00, 0x3C },
                4.0f, 0.5f, 0.001f },
            { "v3.2 nonconstant HDR RGB with LDR alpha",
                { 0x33, 0x62, 0x5D, 0x1C, 0x5D, 0xDD, 0xE6, 0x66, 0xF0, 0x57, 0x8B, 0xA3, 0x78, 0x19, 0x0D, 0x03 },
                4.0f, 0.5f, 0.05f },
            // LDR sRGB uses the high byte of each UNORM16 component before converting to float.
            { "LDR sRGB",
                { 0xFC, 0xFD, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xF0, 0x34, 0x22, 0x22, 0x33, 0x33, 0xFF, 0xFF },
                52.0f / 255.0f, 51.0f / 255.0f, 0.0005f },
        };

        const auto compressor = ICompressor::FindCompressor(astc, ColorSpace::sRGB, false);
        ASSERT_TRUE(compressor);
        for (const DecodeCase& testCase : cases)
        {
            SCOPED_TRACE(testCase.m_name);
            IImageObjectPtr source(IImageObject::CreateImage(imageSize, imageSize, 1, astc));
            source->AddImageFlags(EIF_SRGBRead);
            uint8_t* pixels{};
            uint32_t pitch{};
            source->GetImagePointer(0, pixels, pitch);
            for (size_t offset = 0; offset < source->GetMipBufSize(0); offset += testCase.m_block.size())
            {
                AZStd::copy(testCase.m_block.begin(), testCase.m_block.end(), pixels + offset);
            }

            for (EPixelFormat format : { ePixelFormat_R16G16B16A16F, ePixelFormat_R32G32B32A32F, ePixelFormat_R8G8B8X8 })
            {
                SCOPED_TRACE(format);
                const auto pixelOperation = CreatePixelOperation(format);
                ASSERT_TRUE(pixelOperation);
                const auto decoded = compressor->DecompressImage(source, format);
                ASSERT_TRUE(decoded);
                decoded->GetImagePointer(0, pixels, pitch);
                float r{}, g{}, b{}, a{};
                pixelOperation->GetRGBA(pixels, r, g, b, a);

                float expectedRed = testCase.m_expectedRed;
                float tolerance = testCase.m_tolerance;
                if (format == ePixelFormat_R8G8B8X8)
                {
                    expectedRed = AZStd::min(expectedRed, 1.0f);
                    tolerance = AZStd::max(tolerance, 1.0f / 255.0f);
                }
                EXPECT_NEAR(r, expectedRed, tolerance);
                EXPECT_NEAR(b, testCase.m_expectedBlue, tolerance);
            }
        }
    }

    TEST_F(ImageProcessingTest, Test_AstcNormalPreset_Success)
    {
        ASSERT_TRUE(BuilderSettingManager::Instance()->LoadConfigFromFolder(m_defaultSettingFolder.Native()).IsSuccess());
        const auto& inputFile = m_imagFileNameMap[Image_512x512_normal_tiff];
        const IImageObjectPtr source(LoadImageFromFile(inputFile));
        ASSERT_TRUE(source);
        for (const char* platform : { "android", "ios" })
        {
            SCOPED_TRACE(platform);
            AZStd::vector<AssetBuilderSDK::JobProduct> products;
            AZStd::unique_ptr<ImageConvertProcess> process(
                CreateImageConvertProcess(inputFile, m_outputFolder.Native(), platform, products, m_context.get()));
            ASSERT_TRUE(process);
            process->ProcessAll();
            ASSERT_TRUE(process->IsSucceed());
            const auto output = process->GetOutputImage();
            ASSERT_TRUE(output);
            ASSERT_EQ(output->GetPixelFormat(), ePixelFormat_ASTC_4x4);
            ASSERT_EQ(output->GetWidth(0), source->GetWidth(0));
            ASSERT_EQ(output->GetHeight(0), source->GetHeight(0));

            process->GetAppendOutputProducts(products);
            using AZ::RPI::StreamingImageAsset;
            const auto product = AZStd::find_if(
                products.begin(),
                products.end(),
                [](const AssetBuilderSDK::JobProduct& item)
                {
                    return item.m_productAssetType == azrtti_typeid<StreamingImageAsset>();
                });
            ASSERT_NE(product, products.end());
            EXPECT_EQ(product->m_productSubID, StreamingImageAsset::GetImageAssetSubId());
            const AZ::ObjectStream::FilterDescriptor filter(AZ::Data::AssetFilterNoAssetLoading);
            const AZStd::unique_ptr<StreamingImageAsset> image(
                AZ::Utils::LoadObjectFromFile<StreamingImageAsset>(product->m_productFileName, m_context.get(), filter));
            ASSERT_TRUE(image);
            const auto& descriptor = image->GetImageDescriptor();
            EXPECT_EQ(descriptor.m_format, AZ::RHI::Format::ASTC_4x4_UNORM);
            EXPECT_EQ(descriptor.m_size.m_width, output->GetWidth(0));
            EXPECT_EQ(descriptor.m_size.m_height, output->GetHeight(0));
            EXPECT_EQ(descriptor.m_mipLevels, output->GetMipCount());
            EXPECT_EQ(image->GetTotalImageDataSize(), output->GetTextureMemory());
        }
    }

    TEST_F(ImageProcessingTest, DISABLED_TestImageFilter)
    {
        AZStd::string testImageFile = m_imagFileNameMap[Image_1024X1024_RGB8_Tif];
        IImageObjectPtr srcImage, dstImage;

        QFileInfo fi(testImageFile.c_str());
        AZStd::string imageName = fi.baseName().toUtf8().constData();

        //load source image and convert it to RGBA32F
        srcImage = IImageObjectPtr(LoadImageFromFile(testImageFile));
        ImageToProcess imageToProcess(srcImage);
        imageToProcess.ConvertFormat(ePixelFormat_R32G32B32A32F);
        srcImage = imageToProcess.Get();

        //create destination image with same size and mipmaps
        dstImage = IImageObjectPtr(
            IImageObject::CreateImage(srcImage->GetWidth(0), srcImage->GetHeight(0), 3,
                ePixelFormat_R32G32B32A32F));

        //for each filters
        const std::array<std::pair<MipGenType, AZStd::string>, 7> allFilters =
        {
            {
                {MipGenType::point, "point"},
                {MipGenType::box, "box" },
                { MipGenType::triangle, "triangle" },
                { MipGenType::quadratic, "Quadratic" },
                { MipGenType::blackmanHarris, "blackmanHarris" },
                { MipGenType::kaiserSinc, "kaiserSinc" }
            }
        };

        for (std::pair<MipGenType, AZStd::string> filter : allFilters)
        {
            for (uint mip = 0; mip < dstImage->GetMipCount(); mip++)
            {
                FilterImage(filter.first, MipGenEvalType::sum,
                    0, 0, imageToProcess.Get(), 0, dstImage, mip, nullptr, nullptr);
            }
            SaveImageToFile(dstImage, imageName + "_" + filter.second);
        }
    }

    TEST_F(ImageProcessingTest, TestAverageColor)
    {
        //load builder presets
        auto outcome = BuilderSettingManager::Instance()->LoadConfigFromFolder(m_defaultSettingFolder.Native());
        ASSERT_TRUE(outcome.IsSuccess());

        auto checkAverageColor = [&](ImageFeature figureKey, AZ::Color expectedAverage)
        {
            AZStd::vector<AssetBuilderSDK::JobProduct> outProducts;

            AZStd::string inputFile = m_imagFileNameMap[figureKey];
            ImageConvertProcess* process = CreateImageConvertProcess(inputFile, m_outputFolder.Native(), "pc", outProducts, m_context.get());
            if (process != nullptr)
            {
                process->ProcessAll();

                ASSERT_TRUE(process->IsSucceed());
                ASSERT_TRUE(process->GetOutputImage());
                ASSERT_TRUE(process->GetOutputImage()->GetAverageColor().IsClose(expectedAverage));

                delete process;
            }
        };

        checkAverageColor(Image_32X32_checkerboard_png, AZ::Color(0.5f, 0.5f, 0.5f, 1.0f));
        checkAverageColor(Image_32X32_halfRedHalfTransparentGreen_png, AZ::Color(1.0f, 0.0f, 0.0f, 0.5f));
    }

    TEST_F(ImageProcessingTest, TestColorSpaceConversion)
    {
        IImageObjectPtr srcImage(LoadImageFromFile(m_imagFileNameMap[Image_GreyScale_Png]));

        ImageToProcess imageToProcess(srcImage);
        imageToProcess.GammaToLinearRGBA32F(true);
        SaveImageToFile(imageToProcess.Get(), "GammaTolinear_DeGamma", 1);
        imageToProcess.LinearToGamma();
        SaveImageToFile(imageToProcess.Get(), "LinearToGamma_DeGamma", 1);
    }

    TEST_F(ImageProcessingTest, VerifyRestrictedPlatform)
    {
        auto outcome = BuilderSettingManager::Instance()->LoadConfigFromFolder(m_defaultSettingFolder.Native());
        ASSERT_TRUE(outcome.IsSuccess());
        PlatformNameList platforms = BuilderSettingManager::Instance()->GetPlatformList();

    #ifndef AZ_TOOLS_EXPAND_FOR_RESTRICTED_PLATFORMS
        EXPECT_THAT(platforms, testing::UnorderedPointwise(testing::Eq(), {"pc", "linux", "mac", "ios", "android"}));
    #endif //AZ_TOOLS_EXPAND_FOR_RESTRICTED_PLATFORMS
    }

    //test image conversion for builder
    TEST_F(ImageProcessingTest, TestBuilderImageConvertor)
    {
        //load builder presets
        auto outcome = BuilderSettingManager::Instance()->LoadConfigFromFolder(m_defaultSettingFolder.Native());
        ASSERT_TRUE(outcome.IsSuccess());

        AZStd::string inputFile;
        AZStd::vector<AssetBuilderSDK::JobProduct> outProducts;

        inputFile = m_imagFileNameMap[Image_128x128_Transparent_Tga];
        ImageConvertProcess* process = CreateImageConvertProcess(inputFile, m_outputFolder.Native(), "pc", outProducts, m_context.get());

        if (process != nullptr)
        {
            //the process can be stopped if the job is canceled or the worker is shutting down
            while (!process->IsFinished())
            {
                process->UpdateProcess();
            }

            //get process result
            ASSERT_TRUE(process->IsSucceed());

            SaveImageToFile(process->GetOutputImage(), "rgb", 10);

            process->GetAppendOutputProducts(outProducts);

            delete process;
        }
    }

    TEST_F(ImageProcessingTest, TestIblSkyboxPreset)
    {
        //load builder presets
        auto outcome = BuilderSettingManager::Instance()->LoadConfigFromFolder(m_defaultSettingFolder.Native());
        ASSERT_TRUE(outcome.IsSuccess());

        AZStd::string inputFile;
        AZStd::vector<AssetBuilderSDK::JobProduct> outProducts;

        inputFile = m_imagFileNameMap[Image_workshop_iblskyboxcm_exr];
        ImageConvertProcess* process = CreateImageConvertProcess(inputFile, m_outputFolder.Native(), "pc", outProducts, m_context.get());

        if (process != nullptr)
        {
            process->ProcessAll();

            //get process result
            ASSERT_TRUE(process->IsSucceed());

            auto specularImage = process->GetOutputIBLSpecularCubemap();
            auto diffuseImage = process->GetOutputIBLDiffuseCubemap();
            ASSERT_TRUE(process->GetOutputImage());
            ASSERT_TRUE(specularImage);
            ASSERT_TRUE(diffuseImage);

            // output converted result if save image is enabled
            SaveImageToFile(process->GetOutputImage(), "ibl_skybox", 10);
            SaveImageToFile(specularImage, "ibl_specular", 10);
            SaveImageToFile(diffuseImage, "ibl_diffuse", 10);

            delete process;
        }
    }

    TEST_F(ImageProcessingTest, TextureSettingReflect_SerializingModernDataInAndOut_WritesAndParsesFileAccurately)
    {
        AZStd::string filepath = "test.xml";

        // Fill-in structure with test data
        TextureSettings fakeTextureSettings;
        fakeTextureSettings.m_preset = "testPreset";
        fakeTextureSettings.m_sizeReduceLevel = 0;
        fakeTextureSettings.m_suppressEngineReduce = true;
        fakeTextureSettings.m_enableMipmap = false;
        fakeTextureSettings.m_maintainAlphaCoverage = true;
        fakeTextureSettings.m_mipAlphaAdjust = { 0xDEAD, 0xBADBEEF, 0xBADC0DE, 0xFEEFEE, 0xBADF00D, 0xC0FFEE };
        fakeTextureSettings.m_mipGenEval = MipGenEvalType::max;
        fakeTextureSettings.m_mipGenType = MipGenType::quadratic;

        // Write test data to file
        auto writeOutcome = TextureSettings::WriteTextureSetting(filepath, fakeTextureSettings, m_context.get());
        EXPECT_TRUE(writeOutcome.IsSuccess());

        // Parse test data to file
        TextureSettings parsedFakeTextureSettings;
        auto readOutcome = TextureSettings::LoadTextureSetting(filepath, parsedFakeTextureSettings, m_context.get());
        EXPECT_TRUE(readOutcome.IsSuccess());
        EXPECT_TRUE(parsedFakeTextureSettings.Equals(fakeTextureSettings, m_context.get()));

        // Delete temp data
        AZ::IO::FileIOBase::GetInstance()->Remove(filepath.c_str());
    }

} // UnitTest

AZ_UNIT_TEST_HOOK(DEFAULT_UNIT_TEST_ENV);
