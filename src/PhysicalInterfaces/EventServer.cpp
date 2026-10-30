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

#include "EventServer.h"

#ifdef HAS_ZIP

#include "../GD.h"
#include "../zwave/Cmd.h"

namespace ZWave
{


EventServer::EventServer(std::shared_ptr<BaseLib::Systems::PhysicalInterfaceSettings> settings) : IZWaveIPInterface(settings), _listenPort(41230)
{
    _out.setPrefix(GD::out.getPrefix() + "Z-Wave Z/IP module \"" + settings->id + "\": ");

    signal(SIGPIPE, SIG_IGN);

    if(!settings)
    {
        _out.printCritical("Critical: Error initializing. Settings pointer is empty.");
        return;
    }

    setListenAddress();
}

EventServer::~EventServer()
{
    try
    {
        listener.Stop();

        listener.interface = nullptr;

        _stopCallbackThread = true;
    }
    catch(const std::exception& ex)
    {
        _out.printEx(__FILE__, __LINE__, __PRETTY_FUNCTION__, ex.what());
    }
}

void EventServer::setListenAddress()
{
    try
    {
        if(!_settings->host.empty() && !BaseLib::Net::isIp(_settings->host))
        {
            //Assume address is interface name
            _listenAddress = BaseLib::Net::getMyIpAddress(_settings->host);
        }
        else if(_settings->host.empty())
        {
            _listenAddress = BaseLib::Net::getMyIpAddress();
            if(_listenAddress.empty()) _out.printError("Error: No IP address could be found to bind the server to. Please specify the IP address manually in main.conf.");
        }
        else _listenAddress = _settings->host;


        if(_settings->port.empty())
        {
            _listenPort = 41231;
        }
        else
        {
            _listenPort = std::stoi(_settings->port);
            if (!_listenPort) _listenPort = 41231;
        }
    }
    catch(const std::exception& ex)
    {
        _bl->out.printEx(__FILE__, __LINE__, __PRETTY_FUNCTION__, ex.what());
    }
}

void EventServer::startListening()
{
    listener.interface = this;

    if (psk.empty())
    {
        psk = GD::bl->hf.getUBinary(_settings->password);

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

    IZWaveIPInterface::startListening();

    listener.Start(_listenAddress.c_str(), _listenPort, psk.data(), psk.size());
}

void EventServer::stopListening()
{
    listener.interface = nullptr;

    listener.Stop();

    IZWaveIPInterface::stopListening();

    configured = false;
}


bool EventServer::ConfigureGateway()
{
    if (!configured)
    {
        uint32_t addr = 0;
        if (inet_pton(AF_INET, _listenAddress.c_str(), &addr) == 1)
        {
            ZWAVECommands::GatewayUnsolicitedDestinationSet cmd;

            cmd.SetAddressIpV4(addr);
            cmd.SetPort(_listenPort);

            if (_bl->debugLevel >= 4) _out.printInfo("Configuring address: " + _listenAddress + " port: " + std::to_string(_listenPort) + " as unsolicited address on gateway");

            PZWavePacket packet = std::make_shared<ZWavePacket>(cmd.GetEncoded());

            // those two are useless here for now
            packet->setSenderAddress(addr);
            packet->setDestinationAddress(gateway.getConnectionAddress());
            packet->port = gateway.getPort();
            packet->setPacketNumber(0);

            gateway.Send(packet);
            if (gateway.WaitForTransmission() == TRANSMIT_OK)
            {
                if (_bl->debugLevel >= 4) _out.printInfo("Unsolicited address configuration succeeded.");

                configured = IZWaveIPInterface::ConfigureGateway();
            }
            else // try once more!
            {
                gateway.Send(packet);
                if (gateway.WaitForTransmission() == TRANSMIT_OK)
                {
                    if (_bl->debugLevel >= 4) _out.printInfo("Unsolicited address configuration succeeded.");

                    configured = IZWaveIPInterface::ConfigureGateway();
                }
            }
        }
    }

    if (configured) clientConnections.TryToSend(0, false); // the battery ones will send at wakeup

    return configured;
}

}

#endif
