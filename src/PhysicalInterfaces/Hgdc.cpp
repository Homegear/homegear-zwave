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

#include "../GD.h"
#include "Hgdc.h"

#include "Serial.h"

namespace ZWave
{

HgdcImpl::HgdcImpl(Serial<HgdcImpl> *container)
 : m_container(container)
{
}

HgdcImpl::~HgdcImpl()
{
    GD::bl->hgdc->unregisterPacketReceivedEventHandler(_packetReceivedEventHandlerId);
    _packetReceivedEventHandlerId = -1;
}

void HgdcImpl::EmptyReadBuffers(int tryCount)
{
    try
    {
        if (m_container->_stopCallbackThread)
            return;

        // for now, do nothing, I'll see if there is anything better to do here
    }
    catch(const std::exception& ex)
    {
        m_container->_out.printEx(__FILE__, __LINE__, __PRETTY_FUNCTION__, ex.what());
    }
}

void HgdcImpl::Reset()
{
    try
    {
        GD::bl->hgdc->unregisterPacketReceivedEventHandler(_packetReceivedEventHandlerId);
        _packetReceivedEventHandlerId = GD::bl->hgdc->registerPacketReceivedEventHandler(ZWAVE_FAMILY_ID, std::function<void(int64_t, const std::string&, const std::vector<uint8_t>&)>(std::bind(&HgdcImpl::processPacket, this, std::placeholders::_1, std::placeholders::_2, std::placeholders::_3)));

        m_container->reconnectNoClose();
    }
    catch(const std::exception& ex)
    {
        m_container->_out.printEx(__FILE__, __LINE__, __PRETTY_FUNCTION__, ex.what());
    }
}


bool HgdcImpl::Open()
{
    if (_packetReceivedEventHandlerId == -1) Reset();
    if (_packetReceivedEventHandlerId == -1)
    {
        m_container->_out.printError("Error: Could not open device.");
        SetStopped(); //just to be sure
        return false;
    }
    SetStopped(false);

    return true;
}


bool HgdcImpl::IsStopped() const
{
    return m_container->_stopped;
}

void HgdcImpl::SetStopped(bool stop)
{
    m_container->_stopped = stop;
}

void HgdcImpl::Close()
{
    try
    {
        GD::bl->hgdc->unregisterPacketReceivedEventHandler(_packetReceivedEventHandlerId);
        _packetReceivedEventHandlerId = -1;
        SetStopped();
    }
    catch(const std::exception& ex)
    {
        m_container->_out.printEx(__FILE__, __LINE__, __PRETTY_FUNCTION__, ex.what());
    }
}


void HgdcImpl::sendAck()
{
    try
    {
        static const std::vector<uint8_t> ack{ (uint8_t)ZWaveResponseCodes::ACK };
        rawSend(ack);
    }
    catch(const std::exception& ex)
    {
        m_container->_out.printEx(__FILE__, __LINE__, __PRETTY_FUNCTION__, ex.what());
    }
}

void HgdcImpl::sendNack()
{
    try
    {
        static const std::vector<uint8_t> nack{ (uint8_t)ZWaveResponseCodes::NACK };
        rawSend(nack);
    }
    catch(const std::exception& ex)
    {
        m_container->_out.printEx(__FILE__, __LINE__, __PRETTY_FUNCTION__, ex.what());
    }
}

void HgdcImpl::sendCan()
{
    try
    {
        static const std::vector<uint8_t> can{ (uint8_t)ZWaveResponseCodes::CAN };
        rawSend(can);
    }
    catch(const std::exception& ex)
    {
        m_container->_out.printEx(__FILE__, __LINE__, __PRETTY_FUNCTION__, ex.what());
    }
}


void HgdcImpl::rawSend(const std::vector<uint8_t>& packet)
{
    try
    {
        if(!GD::bl->hgdc->sendPacket(m_container->_settings->serialNumber, packet))
        {
            m_container->_out.printError("Error sending packet " + BaseLib::HelperFunctions::getHexString(packet) + ".");
        }
    }
    catch(const std::exception& ex)
    {
        m_container->_out.printEx(__FILE__, __LINE__, __PRETTY_FUNCTION__, ex.what());
    }
}

void HgdcImpl::processPacket(int64_t familyId, const std::string& serialNumber, const std::vector<uint8_t>& data)
{
    static const std::vector<uint8_t> nak{ (uint8_t)ZWaveResponseCodes::NACK };

    try
    {
        if(serialNumber != m_container->_settings->serialNumber || data.empty()) return;

        const uint8_t byte = data[0];
        if (1 == data.size())
        {
            if(byte == (uint8_t)ZWaveResponseCodes::ACK || byte == (uint8_t)ZWaveResponseCodes::NACK || byte == (uint8_t)ZWaveResponseCodes::CAN)
            {
                m_container->AddPacketToProcessQueue(data);

                m_container->_lastPacketReceived = BaseLib::HelperFunctions::getTime();
                return;
            }

            m_container->_out.printWarning("Warning: Unknown byte received: 0x" + BaseLib::HelperFunctions::getHexString(byte));

            // "The loss of a Data frame MUST be treated as the reception of a NACK frame"
            m_container->AddPacketToProcessQueue(nak);

            return;
        }

        unsigned int packetSize = data[1];
        if(0 == packetSize)
        {
            m_container->_out.printError("Error: Header has invalid size information: 0x" + BaseLib::HelperFunctions::getHexString(data));

            // "The loss of a Data frame MUST be treated as the reception of a NACK frame"
            m_container->AddPacketToProcessQueue(nak);

            return;
        }
        packetSize += 2;

        if (packetSize != data.size())
        {
            m_container->_out.printWarning("Warning: Packet with wrong size received: 0x" + BaseLib::HelperFunctions::getHexString(data));

            m_container->AddPacketToProcessQueue(nak);

            return;
        }

        uint8_t crc8 = m_container->getCrc8(data);
        if(crc8 != data.back())
        {
            m_container->_out.printError("Error: CRC failed for packet: 0x" + BaseLib::HelperFunctions::getHexString(data));
            sendNack(); // for CRC failed, do send NACK, it's the first time (and only time) one is allowed to send it during frame receiving

            // "The loss of a Data frame MUST be treated as the reception of a NACK frame"
            m_container->AddPacketToProcessQueue(nak);
            return;
        }

        sendAck();

        m_container->_lastPacketReceived = BaseLib::HelperFunctions::getTime();
        m_container->AddPacketToProcessQueue(data);
    }
    catch(const std::exception& ex)
    {
        m_container->_out.printEx(__FILE__, __LINE__, __PRETTY_FUNCTION__, ex.what());
    }
}

}
