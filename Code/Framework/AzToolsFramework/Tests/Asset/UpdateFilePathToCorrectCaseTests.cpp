/*
 * Copyright (c) Contributors to the Open 3D Engine Project.
 * For complete copyright and license terms please see the LICENSE at the root of this distribution.
 *
 * SPDX-License-Identifier: Apache-2.0 OR MIT
 *
 */

#include <AzCore/IO/FileIO.h>
#include <AzCore/IO/SystemFile.h>
#include <AzCore/UnitTest/TestTypes.h>
#include <AzCore/Utils/Utils.h>
#include <AzFramework/IO/LocalFileIO.h>
#include <AzTest/Utils.h>
#include <AzToolsFramework/Asset/AssetUtils.h>

namespace UnitTest
{
    // UpdateFilePathToCorrectCase against real files in a temporary folder:
    //   <root>/Textures/Whatever/Texture.dat
    class UpdateFilePathToCorrectCaseTests
        : public LeakDetectionFixture
    {
    protected:
        void SetUp() override
        {
            LeakDetectionFixture::SetUp();
            m_priorFileIO = AZ::IO::FileIOBase::GetInstance();
            AZ::IO::FileIOBase::SetInstance(nullptr);
            m_localFileIO = AZStd::make_unique<AZ::IO::LocalFileIO>();
            AZ::IO::FileIOBase::SetInstance(m_localFileIO.get());

            m_tempDirectory = AZStd::make_unique<AZ::Test::ScopedAutoTempDirectory>();
            m_root = m_tempDirectory->GetDirectory();
            ASSERT_TRUE(AZ::IO::SystemFile::CreateDir((m_root / "Textures" / "Whatever").c_str()));
            ASSERT_TRUE(AZ::Utils::WriteFile("data", (m_root / "Textures" / "Whatever" / "Texture.dat").Native()).IsSuccess());
        }

        void TearDown() override
        {
            m_tempDirectory.reset();
            AZ::IO::FileIOBase::SetInstance(nullptr);
            m_localFileIO.reset();
            AZ::IO::FileIOBase::SetInstance(m_priorFileIO);
            LeakDetectionFixture::TearDown();
        }

        bool Correct(AZStd::string& relativePath, bool checkEntirePath = true)
        {
            return AzToolsFramework::AssetUtils::UpdateFilePathToCorrectCase(m_root.Native(), relativePath, checkEntirePath);
        }

        // the function returns the path joined with the platform's separator
        static AZStd::string Expected(const char* forwardSlashPath)
        {
            AZStd::string path(forwardSlashPath);
            AZStd::replace(path.begin(), path.end(), '/', AZ_CORRECT_FILESYSTEM_SEPARATOR);
            return path;
        }

        AZ::IO::FileIOBase* m_priorFileIO = nullptr;
        AZStd::unique_ptr<AZ::IO::LocalFileIO> m_localFileIO;
        AZStd::unique_ptr<AZ::Test::ScopedAutoTempDirectory> m_tempDirectory;
        AZ::IO::FixedMaxPath m_root;
    };

    TEST_F(UpdateFilePathToCorrectCaseTests, WrongCaseFileName_IsCorrected)
    {
        AZStd::string path = "Textures/Whatever/texture.DAT";
        EXPECT_TRUE(Correct(path));
        EXPECT_STREQ(path.c_str(), Expected("Textures/Whatever/Texture.dat").c_str());
    }

    TEST_F(UpdateFilePathToCorrectCaseTests, WrongCaseDirectories_AreCorrected)
    {
        AZStd::string path = "textures/WHATEVER/texture.dat";
        EXPECT_TRUE(Correct(path));
        EXPECT_STREQ(path.c_str(), Expected("Textures/Whatever/Texture.dat").c_str());
    }

    TEST_F(UpdateFilePathToCorrectCaseTests, BackslashSeparators_AreCorrected)
    {
        AZStd::string path = "textures\\whatever\\texture.dat";
        EXPECT_TRUE(Correct(path));
        EXPECT_STREQ(path.c_str(), Expected("Textures/Whatever/Texture.dat").c_str());
    }

    TEST_F(UpdateFilePathToCorrectCaseTests, DotSegments_AreResolvedAndCorrected)
    {
        AZStd::string path = "textures/./whatever/../Whatever/texture.dat";
        EXPECT_TRUE(Correct(path));
        EXPECT_STREQ(path.c_str(), Expected("Textures/Whatever/Texture.dat").c_str());
    }

    TEST_F(UpdateFilePathToCorrectCaseTests, MissingFile_ReturnsFalse)
    {
        AZStd::string path = "Textures/Whatever/Missing.dat";
        EXPECT_FALSE(Correct(path));
    }

    TEST_F(UpdateFilePathToCorrectCaseTests, MissingDirectory_ReturnsFalse)
    {
        AZStd::string path = "Textures/Missing/Texture.dat";
        EXPECT_FALSE(Correct(path));
    }

    TEST_F(UpdateFilePathToCorrectCaseTests, FileUsedAsDirectory_ReturnsFalse)
    {
        // a middle segment must be a directory: the file Texture.dat cannot be one
        AZStd::string path = "textures/whatever/texture.dat/inner.txt";
        EXPECT_FALSE(Correct(path));
    }

    TEST_F(UpdateFilePathToCorrectCaseTests, CheckEntirePathFalse_CorrectsTheFileNameOnly)
    {
        AZStd::string path = "textures/whatever/TEXTURE.dat";
        EXPECT_TRUE(Correct(path, false));
        EXPECT_STREQ(path.c_str(), Expected("textures/whatever/Texture.dat").c_str());
    }
} // namespace UnitTest
