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

#ifndef ZIPCLIENT_H
#define ZIPCLIENT_H

#include <cstdint>

#include "../../config.h"

#ifdef HAS_ZIP

#include <atomic>
#include <thread>
#include <mutex>
#include <memory>

#include "ZIPConnection.h"
#include "NetworkManagement.h"


namespace ZWAVEXml
{
class ZWAVECmdClasses;
}

namespace ZWave
{
class IZWaveIPInterface;
}

class ZIPClient : public ZIPRecvNotified, ZIPTransmitNotified
{
private:
    ZIPClient(const ZIPClient&) = delete;
    ZIPClient& operator=(const ZIPClient&) = delete;

public:
    ZIPClient();
    virtual ~ZIPClient();

    bool AlreadyConnected(const char* address, int port, const unsigned char* psk, int psk_len);
    bool AlreadyConnected(uint32_t addr);

    bool Start(const char* address, int port, const unsigned char* psk, int psk_len, bool enable_management = false);
    void Stop();
    void StopNoLock();

    bool IsStopped();

    bool IsStoppedNoLock() const;

    void SendCommandNoParam(uint8_t cmdClass, uint8_t cmd, uint8_t epid = 0, bool waitResponse = false, bool keepAwake = false);
    void SendCommandOneParam(uint8_t cmdClass, uint8_t cmd, uint8_t param, uint8_t epid = 0, bool waitResponse = false, bool keepAwake = false);
    void SendCommandParams(uint8_t cmdClass, uint8_t cmd, const std::vector<uint8_t>& params, uint8_t epid = 0, bool waitResponse = false, bool keepAwake = false);
    void SendPacket(const std::vector<uint8_t>& packet, uint8_t epid = 0, bool waitResponse = false, bool keepAwake = false);


    TransmissionStatusCode WaitForTransmission()
    {
        std::shared_ptr<ZIPConnection> conn = connection;

        if (_disposed) return TransmissionStatusCode::TRANSMIT_NOT_OK;
        else if (conn) return conn->WaitForTransmission();

        return TRANSMIT_TIMEOUT;
    }

    bool isBusyNoLock() const
    {
        std::shared_ptr<ZIPConnection> conn = connection;

        return conn && conn->isBusy();
    }


    bool isBusy()
    {
        //std::lock_guard<std::mutex> mutex_lock(connMutex);

        return isBusyNoLock();
    }

    uint32_t getConnectionAddressNoLock() const
    {
        std::shared_ptr<ZIPConnection> conn = connection;

        if (conn) return conn->remote_addr.s4.sin_addr.s_addr;

        return 0;
    }

    uint32_t getConnectionAddress()
    {
        //std::lock_guard<std::mutex> mutex_lock(connMutex);

        return getConnectionAddressNoLock();
    }

    uint32_t getPortNoLock() const
    {
        std::shared_ptr<ZIPConnection> conn = connection;

        if (conn) return ntohs(conn->remote_addr.s4.sin_port);

        return 0;
    }

    uint32_t getPort()
    {
        //std::lock_guard<std::mutex> mutex_lock(connMutex);

        return getPortNoLock();
    }

    void MakeConnectionIdle()
    {
        std::shared_ptr<ZIPConnection> conn = connection;

        if (conn) conn->ForceConnectionIdle();
    }

    std::atomic_bool _disposed;

    ZWave::IZWaveIPInterface *interface;

    ZIPRecvNotified* notificationsObserver;
    ZIPTransmitNotified* transmissionObserver;


    void EnableNetworkManagement();

    // two basic commands, use COMMAND_CLASS_BASIC : BASIC_SET
    void TurnOn()
    {
        SendCommandOneParam(0x20, 0x01, 0xff);
    }

    void TurnOff()
    {
        SendCommandOneParam(0x20, 0x01, 0x0);
    }

    bool Restart(bool enable_management);

private:
    virtual void Recv(uint32_t addr, uint8_t epid, std::vector<uint8_t>& data, int offset) override;
    virtual void Done(uint32_t addr, uint8_t epid, TransmissionStatusCode status) override;

    //std::mutex connMutex;
    std::shared_ptr<ZIPConnection> connection;

    std::thread Thread;

    std::string savedAddress;
    int savedPort;
    std::vector<unsigned char> savedPsk;

    bool saveNetworkManagement;
public:
    std::unique_ptr<NetworkManagement> networkManagement;
};

#endif // ZIPCLIENT_H

#endif
