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

#include "Serial.h"
#include "SerialImpl.h"

namespace ZWave
{

SerialImpl::SerialImpl(Serial<SerialImpl> *container)
    : m_container(container), lastSOFtime(0)
{
}

void SerialImpl::EmptyReadBuffers(int tryCount)
{
    try
    {
        int32_t result = 0;
        char byte = 0;
        int cnt = 0;

        if (m_container->_stopCallbackThread)
            return;

        do
        {
            //Clear buffer, otherwise the address response cannot be sent by the module if the buffer is full.
            result = _serial->readChar(byte, 100000);
            ++cnt;
        }
        while(result == 0 && cnt < tryCount && !m_container->_stopCallbackThread);
    }
    catch(const std::exception& ex)
    {
        m_container->_out.printEx(__FILE__, __LINE__, __PRETTY_FUNCTION__, ex.what());
    }
}

void SerialImpl::rawSend(const std::vector<uint8_t>& packet)
{
    try
    {
        if(!_serial || !_serial->isOpen())
            return;
        _serial->writeData(packet);
        m_container->_out.printInfo("Info: RAW Sending packet " + BaseLib::HelperFunctions::getHexString(packet));
    }
    catch(const std::exception& ex)
    {
        m_container->_out.printEx(__FILE__, __LINE__, __PRETTY_FUNCTION__, ex.what());
    }
}


void SerialImpl::listen()
{
    try
    {
        std::vector<uint8_t> data;
        data.reserve(255);
        char byte = 0;
        int32_t result = 0;
        uint32_t packetSize = 0;
        uint8_t crc8 = 0;

        while(!m_container->_stopCallbackThread)
        {
            try
            {
                if(!IsOpen())
                {
                    if(m_container->_stopCallbackThread)
                    {
                        m_container->_out.printInfo("Listen thread stopped");
                        SetStopped();
                        return;
                    }
                    if(IsStopped())
                        m_container->_out.printWarning("Warning: Connection to device closed. Trying to reconnect...");
                    _serial->closeDevice();

                    std::this_thread::sleep_for(std::chrono::seconds(5));

                    if(!m_container->_stopCallbackThread)
                        m_container->reconnect();
                    else
                    {
                        m_container->_out.printInfo("Listen thread stopped");
                        SetStopped();
                        return;
                    }

                    continue;
                }

                byte = 0;
                result = _serial->readChar(byte, 100000); // 100 ms for timeout
                if(result == -1) // error
                {
                    m_container->_out.printError("Error reading from serial device.");
                    SetStopped();
                    packetSize = 0;
                    data.clear();
                    continue;
                }
                else if(result == 1) // timeout
                {
                    const int64_t curTime = BaseLib::HelperFunctions::getTime();
                    if (curTime - lastSOFtime < 1500)
                        continue; // Serial api host appl guide: timeout only after 1500 ms

                    packetSize = 0;

                    if(!data.empty())
                    {
                        m_container->_out.printWarning("Warning: Incomplete packet received: " + BaseLib::HelperFunctions::getHexString(data));
                        //sendNack(); // Serial api host appl guide: "A host or Z-Wave chip MUST NOT issue a NACK frame after aborting reception of a Data frame"
                        data.clear();

                        // "The loss of a Data frame MUST be treated as the reception of a NACK frame"
                        data.push_back((uint8_t)ZWaveResponseCodes::NACK);

                        m_container->AddPacketToProcessQueue(data);
                        data.clear();
                    }

                    continue;
                }

                if(data.empty())
                {
                    if(byte == (uint8_t)ZWaveResponseCodes::ACK || byte == (uint8_t)ZWaveResponseCodes::NACK || byte == (uint8_t)ZWaveResponseCodes::CAN)
                    {
                        data.push_back(byte);

                        m_container->AddPacketToProcessQueue(data);

                        m_container->_lastPacketReceived = BaseLib::HelperFunctions::getTime();
                        data.clear();


                        continue;
                    }
                    else if(byte != (uint8_t)ZWaveResponseCodes::SOF)
                    {
                        m_container->_out.printWarning("Warning: Unknown start byte received: " + BaseLib::HelperFunctions::getHexString(byte));

                        //sendNack(); // Serial api host appl guide: any other 'start' byte MUST be ignored

                        // "The loss of a Data frame MUST be treated as the reception of a NACK frame"
                        data.push_back((uint8_t)ZWaveResponseCodes::NACK);

                        m_container->AddPacketToProcessQueue(data);
                        data.clear();

                        continue;
                    }
                    // if here, a SOF has been received
                    lastSOFtime = BaseLib::HelperFunctions::getTime();
                }
                data.push_back(byte);

                if(0 == packetSize && 2 == data.size())
                {
                    packetSize = data[1];
                    if(0 == packetSize)
                    {
                        m_container->_out.printError("Error: Header has invalid size information: " + BaseLib::HelperFunctions::getHexString(data));

                        data.clear();

                        //sendNack();

                        // "The loss of a Data frame MUST be treated as the reception of a NAK frame"
                        data.push_back((uint8_t)ZWaveResponseCodes::NACK);

                        m_container->AddPacketToProcessQueue(data);
                        data.clear();

                        continue;
                    }
                    packetSize += 2;
                }

                if(packetSize > 0 && data.size() == packetSize)
                {
                    crc8 = m_container->getCrc8(data);
                    if(crc8 != data.back())
                    {
                        m_container->_out.printError("Error: CRC failed for packet: " + BaseLib::HelperFunctions::getHexString(data));
                        packetSize = 0;
                        data.clear();

                        sendNack(); // for CRC failed, do send NACK, it's the first time (and only time) one is allowed to send it during frame receiving

                        // "The loss of a Data frame MUST be treated as the reception of a NACK frame"
                        data.push_back((uint8_t)ZWaveResponseCodes::NACK);

                        m_container->AddPacketToProcessQueue(data);
                        data.clear();

                        continue;
                    }

                    /*
                    if (Serial<SerialImpl>::CmdFunction(data))
                    {
                        const unsigned int pos = Serial<SerialImpl>::CommandIndex(data);
                        const uint8_t nodeID = Serial<SerialImpl>::GetNodeID(data);

                        if (pos > 0 && nodeID > 0 && data.size() >= pos + 2)
                        {
                            if (!ZWAVEXml::ZWAVECmdClasses::IsSecurityEncapsulation(data[pos], data[pos + 1]) && !ZWAVEXml::ZWAVECmdClasses::IsSecurity2Encapsulation(data[pos], data[pos + 1])) // the ACK/NACK sending is the responsibility of processPacket if the packet is encrypted
                                sendAck();
                        }
                        else
                            sendAck();
                    }
                    else
                    */

                    sendAck();

                    m_container->_lastPacketReceived = BaseLib::HelperFunctions::getTime();
                    packetSize = 0;

                    m_container->AddPacketToProcessQueue(data);

                    data.clear();
                }
            }
            catch(const std::exception& ex)
            {
                m_container->_out.printEx(__FILE__, __LINE__, __PRETTY_FUNCTION__, ex.what());
            }
        }
    }
    catch(const std::exception& ex)
    {
        m_container->_out.printEx(__FILE__, __LINE__, __PRETTY_FUNCTION__, ex.what());
    }

    m_container->_out.printInfo("Listen thread stopped");
}

void SerialImpl::sendAck()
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

void SerialImpl::sendNack()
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

void SerialImpl::sendCan()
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

}
