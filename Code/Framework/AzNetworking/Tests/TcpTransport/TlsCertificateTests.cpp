/*
 * Copyright (c) Contributors to the Open 3D Engine Project.
 * For complete copyright and license terms please see the LICENSE at the root of this distribution.
 *
 * SPDX-License-Identifier: Apache-2.0 OR MIT
 *
 */

#include <AzNetworking/Utilities/EncryptionCommon.h>

#if AZ_TRAIT_USE_OPENSSL

#include <AzCore/Console/Console.h>
#include <AzCore/UnitTest/TestTypes.h>
#include <AzCore/std/smart_ptr/unique_ptr.h>
#include <AzFramework/IO/LocalFileIO.h>
#include <AzNetworking/AutoGen/CorePackets.AutoPackets.h>
#include <AzNetworking/Serialization/NetworkInputSerializer.h>
#include <AzNetworking/UdpTransport/DtlsSocket.h>
#include <AzNetworking/UdpTransport/UdpPacketTracker.h>
#include <AzNetworking/Utilities/NetworkCommon.h>
#include <AzTest/Utils.h>

#include <openssl/asn1.h>
#include <openssl/err.h>
#include <openssl/evp.h>
#include <openssl/pem.h>
#include <openssl/ssl.h>
#include <openssl/x509.h>

namespace UnitTest
{
    class TlsCertificateTests
        : public LeakDetectionFixture
    {
    public:
        void SetUp() override
        {
            m_console.LinkDeferredFunctors(AZ::ConsoleFunctorBase::GetDeferredHead());
            AZ::Interface<AZ::IConsole>::Register(&m_console);
            if (!AZ::IO::FileIOBase::GetInstance())
            {
                AZ::IO::FileIOBase::SetInstance(&m_fileIO);
            }
            const auto pathResult = m_console.GetCvarValue("net_SslExternalCertificateFile", m_originalCertificatePath);
            // The console reports an empty default path as TypeNotConvertible.
            ASSERT_TRUE(pathResult == AZ::GetValueResult::Success || pathResult == AZ::GetValueResult::TypeNotConvertible);
            ASSERT_TRUE(AzNetworking::EncryptionLayerInit());
        }

        void TearDown() override
        {
            AzNetworking::EncryptionLayerShutdown();
            m_console.PerformCommand("net_SslExternalCertificateFile", { m_originalCertificatePath.c_str() });
            if (AZ::IO::FileIOBase::GetInstance() == &m_fileIO)
            {
                AZ::IO::FileIOBase::SetInstance(nullptr);
            }
            AZ::Interface<AZ::IConsole>::Unregister(&m_console);
        }

    protected:
        void WriteCertificate(EVP_PKEY* key, X509* certificate, long notBefore, long notAfter, bool malformedExpiry = false)
        {
            ASSERT_EQ(X509_set_version(certificate, X509_VERSION_3), 1);
            ASSERT_EQ(ASN1_INTEGER_set(X509_get_serialNumber(certificate), 1), 1);
            const AZStd::unique_ptr<X509_NAME, decltype(&X509_NAME_free)> subject(X509_NAME_new(), X509_NAME_free);
            ASSERT_NE(subject.get(), nullptr);
            const unsigned char commonName[] = "AzNetworking Test";
            ASSERT_EQ(X509_NAME_add_entry_by_txt(subject.get(), "CN", MBSTRING_ASC, commonName, -1, -1, 0), 1);
            ASSERT_EQ(X509_set_subject_name(certificate, subject.get()), 1);
            ASSERT_EQ(X509_set_issuer_name(certificate, subject.get()), 1);
            ASSERT_NE(X509_gmtime_adj(X509_getm_notBefore(certificate), notBefore), nullptr);
            ASSERT_NE(X509_gmtime_adj(X509_getm_notAfter(certificate), notAfter), nullptr);
            if (malformedExpiry)
            {
                ASSERT_EQ(ASN1_STRING_set1_string(X509_getm_notAfter(certificate), "20991301000000Z"), 1);
            }
            ASSERT_EQ(X509_set_pubkey(certificate, key), 1);
            ASSERT_GT(X509_sign(certificate, key, EVP_sha256()), 0);

            const auto path = m_tempDirectory.Resolve("certificate.pem");
            ASSERT_TRUE(m_console.PerformCommand("net_SslExternalCertificateFile", { path.c_str() }));
            const AZStd::unique_ptr<BIO, decltype(&BIO_free)> file(BIO_new_file(path.c_str(), "wb"), BIO_free);
            ASSERT_NE(file.get(), nullptr);
            ASSERT_EQ(PEM_write_bio_X509(file.get(), certificate), 1);
        }

        AZ::Console m_console;
        AZ::IO::LocalFileIO m_fileIO;
        AZ::Test::ScopedAutoTempDirectory m_tempDirectory;
        AZ::CVarFixedString m_originalCertificatePath;
    };

    TEST_F(TlsCertificateTests, HandshakeEnforcesCertificateValidity)
    {
        constexpr long SecondsPerDay = 86400;
        struct TestCase
        {
            const char* m_name;
            long m_notBefore;
            long m_notAfter;
            long m_expectedError;
        };
        const TestCase cases[] = {
            { "valid", -SecondsPerDay, SecondsPerDay, X509_V_OK },
            { "expired", -2 * SecondsPerDay, -SecondsPerDay, X509_V_ERR_CERT_HAS_EXPIRED },
            { "not yet valid", SecondsPerDay, 2 * SecondsPerDay, X509_V_ERR_CERT_NOT_YET_VALID },
            { "malformed expiry", -SecondsPerDay, SecondsPerDay, X509_V_ERR_ERROR_IN_CERT_NOT_AFTER_FIELD },
        };

        const AZStd::unique_ptr<EVP_PKEY, decltype(&EVP_PKEY_free)> key(
            EVP_PKEY_Q_keygen(nullptr, nullptr, "EC", "prime256v1"), EVP_PKEY_free);
        ASSERT_NE(key.get(), nullptr);

        for (const TestCase& testCase : cases)
        {
            SCOPED_TRACE(testCase.m_name);
            const AZStd::unique_ptr<X509, decltype(&X509_free)> certificate(X509_new(), X509_free);
            ASSERT_NE(certificate.get(), nullptr);
            ASSERT_NO_FATAL_FAILURE(WriteCertificate(
                key.get(), certificate.get(), testCase.m_notBefore, testCase.m_notAfter,
                testCase.m_expectedError == X509_V_ERR_ERROR_IN_CERT_NOT_AFTER_FIELD));

            const AZStd::unique_ptr<SSL_CTX, decltype(&SSL_CTX_free)> clientContext(
                AzNetworking::CreateSslContext(AzNetworking::SslContextType::TlsClient, AzNetworking::TrustZone::ExternalClientToServer),
                SSL_CTX_free);
            const AZStd::unique_ptr<SSL_CTX, decltype(&SSL_CTX_free)> serverContext(SSL_CTX_new(TLS_server_method()), SSL_CTX_free);
            ASSERT_NE(clientContext.get(), nullptr);
            ASSERT_NE(serverContext.get(), nullptr);
            ASSERT_EQ(SSL_CTX_use_certificate(serverContext.get(), certificate.get()), 1);
            ASSERT_EQ(SSL_CTX_use_PrivateKey(serverContext.get(), key.get()), 1);
            ASSERT_EQ(X509_STORE_add_cert(SSL_CTX_get_cert_store(clientContext.get()), certificate.get()), 1);
            // Make AzNetworking's callback responsible for checking the certificate time.
            ASSERT_EQ(X509_VERIFY_PARAM_set_flags(SSL_CTX_get0_param(clientContext.get()), X509_V_FLAG_NO_CHECK_TIME), 1);

            const AZStd::unique_ptr<SSL, decltype(&SSL_free)> client(SSL_new(clientContext.get()), SSL_free);
            const AZStd::unique_ptr<SSL, decltype(&SSL_free)> server(SSL_new(serverContext.get()), SSL_free);
            ASSERT_NE(client.get(), nullptr);
            ASSERT_NE(server.get(), nullptr);
            SSL_set_connect_state(client.get());
            SSL_set_accept_state(server.get());

            BIO* clientBio = nullptr;
            BIO* serverBio = nullptr;
            ASSERT_EQ(BIO_new_bio_pair(&clientBio, 0, &serverBio, 0), 1);
            SSL_set_bio(client.get(), clientBio, clientBio);
            SSL_set_bio(server.get(), serverBio, serverBio);

            ERR_clear_error();
            for (int attempt = 0; attempt < 8 && !SSL_is_init_finished(client.get()); ++attempt)
            {
                const int clientResult = SSL_do_handshake(client.get());
                const int clientError = SSL_get_error(client.get(), clientResult);
                if (clientError == SSL_ERROR_SSL)
                {
                    break;
                }
                ASSERT_TRUE(clientError == SSL_ERROR_NONE || clientError == SSL_ERROR_WANT_READ);
                const int serverResult = SSL_do_handshake(server.get());
                const int serverError = SSL_get_error(server.get(), serverResult);
                ASSERT_TRUE(serverError == SSL_ERROR_NONE || serverError == SSL_ERROR_WANT_READ);
            }

            EXPECT_EQ(SSL_get_verify_result(client.get()), testCase.m_expectedError);
            EXPECT_EQ(SSL_is_init_finished(client.get()) != 0, testCase.m_expectedError == X509_V_OK);
            EXPECT_EQ(SSL_is_init_finished(server.get()) != 0, testCase.m_expectedError == X509_V_OK);
            ERR_clear_error();
        }
    }

    TEST_F(TlsCertificateTests, DtlsClientHelloFitsInOneInitiateConnectionPacket)
    {
        using namespace AzNetworking;

        const AZStd::unique_ptr<EVP_PKEY, decltype(&EVP_PKEY_free)> key(
            EVP_PKEY_Q_keygen(nullptr, nullptr, "EC", "prime256v1"), EVP_PKEY_free);
        ASSERT_NE(key.get(), nullptr);
        const AZStd::unique_ptr<X509, decltype(&X509_free)> certificate(X509_new(), X509_free);
        ASSERT_NE(certificate.get(), nullptr);
        ASSERT_NO_FATAL_FAILURE(WriteCertificate(key.get(), certificate.get(), -3600, 3600));

        UdpPacketEncodingBuffer handshake;
        ASSERT_TRUE(SocketLayerInit());
        {
            DtlsSocket socket;
            const bool opened = socket.Open(0, UdpSocket::CanAcceptConnections::False, TrustZone::ExternalClientToServer);
            EXPECT_TRUE(opened);
            if (opened)
            {
                DtlsEndpoint endpoint;
                const auto result = socket.ConnectDtlsEndpoint(endpoint, IpAddress(127, 0, 0, 1, 12345), handshake);
                EXPECT_EQ(result, DtlsEndpoint::ConnectResult::Pending);
            }
        }
        EXPECT_TRUE(SocketLayerShutdown());
        ASSERT_GT(handshake.GetSize(), 0u);

        CorePackets::InitiateConnectionPacket packet;
        packet.SetHandshakeBuffer(handshake);
        UdpPacketTracker tracker;
        UdpPacketHeader header(tracker, packet.GetPacketType(), SequenceId{ 0 });
        uint8_t buffer[MaxPacketSize];
        NetworkInputSerializer writer(buffer, sizeof(buffer));
        ISerializer& serializer = writer;
        ASSERT_TRUE(header.SerializePacketFlags(serializer));
        ASSERT_TRUE(serializer.Serialize(header, "Header"));
        ASSERT_TRUE(serializer.Serialize(packet, "Payload"));

        uint32_t overhead = 0;
        ASSERT_EQ(m_console.GetCvarValue("net_SslInflationOverhead", overhead), AZ::GetValueResult::Success);
        EXPECT_LE(writer.GetSize() + overhead, MaxUdpTransmissionUnit);
    }
}

#endif
