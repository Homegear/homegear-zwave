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

#ifndef ZWAVECLIENTCONNECTION_H
#define ZWAVECLIENTCONNECTION_H

#include <cstdint>

#include "../../config.h"

#ifdef HAS_ZIP

#include "../zwave/ZIPClient.h"
#include "../zwave/ZIPConnection.h"
#include "../ZWavePacket.h"

#include <mutex>
#include <queue>

namespace ZWAVEXml
{
class ZWAVECmdClasses;
}

namespace ZWave
{

class IZWaveIPInterface;

class ZWAVEClientConnection : public ZIPRecvNotified, ZIPTransmitNotified
{
public:
    explicit ZWAVEClientConnection(unsigned int maxQueue = 1);
    virtual ~ZWAVEClientConnection();

    ZIPRecvNotified* notificationsObserver;
    ZIPTransmitNotified* transmissionObserver;
    IZWaveIPInterface* interface;

    // should return false if the queues are filled up
    bool Send(PZWavePacket packet, bool willHaveMore = false);

    bool Enqueue(PZWavePacket packet);
    bool TryToSend(bool willHaveMore = false);


    void PairOn(bool highPower)
    {
        std::lock_guard<std::mutex> mutex_lock(Mutex);
        if (client.networkManagement) client.networkManagement->CmdAddNode(false, highPower);
    }

    void SecurePairOn(bool highPower)
    {
        std::lock_guard<std::mutex> mutex_lock(Mutex);
        if (client.networkManagement) client.networkManagement->CmdAddNode(true, highPower);
    }

    void PairOff(bool highPower)
    {
        std::lock_guard<std::mutex> mutex_lock(Mutex);
        if (client.networkManagement) client.networkManagement->CmdRemoveNode(highPower);
    }

    void RemoveFailedNode(uint8_t nodeId)
    {
        std::lock_guard<std::mutex> mutex_lock(Mutex);
        if (client.networkManagement) client.networkManagement->CmdRemoveFailedNode(nodeId);
    }

    void ReplaceFailedNode(uint8_t nodeId)
    {
        std::lock_guard<std::mutex> mutex_lock(Mutex);
        if (client.networkManagement) client.networkManagement->CmdReplaceFailedNode(nodeId);
    }

    void AbortInclusion()
    {
        std::lock_guard<std::mutex> mutex_lock(Mutex);
        if (client.networkManagement /*&& !client.networkManagement->IsIdle()*/) client.networkManagement->AbortInclusion();
    }

    void NetworkUpdate()
    {
        std::lock_guard<std::mutex> mutex_lock(Mutex);
        if (client.networkManagement) client.networkManagement->CmdRequestNetworkUpdate();
    }

    void NetworkReset()
    {
        std::lock_guard<std::mutex> mutex_lock(Mutex);
        if (client.networkManagement) client.networkManagement->CmdSetDefault();
    }

    void SetLearnMode(bool mode)
    {
        std::lock_guard<std::mutex> mutex_lock(Mutex);
        if (client.networkManagement) client.networkManagement->CmdLearnModeSet(mode);
    }


    bool AlreadyConnected(const char* address, int port, const unsigned char* psk, int psk_len)
    {
        std::lock_guard<std::mutex> mutex_lock(Mutex);

        return client.AlreadyConnected(address, port, psk, psk_len);
    }

    bool AlreadyConnected(uint32_t addr)
    {
        std::lock_guard<std::mutex> mutex_lock(Mutex);

        return client.AlreadyConnected(addr);
    }

    bool Start(const char* address, int port, const unsigned char* psk, int psk_len, bool enable_management = false)
    {
        if (_disposed) return false;

        std::lock_guard<std::mutex> mutex_lock(Mutex);

        return client.Start(address, port, psk, psk_len, enable_management);
    }

    void Stop()
    {
        std::lock_guard<std::mutex> mutex_lock(Mutex);

        StopNoLock();
    }

    void StopNoLock()
    {
        std::queue<PZWavePacket> empty;
        std::swap( m_Queue, empty );

        client.StopNoLock();
    }

    bool IsStoppedNoLock() const
    {
        return client.IsStoppedNoLock();
    }

    bool IsStopped()
    {
        return client.IsStopped();
    }


    TransmissionStatusCode WaitForTransmission()
    {
        if (_disposed) return TransmissionStatusCode::TRANSMIT_NOT_OK;

        return client.WaitForTransmission();
    }

    bool isBusyNoLock() const
    {
        return client.isBusyNoLock();
    }

    bool isBusy()
    {
        return client.isBusy();
    }

    bool CanBeStoppedNoLock()
    {
        return !client.isBusyNoLock() || (!client.IsStoppedNoLock() && m_Queue.size());
    }

    bool CanBeStopped()
    {
        std::lock_guard<std::mutex> mutex_lock(Mutex);

        return CanBeStoppedNoLock();
    }

    uint32_t getConnectionAddressNoLock() const
    {
        return client.getConnectionAddressNoLock();
    }

    uint32_t getConnectionAddress()
    {
        std::lock_guard<std::mutex> mutex_lock(Mutex);

        return getConnectionAddressNoLock();
    }

    uint32_t getPortNoLock() const
    {
        return client.getPortNoLock();
    }

    uint32_t getPort()
    {
        std::lock_guard<std::mutex> mutex_lock(Mutex);

        return getPortNoLock();
    }

    bool Restart(bool enable_management)
    {
        if (_disposed) return false;

        std::lock_guard<std::mutex> mutex_lock(Mutex);

        return client.Restart(enable_management);
    }

    void SetDisposed()
    {
        _disposed = true;
        client._disposed = true;
    }

    bool batteryDeviceConnection;

protected:
    virtual void Recv(uint32_t addr, uint8_t epid, std::vector<uint8_t>& data, int offset) override;
    virtual void Done(uint32_t addr, uint8_t epid, TransmissionStatusCode status) override;


    std::atomic_bool _disposed;
    std::mutex Mutex;
    ZIPClient client;

    std::queue<PZWavePacket> m_Queue;
    unsigned int maxQueueSize;

    bool m_willHaveMore;
};

}

#endif // ZWAVECLIENTCONNECTION_H

#endif
