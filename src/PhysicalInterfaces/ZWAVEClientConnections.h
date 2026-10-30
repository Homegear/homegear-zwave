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

#ifndef ZWAVECLIENTCONNECTIONS_H
#define ZWAVECLIENTCONNECTIONS_H

#include <cstdint>

#include "../../config.h"

#ifdef HAS_ZIP

#include "ZWAVEConnectionsPool.h"
#include "../zwave/ZIPConnection.h"

#include "../ZWavePacket.h"

#include <mutex>

// the purpose of this class is to be used as 'client' to connect to zwave devices
// it hides the ugly work with connections, packet queues, the difference between online and battery devices



// one just has to call a 'send' for a packet and register objects to be notified for a received packet and that's about it

// for receiving a packet implementation should be easy, the data just has to be forwarded up the chain into the interface
// but for sending a packet it's quite complicated, because a connection can 'lock' more than one minute
// packet queues must be implemented for connections
// also it might be the case that there is no free connection available in a connection pool
// so packet queues will be needed for a pool, too
// for a particular connection is easy, all of them go to the same address
// for a connection pool the queue will be complicated, the packets go to different addresses
// probably a multimap is needed to get the packets for a specific peer

namespace ZWave
{

class IZWaveIPInterface;

class ZWAVEClientConnections : public ZIPRecvNotified, ZIPTransmitNotified
{
public:
    ZWAVEClientConnections();
    virtual ~ZWAVEClientConnections();


    IZWaveIPInterface *interface;

    bool Enqueue(PZWavePacket packet, bool wakeupDevice);
    bool TryToSend(uint32_t addr, bool wakeupDevice);

    // should return false if the queues are filled up
    bool Send(PZWavePacket packet);
    bool Send(PZWavePacket packet, bool wakeupDevice);

    // this should be called (probably from interface's processPacket) if a wakeup packet was received
    // this should trigger sending the packets from the queue to the device with the 'keepAwake' flag set
    // until the last one
    // it might be the case that there is no connection for the device in the connections pool and no free connection
    // is available
    // in that case a temporary connection should be created???
    void NotifyWakeup(uint32_t addr);


    void WaitForTransmission();

    void SetPsk(std::vector<uint8_t> psk)
    {
        m_OnlinePeerConnections.psk = psk;
        m_WakeupPeerConnections.psk = psk;
    }

    void Stop()
    {
        m_OnlinePeerConnections.Stop();
        m_WakeupPeerConnections.Stop();
    }

    void SetDisposed()
    {
        m_OnlinePeerConnections._disposed = true;
        m_WakeupPeerConnections._disposed = true;
    }

    bool Disposed() const
    {
        return m_OnlinePeerConnections._disposed;
    }

protected:
    virtual void Recv(uint32_t addr, uint8_t epid, std::vector<uint8_t>& data, int offset) override;
    virtual void Done(uint32_t addr, uint8_t epid, TransmissionStatusCode status) override;

    ZWAVEConnectionsPool m_OnlinePeerConnections;
    ZWAVEConnectionsPool m_WakeupPeerConnections;

    std::mutex sendDoneMutex;
    bool sendDoneFlag;
    std::condition_variable condSendDone;
};

}

#endif // ZWAVECLIENTCONNECTIONS_H

#endif
