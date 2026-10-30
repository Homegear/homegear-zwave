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

#ifndef ZWAVECENTRAL_H_
#define ZWAVECENTRAL_H_

#include <cstdint>

#include "../config.h"
#include <homegear-base/BaseLib.h>
#include "ZWavePeer.h"
#include "ZWavePacket.h"

#include <memory>
#include <mutex>
#include <string>
#include <atomic>

class ZWAVEService;
class ZWAVEServices;

namespace ZWave
{

class ZWaveCentral : public BaseLib::Systems::ICentral
{
public:
    typedef std::map<uint32_t, uint32_t> DeviceVersionsMap;

    explicit ZWaveCentral(ICentralEventSink* eventHandler);
    explicit ZWaveCentral(uint32_t deviceType, std::string serialNumber, ICentralEventSink* eventHandler);
    virtual ~ZWaveCentral();
    virtual void dispose(bool wait = true) override;

    virtual std::string handleCliCommand(std::string command) override;

    virtual bool onPacketReceived(std::string& senderID, std::shared_ptr<BaseLib::Systems::Packet> packet) override;

    uint64_t getPeerIdFromSerial(std::string serialNumber)
    {
        std::shared_ptr<ZWavePeer> peer(getPeer(serialNumber));
        if(peer) return peer->getID();

        return 0;
    }

    std::shared_ptr<ZWavePeer> getPeer(uint64_t id);
    std::shared_ptr<ZWavePeer> getPeer(uint32_t addr);
    std::shared_ptr<ZWavePeer> getPeer(std::string serialNumber);

    void updatePeer(ZWAVEService *service, const std::string& interfaceID);
    uint32_t createDeviceForService(const ZWAVEService *service);
    void deletePeer(const ZWAVEService *service);
    void refreshPeers(ZWAVEServices* services, const std::string& interfaceID);

    virtual PVariable createDevice(BaseLib::PRpcClientInfo clientInfo, int32_t deviceType, std::string serialNumber, int32_t address, int32_t firmwareVersion, std::string interfaceId) override;
    virtual PVariable deleteDevice(BaseLib::PRpcClientInfo clientInfo, std::string serialNumber, int32_t flags) override;
    virtual PVariable deleteDevice(BaseLib::PRpcClientInfo clientInfo, uint64_t peerID, int32_t flags) override;
    virtual PVariable getPairingState(BaseLib::PRpcClientInfo clientInfo) override;
    virtual PVariable setInstallMode(BaseLib::PRpcClientInfo clientInfo, bool on, uint32_t duration, BaseLib::PVariable metadata, bool debugOutput = true) override;
    virtual PVariable setRemoveMode(BaseLib::PRpcClientInfo clientInfo, bool on, uint32_t duration = 60, bool debugOutput = true);

    virtual PVariable setRemoveFailedMode(BaseLib::PRpcClientInfo clientInfo, uint8_t nodeID, bool on, uint32_t duration = 60, bool debugOutput = true);
    virtual PVariable setReplaceFailedMode(BaseLib::PRpcClientInfo clientInfo, uint8_t nodeID, bool on, uint32_t duration = 60, bool debugOutput = true);

#ifdef NETWORK_UPDATE
    virtual PVariable setNetworkUpdateMode(BaseLib::PRpcClientInfo clientInfo, bool on, uint32_t duration = 60, bool debugOutput = true);
#endif

#ifdef ZWAVE_LEARN
    virtual PVariable setLearnMode(BaseLib::PRpcClientInfo clientInfo, bool on, uint32_t duration = 60, bool debugOutput = true);
#endif // ZWAVE_LEARN

    PVariable setHealMode(bool on, uint32_t duration, bool all = true, bool debugOutput = true);

    //PVariable setBackupMode(bool debugOutput = true);

    void deletePeerByAddr(uint32_t addr);

    bool RemovePeerFromArrays(uint64_t id);
    void AddPeerIntoArrays(std::shared_ptr<ZWavePeer> peer);
    bool WaitForPeer(std::shared_ptr<ZWavePeer>& peer, unsigned int use_count);

    void AddPairingMessage(const std::string& messageId, const std::string& variable = "");
    void AddPairingState(uint64_t peerId, const std::string& state, const std::string& messageId = "");
protected:
    std::atomic_bool _stopWorkerThread;
    std::thread _workerThread;

    std::atomic_bool _allowDeletePeer;
    std::atomic_bool _stopPairingModeThread;
    std::mutex _pairingModeThreadMutex;
    std::thread _pairingModeThread;

    std::atomic<uint32_t> _deviceTypeCounter;

    std::map<uint64_t, DeviceVersionsMap> _devicesTypeMap;
    std::mutex _devicesTypeMutex;
    //std::mutex _pairMutex;

    std::atomic_bool _highPowerAdmin;

    virtual void loadPeers() override;
    virtual void savePeers(bool full) override;
    virtual void loadVariables() override {}
    virtual void saveVariables() override {}
    void deletePeer(uint64_t id);

    std::shared_ptr<ZWavePeer> createPeer(uint32_t deviceType, int32_t address, std::string serialNumber, bool save = true);
    virtual void worker();
    virtual void init();

    void pairingModeTimer(int32_t duration, bool debugOutput = true);

#ifdef ZWAVE_LEARN
    std::atomic_bool  _learnMode;

    void learnModeTimer(int32_t duration, bool debugOutput = true);
#endif // ZWAVE_LEARN

    std::atomic_bool _healOn;

    void healModeTimer(int32_t duration, bool debugOutput = true);
};

}

#endif
