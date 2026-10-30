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

#ifndef ZWAVEPEER_H_
#define ZWAVEPEER_H_

#include <cstdint>

#include <homegear-base/BaseLib.h>

#include <list>
#include <atomic>

#include "zwave/ZWAVEService.h"
#include "zwave/DecodedPacket.h"
#include "ZWavePacket.h"
#include "PhysicalInterfaces/IZWaveInterface.h"

#include <thread>

using namespace BaseLib;
using namespace BaseLib::DeviceDescription;

namespace ZWAVEXml
{
class ZWAVECmd;
class ZWAVECmdParam;
}

namespace ZWave
{
class ZWAVEParameter;
class ZWaveCentral;

class ZWavePeer : public BaseLib::Systems::Peer, public BaseLib::Rpc::IWebserverEventSink
{
public:
    ZWavePeer(uint32_t parentID, IPeerEventSink* eventHandler);
    ZWavePeer(int32_t id, std::string serialNumber, uint32_t parentID, IPeerEventSink* eventHandler);
    virtual ~ZWavePeer();

    void removeHooks();
    void init();
    void dispose();


    ZWAVEService service;
    std::mutex serviceMutex;

    std::atomic_bool newlyAdded;


    //Features
    virtual bool wireless()
    {
        return true;
    }

    bool wakeupDevice()
    {
        std::lock_guard<std::mutex> serviceLock(serviceMutex);

        return service.IsWakeupDevice();
    }

    bool secureDevice()
    {
        std::lock_guard<std::mutex> serviceLock(serviceMutex);

        return service.SupportsSecurity();
    }

    //End features

    //{{{ In table variables
    std::string getPhysicalInterfaceId();
    void setPhysicalInterfaceId(std::string);
    //}}}

    std::shared_ptr<IZWaveInterface>& getPhysicalInterface()
    {
        return _physicalInterface;
    }
    virtual void setPhysicalInterface(std::shared_ptr<IZWaveInterface> interface);



    virtual void worker();
    virtual std::string handleCliCommand(std::string command) override;
    void packetReceived(PZWavePacket packet);

    virtual bool load(BaseLib::Systems::ICentral* central) override;
    virtual void savePeers() override {}

    virtual int32_t getChannelGroupedWith(int32_t channel)
    {
        return -1;
    }
    virtual int32_t getNewFirmwareVersion() override
    {
        return 0;
    }
    virtual std::string getFirmwareVersionString(int32_t firmwareVersion) override
    {
        return "1.0";
    }
    virtual bool firmwareUpdateAvailable()
    {
        return false;
    }

    std::string printConfig();

    /**
     * {@inheritDoc}
     */
    virtual void homegearStarted() override;

    /**
     * {@inheritDoc}
     */
    virtual void homegearShuttingDown() override;


    //RPC methods
    virtual PVariable getDeviceInfo(BaseLib::PRpcClientInfo clientInfo, std::map<std::string, bool> fields) override;

    virtual PVariable getConfigParameter(PRpcClientInfo clientInfo, uint32_t channel, std::string name) override;

    virtual PVariable getParamsetDescription(BaseLib::PRpcClientInfo clientInfo, int32_t channel, ParameterGroup::Type::Enum type, uint64_t remoteID, int32_t remoteChannel, bool checkAcls) override;
    virtual PVariable getParamset(BaseLib::PRpcClientInfo clientInfo, int32_t channel, ParameterGroup::Type::Enum type, uint64_t remoteID, int32_t remoteChannel, bool checkAcls) override;


    virtual PVariable getValueFromDevice(std::shared_ptr<Parameter>& parameter, int32_t channel, bool asynchronous) override;
    virtual PVariable getValue(BaseLib::PRpcClientInfo clientInfo, uint32_t channel, std::string valueKey, bool requestFromDevice, bool asynchronous) override;

    virtual PVariable putParamset(BaseLib::PRpcClientInfo clientInfo, int32_t channel, ParameterGroup::Type::Enum type, uint64_t remoteID, int32_t remoteChannel, PVariable variables, bool checkAcls, bool onlyPushing = false) override;
    virtual PVariable setValue(BaseLib::PRpcClientInfo clientInfo, uint32_t channel, std::string valueKey, PVariable value, bool wait) override;
    //End RPC methods

    int SendConfigurationPackets(bool wakeupDevice);
    void SendAllGetPackets(bool wakeupDevice);
    void SendAllGetVerPackets(bool wakeupDevice);
    bool SendConfigSetPackets(bool wakeupDevice);

    bool batteryDeviceNonlock() const
    {
        return service.IsWakeupDevice();
    }

    bool isConfigPending() const
    {
        return !getVerPacketsFinished;
    }

    bool isGetStillOn() const
    {
        return !getPacketsSent || !zwavePlusInfoSent;
    }

    void initializeServiceVariables();

    void RefreshDeviceDescription();

    std::atomic_bool zwavePlusInfoSent;
    std::atomic_bool zwavePlusInfoReceived;
    std::atomic_bool getVerPacketsSent;
    std::atomic_bool getVerPacketsFinished;
    std::atomic_bool getPacketsSent;

    std::thread getThread;
protected:
	class FrameValue
	{
	public:
		std::list<uint32_t> channels;
		std::vector<uint8_t> value;
	};

	class FrameValues
	{
	public:
		std::string frameID;
		std::list<uint32_t> paramsetChannels;
		ParameterGroup::Type::Enum parameterSetType;
		std::map<std::string, FrameValue> values;
	};


    //In table variables:
    std::string _physicalInterfaceId;

    std::atomic_bool _shuttingDown;

    std::shared_ptr<IZWaveInterface> _physicalInterface;

    std::mutex serviceMessagesMutex;

    //{{{ getValueFromDevice
    struct GetValueFromDeviceInfo
    {
        std::mutex getValueMutex;
        std::mutex accessMutex;
        bool requested = false;
        std::mutex conditionMutex;
        std::condition_variable conditionVariable;
        bool mutexReady = false;

        int32_t channel = -1;
        std::string variableName;
        PVariable value;
    };

    GetValueFromDeviceInfo _getValueFromDeviceInfo;
    //}}}

    bool ParsePacketStatic(PZWavePacket packet, std::map<uint32_t, std::shared_ptr<std::vector<std::string>>>& valueKeys, std::map<uint32_t, std::shared_ptr<std::vector<PVariable>>>& rpcValues, bool fromNode);
    bool ParsePacketDynamic(PZWavePacket packet, std::map<uint32_t, std::shared_ptr<std::vector<std::string>>>& valueKeys, std::map<uint32_t, std::shared_ptr<std::vector<PVariable>>>& rpcValues, bool fromNode);
    bool DealWithStaticSpecialParams(std::map<uint32_t, std::shared_ptr<std::vector<std::string>>>& valueKeys, std::map<uint32_t, std::shared_ptr<std::vector<PVariable>>>& rpcValues);

    void AddValueForEvents(std::map<uint32_t, std::shared_ptr<std::vector<std::string>>>& valueKeys, std::map<uint32_t, std::shared_ptr<std::vector<PVariable>>>& rpcValues, int channel, const std::string& valueKey, PVariable variable);

    bool convertFromPacketHook(BaseLib::Systems::RpcConfigurationParameter& parameter, std::vector<uint8_t>& data, PVariable& result) override;


    virtual void loadVariables(BaseLib::Systems::ICentral* central, std::shared_ptr<BaseLib::Database::DataTable>& rows) override;
    virtual void saveVariables() override;

    virtual std::shared_ptr<BaseLib::Systems::ICentral> getCentral() override;

    virtual PParameterGroup getParameterSet(int32_t channel, ParameterGroup::Type::Enum type) override;

    void getValuesFromPacket(PZWavePacket packet, std::vector<FrameValues>& frameValues);

    void GetPeerAddrAndPort(uint32_t& addr, unsigned int& port, uint8_t& epid)
    {
        std::lock_guard<std::mutex> serviceLock(serviceMutex);

        addr = service.GetIpAddress();
        epid = service.GetEndPointID();
        port = service.addr.sin_port;
    }

    void GetPeerAddrAndPortAndCtrl(uint32_t& addr, unsigned int& port, uint8_t& epid, bool &controller)
    {
        std::lock_guard<std::mutex> serviceLock(serviceMutex);

        addr = service.GetIpAddress();
        epid = service.GetEndPointID();
        port = service.addr.sin_port;

        controller = service.IsController();
    }

    void AddSetPacketsToMap(std::map<std::string, std::shared_ptr<Parameter::Packet>>& setPacketsMap, const Struct::iterator& variable, BaseLib::Systems::RpcConfigurationParameter& parameter);

    PZWavePacket ConstructSetOrGetPacket(uint32_t addr, unsigned int port, uint8_t epid, PPacket frame, uint32_t channel, std::unordered_map<uint32_t, std::unordered_map<std::string, BaseLib::Systems::RpcConfigurationParameter>>::iterator channelIterator, const ZWAVEXml::ZWAVECmd* pcmd);
    void ConstructPacket(PZWavePacket packet, uint32_t channel, std::unordered_map<uint32_t, std::unordered_map<std::string, BaseLib::Systems::RpcConfigurationParameter>>::iterator channelIterator, const ZWAVEXml::ZWAVECmd* pcmd);

    static void AddParamToPacket(PZWavePacket packet, int& pos, int startPos, std::vector<uint8_t>& data, const ZWAVEXml::ZWAVECmdParam* param, DecodedPacket& decodedPacketToEncode, const ZWAVEXml::ZWAVECmdParam* prevParam = nullptr);
    bool ConvertComplexValue(const std::string& valueKey, PVariable value, BaseLib::VariableType type, bool recursive = false);


    static void WaitForPacket(const PZWavePacket& packet, bool& packetSent, bool& receivedAck);

    PVariable setValue(BaseLib::PRpcClientInfo clientInfo, uint32_t channel, std::string valueKey, PVariable value, bool wait, bool sendPackets);

    PVariable getChannelZeroVariable(std::string valueKey);

    uint8_t GetSupportedClassVersion(uint8_t classkey);
    void setServiceVariable(const std::string& id);

    void MakeAndEnqueueVersionRequestForClass(uint8_t cls, uint32_t addr, unsigned int port, uint8_t epid,  bool wakeupDevice);
    void MakeAndEnqueueZWaveInfoPlusRequest(uint32_t addr, unsigned int port, uint8_t epid,  bool wakeupDevice);
    void MakeAndEnqueueVersionGetRequest(uint32_t addr, unsigned int port, uint8_t epid,  bool wakeupDevice);
    void MakeAndEnqueueConfigSetRequest(uint32_t addr, unsigned int port, uint8_t epid, bool wakeupDevice, int index, int value, int sz = -1);

    void saveVersionReport();

    bool HandleSpecialPacket(const PZWavePacket& packet);
};


}

#endif
