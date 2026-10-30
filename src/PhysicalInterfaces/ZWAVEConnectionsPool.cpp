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


#include "ZWAVEConnectionsPool.h"

#ifdef HAS_ZIP

#include "../GD.h"
#include "zwave/Cmd.h"

namespace ZWave
{

static const unsigned int MaxNumberOfWakeupConnections = 2; // hopefully there won't be more

static const int maxQueueSize = 300;

ZWAVEConnectionsPool::ZWAVEConnectionsPool(bool batteryDeviceConnections, unsigned int NumberOfConnections)
    : notificationsObserver(nullptr), transmissionObserver(nullptr), _disposed(false),
      m_batteryDeviceConnections(batteryDeviceConnections),
      m_ConnectionsPool(NumberOfConnections), m_packetsCount(0)
{
    for (auto & conn : m_ConnectionsPool) InitConnection(&conn);
}

ZWAVEConnectionsPool::~ZWAVEConnectionsPool()
{
    _disposed = true;
    Stop();
}

void ZWAVEConnectionsPool::InitConnection(ZWAVEClientConnection* conn)
{
    if (!conn) return;

    conn->batteryDeviceConnection = m_batteryDeviceConnections;
    conn->notificationsObserver = this;
    conn->transmissionObserver = this;
}


void ZWAVEConnectionsPool::Recv(uint32_t addr, uint8_t epid, std::vector<uint8_t>& data, int offset)
{
    if (notificationsObserver) notificationsObserver->Recv(addr, epid, data, offset);
}

void ZWAVEConnectionsPool::CleanWakedupQueue(uint32_t addrToIgnore)
{
    for (auto it = m_WakedupConnectionsPool.begin(); it != m_WakedupConnectionsPool.end();)
    {
        if (addrToIgnore != it->getConnectionAddressNoLock() && it->CanBeStoppedNoLock())
        {
            it->StopNoLock();
            it = m_WakedupConnectionsPool.erase(it);
        }
        else ++it;
    }
}


void ZWAVEConnectionsPool::StartConnection(ZWAVEClientConnection* conn, uint32_t addr, uint32_t port)
{
    if (!conn) return;

    char addrbuf[INET6_ADDRSTRLEN];
    inet_ntop(AF_INET, &addr, addrbuf, INET6_ADDRSTRLEN);

    conn->Start(addrbuf, port, psk.data(), psk.size());
}


void ZWAVEConnectionsPool::NotifyWakeup(uint32_t addr)
{
    // ignore wakeup from non-battery devices
    if (!m_batteryDeviceConnections || _disposed) return;

    if(GD::bl->debugLevel >= 4) GD::out.printInfo("Info: Wakeup signaled, trying to send packets for woke up device, if any...");
    // first a little cleanup, stop any connection from the emergency connection pool
    // that can be stopped

    std::lock_guard<std::mutex> mutex_lock(Mutex);

    CleanWakedupQueue(addr);

    // first find if there are unsent packets for this address
    auto it = m_Queues.find(addr);
    if (m_Queues.end() == it)
    {
        if(GD::bl->debugLevel >= 4) GD::out.printInfo("Info: No packets found for the woke up device");
        return; //nothing to be done, there are no packets
    }

    PZWavePacket packet = it->second.back();


    bool willHaveMore = it->second.size() > 1 || (1 == it->second.size() && ZWAVEXml::ZWAVECmdClasses::IsVersionCommandGetPacket(packet->commandClass(), packet->commandCode()));

    // find a connected connection to the address
    // if there is one and it's running, do nothing
    ZWAVEClientConnection* conn = GetConnection(addr, packet->port);
    if (conn)
    {
        conn->Send(packet, willHaveMore); // send it again just in case, it won't be accepted if it's already in the queue
        return;
    }

    if(GD::bl->debugLevel >= 4) GD::out.printInfo("Info: No connection (connected or free) found for device, trying the wakeup reserve...");

    // else make a connection (if space is available) and send a packet to it from the queue
    if (m_WakedupConnectionsPool.size() >= MaxNumberOfWakeupConnections)
    {
        if(GD::bl->debugLevel >= 4) GD::out.printInfo("Info: No connection found for device in the reserve, maybe next time");
        return; // maybe next time
    }

    m_WakedupConnectionsPool.emplace_back();
    InitConnection(&m_WakedupConnectionsPool.back());

    StartConnection(&m_WakedupConnectionsPool.back(), addr, packet->port);
    m_WakedupConnectionsPool.back().Send(packet, willHaveMore);
}

void ZWAVEConnectionsPool::Done(uint32_t addr, uint8_t epid, TransmissionStatusCode status)
{
    if (_disposed) return;

    if (TransmissionStatusCode::TRANSMIT_OK == status ||
            TransmissionStatusCode::WAIT_REPORT_TIMEOUT == status ||
            TransmissionStatusCode::TRANSMIT_NOT_OK == status
            /*|| (TransmissionStatusCode::QUEUE_FULL == status && !m_batteryDeviceConnections)*/
            /*|| TransmissionStatusCode::TRANSMIT_TIMEOUT == status*/)
    {
        //bool sentNext = false;

        std::lock_guard<std::mutex> mutex_lock(Mutex);

        PZWavePacket packet = RemoveFromQueue(addr);

        bool wasGetVer = false;
        if (packet)
            wasGetVer = ZWAVEXml::ZWAVECmdClasses::IsVersionCommandGetPacket(packet->commandClass(), packet->commandCode());

        bool willHaveMore = false;
        packet = GetNextFromQueue(addr, willHaveMore);

        // if there is no packet for the address that just finished sending
        // try to send one for any address
        if (!m_batteryDeviceConnections && (!packet || !packet->payload()->size()))
        {
            packet = GetNextFromQueue(willHaveMore);
            if (packet)
                wasGetVer = ZWAVEXml::ZWAVECmdClasses::IsVersionCommandGetPacket(packet->commandClass(), packet->commandCode());
        }

        if (packet)
        {
            if(GD::bl->debugLevel >= 4) GD::out.printInfo("Connections pool: Sending next packet: " + BaseLib::HelperFunctions::getHexString(*packet->payload()));

            SendToClientConnection(packet, willHaveMore || wasGetVer);

            //sentNext = true;
        }

        CleanWakedupQueue(addr);

        //if (!sentNext) CloseConnection(addr);
    }

    if (transmissionObserver) transmissionObserver->Done(addr, epid, status);
}

void ZWAVEConnectionsPool::CloseConnection(uint32_t addr)
{
    if (!addr) return;

    CleanWakedupQueue(0);

    for (auto &conn : m_ConnectionsPool)
    {
        if (addr == conn.getConnectionAddressNoLock())
        {
            if (conn.CanBeStoppedNoLock()) conn.StopNoLock();
            break;
        }
    }
}


bool ZWAVEConnectionsPool::SendToClientConnection(PZWavePacket packet, bool willHaveMore)
{
    if (_disposed || !packet || !packet->payload()->size()) return false;

    ZWAVEClientConnection* conn = GetConnection(packet->destinationAddress(), packet->port);

    if (conn) return conn->Send(packet, willHaveMore);

    return false;
}


bool ZWAVEConnectionsPool::Enqueue(PZWavePacket packet)
{
    if (_disposed) return false;
    else if (!packet || !packet->payload()->size()) return false;

    std::lock_guard<std::mutex> mutex_lock(Mutex);

    packet->setPacketNumber(++m_packetsCount);

    return AddToQueue(packet);
}

bool ZWAVEConnectionsPool::TryToSend(uint32_t addr)
{
    if (_disposed) return false;

    // get a packet from the queue
    bool willHaveMore = false;
    PZWavePacket toSend;

    std::lock_guard<std::mutex> mutex_lock(Mutex);

    toSend = GetNextFromQueue(addr, willHaveMore);
    if (!toSend && !m_batteryDeviceConnections)
        toSend = GetNextFromQueue(willHaveMore);

    bool isGetVer = false;
    if (toSend)
        isGetVer = ZWAVEXml::ZWAVECmdClasses::IsVersionCommandGetPacket(toSend->commandClass(), toSend->commandCode());

    return SendToClientConnection(toSend, willHaveMore || isGetVer);
}



bool ZWAVEConnectionsPool::Send(PZWavePacket packet)
{
    if (_disposed || !Enqueue(packet)) return false;

    return TryToSend(packet->destinationAddress());
}


void ZWAVEConnectionsPool::ChangedAddress(uint32_t newAddr, uint32_t newPort, uint32_t oldAddr)
{
    // this will close the connection to the old address if it exists
    // and change the address for all packets in the queue
    std::lock_guard<std::mutex> mutex_lock(Mutex);


    // change all addresses

}

bool ZWAVEConnectionsPool::AddToQueue(PZWavePacket packet)
{
    if (_disposed) return false;
    else if (m_Queue.size() >= maxQueueSize)
    {
        GD::out.printError("Error: Too many sent packets are queued to be sent. Dropping packet.");
        return false;
    }

    m_Queue.push(packet);

    uint32_t addr = packet->destinationAddress();

    auto it = m_Queues.find(addr);
    if (m_Queues.end() == it)
    {
        std::queue<PZWavePacket> newqueue;
        m_Queues.insert(std::make_pair(addr, newqueue)).first->second.push(packet);
    }
    else it->second.push(packet);

    return true;
}

PZWavePacket ZWAVEConnectionsPool::RemoveFromQueue(uint32_t addr)
{
    PZWavePacket packet;

    auto it = m_Queues.find(addr);
    if (m_Queues.end() != it && !it->second.empty())
    {
        packet = it->second.front();

        if (packet->sent)
        {
            it->second.pop();

            if (it->second.empty())
                m_Queues.erase(it);
        }
    }

    return packet;
}

void ZWAVEConnectionsPool::RemoveAllSentPackets()
{
    while(!m_Queue.empty() && m_Queue.front()->sent)
        m_Queue.pop();
}


PZWavePacket ZWAVEConnectionsPool::GetNextFromQueue(bool& willHaveMore)
{
    willHaveMore = false;

    PZWavePacket packet;

    RemoveAllSentPackets();

    if (!m_Queue.empty())
    {
        packet = m_Queue.front();
        auto it = m_Queues.find(packet->destinationAddress());
        willHaveMore = it->second.size() > 1 || ZWAVEXml::ZWAVECmdClasses::IsVersionCommandGetPacket(packet->commandClass(), packet->commandCode());
    }

    return packet;
}

PZWavePacket ZWAVEConnectionsPool::GetNextFromQueue(uint32_t addr, bool& willHaveMore)
{
    willHaveMore = false;

    PZWavePacket packet;

    RemoveAllSentPackets();

    auto it = m_Queues.find(addr);
    if (m_Queues.end() != it && !it->second.empty())
    {
        packet = it->second.front();
        willHaveMore = it->second.size() > 1 || ZWAVEXml::ZWAVECmdClasses::IsVersionCommandGetPacket(packet->commandClass(), packet->commandCode());

        ZWAVECommands::WakeUpNoMoreInformation noMore;
        if (noMore.GetClass() == packet->commandClass() && noMore.GetCmd() == packet->commandCode())
        {
            if (willHaveMore) // there are more packets in the queue, put this one back at the other end and get the next one
            {
                it->second.pop();
                it->second.push(packet);
                packet = it->second.front();
           }
           else it->second.pop(); // will be sent only once, no retry, no care if it fails, so remove it
        }
    }

    return packet;
}


ZWAVEClientConnection* ZWAVEConnectionsPool::GetConnection(uint32_t addr, uint32_t port)
{
    ZWAVEClientConnection* freeConnection = nullptr;
    ZWAVEClientConnection* connectedConnection = nullptr;

    // check the connection pools to find out if there is a connection for the address

    for (auto &conn : m_ConnectionsPool)
    {
        if (!freeConnection && !conn.isBusyNoLock()) freeConnection = &conn;

        if ((0 == port || conn.getPortNoLock() == port) && addr == conn.getConnectionAddressNoLock())
            connectedConnection = &conn;
    }

    if (!connectedConnection) // try the wakeup ones
        for (auto &conn : m_WakedupConnectionsPool)
            if ((0 == port || conn.getPortNoLock() == port) && addr == conn.getConnectionAddressNoLock())
                connectedConnection = &conn;



    if (connectedConnection)
    {
        if (connectedConnection->IsStoppedNoLock() && 0 != port)
        {
            // if it's stopped, connect it and send the packet
            // perhaps it was already sent and it was a failure of some sort
            // it's not a problem because the max queue length is 1 and it is already there in such case
            char addrbuf[INET6_ADDRSTRLEN];
            inet_ntop(AF_INET, &addr, addrbuf, INET6_ADDRSTRLEN);

            connectedConnection->Start(addrbuf, port, psk.data(), psk.size());
        }

        //if (connectedConnection->isBusyNoLock()) return nullptr; // if it's already sending a packet
        //else
        return connectedConnection;
    }

    // if there isn't a connected one available, pick one that is free and connect it

    // connect the free connection
    if (freeConnection && port != 0)
        StartConnection(freeConnection, addr, port);

    return freeConnection;
}


}

#endif
