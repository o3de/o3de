/*
 * Copyright (c) Contributors to the Open 3D Engine Project.
 * For complete copyright and license terms please see the LICENSE at the root of this distribution.
 *
 * SPDX-License-Identifier: Apache-2.0 OR MIT
 *
 */

#include <AzNetworking/UdpTransport/UdpNetworkInterface.h>
#include <AzNetworking/UdpTransport/UdpPacketTracker.h>
#include <AzNetworking/UdpTransport/UdpPacketIdWindow.h>
#include <AzNetworking/UdpTransport/UdpFragmentQueue.h>
#include <AzNetworking/Serialization/NetworkInputSerializer.h>
#include <AzNetworking/Serialization/NetworkOutputSerializer.h>
#include <AzNetworking/ConnectionLayer/IConnectionListener.h>
#include <AzNetworking/Framework/NetworkingSystemComponent.h>
#include <AzNetworking/AutoGen/CorePackets.AutoPackets.h>
#include <AzCore/Interface/Interface.h>
#include <AzCore/Console/LoggerSystemComponent.h>
#include <AzCore/Time/TimeSystem.h>
#include <AzCore/Name/NameDictionary.h>
#include <AzCore/UnitTest/TestTypes.h>
#include <AzCore/UnitTest/Mocks/MockITime.h>

namespace UnitTest
{
    using namespace AzNetworking;

    class TestUdpConnectionListener
        : public IConnectionListener
    {
    public:
        ConnectResult ValidateConnect([[maybe_unused]] const IpAddress& remoteAddress, [[maybe_unused]] const IPacketHeader& packetHeader, [[maybe_unused]] ISerializer& serializer) override
        {
            return ConnectResult::Accepted;
        }

        void OnConnect([[maybe_unused]] IConnection* connection) override
        {
            ;
        }

        PacketDispatchResult OnPacketReceived([[maybe_unused]] IConnection* connection, const IPacketHeader& packetHeader, [[maybe_unused]] ISerializer& serializer) override
        {
            EXPECT_TRUE((packetHeader.GetPacketType() == static_cast<PacketType>(CorePackets::PacketType::InitiateConnectionPacket))
                     || (packetHeader.GetPacketType() == static_cast<PacketType>(CorePackets::PacketType::HeartbeatPacket)));
            return PacketDispatchResult::Failure;
        }

        void OnPacketLost([[maybe_unused]] IConnection* connection, [[maybe_unused]] PacketId packetId) override
        {

        }

        void OnDisconnect([[maybe_unused]] IConnection* connection, [[maybe_unused]] DisconnectReason reason, [[maybe_unused]] TerminationEndpoint endpoint) override
        {
            // This should fail given we should be in a disconnecting state
            EXPECT_FALSE(connection->Disconnect(reason, endpoint));
        }
    };

    class TestUdpClient
    {
    public:
        TestUdpClient()
        {
            AZStd::string name = AZStd::string::format("UdpClient%d", ++s_numClients);
            m_name = name;
            m_clientNetworkInterface = AZ::Interface<INetworking>::Get()->CreateNetworkInterface(m_name, ProtocolType::Udp, TrustZone::ExternalClientToServer, m_connectionListener);
            m_clientNetworkInterface->Connect(IpAddress(127, 0, 0, 1, 12345));
        }

        ~TestUdpClient()
        {
            AZ::Interface<INetworking>::Get()->DestroyNetworkInterface(m_name);
        }

        AZ::Name m_name;
        TestUdpConnectionListener m_connectionListener;
        INetworkInterface* m_clientNetworkInterface;
        static inline int32_t s_numClients = 0;
    };

    class TestUdpServer
    {
    public:
        TestUdpServer()
        {
            m_serverNetworkInterface = AZ::Interface<INetworking>::Get()->CreateNetworkInterface(m_name, ProtocolType::Udp, TrustZone::ExternalClientToServer, m_connectionListener);
            m_serverNetworkInterface->Listen(12345);
        }

        ~TestUdpServer()
        {
            AZ::Interface<INetworking>::Get()->DestroyNetworkInterface(m_name);
        }

        AZ::Name m_name = AZ::Name(AZStd::string_view("UdpServer"));
        TestUdpConnectionListener m_connectionListener;
        INetworkInterface* m_serverNetworkInterface;
    };

    class UdpTransportTests
        : public LeakDetectionFixture
    {
    public:

        void SetUp() override
        {
            AZ::NameDictionary::Create();

            m_loggerComponent = AZStd::make_unique<AZ::LoggerSystemComponent>();
            m_timeSystem = AZStd::make_unique<AZ::TimeSystem>();
            m_networkingSystemComponent = AZStd::make_unique<AzNetworking::NetworkingSystemComponent>();
        }

        void TearDown() override
        {
            m_networkingSystemComponent.reset();
            m_timeSystem.reset();
            m_loggerComponent.reset();

            AZ::NameDictionary::Destroy();
        }

        AZStd::unique_ptr<AZ::LoggerSystemComponent> m_loggerComponent;
        AZStd::unique_ptr<AZ::TimeSystem> m_timeSystem;
        AZStd::unique_ptr<AzNetworking::NetworkingSystemComponent> m_networkingSystemComponent;
    };

    //! Drives the fragment timeout through a mocked clock, so expiry depends only on the times each test sets.
    class UdpFragmentQueueTests
        : public LeakDetectionFixture
    {
    public:
        void SetUp() override
        {
            m_timeSystem = AZStd::make_unique<AZ::NiceTimeSystemMock>();
        }

        void TearDown() override
        {
            m_timeSystem.reset();
        }

        void SetElapsedTime(AZ::TimeMs time)
        {
            ON_CALL(*m_timeSystem, GetElapsedTimeMs()).WillByDefault(::testing::Return(time));
        }

        PacketDispatchResult ReceiveIncompleteFragment(UdpFragmentQueue& queue, SequenceId sequence, uint8_t chunkCount)
        {
            CorePackets::FragmentedPacket packet;
            packet.SetFragmentSequence(sequence);
            packet.SetUnfragmentedSequence(SequenceId{ 42 });
            packet.SetChunkCount(chunkCount);
            packet.SetChunkIndex(0);
            uint8_t buffer[64] = {};
            NetworkInputSerializer writer(buffer, sizeof(buffer));
            EXPECT_TRUE(packet.Serialize(writer));
            NetworkOutputSerializer reader(buffer, writer.GetSize());
            UdpPacketHeader header;
            TestUdpConnectionListener listener;
            // Each test supplies only the first of multiple chunks, so no connection is dispatched.
            return queue.ProcessReceivedChunk(nullptr, listener, header, reader);
        }

        AZStd::unique_ptr<AZ::NiceTimeSystemMock> m_timeSystem;
    };

    TEST_F(UdpFragmentQueueTests, FragmentTimeoutReleasesHighSequenceBeforeReuse)
    {
        UdpFragmentQueue queue;
        SetElapsedTime(AZ::TimeMs{ 0 });
        ASSERT_EQ(ReceiveIncompleteFragment(queue, SequenceId{ 0x1234 }, 2), PacketDispatchResult::Success);
        SetElapsedTime(AZ::TimeMs{ 6000 });
        queue.Update();

        // Advance through the 16-bit sequence rollover, then reuse the expired key with new metadata.
        ASSERT_EQ(ReceiveIncompleteFragment(queue, SequenceId{ 0x5234 }, 2), PacketDispatchResult::Success);
        ASSERT_EQ(ReceiveIncompleteFragment(queue, SequenceId{ 0x9234 }, 2), PacketDispatchResult::Success);
        ASSERT_EQ(ReceiveIncompleteFragment(queue, SequenceId{ 0xd234 }, 2), PacketDispatchResult::Success);
        ASSERT_EQ(ReceiveIncompleteFragment(queue, SequenceId{ 0x1233 }, 2), PacketDispatchResult::Success);
        EXPECT_EQ(ReceiveIncompleteFragment(queue, SequenceId{ 0x1234 }, 3), PacketDispatchResult::Success);
    }

    TEST_F(UdpFragmentQueueTests, FragmentTimeoutPreservesDifferentPendingSequence)
    {
        UdpFragmentQueue queue;
        SetElapsedTime(AZ::TimeMs{ 0 });
        ASSERT_EQ(ReceiveIncompleteFragment(queue, SequenceId{ 0x1234 }, 2), PacketDispatchResult::Success);
        SetElapsedTime(AZ::TimeMs{ 4000 });
        ASSERT_EQ(ReceiveIncompleteFragment(queue, SequenceId{ 0x0034 }, 3), PacketDispatchResult::Success);
        SetElapsedTime(AZ::TimeMs{ 6000 });
        queue.Update();

        // The later packet is still pending: inconsistent metadata must continue to be rejected.
        EXPECT_EQ(ReceiveIncompleteFragment(queue, SequenceId{ 0x0034 }, 4), PacketDispatchResult::Failure);
    }

    TEST_F(UdpTransportTests, PacketIdWrap)
    {
        const uint32_t SEQUENCE_BOUNDARY = 0xFFFF;
        UdpPacketTracker tracker;

        for (uint32_t i = 0; i < SEQUENCE_BOUNDARY; ++i)
        {
            tracker.GetNextPacketId();
        }
        EXPECT_EQ(tracker.GetNextPacketId(), PacketId(SEQUENCE_BOUNDARY + 1));
    }

    TEST_F(UdpTransportTests, AckReplication)
    {
        static const SequenceId TestReliableSequenceId = InvalidSequenceId;
        static const PacketType TestPacketId = PacketType{ 0 };

        UdpPacketTracker send;
        UdpPacketTracker recv;

        for (uint32_t i = 0; i < 128; i++)
        {
            UdpPacketHeader sendHeader1(send, TestPacketId, TestReliableSequenceId);
            UdpPacketHeader sendHeader2(send, TestPacketId, TestReliableSequenceId);
            UdpPacketHeader sendHeader3(send, TestPacketId, TestReliableSequenceId);
            UdpPacketHeader sendHeader4(send, TestPacketId, TestReliableSequenceId);
            UdpPacketHeader sendHeader5(send, TestPacketId, TestReliableSequenceId);
            UdpPacketHeader sendHeader6(send, TestPacketId, TestReliableSequenceId);
            UdpPacketHeader sendHeader7(send, TestPacketId, TestReliableSequenceId);
            UdpPacketHeader sendHeader8(send, TestPacketId, TestReliableSequenceId);

            UdpPacketHeader recvHeader1(recv, TestPacketId, TestReliableSequenceId);
            UdpPacketHeader recvHeader2(recv, TestPacketId, TestReliableSequenceId);
            UdpPacketHeader recvHeader3(recv, TestPacketId, TestReliableSequenceId);
            UdpPacketHeader recvHeader4(recv, TestPacketId, TestReliableSequenceId);
            UdpPacketHeader recvHeader5(recv, TestPacketId, TestReliableSequenceId);
            UdpPacketHeader recvHeader6(recv, TestPacketId, TestReliableSequenceId);
            UdpPacketHeader recvHeader7(recv, TestPacketId, TestReliableSequenceId);
            UdpPacketHeader recvHeader8(recv, TestPacketId, TestReliableSequenceId);

            send.ProcessReceived(nullptr, recvHeader3);
            recv.ProcessReceived(nullptr, sendHeader3);
            recv.ProcessReceived(nullptr, sendHeader2);
            send.ProcessReceived(nullptr, recvHeader3);
            recv.ProcessReceived(nullptr, sendHeader1);
            recv.ProcessReceived(nullptr, sendHeader5);
            recv.ProcessReceived(nullptr, sendHeader8);
            send.ProcessReceived(nullptr, recvHeader2);

            UdpPacketHeader recvHeaderTmp(recv, TestPacketId, TestReliableSequenceId);
            send.ProcessReceived(nullptr, recvHeaderTmp);

            {
                BitsetChunk sendChunk;
                BitsetChunk recvChunk;

                send.GetAcknowledgedWindow().GetMostRecentAckState(sendChunk);
                recv.GetReceivedWindow().GetMostRecentAckState(recvChunk);

                BitsetChunk testResult = 0;
                for (uint32_t bit = 0; bit < UdpPacketIdWindow::PacketAckContainer::NumBitsetChunkedBits; ++bit)
                {
                    if (send.GetAcknowledgedWindow().GetPacketAckContainer().GetBit(bit))
                    {
                        SetBitHelper(testResult, bit, true);
                    }
                }

                EXPECT_EQ(sendChunk, recvChunk); // PacketTracker: Replication of acked bits
                EXPECT_EQ(sendChunk, testResult); // Optimized ack window generation failed brute force check
            }

            UdpPacketHeader sendHeaderTmp(send, TestPacketId, TestReliableSequenceId);
            recv.ProcessReceived(nullptr, sendHeaderTmp);

            {
                BitsetChunk sendChunk;
                BitsetChunk recvChunk;

                recv.GetAcknowledgedWindow().GetMostRecentAckState(sendChunk);
                send.GetReceivedWindow().GetMostRecentAckState(recvChunk);

                BitsetChunk testResult = 0;
                for (uint32_t bit = 0; bit < UdpPacketIdWindow::PacketAckContainer::NumBitsetChunkedBits; ++bit)
                {
                    if (recv.GetAcknowledgedWindow().GetPacketAckContainer().GetBit(bit))
                    {
                        SetBitHelper(testResult, bit, true);
                    }
                }

                EXPECT_EQ(sendChunk, recvChunk); // PacketTracker: Replication of acked bits
                EXPECT_EQ(sendChunk, testResult); // Optimized ack window generation failed brute force check
            }
        }
    }

    TEST_F(UdpTransportTests, PacketIdWindow)
    {
        const PacketType TestPacketType{ 12212 };

        UdpPacketIdWindow packetWindow;

        UdpPacketHeader header1(TestPacketType, InvalidSequenceId, SequenceId{ 985 }, InvalidSequenceId, 0xF8000FFF, SequenceRolloverCount{ 0 });
        packetWindow.UpdateForRemoteAckStatus(nullptr, header1);

        UdpPacketHeader header2(TestPacketType, InvalidSequenceId, SequenceId{ 995 }, InvalidSequenceId, 0x3FFFFF, SequenceRolloverCount{ 0 });
        packetWindow.UpdateForRemoteAckStatus(nullptr, header2);

        UdpPacketHeader header3(TestPacketType, InvalidSequenceId, SequenceId{ 999 }, InvalidSequenceId, 0x3FFFFFF, SequenceRolloverCount{ 0 });
        packetWindow.UpdateForRemoteAckStatus(nullptr, header3);

        UdpPacketHeader header4(TestPacketType, InvalidSequenceId, SequenceId{ 1080 }, InvalidSequenceId, 0x3FF, SequenceRolloverCount{ 0 });
        packetWindow.UpdateForRemoteAckStatus(nullptr, header4);

        UdpPacketHeader header5(TestPacketType, InvalidSequenceId, SequenceId{ 1090 }, InvalidSequenceId, 0xFFFFF, SequenceRolloverCount{ 0 });
        packetWindow.UpdateForRemoteAckStatus(nullptr, header5);

        UdpPacketHeader header6(TestPacketType, InvalidSequenceId, SequenceId{ 1100 }, InvalidSequenceId, 0x3FFFFFFF, SequenceRolloverCount{ 0 });
        packetWindow.UpdateForRemoteAckStatus(nullptr, header6);

        UdpPacketHeader header7(TestPacketType, InvalidSequenceId, SequenceId{ 1102 }, InvalidSequenceId, 0xFFFFFFFF, SequenceRolloverCount{ 0 });
        packetWindow.UpdateForRemoteAckStatus(nullptr, header7);

        UdpPacketHeader header8(TestPacketType, InvalidSequenceId, SequenceId{ 1134 }, InvalidSequenceId, 0x1, SequenceRolloverCount{ 0 });
        packetWindow.UpdateForRemoteAckStatus(nullptr, header8);

        PacketAckState ackState = packetWindow.GetPacketAckStatus(PacketId(1007));
        EXPECT_EQ(ackState, PacketAckState::Nacked); // Testing that PacketId is not flagged as acked
    }

    TEST_F(UdpTransportTests, TestSingleClient)
    {
        TestUdpServer testServer;
        TestUdpClient testClient;

        constexpr AZ::TimeMs TotalIterationTimeMs = AZ::TimeMs{ 5000 };
        const AZ::TimeMs startTimeMs = AZ::GetElapsedTimeMs();
        for (;;)
        {
            AZStd::this_thread::sleep_for(AZStd::chrono::milliseconds(25));
            m_networkingSystemComponent->OnSystemTick();
            bool timeExpired = (AZ::GetElapsedTimeMs() - startTimeMs > TotalIterationTimeMs);
            bool canTerminate = (testServer.m_serverNetworkInterface->GetConnectionSet().GetConnectionCount() == 1)
                             && (testClient.m_clientNetworkInterface->GetConnectionSet().GetConnectionCount() == 1);
            if (canTerminate || timeExpired)
            {
                break;
            }
        }

        EXPECT_EQ(testServer.m_serverNetworkInterface->GetConnectionSet().GetConnectionCount(), 1);
        EXPECT_EQ(testClient.m_clientNetworkInterface->GetConnectionSet().GetConnectionCount(), 1);

        const AZ::TimeMs timeoutMs = AZ::TimeMs{ 100 };
        testClient.m_clientNetworkInterface->SetTimeoutMs(timeoutMs);
        EXPECT_EQ(testClient.m_clientNetworkInterface->GetTimeoutMs(), timeoutMs);

        EXPECT_FALSE(dynamic_cast<UdpNetworkInterface*>(testClient.m_clientNetworkInterface)->IsEncrypted());

        EXPECT_TRUE(testServer.m_serverNetworkInterface->StopListening());
        EXPECT_FALSE(testServer.m_serverNetworkInterface->StopListening());
        EXPECT_FALSE(dynamic_cast<UdpNetworkInterface*>(testServer.m_serverNetworkInterface)->IsOpen());
    }

    TEST_F(UdpTransportTests, TestMultipleClients)
    {
        constexpr uint32_t NumTestClients = 50;
    
        TestUdpServer testServer;
        TestUdpClient testClient[NumTestClients];
    
        constexpr AZ::TimeMs TotalIterationTimeMs = AZ::TimeMs{ 5000 };
        const AZ::TimeMs startTimeMs = AZ::GetElapsedTimeMs();
        for (;;)
        {
            AZStd::this_thread::sleep_for(AZStd::chrono::milliseconds(25));
            m_networkingSystemComponent->OnSystemTick();
            bool timeExpired = (AZ::GetElapsedTimeMs() - startTimeMs > TotalIterationTimeMs);
            bool canTerminate = testServer.m_serverNetworkInterface->GetConnectionSet().GetConnectionCount() == NumTestClients;
            for (uint32_t i = 0; i < NumTestClients; ++i)
            {
                canTerminate &= testClient[i].m_clientNetworkInterface->GetConnectionSet().GetConnectionCount() == 1;
            }
            if (canTerminate || timeExpired)
            {
                break;
            }
        }
    
        EXPECT_EQ(testServer.m_serverNetworkInterface->GetConnectionSet().GetConnectionCount(), NumTestClients);
        for (uint32_t i = 0; i < NumTestClients; ++i)
        {
            EXPECT_EQ(testClient[i].m_clientNetworkInterface->GetConnectionSet().GetConnectionCount(), 1);
        }
    }

    TEST_F(UdpTransportTests, StopListeningWaitsForTheGoodbyeAck)
    {
        // Each end has its own reader thread, so the client can keep updating while the server waits in StopListening.
        // They live on the heap: their receive buffers overflow the stack.
        AZStd::unique_ptr<UdpReaderThread> serverReaderThread = AZStd::make_unique<UdpReaderThread>();
        AZStd::unique_ptr<UdpReaderThread> clientReaderThread = AZStd::make_unique<UdpReaderThread>();
        UdpReaderThread& serverReader = *serverReaderThread;
        UdpReaderThread& clientReader = *clientReaderThread;
        UdpHeartbeatThread heartbeatThread;
        TestUdpConnectionListener serverListener;
        TestUdpConnectionListener clientListener;
        UdpNetworkInterface server(AZ::Name(AZStd::string_view("GoodbyeServer")), serverListener, TrustZone::ExternalClientToServer, serverReader, heartbeatThread);
        UdpNetworkInterface client(AZ::Name(AZStd::string_view("GoodbyeClient")), clientListener, TrustZone::ExternalClientToServer, clientReader, heartbeatThread);
        server.Listen(12346);
        client.Connect(IpAddress(127, 0, 0, 1, 12346));
        auto updateClient = [&clientReader, &client]() { clientReader.SwapBuffers(); client.Update(); };
        auto clientConnected = [&client]()
        {
            bool connected = false;
            client.GetConnectionSet().VisitConnections([&connected](IConnection& connection) { connected = connection.GetConnectionState() == ConnectionState::Connected; });
            return connected;
        };
        for (int32_t tick = 0; tick < 200 && !(clientConnected() && server.GetConnectionSet().GetConnectionCount() == 1); ++tick)
        {
            AZStd::this_thread::sleep_for(AZStd::chrono::milliseconds(10));
            serverReader.SwapBuffers();
            server.Update();
            updateClient();
        }
        ASSERT_EQ(server.GetConnectionSet().GetConnectionCount(), 1);

        AZStd::atomic_bool stop{ false };
        AZStd::thread clientThread([&stop, &updateClient]()
        {
            while (!stop)
            {
                updateClient();
                AZStd::this_thread::sleep_for(AZStd::chrono::milliseconds(1));
            }
        });
        server.GetConnectionSet().VisitConnections([](IConnection& connection) { connection.Disconnect(DisconnectReason::TerminatedByServer, TerminationEndpoint::Local); });
        EXPECT_TRUE(server.StopListening());
        stop = true;
        clientThread.join();

        // The server deletes its connection only once the goodbye is acked (an unacked one stays), then closes the socket
        EXPECT_EQ(server.GetConnectionSet().GetConnectionCount(), 0);
        EXPECT_FALSE(server.IsOpen());
        EXPECT_EQ(client.GetConnectionSet().GetConnectionCount(), 0);
    }
}
