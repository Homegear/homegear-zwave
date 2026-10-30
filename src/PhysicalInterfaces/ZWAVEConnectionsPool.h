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

#ifndef ZWAVECONNECTIONSPOOL_H
#define ZWAVECONNECTIONSPOOL_H

#include <cstdint>

#include "../../config.h"

#ifdef HAS_ZIP

#include "../zwave/ZIPConnection.h"
#include "../ZWavePacket.h"

#include "ZWAVEClientConnection.h"

#include <mutex>
#include <vector>
#include <map>
#include <queue>
#include <list>

namespace ZWave
{

class ZWAVEConnectionsPool : public ZIPRecvNotified, ZIPTransmitNotified
{
public:
    ZWAVEConnectionsPool(bool batteryDeviceConnections = true, unsigned int numberOfConnections = 1);
    virtual ~ZWAVEConnectionsPool();

    ZIPRecvNotified* notificationsObserver;
    ZIPTransmitNotified* transmissionObserver;

    std::vector<uint8_t> psk;

    bool Enqueue(PZWavePacket packet);
    bool TryToSend(uint32_t addr);

    // should return false if the queues are filled up
    bool Send(PZWavePacket packet);

    void NotifyWakeup(uint32_t addr);

    void ChangedAddress(uint32_t newAddr, uint32_t newPort, uint32_t oldAddr);

    void StopNoLock()
    {
        std::queue<PZWavePacket> empty;
        std::swap( m_Queue, empty );
        m_Queues.clear();

        m_WakedupConnectionsPool.clear();
        m_ConnectionsPool.clear();
    }

    void Stop()
    {
        std::lock_guard<std::mutex> mutex_lock(Mutex);

        StopNoLock();
    }

    std::atomic_bool _disposed;

protected:
    virtual void Recv(uint32_t addr, uint8_t epid, std::vector<uint8_t>& data, int offset) override;
    virtual void Done(uint32_t addr, uint8_t epid, TransmissionStatusCode status) override;

    bool AddToQueue(PZWavePacket packet);
    PZWavePacket RemoveFromQueue(uint32_t addr);
    PZWavePacket GetNextFromQueue(bool& willHaveMore);
    PZWavePacket GetNextFromQueue(uint32_t addr, bool& willHaveMore);
    void RemoveAllSentPackets();
    bool SendToClientConnection(PZWavePacket packet, bool willHaveMore = false);
    void CleanWakedupQueue(uint32_t addrToIgnore = 0);
    void StartConnection(ZWAVEClientConnection* conn, uint32_t addr, uint32_t port);
    void CloseConnection(uint32_t addr);

    ZWAVEClientConnection* GetConnection(uint32_t addr, uint32_t port);

    void InitConnection(ZWAVEClientConnection* conn);

    bool m_batteryDeviceConnections;

    std::mutex Mutex;

    std::queue<PZWavePacket> m_Queue;
    std::map<uint32_t, std::queue<PZWavePacket>> m_Queues;

    // this is a reserve for the case that m_ConnectionsPool is used up
    // a wakeup event must be treated immediately so this pool is for that case
    // I should impose a limit though on this, too
    // if things are too busy the wakeup event will be ignored and hopefully the next time
    // it will be luckier
    std::list<ZWAVEClientConnection> m_WakedupConnectionsPool;

    std::vector<ZWAVEClientConnection> m_ConnectionsPool;
    unsigned int m_packetsCount;
};

}

#endif // ZWAVECONNECTIONSPOOL_H

#endif
