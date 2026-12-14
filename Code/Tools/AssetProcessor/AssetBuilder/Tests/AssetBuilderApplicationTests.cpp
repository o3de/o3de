/*
 * Copyright (c) Contributors to the Open 3D Engine Project.
 * For complete copyright and license terms please see the LICENSE at the root of this distribution.
 *
 * SPDX-License-Identifier: Apache-2.0 OR MIT
 *
 */
#include <AssetBuilderApplication.h>
#include <TraceMessageHook.h>
#include <AzCore/StringFunc/StringFunc.h>
#include <AzCore/UnitTest/TestTypes.h>

#include <AzToolsFramework/Component/EditorComponentAPIComponent.h>
#include <AzToolsFramework/Debug/TraceContext.h>
#include <AzToolsFramework/Entity/EditorEntityContextComponent.h>
#include <AzToolsFramework/Entity/EditorEntityModelComponent.h>
#include <AzToolsFramework/Entity/EditorEntitySearchComponent.h>
#include <AzToolsFramework/Slice/SliceMetadataEntityContextComponent.h>

namespace AssetBuilder
{
    using namespace UnitTest;

    using AssetBuilderAppTest = LeakDetectionFixture;

    TEST_F(AssetBuilderAppTest, AssetBuilder_EditorScriptingComponents_Exists)
    {
        // the application makes a QCoreApplication from the command line, as the executable's main gives it
        char executableName[] = "AssetBuilder.Tests";
        char* argvValues[] = { executableName, nullptr };
        int argc = 1;
        char** argv = argvValues;
        AssetBuilderApplication app(&argc, &argv);
        AZ::ComponentTypeList systemComponents = app.GetRequiredSystemComponents();

        auto searchFor = [&systemComponents](const AZ::Uuid& typeId) -> bool
        {
            auto entry = AZStd::find(systemComponents.begin(), systemComponents.end(), typeId);
            return systemComponents.end() != entry;
        };

        EXPECT_TRUE(searchFor(azrtti_typeid<AzToolsFramework::SliceMetadataEntityContextComponent>()));
        EXPECT_TRUE(searchFor(azrtti_typeid<AzToolsFramework::Components::EditorComponentAPIComponent>()));
        EXPECT_TRUE(searchFor(azrtti_typeid<AzToolsFramework::Components::EditorEntitySearchComponent>()));
        EXPECT_TRUE(searchFor(azrtti_typeid<AzToolsFramework::Components::EditorEntityModelComponent>()));
        EXPECT_TRUE(searchFor(azrtti_typeid<AzToolsFramework::EditorEntityContextComponent>()));
    }
    

    //! TraceMessageHook prints, for each line of a message, every trace context line ("C: [name] = value") and then the line with
    //! its prefix. The first context is the test's own ("Source" = "Test"); warnings and errors add their "Trace" and "Type".
    void VerifyContextOnEachLine(const AZStd::string& output, const AZStd::string& firstLinePrefix, const AZStd::string& linePrefix,
        size_t contextCount, const char* type)
    {
        AZStd::vector<AZStd::string> tokens;
        AZ::StringFunc::Tokenize(output, tokens, "\n", false, false);

        const char* messageLines[] = { "line1", "line2", "line3" };
        ASSERT_EQ(AZ_ARRAY_SIZE(messageLines) * (contextCount + 1), tokens.size()) << output.c_str();

        for (size_t lineIndex = 0; lineIndex < AZ_ARRAY_SIZE(messageLines); ++lineIndex)
        {
            const size_t first = lineIndex * (contextCount + 1);
            EXPECT_STREQ("C: [Source] = Test", tokens[first].c_str());
            for (size_t contextIndex = 1; contextIndex < contextCount; ++contextIndex)
            {
                EXPECT_TRUE(tokens[first + contextIndex].starts_with("C: [")) << tokens[first + contextIndex].c_str();
            }
            if (type)
            {
                EXPECT_EQ(AZStd::string::format("C: [Type] = %s", type), tokens[first + contextCount - 1]);
            }
            const AZStd::string expectedLine = (lineIndex == 0 ? firstLinePrefix : linePrefix) + messageLines[lineIndex];
            EXPECT_EQ(expectedLine, tokens[first + contextCount]);
        }
    }

    struct LoggingTest
        : LeakDetectionFixture
    {
        void SetUp() override
        {
            LeakDetectionFixture::SetUp();
            m_messageHook.EnableTraceContext(true);
        }

        TraceMessageHook m_messageHook;
    };

    TEST_F(LoggingTest, TracePrintf_ContainsContextOnEachLine)
    {
        testing::internal::CaptureStdout();

        AZ_TraceContext("Source", "Test");
        AZ_TracePrintf("window", "line1\nline2\nline3");

        VerifyContextOnEachLine(testing::internal::GetCapturedStdout().c_str(), "window: ", "window: ", 1, nullptr);
    }

    TEST_F(LoggingTest, Warning_ContainsContextOnEachLine)
    {
        testing::internal::CaptureStdout();

        AZ_TraceContext("Source", "Test");
        AZ_Warning("window", false, "line1\nline2\nline3");

        VerifyContextOnEachLine(testing::internal::GetCapturedStdout().c_str(), "W: window: ", "W: ", 3, "Trace::Warning");
    }

    TEST_F(LoggingTest, Error_ContainsContextOnEachLine)
    {
        testing::internal::CaptureStdout();

        AZ_TraceContext("Source", "Test");
        AZ_TEST_START_TRACE_SUPPRESSION;
        AZ_Error("window", false, "line1\nline2\nline3");
        AZ_TEST_STOP_TRACE_SUPPRESSION(1);

        VerifyContextOnEachLine(testing::internal::GetCapturedStdout().c_str(), "E: window: ", "E: ", 3, "Trace::Error");
    }

    // The test environment's trace hook handles an AZ_Assert before TraceMessageHook::OnAssert would be called, so the hook is
    // given the assert message directly, as the AssetBuilder's trace system gives it.
    TEST_F(LoggingTest, Assert_ContainsContextOnEachLine)
    {
        testing::internal::CaptureStdout();

        AZ_TraceContext("Source", "Test");
        m_messageHook.OnAssert("line1\nline2\nline3");

        const AZStd::string output = testing::internal::GetCapturedStdout().c_str();
        // the assert's lines come first; the call stack it prints after them is not part of this check
        AZStd::vector<AZStd::string> tokens;
        AZ::StringFunc::Tokenize(output, tokens, "\n", false, false);
        ASSERT_GE(tokens.size(), 6u) << output.c_str();
        tokens.resize(6);
        AZStd::string assertLines;
        for (const AZStd::string& token : tokens)
        {
            assertLines += token + "\n";
        }
        VerifyContextOnEachLine(assertLines, "E: ", "E: ", 1, nullptr);
    }
} // namespace AssetBuilder

AZ_UNIT_TEST_HOOK(DEFAULT_UNIT_TEST_ENV);
