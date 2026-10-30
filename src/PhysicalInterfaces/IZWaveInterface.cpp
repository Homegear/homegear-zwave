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
#include "../zwave/Cmd.h"
#include "IZWaveInterface.h"
#include "../ZWavePacket.h"
#include "../ZWave.h"
#include "../zwave/TransportSession.h"

namespace ZWave
{


IZWaveInterface::IZWaveInterface(std::shared_ptr<BaseLib::Systems::PhysicalInterfaceSettings> settings)
:
    IPhysicalInterface(GD::bl, GD::family->getFamily(), settings), isIP(false)
{
    transportSessionsRX = new TransportSessionsRX(this);

    _settings = settings;
    _bl = GD::bl;
    _out.init(GD::bl);
    _out.setPrefix("Module ZWave: Interface: ");
}

IZWaveInterface::~IZWaveInterface()
{
    // wait a little to give a chance for threads to end
    std::this_thread::sleep_for(std::chrono::seconds(5));

    delete transportSessionsRX;
}


uint8_t IZWaveInterface::getCrc8(const std::vector<uint8_t>& packet)
{
    uint8_t crc8 = 0xFF;

    for(uint32_t i = 1; i < packet.size() - 1; ++i)
        crc8 ^= packet[i];

    return crc8;
}


void IZWaveInterface::addCrc8(std::vector<uint8_t>& packet)
{
    if(packet.size() < 2) return;

    packet.back() = getCrc8(packet);
}


void IZWaveInterface::processPacket(uint32_t addr, uint8_t epid, std::vector<uint8_t>& data, int offset, uint8_t callbackReply)
{
    int savePos = offset;

    if (data.size() >= size_t(offset + 2))
    {
        ZWAVECommands::MultiCmd multiCmd;
        ZWAVECommands::Crc16Encap crcEncapCmd;
        ZWAVECommands::MultiChannelCmdEncap multichancmd;
        ZWAVECommands::MultiInstanceCmdEncap multiinstcmd;
        ZWAVECommands::SupervisionGet supervisioncmd;

        const uint8_t cls = data[offset];
        const uint8_t cmd = data[offset + 1];

        if (ZWAVEXml::ZWAVECmdClasses::IsTransportClass(cls))
        {
            transportSessionsRX->ReceivePacket(addr, data, offset);

            return;
        }
        else if (cls == supervisioncmd.GetClass() && cmd == supervisioncmd.GetCmd())
        {
            if (supervisioncmd.Decode(data, offset))
            {
                if (_bl->debugLevel >= 4) _out.printInfo("Received supervision encapsulated packet, using decoder, passing further the encapsulated command...");

                processPacket(addr, epid, supervisioncmd.encapCommand, 0, callbackReply);

                // now replying to the supervision request having it handled
                ZWAVECommands::SupervisionReport supervisionReport;
                supervisionReport.setSessionID(supervisioncmd.getSessionID());
                // will be 'this is the last report' with the default value and SUCCESS in the status code
                // duration will be 0 meaning 'already at the target value'

                PZWavePacket packet = std::make_shared<ZWavePacket>(supervisionReport.GetEncoded());
                packet->setDestinationAddress(addr);
                packet->expectsResponse = false;
                packet->endPoint = epid;
                packet->callbackReply = callbackReply;
                sendPacket(packet, false); // reply immediately through online queue
            }
            else _out.printDebug("Received supervision encapsulated packet, decoding failed");

            return;
        }
        else if (cls == multiCmd.GetClass() && cmd == multiCmd.GetCmd()) // multi cmd
        {
            if (multiCmd.Decode(data, offset))
            {
                if (_bl->debugLevel >= 4) _out.printInfo("Received multi-cmd packet, using decoder, it will look like receiving several separated commands...");

                std::vector<std::vector<uint8_t>>& packets = multiCmd.GetPackets();

                for (auto& packetdata : packets)
                {
                    processPacket(addr, epid, packetdata, 0, callbackReply);
                }
            }
            else _out.printDebug("Received multi-cmd packet, decoding failed");

            return;
        }
        else if (cls == crcEncapCmd.GetClass() && cmd == crcEncapCmd.GetCmd())
        {
            if (crcEncapCmd.Decode(data, offset))
            {
                if (_bl->debugLevel >= 4) _out.printInfo("Received CRC encapsulated packet, using decoder, it will look like receiving a regular packet...");

                std::vector<uint8_t>& packet = crcEncapCmd.GetEncCmdPacket();

                if (_bl->debugLevel >= 4)
                {
                    uint16_t crc = ZWAVECommands::Crc16Encap::CalcCrc(packet);
                    _out.printInfo("Packet: " + BaseLib::HelperFunctions::getHexString(packet));
                    if (crcEncapCmd.GetDecCrc() != crc) _out.printInfo("CRC for crc encapsulated packet does not match");
                }

                processPacket(addr, epid, packet, 0, callbackReply);
            }
            else _out.printDebug("Received CRC encapsulated packet, decoding failed");

            return;
        }
        else if (cls == multichancmd.GetClass() && cmd == multichancmd.GetCmd())
        {
            if (multichancmd.Decode(data, offset))
            {
                if (_bl->debugLevel >= 4) _out.printInfo("Received multi channel encapsulation, node id: 0x" + BaseLib::HelperFunctions::getHexString(addr) + " end point: " + std::to_string(int(multichancmd.SourceEndPoint)));

                processPacket(addr, multichancmd.SourceEndPoint, multichancmd.Payload, 0, callbackReply);
            }
            else _out.printDebug("Received multi channel encapsulation packet, decoding failed");

            return;
        }
        else if (cls == multiinstcmd.GetClass() && cmd == multiinstcmd.GetCmd())
        {
            if (multiinstcmd.Decode(data, offset))
            {
                if (_bl->debugLevel >= 4) _out.printInfo("Received multi instance encapsulation...");

                processPacket(addr, multiinstcmd.Instance, multiinstcmd.Payload, 0, callbackReply);
            }
            else _out.printDebug("Received multi instance encapsulation packet, decoding failed");

            return;
        }
    }


    PZWavePacket packet = std::make_shared<ZWavePacket>(data, savePos);
    packet->setSenderAddress(addr);
    packet->endPoint = epid;

    //packet->fakeAddr = GetFakeAddress(addr, epid);

    /*
    offset = savePos;
    if (GD::bl && GD::bl->debugLevel >= 5 && data.size() > size_t(offset))
    {
        DecodedPacket decoded = ZWAVEXml::ZWAVECmdClasses::Decode(GD::family->_commandClasses, data, offset);
        decoded.PrintDecoded();
    }
    */

    raisePacketReceived(packet);

    if (data.size() >= (unsigned int)savePos + 2 && ZWAVEXml::ZWAVECmdClasses::IsWakeupPacket(data[savePos], data[savePos + 1]))
        NotifyWakeup(addr);
}


uint32_t IZWaveInterface::GetFakeAddress(uint32_t addr, uint8_t epid)
{
    return addr | (epid << 8);
}


#ifdef HAS_ZIP

static const unsigned int maxGatewayQueueLen = 100;

IZWaveIPInterface::IZWaveIPInterface(std::shared_ptr<BaseLib::Systems::PhysicalInterfaceSettings> settings)
    : IZWaveInterface(settings),
      gateway(maxGatewayQueueLen), configured(false),
      _services(std::make_shared<ZWAVEServices>())
{
    isIP = true;
    _maxPacketProcessingTime = 15000;
    if(settings->listenThreadPriority == -1)
    {
        settings->listenThreadPriority = 0;
        settings->listenThreadPolicy = SCHED_OTHER;
    }

    if (psk.empty())
    {
        psk = GD::bl->hf.getUBinary(settings->password);

        // just ensure that the psk is of the correct size
        const int len = psk.size();
        if (len > 16) psk.resize(16);
        else if (len > 0 && len < 16)
        {
            static const uint8_t defpass[16] = {0xA1, 0x1C, 0xBD, 0x1F, 0x35, 0x1C, 0x87, 0xB2, 0xA4, 0x3E, 0xE2, 0x81, 0x27, 0x33, 0x8B, 0xAF };
            psk.resize(16);
            std::copy(defpass + len, defpass + 16, psk.begin() + len);
        }

        clientConnections.SetPsk(psk);
    }

    clientConnections.interface = this;
    gateway.interface = this;

    setBrowseAddress();
}

IZWaveIPInterface::~IZWaveIPInterface()
{
    Close();
}

void IZWaveIPInterface::Close()
{
    _services.reset();

    clientConnections.SetDisposed();

    gateway.SetDisposed();
    //gateway.interface = nullptr;

    if (_bl->debugLevel >= 4) _out.printInfo("Stopping client connections...");

    clientConnections.Stop();

    if (_bl->debugLevel >= 4) _out.printInfo("Stopping gateway connection...");

    gateway.Stop();
}


void IZWaveIPInterface::ConnectToGateway(const char* address, int port)
{
    if (clientConnections.Disposed()) return;

    if (psk.empty())
    {
        psk = GD::bl->hf.getUBinary(_settings->password);
        clientConnections.SetPsk(psk);
    }

    if (!gateway.AlreadyConnected(address, port, psk.data(), psk.size()))
    {
        if (_bl->debugLevel >= 4) _out.printInfo("Connecting to the gateway...");

        bool connected = gateway.Start(address, port, psk.data(), psk.size(), true);
        if (connected) ConfigureGateway();
    }
}


bool IZWaveIPInterface::ConfigureGateway()
{
    if (clientConnections.Disposed()) return false;

    // nothing for now, but it might probably in the future check and set the gateway unsolicited destination address and port to the listener ones

    ZWAVECommands::MailboxConfigurationSet cmd;
    cmd.SetMode(0);

    PZWavePacket packet = std::make_shared<ZWavePacket>(cmd.GetEncoded());

    // those two are useless here for now
    packet->setSenderAddress(getAddress());
    packet->setDestinationAddress(gateway.getConnectionAddress());
    packet->port = gateway.getPort();
    packet->setPacketNumber(0);

    gateway.Send(packet);

    if (gateway.WaitForTransmission() == TRANSMIT_OK)
    {
        if (_bl->debugLevel >= 4) _out.printInfo("Mailbox disabled.");

        return true;
    }
    else // try once more!
    {
        gateway.Send(packet);

        if (gateway.WaitForTransmission() == TRANSMIT_OK)
        {
            if (_bl->debugLevel >= 4) _out.printInfo("Mailbox disabled.");

            return true;
        }
    }

    return false;
}

void IZWaveIPInterface::setBrowseAddress()
{
    try
    {
        if(!_settings->host.empty() && !BaseLib::Net::isIp(_settings->host))
        {
            //Assume address is interface name
            _browseAddress = BaseLib::Net::getMyIpAddress(_settings->host);
        }
        else if(_settings->host.empty())
        {
            _browseAddress = BaseLib::Net::getMyIpAddress();
            if(_browseAddress.empty()) _out.printError("Error: No IP address could be found to browse mDNS. Please specify the IP address manually in main.conf.");
        }
        else _browseAddress = _settings->host;
    }
    catch(const std::exception& ex)
    {
        _out.printEx(__FILE__, __LINE__, __PRETTY_FUNCTION__, ex.what());
    }
}

void IZWaveIPInterface::sendPacket(std::shared_ptr<BaseLib::Systems::Packet> packet)
{
    if (_bl->debugLevel >= 4)
    {
        _out.printInfo("Sending packet...");
        _out.printInfo("Packet: " + BaseLib::HelperFunctions::getHexString(*packet->payload()));
    }

    if (gateway.getConnectionAddress() == (uint32_t)packet->destinationAddress())
    {
        if (_bl->debugLevel >= 4) _out.printInfo("Goes to the gateway...");

        if (!gateway.AlreadyConnected(gateway.getConnectionAddress())) gateway.Restart(true);

        gateway.Send(std::static_pointer_cast<ZWavePacket>(packet));
    }
    else
        clientConnections.Send(std::static_pointer_cast<ZWavePacket>(packet));
}

void IZWaveIPInterface::sendPacket(std::shared_ptr<BaseLib::Systems::Packet> packet, bool wakeupDevice, bool secureDevice)
{
    if (_bl->debugLevel >= 4)
    {
        _out.printInfo("Sending packet...");
        _out.printInfo("Packet: " + BaseLib::HelperFunctions::getHexString(*packet->payload()));
    }

    if (gateway.getConnectionAddress() == (uint32_t)packet->destinationAddress())
    {
        if (_bl->debugLevel >= 4) _out.printInfo("Goes to the gateway...");

        if (!gateway.AlreadyConnected(gateway.getConnectionAddress())) gateway.Restart(true);

        gateway.Send(std::static_pointer_cast<ZWavePacket>(packet));
    }
    else
        clientConnections.Send(std::static_pointer_cast<ZWavePacket>(packet), wakeupDevice);
}

bool IZWaveIPInterface::enqueuePacket(std::shared_ptr<BaseLib::Systems::Packet> packet, bool wakeupDevice, bool secureDevice)
{
    if (_bl->debugLevel >= 4)
    {
        _out.printInfo("Enqueue packet...");
        _out.printInfo("Packet: " + BaseLib::HelperFunctions::getHexString(*packet->payload()));
    }

    if (gateway.getConnectionAddress() == (uint32_t)packet->destinationAddress())
    {
        if (_bl->debugLevel >= 4) _out.printInfo("Enqueued to the gateway...");

        return gateway.Enqueue(std::static_pointer_cast<ZWavePacket>(packet));
    }

    return clientConnections.Enqueue(std::static_pointer_cast<ZWavePacket>(packet), wakeupDevice);
}


bool IZWaveIPInterface::tryToSend(uint32_t addr, bool wakeupDevice, bool trymore)
{
    if (_bl->debugLevel >= 4) _out.printInfo("Trying to send...");

    if (gateway.getConnectionAddress() == addr)
    {
        if (_bl->debugLevel >= 4) _out.printInfo("Attempting to send to the gateway...");

        if (!gateway.AlreadyConnected(gateway.getConnectionAddress())) gateway.Restart(true);

        return gateway.TryToSend();
    }

    return clientConnections.TryToSend(addr, wakeupDevice);
}


uint32_t IZWaveIPInterface::GetFakeAddress(uint32_t addr, uint8_t epid) const
{
    if (_services)
        addr = _services->GetNodeID(addr, epid);

    return IZWaveInterface::GetFakeAddress(addr, epid);
}
#endif

}
