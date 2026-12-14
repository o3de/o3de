/*
 * Copyright (c) Contributors to the Open 3D Engine Project.
 * For complete copyright and license terms please see the LICENSE at the root of this distribution.
 *
 * SPDX-License-Identifier: Apache-2.0 OR MIT
 *
 */

#pragma once

#include <AzCore/Debug/TraceMessageBus.h>
#include <AzTest/AzTest.h>
#include <AssetManager/FileStateCache.h>
#include <QTemporaryDir>

namespace UnitTests
{
    using namespace testing;
    using ::testing::NiceMock;

    // Counts the asserts reported while it exists and keeps them out of the log, as the trace suppression macros do (this
    // module's test environment installs no trace hook, so those macros would not see them).
    struct AssertCounter : public AZ::Debug::TraceMessageBus::Handler
    {
        AssertCounter()
        {
            BusConnect();
        }
        ~AssertCounter() override
        {
            BusDisconnect();
        }
        bool OnPreAssert(const char*, int, const char*, const char*) override
        {
            ++m_count;
            return true;
        }
        int m_count = 0;
    };

    class FileStateCacheTests : public ::testing::Test
    {
    public:
        void SetUp() override;
        void TearDown() override;

        void CheckForFile(QString path, bool shouldExist);

    protected:
        QTemporaryDir m_temporaryDir;
        QDir m_temporarySourceDir;
        AZStd::unique_ptr<AssetProcessor::FileStateBase> m_fileStateCache;
        AssertCounter m_assertCounter;
        int m_expectedAsserts = 0; // checked in TearDown
    };
}
