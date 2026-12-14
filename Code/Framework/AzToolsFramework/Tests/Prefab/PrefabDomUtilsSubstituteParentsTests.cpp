/*
 * Copyright (c) Contributors to the Open 3D Engine Project.
 * For complete copyright and license terms please see the LICENSE at the root of this distribution.
 *
 * SPDX-License-Identifier: Apache-2.0 OR MIT
 *
 */

#include <AzCore/UnitTest/TestTypes.h>
#include <AzTest/AzTest.h>
#include <AzToolsFramework/Prefab/PrefabDomUtils.h>

namespace UnitTest
{
    using namespace AzToolsFramework::Prefab;

    class PrefabDomUtilsSubstituteParentsTests : public LeakDetectionFixture
    {
    protected:
        static PrefabDom ParseDom(const char* json)
        {
            PrefabDom dom;
            dom.Parse(json);
            EXPECT_FALSE(dom.HasParseError());
            return dom;
        }

        static AZStd::string ParentOf(const PrefabDom& dom, const char* entityAlias)
        {
            const auto& transform = dom["Entities"][entityAlias]["Components"]["Component_Transform"];
            return transform["Parent Entity"].GetString();
        }
    };

    // Prefabs are stored with default values stripped, so an entity without components has no 'Components' container.
    TEST_F(PrefabDomUtilsSubstituteParentsTests, EntityStoredWithoutComponents_AcceptedWithoutError)
    {
        PrefabDom dom = ParseDom(R"({
            "ContainerEntity": { "Id": "ContainerEntity", "Name": "test" },
            "Source": "test.prefab",
            "Entities": { "Entity_1": { "Id": "Entity_1", "Name": "Empty" } }
        })");

        AZ_TEST_START_TRACE_SUPPRESSION;
        EXPECT_TRUE(PrefabDomUtils::SubstituteInvalidParentsInEntities(dom));
        AZ_TEST_STOP_TRACE_SUPPRESSION(0);
    }

    TEST_F(PrefabDomUtilsSubstituteParentsTests, ComponentsNotAnObject_ReportsAnError)
    {
        PrefabDom dom = ParseDom(R"({
            "ContainerEntity": { "Id": "ContainerEntity", "Name": "test" },
            "Source": "test.prefab",
            "Entities": { "Entity_1": { "Id": "Entity_1", "Name": "Broken", "Components": 5 } }
        })");

        AZ_TEST_START_TRACE_SUPPRESSION;
        EXPECT_FALSE(PrefabDomUtils::SubstituteInvalidParentsInEntities(dom));
        AZ_TEST_STOP_TRACE_SUPPRESSION(1);
    }

    TEST_F(PrefabDomUtilsSubstituteParentsTests, TransformWithEmptyParent_RelinkedUnderTheContainer)
    {
        PrefabDom dom = ParseDom(R"({
            "ContainerEntity": { "Id": "ContainerEntity", "Name": "test" },
            "Source": "test.prefab",
            "Entities": {
                "Entity_1": { "Id": "Entity_1", "Name": "Empty" },
                "Entity_2": { "Id": "Entity_2", "Name": "Orphan", "Components": {
                    "Component_Transform": { "$type": "TransformComponent", "Parent Entity": "" } } }
            }
        })");

        AZ_TEST_START_TRACE_SUPPRESSION;
        EXPECT_FALSE(PrefabDomUtils::SubstituteInvalidParentsInEntities(dom));
        AZ_TEST_STOP_TRACE_SUPPRESSION(1);
        EXPECT_EQ("ContainerEntity", ParentOf(dom, "Entity_2"));
    }

    TEST_F(PrefabDomUtilsSubstituteParentsTests, TransformWithParent_Unchanged)
    {
        PrefabDom dom = ParseDom(R"({
            "ContainerEntity": { "Id": "ContainerEntity", "Name": "test" },
            "Source": "test.prefab",
            "Entities": {
                "Entity_1": { "Id": "Entity_1", "Name": "Child", "Components": {
                    "Component_Transform": { "$type": "TransformComponent", "Parent Entity": "Entity_2" } } }
            }
        })");

        AZ_TEST_START_TRACE_SUPPRESSION;
        EXPECT_TRUE(PrefabDomUtils::SubstituteInvalidParentsInEntities(dom));
        AZ_TEST_STOP_TRACE_SUPPRESSION(0);
        EXPECT_EQ("Entity_2", ParentOf(dom, "Entity_1"));
    }
} // namespace UnitTest
