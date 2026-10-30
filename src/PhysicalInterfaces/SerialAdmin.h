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

#ifndef SERIALADMIN_H
#define SERIALADMIN_H

#include <cstdint>

#include <homegear-base/BaseLib.h>

#include "../utils/Event.h"

#include <list>

namespace ZWave
{

template<class Serial> class SerialAdmin
{
public:
    SerialAdmin();
    ~SerialAdmin();

    void PairOn(bool highPower);
    void SecurePairOn(bool highPower, bool S2, int S2level, bool GrantOnlyMaxLevel, const std::vector<uint8_t>& dskTest);
    void PairOff(bool highPower);
    void AbortInclusion(uint8_t nodeId = 0xff);
    void RemoveFailedNode(uint8_t nodeId);
    void ReplaceFailedNode(uint8_t nodeId);
    void NetworkReset();

    /*
    void StartBackup(const std::string& fileName);
    void StartRestore(const std::string& fileName);
    */

//This API call is used to request a network update from a SUC/SIS controller.
//This node is the primary SUC/SIS, though, I doubt this is useful
//although "All controllers MAY use this call if there is a SUC/SIS in the network."
// the update starts when called on node 1, but it fails or never ends, in tests
#ifdef NETWORK_UPDATE
    void NetworkUpdate();
    bool HandleNetworkUpdateFunction(const std::vector<uint8_t>& data);
#endif

#ifdef ZWAVE_LEARN
    void SetLearnMode(bool on);
    bool HandleLearnModeFunction(const std::vector<uint8_t>& data);
#endif // ZWAVE_LEARN

    void HealNetwork(bool onlyOnline = true);
    void AbortHeal();

    void RequestIsNodeFailed(uint8_t nodeId = 0xff);
    void RequestNeighborList(uint8_t nodeId = 1, bool includeDead = false, bool onlyRepeaters = false);
    void RequestNeighborUpdate(uint8_t nodeId = 0xff);
    bool RequestReturnRouteAdd(uint8_t nodeId, uint8_t rNode = 1, bool enterNetworkAdmin = true);
    bool RequestReturnRouteDel(uint8_t nodeId = 0xff, bool enterNetworkAdmin = true);
    bool RequestSUCRouteAdd(uint8_t nodeId = 1, bool enterNetworkAdmin = true);
    bool RequestSUCRouteDel(uint8_t nodeId = 1, bool enterNetworkAdmin = true);
    void RequestRediscoveryNeeded(uint8_t nodeId = 1);

    bool HandleNodeAddFunction(const std::vector<uint8_t>& data);
    bool HandleNodeRemoveFunction(const std::vector<uint8_t>& data);
    bool HandleFailedNodeRemoveFunction(const std::vector<uint8_t>& data);
    bool HandleFailedNodeReplaceFunction(const std::vector<uint8_t>& data);

    bool HandleIsFailedNodeFunction(const std::vector<uint8_t>& data);

    bool HandleNeighborListFunction(const std::vector<uint8_t>& data);
    bool HandleNeighborUpdateFunction(const std::vector<uint8_t>& data);
    bool HandleReturnRouteAddFunction(const std::vector<uint8_t>& data);
    bool HandleReturnRouteDelFunction(const std::vector<uint8_t>& data);
    bool HandleSUCRouteAddFunction(const std::vector<uint8_t>& data);
    bool HandleSUCRouteDelFunction(const std::vector<uint8_t>& data);
    bool HandleRediscoveryNeededFunction(const std::vector<uint8_t>& data);
    bool StatusRouteOpp(const std::vector<uint8_t>& data);

    //bool HandleBackupFunction(const std::vector<uint8_t>& data);

    Serial* serial;

    typedef enum
    {
        NoAdmin = 0,
        RemoveNode,
        AddNode,
        AddNodeSecure,
        RemoveFailed,
        ReplaceFailed,
        Reset,
        Update,
        Learn,
        Heal,
        //Backup,
        //Restore
    } NetworkAdminFunction;

    std::atomic_bool _networkManagement;
    std::atomic<NetworkAdminFunction> _networkAdminFunc;

    // S2 related info
    std::atomic_bool S2mode;
    std::atomic_bool GrantOnlyMaxLevel;
    std::atomic_int MaxLevelGranted;
    std::vector<uint8_t> dskStart;

    bool isWakeupAdmin = false;

    ZWAVEService _creatingService;
    std::mutex _creatingServiceMutex;

    BaseLib::Output _out;

    typedef enum
    {
        None = 0,
        PairOnStart,
        RemoveStart,
        RemoveFailedStart,
        ReplaceFailedStart,
        AddReady,
        AddFound,
        AddController,
        AddSlave,
        AddProtocolDone,
        AddDone,
        AddFailed,
        AddUnknown,
        RemoveReady,
        RemoveFound,
        RemoveSlave,
        RemoveController,
        RemoveProtocolDone,
        RemoveDone,
        RemoveNodeFailed,
        RemoveUnknown,
        RemoveFailedNotFound,
        RemoveFailedFound,
        RemoveFailedRemoved,
        RemoveFailedNodeOk,
        RemoveFailedNotRemoved,
        RemoveFailedUnknown,
        ReplaceFailedNotFound,
        ReplaceFailedFound,
        ReplaceFailedNodeOk,
        ReplaceFailedWaiting,
        ReplaceFailedReplaced,
        ReplaceFailedNotReplaced,
        ReplaceFailedUnknown,
        StickReset,
        NetworkHealing,
        //BackupSave,
        //RestoreRead
    } AdminStage;


    AdminStage GetAdminStage() const { return _adminStage; }

    double GetTimeSinceLastStage();

    uint8_t GetAdminNodeId() const { return _adminNodeId; }

    bool StartNetworkAdmin();
    void EndNetworkAdmin(bool trySending = true);

protected:

    std::atomic<uint8_t> _adminNodeId;


    std::map<AdminStage, std::string> _adminStageMessageId;

    std::mutex _stageMutex;
    std::chrono::time_point<std::chrono::system_clock> lastStageTime;
    std::atomic<AdminStage> _adminStage;

    void SetStageTime();

    void SetAdminStage(AdminStage stage);

    void WaitForSerial();

    void StartWaitingThread();
    void waitForTimeoutThread();

    std::vector<uint8_t> RequestInclusionPacket(bool highPower) const;
    std::vector<uint8_t> RequestInclusionDonePacket(bool highPower = false) const;

    uint8_t failedNodeId = 0xff;
    uint8_t routeNodeId = 0;


    ZWaveUtils::Event admFinishedEvent;

    void NotifyAdmFinished()
    {
        admFinishedEvent.SetFlag();
        admFinishedEvent.NotifyAll();
    }

    std::atomic_bool _neighborsReceived;

    ZWaveUtils::Event admHealFinishedEvent;

    void NotifyHealAdmFinished()
    {
        if (Heal != _networkAdminFunc) return;

        admFinishedEvent.SetFlag();
        admFinishedEvent.NotifyAll();
    }

    void waitForHeal(unsigned int numSeconds = 30);


    ZWaveUtils::Event admRouteFinishedEvent;

    void NotifyRouteAdmFinished()
    {
        admRouteFinishedEvent.SetFlag();
        admRouteFinishedEvent.NotifyAll();
    }

    void waitForRoute(unsigned int numSeconds = 5);



    void SetRoutes(std::list<uint8_t>& parents, uint8_t level, std::set<uint8_t>& unvisited, std::vector<uint8_t>& nrRoutes, std::set<uint8_t>& routesDeleted, bool onlineOnly);

    void Rediscovery(uint8_t node, int retries);
    void NeighborUpdate(uint8_t node, int retries = 3);
    void DeleteRoute(uint8_t node, int retries = 2);
    void DeleteSUCRoute(uint8_t node, int retries = 2);
    void RouteAdd(uint8_t node, uint8_t dst, int retries = 3);
    void RouteSUCAdd(uint8_t dst, int retries = 3);

    void OpenBackupRestore();
    void CloseBackupRestore();
    void ReadBackupData(unsigned short int pos, uint8_t len);
    void WriteRestoreData(unsigned short int pos, const std::vector<uint8_t>& data);

    std::thread waitThread;

    std::atomic_bool failure;

    /*
    unsigned short int backupPos;

    std::string backupFileName;
    std::ifstream restoreStream;
    std::ofstream backupStream;
    unsigned int restoreLength;
    bool finalBackupPart;
    */
};

}

#ifndef SERIAL_ADMIN_IMPL
#include "SerialAdmin.hpp"
#endif // SERIAL_ADMIN_IMPL

#endif // SERIALADMIN_H
