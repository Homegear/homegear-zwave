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

#ifndef SSLHELPER_H
#define SSLHELPER_H

#include <cstdint>

#include "../../config.h"

#ifdef HAS_ZIP

#include <vector>
#include <mutex>
#include <thread>
#include <atomic>

#include <openssl/ssl.h>
#include <openssl/bio.h>
#include <openssl/err.h>
#include <openssl/rand.h>

#include <mutex>

#define COOKIE_SECRET_LENGTH 16
#define MAXPSK 64


#include <vector>

class ZIPConnection;

class SSLHelper
{
private:
    SSLHelper(const SSLHelper&) = delete;
    SSLHelper& operator=(const SSLHelper&) = delete;

public:
    SSLHelper();
    virtual ~SSLHelper();


    void SetConnection(ZIPConnection *conn);
    ZIPConnection *GetConnection();
    static ZIPConnection *GetConnection(SSL* ssl);

    SSL *ssl;
    std::vector<unsigned char> psk;
    int self_pipe[2];

    void SetClientContext();
    static SSL_CTX* SetListenerContext();
    void SetListenerBIO(SSL_CTX *ctx, ZIPConnection *connection, ZIPConnection* client_connection);

    int Handshake(int fd, struct sockaddr_storage *ss);
    int Accept(int fd, struct sockaddr_storage *ss);
    int Listen(struct sockaddr_storage *ss);
    int IsInitFinished();
    int GetShutdown();
    void SetTimeout(timeval* timeout);
    int Read(void *buf, int num);
    int GetError(int len);
    long int IsTimeout();
    int WaitForIncoming(int fd, int mseconds = 100);
    void Poke();

    void CleanSSL();

    static int GenerateCookie(SSL *ssl, unsigned char *cookie, unsigned int *cookie_len);
    static int VerifyCookie(SSL *ssl, unsigned char *cookie, unsigned int cookie_len);

    static unsigned int PSKServerCallback(SSL *ssl, const char *identity, unsigned char *psk, unsigned int max_psk_len);
    static unsigned int PSKClientCallback(SSL *ssl, const char *hint, char *identity, unsigned int max_identity_len, unsigned char *psk, unsigned int max_psk_len);

    static void SendDTLS(ZIPConnection *connection, const uint8_t *data, uint16_t datalen);

    static unsigned long int ThreadIdFunction();

    static int DTLSVerifyCallback(int ok, X509_STORE_CTX *ctx);

protected:
    static void LockingFunction(int mode, int n, const char *file, int line);

private:
    static int userDataIndex;

    static bool cookieInitialized;
    static unsigned char cookie_secret[COOKIE_SECRET_LENGTH];

    static std::atomic_int referenceCount;

    static std::vector<std::mutex> mutexes;
    static char pInfoIndexName[];

    static std::mutex mtx;
};

#endif // SSLHELPER_H

#endif // HAS_ZIP

