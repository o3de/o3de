/*
 * Copyright (c) Contributors to the Open 3D Engine Project.
 * For complete copyright and license terms please see the LICENSE at the root of this distribution.
 *
 * SPDX-License-Identifier: Apache-2.0 OR MIT
 *
 */

#include <AzCore/Component/TickBus.h>
#include <AzCore/IO/FileIO.h>
#include <AzCore/IO/Path/Path.h>
#include <AzCore/IO/SystemFile.h>
#include <AzCore/Settings/SettingsRegistryMergeUtils.h>
#include <AzCore/Utils/Utils.h>
#include <AzFramework/Asset/AssetCatalogBus.h>
#include <AZTestShared/Utils/Utils.h>
#include <Prefab/PrefabTestFixture.h>
#include <Prefab/Procedural/ProceduralPrefabAsset.h>
#include <Prefab/PrefabSystemComponentInterface.h>
#include <Prefab/ProceduralPrefabSystemComponentInterface.h>

namespace UnitTest
{
    struct PrefabPublicNotificationsListener : PrefabPublicNotificationBus::Handler
    {
        PrefabPublicNotificationsListener()
        {
            BusConnect();
        }

        ~PrefabPublicNotificationsListener() override
        {
            BusDisconnect();
        }

        void OnPrefabInstancePropagationBegin() override
        {
            m_updated = true;
        }

        bool m_updated = false;
    };

    // A procedural prefab is placed in a level the way the Editor holds one: its instance is nested under the level's
    // root prefab, which has the focus, and its file is a product in the asset cache, known to the asset catalog by its
    // cache-relative path. The asset cache is a temporary directory here.
    class ProceduralPrefabSystemComponentTests : public PrefabTestFixture
    {
    protected:
        void SetUpEditorFixtureImpl() override
        {
            PrefabTestFixture::SetUpEditorFixtureImpl();

            m_settingsRegistryInterface->Get(m_previousCacheRoot, AZ::SettingsRegistryMergeUtils::FilePathKey_CacheRootFolder);
            m_settingsRegistryInterface->Set(AZ::SettingsRegistryMergeUtils::FilePathKey_CacheRootFolder, m_temporaryDirectory.GetDirectory());

            AZ::IO::FileIOBase* fileIo = AZ::IO::FileIOBase::GetInstance();
            ASSERT_NE(nullptr, fileIo);
            if (const char* productsAlias = fileIo->GetAlias("@products@"))
            {
                m_previousProductsAlias = productsAlias;
            }
            fileIo->SetAlias("@products@", m_temporaryDirectory.GetDirectory());
        }

        void TearDownEditorFixtureImpl() override
        {
            AZ::IO::FileIOBase* fileIo = AZ::IO::FileIOBase::GetInstance();
            if (m_previousProductsAlias.empty())
            {
                fileIo->ClearAlias("@products@");
            }
            else
            {
                fileIo->SetAlias("@products@", m_previousProductsAlias.c_str());
            }
            m_settingsRegistryInterface->Set(AZ::SettingsRegistryMergeUtils::FilePathKey_CacheRootFolder, m_previousCacheRoot);

            PrefabTestFixture::TearDownEditorFixtureImpl();
        }

        static constexpr const char* OriginalName = "Original";
        static constexpr const char* ChangedName = "Changed";

        // Places a prefab of one entity named OriginalName in the level and saves it to the asset cache as test.prefab,
        // then renames the entity to ChangedName in the file only, as a changed procedural prefab asset would.
        void PlacePrefabAndChangeItsFile()
        {
            const AZ::IO::Path fullPath = AZ::IO::Path(m_temporaryDirectory.GetDirectory()) / m_prefabFile;

            const AZ::EntityId entityId = CreateEditorEntityUnderRoot(OriginalName);
            m_containerId = CreateEditorPrefab(m_prefabFile, { entityId });
            ASSERT_FALSE(FindEntityAliasInInstance(m_containerId, OriginalName).empty());

            auto* prefabSystemComponentInterface = AZ::Interface<PrefabSystemComponentInterface>::Get();
            ASSERT_NE(nullptr, prefabSystemComponentInterface);
            m_templateId =
                prefabSystemComponentInterface->GetTemplateIdFromFilePath(m_prefabLoaderInterface->GenerateRelativePath(m_prefabFile));
            ASSERT_NE(InvalidTemplateId, m_templateId);

            // The file is written the way the Asset Processor writes a procedural prefab product: the Editor never saves one.
            AZStd::string text;
            ASSERT_TRUE(m_prefabLoaderInterface->SaveTemplateToString(m_templateId, text));
            const AZStd::string quotedOriginal = AZStd::string::format("\"%s\"", OriginalName);
            const size_t namePosition = text.find(quotedOriginal);
            ASSERT_NE(AZStd::string::npos, namePosition);
            text.replace(namePosition, quotedOriginal.size(), AZStd::string::format("\"%s\"", ChangedName));
            // Written past the file IO layer, which (rightly) refuses to write into the asset cache: the Asset Processor
            // is a separate process.
            AZ::IO::SystemFile productFile;
            ASSERT_TRUE(productFile.Open(
                fullPath.c_str(),
                AZ::IO::SystemFile::SF_OPEN_CREATE | AZ::IO::SystemFile::SF_OPEN_CREATE_PATH | AZ::IO::SystemFile::SF_OPEN_WRITE_ONLY));
            ASSERT_EQ(text.size(), productFile.Write(text.data(), text.size()));
            productFile.Close();

            AZ::Data::AssetCatalogRequestBus::BroadcastResult(
                m_assetId, &AZ::Data::AssetCatalogRequestBus::Events::GetAssetIdByPath, m_prefabFile.c_str(),
                azrtti_typeid<AZ::Prefab::ProceduralPrefabAsset>(), true);
            ASSERT_TRUE(m_assetId.IsValid());
        }

        AZ::Test::ScopedAutoTempDirectory m_temporaryDirectory;
        AZStd::string m_previousCacheRoot;
        AZStd::string m_previousProductsAlias;
        const AZ::IO::Path m_prefabFile{ "test.prefab" }; // relative to the asset cache, lowercase as product paths are
        AZ::EntityId m_containerId;
        TemplateId m_templateId = InvalidTemplateId;
        AZ::Data::AssetId m_assetId;
    };

    TEST_F(ProceduralPrefabSystemComponentTests, RegisteredPrefabUpdates)
    {
        ASSERT_NO_FATAL_FAILURE(PlacePrefabAndChangeItsFile());

        auto* proceduralPrefabSystemComponentInterface = AZ::Interface<ProceduralPrefabSystemComponentInterface>::Get();
        ASSERT_NE(nullptr, proceduralPrefabSystemComponentInterface);
        proceduralPrefabSystemComponentInterface->RegisterProceduralPrefab(m_prefabFile.Native(), m_templateId);

        PrefabPublicNotificationsListener listener;

        // The changed asset is reloaded and the level's instance is updated from it, with no error or assert.
        AZ_TEST_START_TRACE_SUPPRESSION;
        AzFramework::AssetCatalogEventBus::Broadcast(&AzFramework::AssetCatalogEventBus::Events::OnCatalogAssetChanged, m_assetId);
        AZ::SystemTickBus::Broadcast(&AZ::SystemTickBus::Events::OnSystemTick);
        AZ_TEST_STOP_TRACE_SUPPRESSION(0);

        EXPECT_TRUE(listener.m_updated);
        EXPECT_FALSE(FindEntityAliasInInstance(m_containerId, ChangedName).empty());
        EXPECT_TRUE(FindEntityAliasInInstance(m_containerId, OriginalName).empty());
    }

    TEST_F(ProceduralPrefabSystemComponentTests, UnregisteredPrefabDoesNotUpdate)
    {
        ASSERT_NO_FATAL_FAILURE(PlacePrefabAndChangeItsFile());

        PrefabPublicNotificationsListener listener;

        AZ_TEST_START_TRACE_SUPPRESSION;
        AzFramework::AssetCatalogEventBus::Broadcast(&AzFramework::AssetCatalogEventBus::Events::OnCatalogAssetChanged, m_assetId);
        AZ::SystemTickBus::Broadcast(&AZ::SystemTickBus::Events::OnSystemTick);
        AZ_TEST_STOP_TRACE_SUPPRESSION(0);

        EXPECT_FALSE(listener.m_updated);
        EXPECT_FALSE(FindEntityAliasInInstance(m_containerId, OriginalName).empty());
        EXPECT_TRUE(FindEntityAliasInInstance(m_containerId, ChangedName).empty());
    }
} // namespace UnitTest
