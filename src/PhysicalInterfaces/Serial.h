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

#ifndef SERIAL_H
#define SERIAL_H

#include <cstdint>

#include <map>

#include "../GD.h"

#include "../utils/Threading.h"
#include "../utils/Event.h"
#include "../utils/CallbackTimer.h"

#include "IZWaveInterface.h"
#include "../ZWavePacket.h"
#include "../zwave/Nonce.h"
#include "ZWaveFunctionIds.h"
#include "ZWaveResponseCodes.h"
#include "../zwave/ZWAVEService.h"

#include "SerialQueues.h"
#include "SerialAdmin.h"
#include "SerialSecurity0.h"
#include "SerialSecurity2.h"
#include "SerialHL.h"

#include "../zwave/TransportSession.h"

namespace ZWave
{



template<class Impl> class Serial : public IZWaveInterface
{
    friend class SerialAdmin<Serial>;
    friend Impl;
    friend class SerialQueues<Serial>;
    friend class SerialSecurity0<Serial>;
    friend class SerialSecurity2<Serial>;
    friend class SerialHL<Serial>;
public:
    explicit Serial(std::shared_ptr<BaseLib::Systems::PhysicalInterfaceSettings> settings);
    virtual ~Serial();

    virtual void startListening() override;
    virtual void stopListening() override;
    virtual void setup(int32_t userID, int32_t groupID, bool setPermissions);


    virtual void PairOn(bool highPower) override
    {
        networkAdmin.PairOn(highPower);
    }

    virtual void SecurePairOn(bool highPower, bool S2, int S2level, bool GrantOnlyMaxLevel, const std::vector<uint8_t>& dskTest) override
    {
        networkAdmin.SecurePairOn(highPower, S2, S2level, GrantOnlyMaxLevel, dskTest);
    }

    virtual void PairOff(bool highPower) override
    {
        networkAdmin.PairOff(highPower);
    }

    virtual void AbortInclusion(uint8_t nodeId = 0xff) override
    {
        networkAdmin.AbortInclusion(nodeId);
    }

    virtual void RemoveFailedNode(uint8_t nodeId) override
    {
        networkAdmin.RemoveFailedNode(nodeId);
    }

    virtual void ReplaceFailedNode(uint8_t nodeId) override
    {
        networkAdmin.ReplaceFailedNode(nodeId);
    }

    virtual void NetworkReset() override
    {
        networkAdmin.NetworkReset();
    }

#ifdef NETWORK_UPDATE
    virtual void NetworkUpdate() override
    {
        networkAdmin.NetworkUpdate();
    }
#endif

// NOTE: this is useful only if one wants to add this controller to an existing zwave network
// it's of no use for the zwave module unless the process also makes this controller the primary controller
// but even in such a case there is a problem that would require some changes: the code assumes that from the
// beginning, this node is SUC/SIS and has node id 1
// I guess for adding it later in the network it should support a node id different than 1.
// It can be done but I'm not sure it's worth it.
#ifdef ZWAVE_LEARN
    virtual void SetLearnMode(bool on) override
    {
        networkAdmin.SetLearnMode(on);
    }
#endif

    virtual void Heal(bool all) override
    {
        _bl->threadManager.join(healThread);
        _bl->threadManager.start(healThread, true, &SerialAdmin<Serial<Impl>>::HealNetwork, &networkAdmin, !all);
    }

    virtual void AbortHeal() override
    {
        networkAdmin.AbortHeal();
    }

    /*
    virtual void Backup() override;
    virtual void Restore() override;
    */

    virtual bool isOpen() override
    {
        return serialImplementation.IsOpen();
    }

    virtual void sendPacket(std::shared_ptr<BaseLib::Systems::Packet> packet) override;
    virtual void sendPacket(std::shared_ptr<BaseLib::Systems::Packet> packet, bool wakeupDevice, bool secureDevice) override;
    virtual void sendPacket(std::shared_ptr<BaseLib::Systems::Packet> packet, bool wakeupDevice) override
    {
        PZWavePacket myPacket(std::static_pointer_cast<ZWavePacket>(packet));
        const bool secureDev = Security0.IsSecurePacket(myPacket);

        sendPacket(packet, wakeupDevice, secureDev);
    }

    virtual void sendPacketImmediately(std::shared_ptr<BaseLib::Systems::Packet> packet) override;

    virtual bool enqueuePacket(std::shared_ptr<BaseLib::Systems::Packet> packet, bool wakeupDevice, bool secureDevice) override
    {
        return queues.enqueuePacket(packet, wakeupDevice, secureDevice);
    }

    virtual bool enqueuePacket(std::shared_ptr<BaseLib::Systems::Packet> packet, bool wakeupDevice) override
    {
        bool secureDev = false;

        {
            PZWavePacket myPacket(std::static_pointer_cast<ZWavePacket>(packet));
            secureDev = Security0.IsSecurePacket(myPacket);
        }

        return queues.enqueuePacket(packet, wakeupDevice, secureDev);
    }

    bool enqueueTransportPacket(std::shared_ptr<BaseLib::Systems::Packet> packet)
    {
        return queues.enqueueTransportPacket(packet);
    }

    virtual bool tryToSend(uint32_t addr, bool wakeupDevice, bool trymore = false) override;

    virtual void NotifyWakeup(uint32_t addr) override;

    virtual void SetVersionForClass(uint32_t addr, uint8_t cls, uint8_t version, uint8_t epid) override;

    virtual void LoadedService(ZWAVEService* service) override;

    bool IsVersionRetrievedInRootDevice(uint32_t addr, uint8_t cls);
    bool SupportsVersion(uint8_t nodeId, uint8_t channel);
    bool SupportsTransportSession(uint8_t nodeId);
    void RemoveSentPacket(PZWavePacket packet, bool successSending);

    bool DoesServiceExist(const uint8_t nodeId)
    {
        std::lock_guard<std::mutex> lock(_servicesMutex);
        return services.find(nodeId) != services.end();
    }

    bool IsServiceSecuredS2(const uint8_t nodeId)
    {
        std::lock_guard<std::mutex> lock(_servicesMutex);
        if (services.find(nodeId) != services.end())
        {
            if (services[nodeId].isSecured2)
                return true;
        }

        return false;
    }

    bool IsInclusion() const
    {
        return _Caps & 0x4;
    }
    bool IsSecondary() const
    {
        return _initCaps & 0x4;
    }
    bool IsPrimary() const
    {
        return !IsSecondary();
    }
    bool IsStaticUpdate() const
    {
        return _initCaps & 0x8;
    }

    // callback id cannot be zero, if it's zero is considered as 'no callback'
    uint8_t getNextCallbackId()
    {
        uint8_t val = ++_callbackID;
        if (val < 12 || 0xff == val)
            _callbackID = 12;
        return val ? val : 11;
    }
    uint8_t getNextSequenceNumber()
    {
        uint8_t val = ++_sequenceNo;
        if (val > 0xf)
            _sequenceNo = 0;
        return val > 0xf ? 0x0 : val;
    }

    void ResetStick();
    void SoftResetStick(); // just sends the command
    void SoftResetStickWait(); // waits and reopens

    virtual bool IsInNetworkAdminMode() const override
    {
        return networkAdmin._networkManagement;
    }
    virtual double TimeSinceLastAdminStage() override
    {
        return networkAdmin.GetTimeSinceLastStage();
    }

    uint8_t GetAdminNodeID() const
    {
        return networkAdmin.GetAdminNodeId();
    }


    static void RemoveCrcAndCallback(std::vector<uint8_t>& response)
    {
        int len = response.size();
        if (Serial::function(response) == (uint8_t)ZWaveFunctionIds::APPLICATION_COMMAND_HANDLER /*|| function(response) == (uint8_t)ZWaveFunctionIds::ZW_APPLICATION_COMMAND_HANLDER_BRIDGE*/)
        {
            if (len > 0)
            {
                --len;
                response.resize(len); // take the crc out, it was already checked
            }
        }
        else if (len > 1)
        {
            len -= 2;
            response.resize(len); // take the crc out and callback id, it was already checked
        }

        if (CmdFunction(response))
        {
            // this is new, not enough tests yet, might be buggy!!!!!
            const int cmdlen = LengthForCommand(response);
            if (cmdlen > 0) // just in case something buggy lets it zero
            {
                const int expectedLen = CommandIndex(response) + cmdlen;
                if (expectedLen < len)
                    response.resize(expectedLen);
            }
        }
    }

    virtual void TriggerTransportTimeout() override
    {
        //curSendingPacket.reset();
        // this sets the active session to 0:
        PZWavePacket packet;
        HighLevel.transportSessionsTX->SetPacket(packet);

        ReceivedResponse(false);

        //curSendingPacket.reset(); // ????
    }

    virtual void TXTransportSessionCompleted() override;
    virtual void RXTransportSessionCompleted() override;

protected:
    class Request
    {
    public:
        std::mutex accessMutex;
        uint16_t packetType = 0;

        ZWaveUtils::Event event;

        bool resend = false;
        std::vector<uint8_t> request;
        std::vector<uint8_t> response;

        uint8_t callbackId = 0;
        uint8_t nodeId = 0;
        bool waitForCallback = false;
        bool waitForResponse = false;
        uint8_t cls = 0;
        uint8_t cmd = 0;
        uint8_t nrResends = 0;

        std::atomic_bool waiting;

        ZWaveUtils::Event waitingEvent;

        Request() : waiting(false) {}
        virtual ~Request() {}

        void Notify()
        {
            event.SetFlag();
            event.NotifyAll();

            // ensure notification is received and there is no more waiting for the packet!
            //if (waiting) waitingEvent.WaitMilliseconds(1000);
        }

        bool NotifyResend()
        {
            bool result = false;

            accessMutex.lock();

            if (nrResends < 3) // only 3 retransmissions as in 6.3 retransmission in Serial API Host Appl. Prg. Guide
            {
                resend = true;
                ++nrResends;
                result = true;
            }
            else
            {
                resend = false;
                nrResends = 0;
            }
            accessMutex.unlock();

            Notify();

            return result;
        }

        void Unset()
        {
            event.ResetFlag();
        }

        void Clear()
        {
            //std::lock_guard<std::mutex> lock(accessMutex);
            packetType = 0;
            callbackId = 0;
            nodeId = 0;
            waitForCallback = false;
            waitForResponse = false;
            cmd = 0;
            cls = 0;
            nrResends = 0;
            request.clear();
            response.clear();
        }

        void NotifyIfExpectedAndNotWait(uint16_t pType, const std::vector<uint8_t>& data)
        {
            accessMutex.lock();
            if(packetType != 0 && packetType == pType && !waitForCallback && !waitForResponse)
            {
                response = data;
                resend = false;
                accessMutex.unlock();

                Notify();
            }
            else
                accessMutex.unlock();
        }
    };

    static const std::map<unsigned char, std::string> _zWaveFunctionIds;
    static const std::map<unsigned char, std::string> _zWaveControllerCapabilities;
    static const std::map<unsigned char, std::string> _zWaveInitCapabilities;
    static const std::map<unsigned char, std::string> _zWaveType6;


    uint16_t _manufacturerId = 0;
    uint16_t _productType = 0;
    uint16_t _productId = 0;

    uint32_t _homeId = 0;
    uint8_t _sucNodeId = 0;
    uint8_t _controlNodeId = 0;

    std::vector<uint8_t> _virtualNodes;
    std::vector<uint8_t> _nodesList;

    bool VirtualNode(uint8_t nodeId) const
    {
        --nodeId;

        uint8_t byte = nodeId >> 3;
        uint8_t bit = 1 << (nodeId & 0x7);

        return _virtualNodes.at(byte) & bit;
    }

    uint8_t _initVersion = 0;
    uint8_t _initCaps = 0;
    uint8_t _Caps = 0;

    std::mutex _servicesMutex;
    std::map<uint16_t, ZWAVEService> services; // map of services

    std::array<uint8_t, 32> _random;

    Request _request;

    std::atomic_bool _initComplete;
    std::thread _initThread;

    Impl serialImplementation;


    SerialQueues<Serial<Impl>> queues;

    std::atomic<uint8_t> _callbackID;
    std::atomic<uint8_t> _sequenceNo;

    PZWavePacket curSendingPacket;

    std::mutex _cmdAccessMutex;

    std::vector<int32_t> _supportedFunctions;

    SerialAdmin<Serial<Impl>> networkAdmin;

    SerialSecurity0<Serial<Impl>> Security0;
    SerialSecurity2<Serial<Impl>> Security2;

    SerialHL<Serial<Impl>> HighLevel;

    uint8_t _version = 0;
    uint8_t _revision = 0;

    std::thread healThread;

    ZWaveUtils::Event infoReadyEvent;

    std::atomic_int retryno;
    std::atomic_int infoNode;

    // to avoid duplicates notifications
    std::mutex lastResponseCallbackMutex;
    std::map<uint8_t, uint8_t> lastResponseCallback;

    void RetryInit();

    bool IsFunctionSupported(int32_t funcID) const;

    bool HandleSpecialFunction(const std::vector<uint8_t>& data);

    void RemoveNodeFromServices(uint8_t nodeId);

    virtual void processPacket(uint32_t addr, uint8_t epid, std::vector<uint8_t>& data, int offset, uint8_t callbackReply) override;

    // the high power option does not seem to have much influence here
    bool sendCmdPacket(uint8_t nodeId, uint8_t callbackid, std::vector<uint8_t>& packet, uint8_t options = uint8_t(ZWaveTransmitOptions::TransmitACK) | uint8_t(ZWaveTransmitOptions::TransmitAutoRoute) | uint8_t(ZWaveTransmitOptions::TransmitExplore) /*| uint8_t(ZWaveTransmitOptions::TransmitHighPower)*/);
    bool sendCmdPacketWaitResponse(uint8_t nodeId, uint8_t callbackid, std::vector<uint8_t>& packet, uint8_t cls, uint8_t cmd, std::vector<uint8_t> &response, unsigned int seconds = 6, uint8_t options = uint8_t(ZWaveTransmitOptions::TransmitACK) | uint8_t(ZWaveTransmitOptions::TransmitAutoRoute) | uint8_t(ZWaveTransmitOptions::TransmitExplore) /*| uint8_t(ZWaveTransmitOptions::TransmitHighPower)*/);


    static std::vector<uint8_t> PackCmdPacket(uint8_t nodeId, uint8_t callbackid, const std::vector<uint8_t>& packet, uint8_t options = uint8_t(ZWaveTransmitOptions::TransmitACK) | uint8_t(ZWaveTransmitOptions::TransmitAutoRoute) | uint8_t(ZWaveTransmitOptions::TransmitExplore) /*| uint8_t(ZWaveTransmitOptions::TransmitHighPower)*/);

    void getResponse(uint16_t packetType, const std::vector<uint8_t>& requestPacket, std::vector<uint8_t>& responsePacket, uint8_t nodeId = 1, int retries = 1, uint8_t callbackId = 0, bool waitForCallback = false, bool waitForResponse = false, uint8_t cls = 0, uint8_t cmd = 0, uint8_t timeoutSecs = 5);

    bool init();
    void reconnect();
    void reconnectNoClose();
    void processRawPacket(std::vector<uint8_t>& data);
    //void _processRawPacket(std::vector<uint8_t> data);

    void HandleAckCanNack(uint8_t code);

    //********************************************************************************************************************************************


    typedef ZWaveUtils::WorkerThreadsPool<Serial, std::vector<uint8_t>> ProcessPacketsThreadsPool;
    friend ProcessPacketsThreadsPool;

    ProcessPacketsThreadsPool m_processPacketsThreadsPool;

    void AddPacketToProcessQueue(const std::vector<uint8_t>& data)
    {
        m_processPacketsThreadsPool.AddJob(data);
    }

    void ProcessJob(std::vector<uint8_t>& packet)
    {
        processRawPacket(packet);
    }

    //********************************************************************************************************************************************

    class TryToSendJob
    {
    public:
        TryToSendJob(uint32_t addr, bool wakeupDevice, bool trymore)
            : m_addr(addr), m_wakeupDevice(wakeupDevice), m_trymore(trymore)
        {
        }

        uint32_t m_addr;
        bool m_wakeupDevice;
        bool m_trymore;
    };


    typedef ZWaveUtils::WorkerThread<Serial, TryToSendJob> TryToSendWorker;
    friend TryToSendWorker;

    TryToSendWorker m_tryToSendWorker;

    void ProcessJob(const TryToSendJob& job)
    {
        _tryToSend(job.m_addr, job.m_wakeupDevice, job.m_trymore);
    }

    void _tryToSend(uint32_t addr, bool wakeupDevice, bool trymore);

    //********************************************************************************************************************************************

    // might turn this into a generic class

    class WaitingThread
    {
    public:

        explicit WaitingThread(Serial* parent)
        : _stopCallbackThread(false), m_parent(parent)
        {
        }

        ~WaitingThread()
        {
            Stop();
        }

        void Start()
        {
            m_parent->_bl->threadManager.start(waitingThread, true, &WaitingThread::waitForCmdThread, this);
        }

        void Stop()
        {
            _stopCallbackThread = true;

            if (waitingThread.joinable())
            {
                waitThreadWaitingEvent.SetFlag();
                waitThreadWaitingEvent.NotifyOne();

                StartWaiting(0, 0);

                waitThreadCv.notify_all();
                NotifyCmdFinished();
                m_parent->_bl->threadManager.join(waitingThread);
            }
        }

        class WaitJob
        {
        public:
            WaitJob() : m_addr(0), m_seconds(3) {}
            WaitJob(uint8_t addr, int seconds = 3) : m_addr(addr), m_seconds(seconds) {}


            int GetSeconds() const
            {
                return m_seconds;
            }

            uint8_t m_addr;
            int m_seconds;
        };



        void NotifyCmdFinished()
        {
            cmdFinishedEvent.SetFlag();
            cmdFinishedEvent.NotifyAll();
        }

        void UnsetCmdFinished()
        {
            cmdFinishedEvent.ResetFlag();
        }

        void WaitForWaitThreadToFinishJob()
        {
            waitThreadWaitingEvent.Wait();
        }

        void StartWaiting(uint8_t nodeId, int seconds = 3)
        {
            WaitJob newJob(nodeId, seconds);
            StartWaiting(newJob);
        }

        void StartWaiting(const WaitJob& job)
        {
            {
                std::lock_guard<std::mutex> lck(waitThreadMutex);
                waitJob = job;
                waitWakeup = true;
            }
            UnsetCmdFinished();
            waitThreadCv.notify_one(); // 'restarts' the waiting thread
        }

        void NotifyReady()
        {
            waitThreadWaitingEvent.SetFlag();
            waitThreadWaitingEvent.NotifyOne();
        }

        void RestartWaitThread(uint8_t nodeId, int seconds)
        {
            m_parent->_out.printInfo("Restarting the waiting thread, or else it might timeout");

            NotifyCmdFinished(); // finish the waiting thread, or else it might timeout
            WaitForWaitThreadToFinishJob();
            UnsetCmdFinished();
            StartWaiting(nodeId, seconds);
            m_parent->_out.printInfo("Restarted");
        }

        void waitForCmdThread()
        {
            WaitJob theJob;

            while (!_stopCallbackThread)
            {
                NotifyReady();

                // waits for a 'waiting' job
                {
                    std::unique_lock<std::mutex> waitThreadLock(waitThreadMutex);
                    while (!waitWakeup)
                        waitThreadCv.wait(waitThreadLock, [this] {return waitWakeup;});
                    waitWakeup = false;

                    theJob = waitJob;
                }

                if (_stopCallbackThread)
                    return;

                // executes the 'waiting' job

                m_parent->_out.printInfo("Waiting thread started");

                if (!cmdFinishedEvent.WaitSeconds(theJob.m_seconds))
                {
                    // was a timeout
                    m_parent->curSendingPacket.reset();

                    if (_stopCallbackThread)
                        return;

                    PZWavePacket emptyPack;
                    m_parent->HighLevel.transportSessionsTX->SetPacket(emptyPack);

                    m_parent->_out.printInfo("Waiting thread timeout");

                    m_parent->tryToSend(theJob.m_addr, true);
                }
                else
                {
                    m_parent->_out.printInfo("Waiting thread stopped");
                }
            }
        }


        ZWaveUtils::Event cmdFinishedEvent;

    protected:

        std::mutex waitThreadMutex;
        std::condition_variable waitThreadCv;
        bool waitWakeup{false};
        WaitJob waitJob;

        ZWaveUtils::Event waitThreadWaitingEvent;

        std::atomic_bool _stopCallbackThread;

        Serial* m_parent;
        std::thread waitingThread;
    };

    WaitingThread waitingThread;

    //********************************************************************************************************************************************

    virtual void rawSend(const std::vector<uint8_t>& packet) override
    {
        serialImplementation.rawSend(packet);
    }

    bool rawSendWaitAck(const std::vector<uint8_t>& packet, uint8_t nodeId = 1);
    bool rawSendWaitCallback(const std::vector<uint8_t>& packet, uint8_t nodeId, uint8_t callbackId);
    bool rawSendWaitResponse(const std::vector<uint8_t>& packet, uint8_t nodeId, uint8_t callbackId, uint8_t cls, uint8_t cmd, std::vector<uint8_t> &response, unsigned int seconds);

    bool PingNode(uint8_t nodeId);

    bool IsWakeupDevice(uint8_t nodeId);

    bool CreateNode(uint8_t nodeId);
    void RequestNodeInfo(uint8_t nodeId);

    void ReceivedResponse(bool success, bool checkInTransport = true);
    void ReceivedSomeResponse();

    void setFailedNode(uint8_t nodeID, bool val = true)
    {
        if (nodeID <= 1)
            return;

        std::lock_guard<std::mutex> lock(_servicesMutex);
        ZWAVEService& service = services[nodeID];
        service.isFailed = val;
    }

    void setNeighborList(uint8_t nodeID, std::vector<uint8_t>& nodes)
    {
        if (!nodeID)
            return;

        if (_bl->debugLevel >= 5)
        {
            std::string msg("Neighbor list for node 0x");
            msg += BaseLib::HelperFunctions::getHexString(nodeID);
            msg += ":";

            for (unsigned int i = 0; i < nodes.size(); ++i)
            {
                if (0 == i)
                    msg += " 0x";
                else
                    msg += ", 0x";

                msg +=  BaseLib::HelperFunctions::getHexString(nodes[i]);
            }

            _out.printInfo(msg);
        }

        std::lock_guard<std::mutex> lock(_servicesMutex);
        ZWAVEService& service = services[nodeID];
        service.neighbors.swap(nodes);

        if (1 == nodeID)
            saveSettingToDatabase("neighbors", service.neighbors);
    }

    void routeAdd(uint8_t nodeID, uint8_t routeID)
    {
        if (!nodeID)
            return;

        std::lock_guard<std::mutex> lock(_servicesMutex);
        ZWAVEService& service = services[nodeID];
        service.routeNodes.push_back(routeID);

        if (1 == nodeID)
            saveSettingToDatabase("routeNodes", service.routeNodes);
    }

    void routeDel(uint8_t nodeID)
    {
        if (!nodeID)
            return;

        std::lock_guard<std::mutex> lock(_servicesMutex);
        ZWAVEService& service = services[nodeID];
        service.routeNodes.clear();
    }

    void saveSettingToDatabase(std::string setting, std::vector<uint8_t>& value);


    bool isAlreadyReceived(uint8_t nodeID, const std::vector<uint8_t>& data)
    {
        if (0 == nodeID)
            return false;

        bool alreadyReceived = false;

        std::lock_guard<std::mutex> lock(_servicesMutex);

        if (services.find(nodeID) == services.end())
            return false;

        ZWAVEService& service = services[nodeID];

        auto curTime = std::chrono::system_clock::now();

        alreadyReceived = service.lastPacket == data;

        std::chrono::duration<double> dif = curTime - service.lastPacketTime;

        return alreadyReceived && dif.count() < 30.;
    }

    void setLastPacketReceived(uint8_t nodeID, const std::vector<uint8_t>& data)
    {
        if (0 == nodeID)
            return;

        std::lock_guard<std::mutex> lock(_servicesMutex);

        if (services.find(nodeID) == services.end())
            return;

        ZWAVEService& service = services[nodeID];

        service.lastPacket = data;
        service.lastPacketTime = std::chrono::system_clock::now();
    }

    static uint8_t direction(const std::vector<uint8_t>& data)
    {
        return data.size() > 2 ? data.at(2) : 0;
    }

    static uint8_t function(const std::vector<uint8_t>& data)
    {
        return data.size() > 3 ? data.at(3) : 0;
    }

    static uint8_t controlByte(const std::vector<uint8_t>& data)
    {
        return data.size() > 4 ? data.at(4) : 0;
    }

    static uint8_t destNode(const std::vector<uint8_t>& data)
    {
        return (function(data) == (uint32_t)ZWaveFunctionIds::APPLICATION_COMMAND_HANDLER && data.size() > 5 ? data.at(5) : (function(data) == (uint32_t)ZWaveFunctionIds::ZW_APPLICATION_COMMAND_HANLDER_BRIDGE && data.size() > 6 ? data.at(6) : (data.size() > 4 ? data.at(4) : 0)));
    }

    static bool CmdFunction(const std::vector<uint8_t>& data)
    {
        ZWaveFunctionIds func = (ZWaveFunctionIds)function(data);

        return func == ZWaveFunctionIds::ZW_SEND_DATA || func == ZWaveFunctionIds::APPLICATION_COMMAND_HANDLER || func == ZWaveFunctionIds::ZW_APPLICATION_COMMAND_HANLDER_BRIDGE;
    }

    static unsigned int CommandIndex(const std::vector<uint8_t>& data)
    {
        unsigned int pos = 6;
        if (ZWaveFunctionIds::ZW_APPLICATION_COMMAND_HANLDER_BRIDGE == (ZWaveFunctionIds)function(data))
            pos = 8;
        else if (ZWaveFunctionIds::APPLICATION_COMMAND_HANDLER  == (ZWaveFunctionIds)function(data))
            pos = 7;

        return pos;
    }

    static uint8_t LengthForCommand(const std::vector<uint8_t>& data)
    {
        return (function(data) == (uint32_t)ZWaveFunctionIds::APPLICATION_COMMAND_HANDLER && data.size() > 6 ? data.at(6) : (function(data) == (uint32_t)ZWaveFunctionIds::ZW_APPLICATION_COMMAND_HANLDER_BRIDGE && data.size() > 7 ? data.at(7) : (data.size() > 5 ? data.at(5) : 0)));
    }

    static uint8_t GetNodeID(const std::vector<uint8_t>& data)
    {
        const ZWaveFunctionIds funcId = (ZWaveFunctionIds)function(data);

        if (ZWaveFunctionIds::ZW_APPLICATION_COMMAND_HANLDER_BRIDGE == funcId && data.size() > 6)
            return data.at(6);
        else if ((ZWaveFunctionIds::APPLICATION_COMMAND_HANDLER  == funcId || ZWaveFunctionIds::ZW_APPLICATION_UPDATE == funcId) && data.size() > 5)
            return data.at(5);
        else if (data.size() > 4)
            return data.at(4);

        return 0;
    }

    static uint8_t GetRejectionCode(const std::vector<uint8_t>& data)
    {
        const ZWaveFunctionIds funcId = (ZWaveFunctionIds)function(data);

        if (ZWaveFunctionIds::ZW_APPLICATION_COMMAND_HANLDER_BRIDGE == funcId && data.size() > 8)
            return data.at(7);
        else if ((ZWaveFunctionIds::APPLICATION_COMMAND_HANDLER  == funcId || ZWaveFunctionIds::ZW_APPLICATION_UPDATE == funcId) && data.size() > 7)
            return data.at(6);
        else if (data.size() > 6)
            return data.at(5);

        return 0;
    }

    static bool AvoidDuplicates(uint8_t cls, uint8_t cmd)
    {
        const bool isVersionResponse = 0x86 == cls && 0x14 == cmd;

        // those should remain what they are, repeating them can be safely ignored
        const bool isZWavePlusResponse = 0x5E == cls && 0x2 == cmd;
        //const bool isManufacturerReport = 0x72 == cls && 0x05 == cmd;

        return isVersionResponse || isZWavePlusResponse /*|| isManufacturerReport*/;
    }
};

}

#ifndef _SERIAL_HPP
#include "Serial.hpp"
#endif

#endif
