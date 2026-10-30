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

#include "ZWAVEClientConnections.h"

#ifdef HAS_ZIP

#include "IZWaveInterface.h"

namespace ZWave
{

ZWAVEClientConnections::ZWAVEClientConnections()
    :  interface(nullptr), m_OnlinePeerConnections(false), m_WakeupPeerConnections(true), sendDoneFlag(false)
{
    m_OnlinePeerConnections.notificationsObserver = this;
    m_OnlinePeerConnections.transmissionObserver = this;

    m_WakeupPeerConnections.notificationsObserver = this;
    m_WakeupPeerConnections.transmissionObserver = this;
}

ZWAVEClientConnections::~ZWAVEClientConnections()
{
    SetDisposed();
}


void ZWAVEClientConnections::Recv(uint32_t addr, uint8_t epid, std::vector<uint8_t>& data, int offset)
{
    if (interface) interface->processPacket(addr, epid, data, offset);
}



void ZWAVEClientConnections::Done(uint32_t addr, uint8_t epid, TransmissionStatusCode status)
{
    ZIPConnection::Signal(sendDoneMutex, sendDoneFlag, condSendDone);
}



bool ZWAVEClientConnections::Enqueue(PZWavePacket packet, bool wakeupDevice)
{
    if (nullptr == interface) return false;
    else if (wakeupDevice)
        return m_WakeupPeerConnections.Enqueue(packet);
    else
        return m_OnlinePeerConnections.Enqueue(packet);

    return false;
}

bool ZWAVEClientConnections::TryToSend(uint32_t addr, bool wakeupDevice)
{
    if (nullptr == interface) return false;
    else if (wakeupDevice)
        return m_WakeupPeerConnections.TryToSend(addr);
    else
        return m_OnlinePeerConnections.TryToSend(addr);

    return false;
}


bool ZWAVEClientConnections::Send(PZWavePacket packet, bool wakeupDevice)
{
    if (nullptr == interface) return false;

    // just find if it's for online or wakeup type device and forward it to the proper connections pool

    else if (wakeupDevice)
        return m_WakeupPeerConnections.Send(packet);
    else
        return m_OnlinePeerConnections.Send(packet);

    return false;
}


bool ZWAVEClientConnections::Send(PZWavePacket packet)
{
    if (nullptr == interface) return false;

    // just find if it's for online or wakeup type device and forward it to the proper connections pool

    else if (interface->_services)
        return Send(packet, interface->_services->IsWakeupService(packet->destinationAddress()));

    return false;
}


void ZWAVEClientConnections::NotifyWakeup(uint32_t addr)
{
    if (nullptr == interface) return;

//    if (interface->_services)
//    {
//        if (interface->_services->IsWakeupService(addr))
    m_WakeupPeerConnections.NotifyWakeup(addr);
//        else
//            m_OnlinePeerConnections.NotifyWakeup(addr); //should now happen, but it should not hurt
//    }
}


void ZWAVEClientConnections::WaitForTransmission()
{
    ZIPConnection::WaitFor(sendDoneMutex, sendDoneFlag, condSendDone);
}

}

#endif
