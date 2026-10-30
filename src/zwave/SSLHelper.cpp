/* Copyright 2013-2019 Homegear GmbH
 *
 * Homegear is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * Homegear is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with Homegear.  If not, see <http://www.gnu.org/licenses/>.
 *
 * In addition, as a special exception, the copyright holders give
 * permission to link the code of portions of this program with the
 * OpenSSL library under certain conditions as described in each
 * individual source file, and distribute linked combinations
 * including the two.
 * You must obey the GNU General Public License in all respects
 * for all of the code used other than OpenSSL.  If you modify
 * file(s) with this exception, you may extend this exception to your
 * version of the file(s), but you are not obligated to do so.  If you
 * do not wish to do so, delete this exception statement from your
 * version.  If you delete this exception statement from all source
 * files in the program, then also delete it here.
 */

#include "SSLHelper.h"

#ifdef HAS_ZIP

#include <stdio.h>
#include <unistd.h>
#include <stdlib.h>
#include <string.h>

#include <signal.h>

#include <algorithm>


#include "ZIPConnection.h"

#include "../GD.h"



std::vector<std::mutex> SSLHelper::mutexes(0);
char SSLHelper::pInfoIndexName[] = "pinfo index";
int SSLHelper::userDataIndex = -1;
std::atomic_int SSLHelper::referenceCount(0);
bool SSLHelper::cookieInitialized = false;
unsigned char SSLHelper::cookie_secret[COOKIE_SECRET_LENGTH];
std::mutex SSLHelper::mtx;


SSLHelper::SSLHelper()
    : ssl(nullptr), psk(MAXPSK, '\0')
{
    self_pipe[0] = self_pipe[1] = 0;

    std::lock_guard<std::mutex> mutex_lock(mtx);

    if (userDataIndex == -1)
    {
        std::vector<std::mutex> allocmutexes(CRYPTO_num_locks());
        SSLHelper::mutexes.swap(allocmutexes);

        SSL_library_init();

        CRYPTO_set_id_callback(ThreadIdFunction);
        CRYPTO_set_locking_callback(LockingFunction);

        SSL_load_error_strings();
        ERR_load_BIO_strings();
        OpenSSL_add_ssl_algorithms();

        userDataIndex = SSL_get_ex_new_index(0, pInfoIndexName, NULL, NULL, NULL);
    }

    ++referenceCount;
}

SSLHelper::~SSLHelper()
{
    CleanSSL();

    std::lock_guard<std::mutex> mutex_lock(mtx);

    if (--referenceCount == 0)
    {
        CRYPTO_set_id_callback(NULL);
        CRYPTO_set_locking_callback(NULL);

        ERR_free_strings();

        userDataIndex = -1;
    }
}

void SSLHelper::CleanSSL()
{
    if (ssl)
    {
        SSL_shutdown(ssl);
        SSL_free(ssl);
        ssl = nullptr;
    }
}


void SSLHelper::SetConnection(ZIPConnection *conn)
{
    SSL_set_ex_data(ssl, userDataIndex, conn);
}

ZIPConnection *SSLHelper::GetConnection(SSL *ssl)
{
    return (ZIPConnection*)SSL_get_ex_data(ssl, userDataIndex);
}


ZIPConnection *SSLHelper::GetConnection()
{
    return GetConnection(ssl);
}

void SSLHelper::SetClientContext()
{
    SSL_CTX *ctx = SSL_CTX_new(DTLSv1_client_method());
    SSL_CTX_set_cipher_list(ctx, "PSK");

    SSL_CTX_set_psk_client_callback(ctx, PSKClientCallback);

    SSL_CTX_set_verify_depth(ctx, 2);
    SSL_CTX_set_read_ahead(ctx, 1);

    if (ssl) CleanSSL();

    ssl = SSL_new(ctx);
}


SSL_CTX* SSLHelper::SetListenerContext()
{
    SSL_CTX *ctx = SSL_CTX_new(DTLSv1_server_method());
    // We accept all ciphers, including NULL.
    // Not recommended beyond testing and debugging

    SSL_CTX_set_cipher_list(ctx, "PSK");

    //Setup PSK callback
    SSL_CTX_set_psk_server_callback(ctx, PSKServerCallback);

    // Client has to authenticate
    SSL_CTX_set_verify(ctx, SSL_VERIFY_PEER | SSL_VERIFY_CLIENT_ONCE, DTLSVerifyCallback);
    SSL_CTX_set_read_ahead(ctx, 1);
    SSL_CTX_set_cookie_generate_cb(ctx, GenerateCookie);
    SSL_CTX_set_cookie_verify_cb(ctx, VerifyCookie);

    return ctx;
}

void SSLHelper::SetListenerBIO(SSL_CTX *ctx, ZIPConnection *connection, ZIPConnection* client_connection)
{
    timeval timeout;
    timeout.tv_sec = client_connection->timeout;
    timeout.tv_usec = 0;

    // Create BIO
    BIO *bio = BIO_new_dgram(connection->fd, BIO_NOCLOSE);
    BIO_ctrl(bio, BIO_CTRL_DGRAM_SET_RECV_TIMEOUT, 0, &timeout);

    if (ssl) CleanSSL();
    ssl = SSL_new(ctx);

    SetConnection(client_connection);

    SSL_set_bio(ssl, bio, bio);
    SSL_set_options(ssl, SSL_OP_COOKIE_EXCHANGE);

    ssl->d1->listen = 1;
}


int SSLHelper::Handshake(int fd, struct sockaddr_storage *ss)
{
    if (!ssl) return -1;

    timeval timeout;
    timeout.tv_sec = 2;
    timeout.tv_usec = 0;

    BIO *sbio = BIO_new_dgram(fd, BIO_NOCLOSE);
    BIO_ctrl_set_connected(sbio, 1, ss);
    BIO_ctrl(sbio, BIO_CTRL_DGRAM_SET_SEND_TIMEOUT, 0, &timeout);
    BIO_ctrl(sbio, BIO_CTRL_DGRAM_SET_RECV_TIMEOUT, 0, &timeout);

    BIO_ctrl(sbio, BIO_CTRL_DGRAM_MTU_DISCOVER, 0, NULL);

    SSL_set_bio(ssl, sbio, sbio);
    SSL_set_connect_state(ssl);

    return SSL_do_handshake(ssl);
}


int SSLHelper::Accept(int fd, struct sockaddr_storage *ss)
{
    if (!ssl) return -1;

    int ret;

    BIO_set_fd(SSL_get_rbio(ssl), fd, BIO_NOCLOSE);
    BIO_ctrl(SSL_get_rbio(ssl), BIO_CTRL_DGRAM_SET_CONNECTED, 0, ss);

    do
    {
        ret = SSL_accept(ssl);
    }
    while (ret == 0);

    return ret;
}

int SSLHelper::Listen(struct sockaddr_storage *ss)
{
    if (!ssl) return -1;

    return DTLSv1_listen(ssl, ss);
}


void SSLHelper::LockingFunction(int mode, int n, const char *file, int line)
{
    if (mode & CRYPTO_LOCK)
        mutexes[n].lock();
    else
        mutexes[n].unlock();
}

unsigned long int SSLHelper::ThreadIdFunction()
{
    static_assert(sizeof(std::thread::id)==sizeof(uint64_t),"size of thread::id is not equal with the size of unsigned long");

    std::thread::id this_id = std::this_thread::get_id();

    return *(unsigned long int*)&this_id;
}

int SSLHelper::GenerateCookie(SSL *ssl, unsigned char *cookie, unsigned int *cookie_len)
{
    unsigned char *buffer, result[EVP_MAX_MD_SIZE];
    unsigned int length = 0, resultlength;

    union
    {
        struct sockaddr_storage ss;
        struct sockaddr_in6 s6;
        struct sockaddr_in s4;
    } peer;

    /* Initialize a random secret */
    if (!cookieInitialized)
    {
        if (!RAND_bytes(cookie_secret, COOKIE_SECRET_LENGTH))
        {
            ZWave::GD::out.printCritical("SSL: Error setting random cookie secret");
            return 0;
        }
        cookieInitialized = true;
    }

    /* Read peer information */
    (void)BIO_dgram_get_peer(SSL_get_rbio(ssl), &peer);

    /* Create buffer with peer's address and port */
    length = 0;
    switch (peer.ss.ss_family)
    {
    case AF_INET:
        length += sizeof(in_addr);
        break;
    case AF_INET6:
        length += sizeof(in6_addr);
        break;
    default:
        OPENSSL_assert(0);
        break;
    }

    length += sizeof(in_port_t);
    buffer = (unsigned char *)OPENSSL_malloc(length);

    if (buffer == NULL)
    {
        ZWave::GD::out.printCritical("SSL: out of memory");
        return 0;
    }

    switch (peer.ss.ss_family)
    {
    case AF_INET:
        memcpy(buffer, &peer.s4.sin_port, sizeof(in_port_t));
        memcpy(buffer + sizeof(peer.s4.sin_port), &peer.s4.sin_addr, sizeof(in_addr));
        break;
    case AF_INET6:
        memcpy(buffer, &peer.s6.sin6_port, sizeof(in_port_t));
        memcpy(buffer + sizeof(in_port_t), &peer.s6.sin6_addr, sizeof(in6_addr));
        break;
    default:
        OPENSSL_assert(0);
        break;
    }

    /* Calculate HMAC of buffer using the secret */
    HMAC(EVP_sha1(), (const void *)cookie_secret, COOKIE_SECRET_LENGTH, (const unsigned char *)buffer, length, result, &resultlength);
    OPENSSL_free(buffer);

    memcpy(cookie, result, resultlength);
    *cookie_len = resultlength;

    return 1;
}

int SSLHelper::VerifyCookie(SSL *ssl, unsigned char *cookie, unsigned int cookie_len)
{
    unsigned char *buffer, result[EVP_MAX_MD_SIZE];
    unsigned int length = 0, resultlength;
    union
    {
        struct sockaddr_storage ss;
        struct sockaddr_in6 s6;
        struct sockaddr_in s4;
    } peer;

    /* If secret isn't initialized yet, the cookie can't be valid */
    if (!cookieInitialized) return 0;

    /* Read peer information */
    (void)BIO_dgram_get_peer(SSL_get_rbio(ssl), &peer);

    /* Create buffer with peer's address and port */
    length = 0;
    switch (peer.ss.ss_family)
    {
    case AF_INET:
        length += sizeof(in_addr);
        break;
    case AF_INET6:
        length += sizeof(in6_addr);
        break;
    default:
        OPENSSL_assert(0);
        break;
    }
    length += sizeof(in_port_t);
    buffer = (unsigned char *)OPENSSL_malloc(length);

    if (buffer == NULL)
    {
        ZWave::GD::out.printCritical("SSL: out of memory");
        return 0;
    }

    switch (peer.ss.ss_family)
    {
    case AF_INET:
        memcpy(buffer, &peer.s4.sin_port, sizeof(in_port_t));
        memcpy(buffer + sizeof(in_port_t), &peer.s4.sin_addr, sizeof(in_addr));
        break;
    case AF_INET6:
        memcpy(buffer, &peer.s6.sin6_port, sizeof(in_port_t));
        memcpy(buffer + sizeof(in_port_t), &peer.s6.sin6_addr, sizeof(in6_addr));
        break;
    default:
        OPENSSL_assert(0);
        break;
    }

    /* Calculate HMAC of buffer using the secret */
    HMAC(EVP_sha1(), (const void *)cookie_secret, COOKIE_SECRET_LENGTH, (const unsigned char *)buffer, length, result, &resultlength);
    OPENSSL_free(buffer);

    if (cookie_len == resultlength && memcmp(result, cookie, resultlength) == 0)
        return 1;

    return 0;
}


unsigned int SSLHelper::PSKServerCallback(SSL *ssl, const char *identity, unsigned char *psk, unsigned int max_psk_len)
{
    ZIPConnection *conn = GetConnection(ssl);

    unsigned int len = std::min<unsigned int>(conn->sslHelper.psk.size(), max_psk_len);
    memcpy(psk, conn->sslHelper.psk.data(), len);

    return len;
}

unsigned int SSLHelper::PSKClientCallback(SSL *ssl, const char *hint, char *identity, unsigned int max_identity_len, unsigned char *psk, unsigned int max_psk_len)
{
    strncpy(identity, "Client_identity", max_identity_len);

    ZIPConnection *conn = GetConnection(ssl);

    unsigned int len = std::min<unsigned int>(conn->sslHelper.psk.size(), max_psk_len);

    memcpy(psk, conn->sslHelper.psk.data(), len);

    return len;
}

int SSLHelper::DTLSVerifyCallback(int ok, X509_STORE_CTX *ctx)
{
    /* This function should ask the user
     * if he trusts the received certificate.
     * Here we always trust.
     */
    return 1;
}


void SSLHelper::SendDTLS(ZIPConnection *connection, const uint8_t *data, uint16_t datalen)
{
    char buf[1024];

    if (!connection || !connection->is_running || !connection->sslHelper.ssl) return;

    int len = SSL_write(connection->sslHelper.ssl, data, datalen);

    switch (SSL_get_error(connection->sslHelper.ssl, len))
    {
    case SSL_ERROR_NONE:
        if(ZWave::GD::bl->debugLevel >= 4) ZWave::GD::out.printInfo(std::string("SSL: Thread ") + std::to_string(ThreadIdFunction()) + " wrote " + std::to_string(len) + " bytes");
        break;
    case SSL_ERROR_WANT_WRITE:
        /* Can't write because of a renegotiation, so
         * we actually have to retry sending this message...
         */
        if(ZWave::GD::bl->debugLevel >= 4) ZWave::GD::out.printInfo("SSL: WANT write");
        break;
    case SSL_ERROR_WANT_READ:
        /* continue with reading */
        if(ZWave::GD::bl->debugLevel >= 4) ZWave::GD::out.printInfo("SSL: WANT read");
        break;

    case SSL_ERROR_WANT_CONNECT:
        if(ZWave::GD::bl->debugLevel >= 4) ZWave::GD::out.printInfo("SSL: WANT connect");
        break;
    case SSL_ERROR_WANT_ACCEPT:
        if(ZWave::GD::bl->debugLevel >= 4) ZWave::GD::out.printInfo("SSL: WANT accept");
        break;

    case SSL_ERROR_SYSCALL:
        if(ZWave::GD::bl->debugLevel >= 4) ZWave::GD::out.printInfo("SSL: socket write error.");
        connection->handle_socket_error();
        break;
    case SSL_ERROR_SSL:
        ZWave::GD::out.printCritical(std::string("SSL: write error: ") + ERR_error_string(ERR_get_error(), buf) + std::to_string(SSL_get_error(connection->sslHelper.ssl, len)));
        break;
    default:
        ZWave::GD::out.printCritical("SSL: Unexpected error while writing!");
        break;
    }
}

int SSLHelper::IsInitFinished()
{
    return SSL_is_init_finished(ssl);
}

int SSLHelper::GetShutdown()
{
    return SSL_get_shutdown(ssl);
}

void SSLHelper::SetTimeout(timeval* timeout)
{
    BIO_ctrl(SSL_get_rbio(ssl), BIO_CTRL_DGRAM_SET_RECV_TIMEOUT, 0, timeout);
}

int SSLHelper::Read(void *buf, int num)
{
    return SSL_read(ssl, buf, num);
}

int SSLHelper::GetError(int len)
{
    return SSL_get_error(ssl, len);
}


long int SSLHelper::IsTimeout()
{
    return BIO_ctrl(SSL_get_rbio(ssl), BIO_CTRL_DGRAM_GET_RECV_TIMER_EXP, 0, NULL);
}


int SSLHelper::WaitForIncoming(int fd, int mseconds)
{
    if (!self_pipe[0] || !fd) return 0;

    // Wait up to 5 seconds for incoming data before retrying.
    struct timeval timeout;
    timeout.tv_sec = 0;
    timeout.tv_usec = mseconds * 1000;

    // Create an 'fd_set' that has only the fd being used by OpenSSL and
    // a self-pipe used when signaling a shut down.
    fd_set fds;
    FD_ZERO(&fds);
    FD_SET(fd, &fds);
    FD_SET(self_pipe[0], &fds);

    int fdsel = (self_pipe[0] > fd ? self_pipe[0] : fd) + 1;

    return select(fdsel, &fds, NULL, NULL, &timeout);
}

void SSLHelper::Poke()
{
    static const char carr[] = { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 };
    // 'Poke' the self-pipe stored in pass_info to signal a shut down.
    if (self_pipe[0] && self_pipe[1]) write(self_pipe[1], carr, 10);
}

#endif // HAS_ZIP

