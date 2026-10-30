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

#ifndef IZWAVEINTERFACE_H_
#define IZWAVEINTERFACE_H_

#include <cstdint>

#include <limits>

#include "../../config.h"

#include <homegear-base/BaseLib.h>

#include "../zwave/ZIPClient.h"
#include "../zwave/ZWAVEServices.h"
#include "ZWAVEClientConnections.h"

class ZWAVEService;

namespace ZWave
{

class TransportSessionsRX;

class IZWaveInterface : public BaseLib::Systems::IPhysicalInterface
{
public:
    explicit IZWaveInterface(std::shared_ptr<BaseLib::Systems::PhysicalInterfaceSettings> settings);
    virtual ~IZWaveInterface();

    bool isIP;
    std::vector<uint8_t> psk;
    std::vector<uint8_t> pskS21;
    std::vector<uint8_t> pskS22;
    std::vector<uint8_t> pskS23;

    virtual void startListening() override
    {
        BaseLib::Systems::IPhysicalInterface::startListening();
    }
    virtual void stopListening() override
    {
        BaseLib::Systems::IPhysicalInterface::stopListening();
    }

    virtual void Close() {}

    static uint32_t GetFakeAddress(uint32_t addr, uint8_t epid);

    virtual void PairOn(bool highPower) {}
    virtual void SecurePairOn(bool highPower, bool S2, int S2Level, bool GrantOnlyMaxLevel, const std::vector<uint8_t>& dskTest)
    {
        PairOn(highPower);
    }
    virtual void PairOff(bool highPower) {}
    virtual void AbortInclusion(uint8_t nodeId = 0xff) {}
    virtual void RemoveFailedNode(uint8_t nodeId) {}
    virtual void ReplaceFailedNode(uint8_t nodeId) {}
    virtual void NetworkReset() {}

#ifdef NETOPWRK_UPDATE
    virtual void NetworkUpdate() {}
#endif // NETOPWRK_UPDATE

#ifdef ZWAVE_LEARN
    virtual void SetLearnMode(bool on) {}
#endif

    virtual void Heal(bool all) {}
    virtual void AbortHeal() {}

    /*
    virtual void Backup() {}
    virtual void Restore() {}
    */

    virtual void sendPacket(std::shared_ptr<BaseLib::Systems::Packet> packet) {}

    virtual void sendPacket(std::shared_ptr<BaseLib::Systems::Packet> packet, bool wakeupDevice, bool secureDevice) {};
    virtual void sendPacket(std::shared_ptr<BaseLib::Systems::Packet> packet, bool wakeupDevice) {};

    // TODO: if ZIP is enabled, implement it for it, too
    virtual void sendPacketImmediately(std::shared_ptr<BaseLib::Systems::Packet> packet) {}


    virtual bool enqueuePacket(std::shared_ptr<BaseLib::Systems::Packet> packet, bool wakeupDevice, bool secureDevice)
    {
        return false;
    };
    virtual bool enqueuePacket(std::shared_ptr<BaseLib::Systems::Packet> packet, bool wakeupDevice)
    {
        return false;
    };
    virtual bool tryToSend(uint32_t addr, bool wakeupDevice, bool trymore = false)
    {
        return false;
    };

    virtual void processPacket(uint32_t addr, uint8_t epid, std::vector<uint8_t>& data, int offset, uint8_t callbackReply);

    virtual void SetVersionForClass(uint32_t addr, uint8_t cls, uint8_t version, uint8_t epid) {}

    virtual void NotifyWakeup(uint32_t addr) {}

    virtual void LoadedService(ZWAVEService* service) {}

    virtual bool isNetworkDevice() override { return false; }

    virtual bool IsInNetworkAdminMode() const { return false; }
    virtual double TimeSinceLastAdminStage() { return std::numeric_limits<double>::max(); }

    virtual void TriggerTransportTimeout() {}
    virtual void TXTransportSessionCompleted() {}
    virtual void RXTransportSessionCompleted() {}

    /*
    void SetLastPacketReceived()
    {
        std::lock_guard<std::mutex> lock(lastPacketMutex);

        lastPacketTime = std::chrono::system_clock::now();
    }

    std::chrono::time_point<std::chrono::system_clock> GetLastPacketReceived()
    {
        std::lock_guard<std::mutex> lock(lastPacketMutex);

        return lastPacketTime;
    }
    */

protected:
    BaseLib::SharedObjects* _bl = nullptr;
    BaseLib::Output _out;

    TransportSessionsRX* transportSessionsRX;

    //std::mutex lastPacketMutex;
    //std::chrono::time_point<std::chrono::system_clock> lastPacketTime;

    virtual void rawSend(const std::vector<uint8_t>& packet) {}
    static void addCrc8(std::vector<uint8_t>& packet);
    static uint8_t getCrc8(const std::vector<uint8_t>& packet);
};


#ifdef HAS_ZIP


class IZWaveIPInterface : public IZWaveInterface
{
public:
    IZWaveIPInterface(std::shared_ptr<BaseLib::Systems::PhysicalInterfaceSettings> settings);
    virtual ~IZWaveIPInterface();

    virtual std::string listenAddress() = 0;

    void ConnectToGateway(const char* address, int port = DTLS_PORT);
    virtual bool ConfigureGateway();

    virtual void NotifyWakeup(uint32_t addr)
    {
        if (addr != gateway.getConnectionAddress())
            clientConnections.NotifyWakeup(addr);
    }

    virtual void PairOn(bool highPower) override
    {
        if (!gateway.AlreadyConnected(gateway.getConnectionAddress())) gateway.Restart(true);

        gateway.PairOn(highPower);
    }
    virtual void SecurePairOn(bool highPower, bool S2, int S2level, bool GrantOnlyMaxLevel, const std::vector<uint8_t>& dskTest) override
    {
        if (!gateway.AlreadyConnected(gateway.getConnectionAddress())) gateway.Restart(true);

        gateway.SecurePairOn(highPower);
    }

    virtual void PairOff(bool highPower) override
    {
        if (!gateway.AlreadyConnected(gateway.getConnectionAddress())) gateway.Restart(true);

        gateway.PairOff(highPower);
    }

    virtual void RemoveFailedNode(uint8_t nodeId) override
    {
        if (!gateway.AlreadyConnected(gateway.getConnectionAddress())) gateway.Restart(true);

        gateway.RemoveFailedNode(nodeId);
    }

    virtual void ReplaceFailedNode(uint8_t nodeId) override
    {
        if (!gateway.AlreadyConnected(gateway.getConnectionAddress())) gateway.Restart(true);

        gateway.ReplaceFailedNode(nodeId);
    }

    virtual void AbortInclusion(uint8_t nodeId = 0xff) override
    {
        if (!gateway.AlreadyConnected(gateway.getConnectionAddress())) gateway.Restart(true);

        gateway.AbortInclusion();
    }

    virtual void NetworkUpdate() override
    {
        if (!gateway.AlreadyConnected(gateway.getConnectionAddress())) gateway.Restart(true);

        gateway.NetworkUpdate();
    }

    virtual void NetworkReset() override
    {
        if (!gateway.AlreadyConnected(gateway.getConnectionAddress())) gateway.Restart(true);

        gateway.NetworkReset();
    }

    virtual void SetLearnMode(bool on) override
    {
        if (!gateway.AlreadyConnected(gateway.getConnectionAddress())) gateway.Restart(true);

        gateway.SetLearnMode(on);
    }

    void Browse()
    {
        if (_services) _services->Browse(_browseAddress.c_str());
    }

    virtual void sendPacket(std::shared_ptr<BaseLib::Systems::Packet> packet) override;
    virtual void sendPacket(std::shared_ptr<BaseLib::Systems::Packet> packet, bool wakeupDevice, bool secureDevice) override;
    virtual void sendPacket(std::shared_ptr<BaseLib::Systems::Packet> packet, bool wakeupDevice) override
    {
        sendPacket(packet, wakeupDevice, false);
    }

    virtual bool enqueuePacket(std::shared_ptr<BaseLib::Systems::Packet> packet, bool wakeupDevice, bool secureDevice);
    virtual bool enqueuePacket(std::shared_ptr<BaseLib::Systems::Packet> packet, bool wakeupDevice)
    {
        return enqueuePacket(packet, wakeupDevice, false);
    }

    virtual bool tryToSend(uint32_t addr, bool wakeupDevice, bool trymore = false);

    virtual void Close();


    virtual void SetVersionForClass(uint32_t addr, uint8_t cls, uint8_t version, uint8_t epid)
    {
        if (_services) _services->SetVersionForClass(addr, cls, version, epid);
    }

    virtual uint32_t GetFakeAddress(uint32_t addr, uint8_t epid) const override;
protected:
    ZWAVEClientConnections clientConnections;

    ZWAVEClientConnection gateway;

    std::string _browseAddress;
    std::atomic_bool configured;

public:
    std::shared_ptr<ZWAVEServices> _services;

protected:
    void setBrowseAddress();
};

#endif // HAS_ZIP

}

#endif
