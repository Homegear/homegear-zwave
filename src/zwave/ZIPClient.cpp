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

#include "ZIPClient.h"

#ifdef HAS_ZIP

#include "ZIPConnection.h"
#include "DecodedPacket.h"
#include "ZWAVECmdClasses.h"

#include "../GD.h"
#include "../PhysicalInterfaces/IZWaveInterface.h"

#include <iostream>
#include <iomanip>

ZIPClient::ZIPClient()
    :  _disposed(false), interface(nullptr), notificationsObserver(nullptr), transmissionObserver(nullptr),
       savedPort(DTLS_PORT), saveNetworkManagement(false)
{
    //ctor
}

ZIPClient::~ZIPClient()
{
    _disposed = true;

    //std::lock_guard<std::mutex> mutex_lock(connMutex);

    StopNoLock();
}

void ZIPClient::Recv(uint32_t addr, uint8_t epid, std::vector<uint8_t>& data, int offset)
{
    if (_disposed) return;

    if(ZWave::GD::bl->debugLevel >= 4)
    {
        ZWave::GD::out.printInfo(std::string("Client: Received Command Packet, length: ") + std::to_string(data.size()) + " bytes:");
        ZWave::GD::out.printBinary(data);
    }

    if (networkManagement) networkManagement->ParseInclusionPacket(data.data() + offset, data.size() - offset);

    if (notificationsObserver) notificationsObserver->Recv(addr, epid, data, offset);

    if (interface) interface->processPacket(addr, epid, data, offset);
}


void ZIPClient::Done(uint32_t addr, uint8_t epid, TransmissionStatusCode status)
{
    if (_disposed) return;
    else if(ZWave::GD::bl->debugLevel >= 4)
    {
        if (TransmissionStatusCode::TRANSMIT_OK == status) ZWave::GD::out.printInfo("Transmit done: Transmit status ok");
        else if (TransmissionStatusCode::TRANSMIT_TIMEOUT == status) ZWave::GD::out.printInfo("Transmit done: Transmit status timeout");
        else if (TransmissionStatusCode::WAIT_REPORT_TIMEOUT == status) ZWave::GD::out.printInfo("Transmit done: Report not received back");
        else if (TransmissionStatusCode::QUEUE_FULL == status) ZWave::GD::out.printInfo("Transmit done: The transmitted packet was either rejected because the queue was full, it was queued or the gateway queue is disabled.");
        else ZWave::GD::out.printInfo("Transmit done: Transmit status not ok");
    }

    if (transmissionObserver)
    {
        std::thread([this, addr, epid, status]()
        {
            if (transmissionObserver) transmissionObserver->Done(addr, epid, status);
        }).detach();
    }
}

bool ZIPClient::AlreadyConnected(const char* address, int port, const unsigned char* psk, int psk_len)
{
    //std::unique_lock<std::mutex> lck(connMutex);

    std::shared_ptr<ZIPConnection> conn = connection;

    if (conn && conn->is_running)
    {
        if (savedAddress == address && savedPort == port && savedPsk.size() == (unsigned int)psk_len)
        {
            bool match = true;
            for (unsigned int i = 0; i < (unsigned int)psk_len; ++i)
            {
                if (psk[i] != savedPsk[i])
                {
                    match = false;
                    break;
                }
            }

            if (match) return true;
        }
    }

    return false;
}

bool ZIPClient::AlreadyConnected(uint32_t addr)
{
    //std::unique_lock<std::mutex> lck(connMutex);

    std::shared_ptr<ZIPConnection> conn = connection;

    if (conn && conn->is_running && conn->remote_addr.s4.sin_addr.s_addr == addr)
        return true;

    return false;
}

bool ZIPClient::Restart(bool enable_management)
{
    if (_disposed) return false;

    std::shared_ptr<ZIPConnection> conn;

    {
        //std::lock_guard<std::mutex> mutex_lock(connMutex);

        StopNoLock();

        conn = std::make_shared<ZIPConnection>();

        conn->notificationsObserver = this;
        conn->transmissionObserver = this;
        conn->send = SSLHelper::SendDTLS;


        if (inet_pton(AF_INET, savedAddress.c_str(), &conn->remote_addr.s4.sin_addr) == 1)
        {
            conn->remote_addr.s4.sin_family = AF_INET;
#ifdef HAVE_SIN_LEN
            conn->remote_addr.s4.sin_len = sizeof(struct sockaddr_in);
#endif
            conn->remote_addr.s4.sin_port = htons(savedPort);
        }
        else if (inet_pton(AF_INET6, savedAddress.c_str(), &conn->remote_addr.s6.sin6_addr) == 1)
        {
            conn->remote_addr.s6.sin6_family = AF_INET6;
#ifdef HAVE_SIN6_LEN
            conn->remote_addr.s6.sin6_len = sizeof(struct sockaddr_in6);
#endif
            conn->remote_addr.s6.sin6_port = htons(savedPort);
            conn->remote_addr.s6.sin6_flowinfo = 0;
        }
        else return false;

        conn->local_addr.ss.ss_family = conn->remote_addr.ss.ss_family;


        conn->sslHelper.SetClientContext();

        conn->sslHelper.psk.resize(savedPsk.size());
        std::copy(savedPsk.begin(), savedPsk.end(), conn->sslHelper.psk.begin());

        connection = conn;
        Thread = std::thread(&ZIPConnection::ConnectionHandle, connection);
    }

    conn->WaitForHandshake();

    if (conn->is_running)
    {
        if (saveNetworkManagement || enable_management) EnableNetworkManagement();

        return true;
    }
    else Stop();

    return false;
}


bool ZIPClient::Start(const char* address, int port, const unsigned char* psk, int psk_len, bool enable_management)
{
    if (_disposed) return false;
    else if (AlreadyConnected(address, port, psk, psk_len))
    {
        if (enable_management && !saveNetworkManagement) EnableNetworkManagement();

        return true;
    }

    Stop();

    savedAddress = address;
    savedPsk.resize(psk_len);
    std::copy(psk, psk + psk_len, savedPsk.begin());
    savedPort = port;

    return Restart(enable_management);
}

void ZIPClient::Stop()
{
    //std::lock_guard<std::mutex> mutex_lock(connMutex);

    StopNoLock();
}

void ZIPClient::StopNoLock()
{
    networkManagement.reset();

    std::shared_ptr<ZIPConnection> conn = connection;

    if (conn)
    {
        conn->is_running = false;
        conn->m_waitForResponse = false;
        conn->sslHelper.Poke();
    }

    if (Thread.joinable())
    {
        if(ZWave::GD::bl->debugLevel >= 4) ZWave::GD::out.printInfo("Waiting for connection thread to finish...");
        try
        {
            Thread.join();
        }
        catch(...)
        {
        }
        if(ZWave::GD::bl->debugLevel >= 4) ZWave::GD::out.printInfo("Connection thread finished!");
    }

    connection.reset();
}


bool ZIPClient::IsStopped()
{
    //std::lock_guard<std::mutex> mutex_lock(connMutex);

    return IsStoppedNoLock();
}

bool ZIPClient::IsStoppedNoLock() const
{
    std::shared_ptr<ZIPConnection> conn = connection;

    return !conn || !conn->is_running;
}



void ZIPClient::SendCommandNoParam(uint8_t cmdClass, uint8_t cmd, uint8_t epid, bool waitResponse, bool keepAwake)
{
    if (_disposed) return;
    else if (IsStoppedNoLock()) Start(savedAddress.c_str(), savedPort, savedPsk.data(), savedPsk.size());

    if (!connection) return;

    connection->SendCommandNoParam(cmdClass, cmd, epid, waitResponse, keepAwake);
}

void ZIPClient::SendCommandOneParam(uint8_t cmdClass, uint8_t cmd, uint8_t param, uint8_t epid, bool waitResponse, bool keepAwake)
{
    if (_disposed) return;
    else if (IsStoppedNoLock()) Start(savedAddress.c_str(), savedPort, savedPsk.data(), savedPsk.size());

    if (!connection) return;

    connection->SendCommandOneParam(cmdClass, cmd, param, epid, waitResponse, keepAwake);
}

void ZIPClient::SendCommandParams(uint8_t cmdClass, uint8_t cmd, const std::vector<uint8_t>& params, uint8_t epid, bool waitResponse, bool keepAwake)
{
    if (_disposed) return;
    else if (IsStoppedNoLock()) Start(savedAddress.c_str(), savedPort, savedPsk.data(), savedPsk.size());

    if (!connection) return;

    connection->SendCommandParams(cmdClass, cmd, params, epid, waitResponse, keepAwake);
}

void ZIPClient::SendPacket(const std::vector<uint8_t>& packet, uint8_t epid, bool waitResponse, bool keepAwake)
{
    if (_disposed) return;
    else if (IsStoppedNoLock()) Start(savedAddress.c_str(), savedPort, savedPsk.data(), savedPsk.size());

    if (!connection) return;

    if(ZWave::GD::bl->debugLevel >= 4) ZWave::GD::out.printInfo("Client: Sending packet async: " + BaseLib::HelperFunctions::getHexString(packet));

    connection->SendAsync(packet.data(), packet.size(), epid, waitResponse, keepAwake);
}

void ZIPClient::EnableNetworkManagement()
{
    if (_disposed || !connection || networkManagement) return;

    saveNetworkManagement = true;

    // std::make_unique is available since C++14, so use new for now
    networkManagement.reset(new NetworkManagement(connection));

    if(ZWave::GD::bl->debugLevel >= 4) ZWave::GD::out.printInfo("Client: Network Management enabled");
}

#endif
