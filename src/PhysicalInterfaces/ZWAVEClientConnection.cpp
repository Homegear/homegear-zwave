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

#include "ZWAVEClientConnection.h"

#ifdef HAS_ZIP

#include "IZWaveInterface.h"
#include "../GD.h"

namespace ZWave
{

ZWAVEClientConnection::ZWAVEClientConnection(unsigned int maxQueue)
    : notificationsObserver(nullptr), transmissionObserver(nullptr), interface(nullptr),
      batteryDeviceConnection(true), _disposed(false), maxQueueSize(maxQueue), m_willHaveMore(false)
{
    client.notificationsObserver = this;
    client.transmissionObserver = this;
}

ZWAVEClientConnection::~ZWAVEClientConnection()
{
    SetDisposed();
}

void ZWAVEClientConnection::Recv(uint32_t addr, uint8_t epid, std::vector<uint8_t>& data, int offset)
{
    if (_disposed) return;

    if (notificationsObserver) notificationsObserver->Recv(addr, epid, data, offset);
    if (interface) interface->processPacket(addr, epid, data, offset);
}


void ZWAVEClientConnection::Done(uint32_t addr, uint8_t epid, TransmissionStatusCode status)
{
    if (_disposed) return;

    {
        std::lock_guard<std::mutex> mutex_lock(Mutex);

        if ((TransmissionStatusCode::TRANSMIT_OK == status
                || TransmissionStatusCode::WAIT_REPORT_TIMEOUT == status // for this case the packet was sent ok, but the response was not received back, so remove the sent packet from the queue
                || TransmissionStatusCode::TRANSMIT_NOT_OK == status // rejected
                /*|| TransmissionStatusCode::TRANSMIT_TIMEOUT == status*/) && !m_Queue.empty())
        {
            if (!m_Queue.empty())
            {
                PZWavePacket sentPacket = m_Queue.front();

                sentPacket->sent = true;
                m_Queue.pop();

                if(GD::bl->debugLevel >= 4)
                {
                    if (TransmissionStatusCode::TRANSMIT_OK == status) GD::out.printInfo("Client connection (from done): Packet sent: " + BaseLib::HelperFunctions::getHexString(*sentPacket->payload()));
                    else if (TransmissionStatusCode::TRANSMIT_NOT_OK == status) GD::out.printInfo("Client connection (from done): Packet rejected: " + BaseLib::HelperFunctions::getHexString(*sentPacket->payload()));
                    else if (TransmissionStatusCode::TRANSMIT_TIMEOUT == status) GD::out.printInfo("Client connection (from done): Packet timeout: " + BaseLib::HelperFunctions::getHexString(*sentPacket->payload()));
                    else GD::out.printInfo("Client connection (from done): Get packet did not receive report back: " + BaseLib::HelperFunctions::getHexString(*sentPacket->payload()));
                }
            }
        }


        // it might be the case that this connection is not part of the connection pool
        // for example for gateway connection
        // in such case the queue might have more than the currently sent packet

        // in order to prevent sending a packet (with the Send call implemented below) before having this called
        // the connection stays busy (for the client connection) until is set manually idle in this callback
        if (!m_Queue.empty() && TransmissionStatusCode::QUEUE_FULL != status)
        {
            PZWavePacket sendPacket = m_Queue.front();

            if(GD::bl->debugLevel >= 4) GD::out.printInfo("Client connection: Sending packet: " + BaseLib::HelperFunctions::getHexString(*sendPacket->payload()));

            client.MakeConnectionIdle(); // here it's set to idle before the next call, or else the packet won't go through, because of the 'busy' state

            client.SendPacket(*sendPacket->payload(), sendPacket->endPoint, sendPacket->expectsResponse, batteryDeviceConnection && (m_Queue.size() > 1 || m_willHaveMore));
        }
        else
        {
            if (TransmissionStatusCode::QUEUE_FULL == status && !m_Queue.empty()) // send it later, get it out of this queue to make the connection available
                m_Queue.pop();
            client.MakeConnectionIdle();
        }
    }

    // this should pop out from the connections pool queue the existing packet
    // and feed the next one if there is one
    if (transmissionObserver) transmissionObserver->Done(addr, epid, status);
}

bool ZWAVEClientConnection::Enqueue(PZWavePacket packet)
{
    if (!packet || _disposed) return false;

    std::lock_guard<std::mutex> mutex_lock(Mutex);

    if (m_Queue.size() < maxQueueSize)
    {
        m_Queue.push(packet);

        return true;
    }

    if(GD::bl->debugLevel >= 4) GD::out.printInfo("Client connection: Queue full. Not sending packet: " + BaseLib::HelperFunctions::getHexString(*packet->payload()) + " yet");

    return false;
}

bool ZWAVEClientConnection::TryToSend(bool willHaveMore)
{
    if (_disposed) return false;

    std::lock_guard<std::mutex> mutex_lock(Mutex);

    m_willHaveMore = willHaveMore;

    if (!client.isBusyNoLock() && !m_Queue.empty())
    {
        PZWavePacket sendPacket = m_Queue.front();

        if(GD::bl->debugLevel >= 4) GD::out.printInfo("Client connection: Sending packet: " + BaseLib::HelperFunctions::getHexString(*sendPacket->payload()));

        client.SendPacket(*sendPacket->payload(), sendPacket->endPoint, sendPacket->expectsResponse, batteryDeviceConnection && (m_Queue.size() > 1 || m_willHaveMore));

        return true;
    }

    return false;
}


bool ZWAVEClientConnection::Send(PZWavePacket packet, bool willHaveMore)
{
    if (_disposed) return false;
    else if (!Enqueue(packet)) return false;

    return TryToSend(willHaveMore);
}




}

#endif
