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

#include "ZIPServer.h"

#ifdef HAS_ZIP

#include "DecodedPacket.h"
#include "ZWAVECmdClasses.h"

#include "../GD.h"

ZIPServer::ZIPServer()
    : interface(nullptr), stopThread(false), port(41230), clientsNum(0)
{
    //ctor
}

ZIPServer::~ZIPServer()
{
    Stop();
}

void ZIPServer::Recv(uint32_t addr, uint8_t epid, std::vector<uint8_t>& data, int offset)
{
    if(ZWave::GD::bl->debugLevel >= 4)
    {
        ZWave::GD::out.printInfo(std::string("Listener: Received Command Packet, length: ") + std::to_string(data.size()) + " bytes:");
        ZWave::GD::out.printBinary(data);
    }

    if (interface) interface->processPacket(addr, epid, data, offset);
}

bool ZIPServer::Start(const char* server_address, int prt, const unsigned char* passedPsk, int psk_len)
{
    Stop();

    psk.resize(psk_len);
    std::copy(passedPsk, passedPsk + psk_len, psk.begin());

    if (server_address) address = server_address;
    else address = "";

    port = prt;

    Thread = std::thread([this]()
    {

        if(ZWave::GD::bl->debugLevel >= 4)
        {
            if (address.size()) ZWave::GD::out.printInfo(std::string("Listener: Starting listening on address: ") + address + " and port: " + std::to_string(port));
            else ZWave::GD::out.printInfo(std::string("Listener: Starting listening on default address on port: ") + std::to_string(port));
        }

        ZIPConnection *connection = new ZIPConnection();
        connection->sslHelper.psk = psk;

        connection->is_client = false;
        connection->notificationsObserver = this;


        SSL_CTX *ctx;

        const int on = 1, off = 0;

        memset(&connection->local_addr, 0, sizeof(struct sockaddr_storage));

        if (address.length() == 0)
        {
            connection->local_addr.s6.sin6_family = AF_INET6;
#ifdef HAVE_SIN6_LEN
            connection->local_addr.s6.sin6_len = sizeof(struct sockaddr_in6);
#endif
            connection->local_addr.s6.sin6_addr = in6addr_any;
            connection->local_addr.s6.sin6_port = htons(port);
            connection->local_addr.s6.sin6_flowinfo = 0;

            // better use ipv4 for now
            connection->local_addr.s4.sin_addr.s_addr = INADDR_ANY;
            connection->local_addr.s4.sin_family = AF_INET;
            connection->local_addr.s4.sin_port = htons(port);
        }
        else
        {
            if (inet_pton(AF_INET, address.c_str(), &connection->local_addr.s4.sin_addr) == 1)
            {
                connection->local_addr.s4.sin_family = AF_INET;
#ifdef HAVE_SIN_LEN
                local_addr.s4.sin_len = sizeof(struct sockaddr_in);
#endif
                connection->local_addr.s4.sin_port = htons(port);
            }
            else if (inet_pton(AF_INET6, address.c_str(), &connection->local_addr.s6.sin6_addr) == 1)
            {
                connection->local_addr.s6.sin6_family = AF_INET6;
                connection->local_addr.s6.sin6_flowinfo = 0;
#ifdef HAVE_SIN6_LEN
                connection->local_addr.s6.sin6_len = sizeof(struct sockaddr_in6);
#endif
                connection->local_addr.s6.sin6_port = htons(port);
            }
            else
            {
                connection->Cleanup();

                return;
            }
        }

        ctx = SSLHelper::SetListenerContext();

        connection->fd = socket(connection->local_addr.ss.ss_family == AF_INET ? PF_INET : PF_INET6, SOCK_DGRAM, 0);
        if (connection->fd < 0)
        {
            ZWave::GD::out.printCritical(std::string("Listener: socket creation error:") + std::strerror(errno));
            connection->Cleanup();

            return;
        }

        setsockopt(connection->fd, SOL_SOCKET, SO_REUSEADDR, (const void *)&on, (socklen_t)sizeof(on));
#ifdef SO_REUSEPORT
        setsockopt(connection->fd, SOL_SOCKET, SO_REUSEPORT, (const void *)&on, (socklen_t)sizeof(on));
#endif

        if (connection->local_addr.ss.ss_family == AF_INET)
        {
            bind(connection->fd, (const struct sockaddr *)&connection->local_addr, sizeof(struct sockaddr_in));
        }
        else
        {
            setsockopt(connection->fd, IPPROTO_IPV6, IPV6_V6ONLY, (char *)&off, sizeof(off));
            bind(connection->fd, (const struct sockaddr *)&connection->local_addr, sizeof(struct sockaddr_in6));
        }

        connection->timeout = 5;
        connection->is_running = true;

        while (!stopThread)
        {
            ZIPConnection *client_connection = new ZIPConnection();
            client_connection->timeout = 5;
            client_connection->is_client = false;
            client_connection->is_running = true;
            client_connection->sslHelper.psk = connection->sslHelper.psk;

            client_connection->notificationsObserver = this;

            connection->remote_addr.ss.ss_family = connection->local_addr.ss.ss_family;

            // Create BIO
            client_connection->sslHelper.SetListenerBIO(ctx, connection, client_connection);

            client_connection->send = SSLHelper::SendDTLS;

            memcpy(&client_connection->local_addr, &connection->local_addr, sizeof(struct sockaddr_storage));

            while (client_connection->sslHelper.Listen(&client_connection->remote_addr.ss) <= 0)
            {
                //char buf[1024];
                //ZWave::GD::out.printCritical(std::string("SSL: error: ") + ERR_error_string(ERR_get_error(), buf) + " " + SSL_state_string_long(client_connection->sslHelper.ssl));

                //fprintf(stderr, "DTLSv1_listen\n");
                if (stopThread)
                {
                    client_connection->Cleanup();
                    client_connection = nullptr;
                    break;
                }
            }

            if (nullptr == client_connection) break;

            if(ZWave::GD::bl->debugLevel >= 4) ZWave::GD::out.printInfo("Listener: received an incomming connection, starting a thread...");

            std::thread clientThread(&ZIPConnection::ConnectionHandle, client_connection);
            clientThread.detach();
        }

        if(ZWave::GD::bl->debugLevel >= 4) ZWave::GD::out.printInfo("Listener: Stopping listener thread...");

        WaitForClientThreads();

        connection->Cleanup();
        connection = nullptr;
    });

    return true;
}

void ZIPServer::Stop()
{
    stopThread = true;
    if (Thread.joinable()) Thread.join();
    stopThread = false;
    if(ZWave::GD::bl->debugLevel >= 4) ZWave::GD::out.printInfo("Listener: Listener thread stopped");
}


void ZIPServer::WaitForClientThreads()
{
    auto when = std::chrono::steady_clock::now() + std::chrono::milliseconds(10000);
    std::unique_lock<std::mutex> lk(clientsMutex);
//  condClients.wait_for(lk, std::chrono::milliseconds(10000), [this] { return clientsNum <= 0; });
    for(;;)
    {
        if (condClients.wait_until(lk, when) == std::cv_status::timeout)
        {
            return clientsNum <= 0;
        }
        else if (clientsNum <= 0)
        {
            return true;
        }
        // else it's spurious, ignore it
    }
}

#endif
