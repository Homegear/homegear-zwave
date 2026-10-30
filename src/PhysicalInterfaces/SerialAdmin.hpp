/* Copyright 2013-2019 Homegear GmbH */

#include "Serial.h"
#include "../GD.h"
#include "ZWaveResponseCodes.h"
#include "ZWaveTransmitOptions.h"

#include "../ZWave.h"
#include "../zwave/ZWAVEService.h"
#include "../zwave/ZWAVEServices.h"
#include "../ZWaveCentral.h"

#include <chrono>
#include <thread>

#define SERIAL_ADMIN_IMPL

namespace ZWave
{

template<class Serial> SerialAdmin<Serial>::SerialAdmin()
:  serial(nullptr), _networkManagement(false), _networkAdminFunc(NoAdmin),
S2mode(false), GrantOnlyMaxLevel(false), MaxLevelGranted(3),
_adminNodeId(0), _adminStage(AdminStage::None),
_neighborsReceived(false), failure(true)
{
    //ctor
    _creatingService.isSerial = true;

    _adminStageMessageId[PairOnStart] = "l10n.zwave.pairing.pairOnStart";
    _adminStageMessageId[ReplaceFailedStart] = "l10n.zwave.pairing.replaceFailedStart";
    _adminStageMessageId[AddReady] = "l10n.zwave.pairing.addReady";
    _adminStageMessageId[AddFound] = "l10n.zwave.pairing.addFound";
    _adminStageMessageId[AddController] = "l10n.zwave.pairing.addController";
    _adminStageMessageId[AddSlave] = "l10n.zwave.pairing.addSlave";
    _adminStageMessageId[AddProtocolDone] = "l10n.zwave.pairing.addProtocolDone";
    _adminStageMessageId[AddDone] = "l10n.zwave.pairing.addDone";
    _adminStageMessageId[AddFailed] = "l10n.zwave.pairing.addFailed";
    _adminStageMessageId[AddUnknown] = "l10n.zwave.pairing.addUnknown";
    _adminStageMessageId[ReplaceFailedNotFound] = "l10n.zwave.pairing.replaceFailedNotFound";
    _adminStageMessageId[ReplaceFailedFound] = "l10n.zwave.pairing.replaceFailedFound";
    _adminStageMessageId[ReplaceFailedNodeOk] = "l10n.zwave.pairing.replaceFailedNodeOk";
    _adminStageMessageId[ReplaceFailedWaiting] = "l10n.zwave.pairing.replaceFailedWaiting";
    _adminStageMessageId[ReplaceFailedReplaced] = "l10n.zwave.pairing.replaceFailedReplaced";
    _adminStageMessageId[ReplaceFailedNotReplaced] = "l10n.zwave.pairing.replaceFailedNotReplaced";
    _adminStageMessageId[ReplaceFailedUnknown] = "l10n.zwave.pairing.replaceFailedUnknown";

    SetStageTime();
}

template<class Serial> SerialAdmin<Serial>::~SerialAdmin()
{
    NotifyAdmFinished();
}

template<class Serial> void SerialAdmin<Serial>::SetStageTime()
{
    std::lock_guard<std::mutex> lock(_stageMutex);

    lastStageTime = std::chrono::system_clock::now();
}

template<class Serial> void SerialAdmin<Serial>::SetAdminStage(AdminStage stage)
{
    _adminStage = stage;

    // can do more than setting the stage

    // for example, adding pairing messages:
    if (NetworkAdminFunction::AddNode == _networkAdminFunc || NetworkAdminFunction::AddNodeSecure == _networkAdminFunc || NetworkAdminFunction::RemoveFailed == _networkAdminFunc)
    {
        // make a message depending on the stage
        if (GD::family)
        {
            std::shared_ptr<ZWaveCentral> central = std::dynamic_pointer_cast<ZWaveCentral>(GD::family->getCentral());
            if (central)
            {
                // now can set a messages into it
                if (_adminStageMessageId.find(stage) != _adminStageMessageId.end())
                    central->AddPairingMessage(_adminStageMessageId[stage]);
            }
        }
    }
}


template<class Serial> double SerialAdmin<Serial>::GetTimeSinceLastStage()
{
    auto endtime = std::chrono::system_clock::now();

    std::lock_guard<std::mutex> lock(_stageMutex);

    std::chrono::duration<double> diff = endtime - lastStageTime;

    return diff.count();
}


template<class Serial> std::vector<uint8_t> SerialAdmin<Serial>::RequestInclusionPacket(bool highPower) const
{
    std::vector<uint8_t> realPacket(8);

    realPacket[0] = (uint8_t)ZWaveResponseCodes::SOF;
    realPacket[1] = 6; // length of frame
    realPacket[2] = uint8_t(ZWaveDirection::REQ); // request
    realPacket[3] = (uint8_t)ZWaveFunctionIds::ZW_ADD_NODE_TO_NETWORK;

    realPacket[4] = uint8_t(ZWaveTransmitOptions::TransmitACK);
    if (highPower)
    {
        realPacket[4] |= uint8_t(ZWaveTransmitOptions::TransmitHighPower);
        if (serial->IsFunctionSupported((uint8_t)ZWaveFunctionIds::ZW_EXPLORE_REQUEST_INCLUSION)) realPacket[4] |= uint8_t(ZWaveTransmitOptions::TransmitNetworkWide);
    }

    realPacket[5] = 0x1; // any

    realPacket[6] = serial->getNextCallbackId();
    Serial::addCrc8(realPacket);

    return realPacket;
}


template<class Serial> std::vector<uint8_t> SerialAdmin<Serial>::RequestInclusionDonePacket(bool highPower) const
{
    std::vector<uint8_t> realPacket(8);

    realPacket[0] = (uint8_t)ZWaveResponseCodes::SOF;
    realPacket[1] = 6; // length of frame
    realPacket[2] = uint8_t(ZWaveDirection::REQ); // request
    realPacket[3] = (uint8_t)(_networkAdminFunc == RemoveNode ? ZWaveFunctionIds::ZW_REMOVE_NODE_FROM_NETWORK : ZWaveFunctionIds::ZW_ADD_NODE_TO_NETWORK);

    realPacket[4] = uint8_t(ZWaveTransmitOptions::TransmitACK);
    if (highPower)
    {
        realPacket[4] |= uint8_t(ZWaveTransmitOptions::TransmitHighPower);
        if (serial->IsFunctionSupported((uint8_t)ZWaveFunctionIds::ZW_EXPLORE_REQUEST_INCLUSION)) realPacket[4] |= uint8_t(ZWaveTransmitOptions::TransmitNetworkWide);
    }

    realPacket[5] = 0x0; // done!

    realPacket[6] = serial->getNextCallbackId();
    Serial::addCrc8(realPacket);

    return realPacket;
}


template<class Serial> bool SerialAdmin<Serial>::StartNetworkAdmin()
{
    if (_networkManagement.exchange(true))
    {
        _out.printInfo("Already in network management, cannot enter");
        return false;
    }

    _out.printInfo("Entering network management");

    WaitForSerial();

    SetStageTime();

    return true;
}

template<class Serial> void SerialAdmin<Serial>::WaitForSerial()
{
    serial->waitingThread.cmdFinishedEvent.WaitSeconds(5);
}


template<class Serial> void SerialAdmin<Serial>::PairOn(bool highPower)
{
    if (!StartNetworkAdmin()) return;

    _out.printInfo("Pair on");

    // begin anyway
    _adminNodeId = 0;
    _networkAdminFunc = AddNode;

    std::vector<uint8_t> realPacket = RequestInclusionPacket(highPower);

    _out.printInfo("Trying to add node");

    SetAdminStage(AdminStage::PairOnStart);

    serial->rawSend(realPacket);
}

template<class Serial> void SerialAdmin<Serial>::SecurePairOn(bool highPower, bool S2, int S2level, bool grantOnlyMaxLevel, const std::vector<uint8_t>& dskTest)
{
    if (!StartNetworkAdmin()) return;

    _out.printInfo("Pair on");

    // begin anyway
    _adminNodeId = 0;
    S2mode = S2;
    MaxLevelGranted = S2level;
    GrantOnlyMaxLevel = grantOnlyMaxLevel;
    dskStart = dskTest;
    _networkAdminFunc = AddNodeSecure; // the only difference compared with the non secure one


    std::vector<uint8_t> realPacket = RequestInclusionPacket(highPower);

    _out.printInfo("Trying to add node securely");

    SetAdminStage(AdminStage::PairOnStart);

    serial->rawSend(realPacket);
}


template<class Serial> void SerialAdmin<Serial>::PairOff(bool highPower)
{
    if (!StartNetworkAdmin()) return;

    _out.printInfo("Pair off");

    _adminNodeId = 0;
    _networkAdminFunc = RemoveNode;

    std::vector<uint8_t> realPacket(8);

    realPacket[0] = (uint8_t)ZWaveResponseCodes::SOF;
    realPacket[1] = 6; // length of frame
    realPacket[2] = uint8_t(ZWaveDirection::REQ); // request
    realPacket[3] = (uint8_t)ZWaveFunctionIds::ZW_REMOVE_NODE_FROM_NETWORK;

    realPacket[4] = uint8_t(ZWaveTransmitOptions::TransmitACK);
    if (highPower)
    {
        realPacket[4] |= uint8_t(ZWaveTransmitOptions::TransmitHighPower);
        if (serial->IsFunctionSupported((uint8_t)ZWaveFunctionIds::ZW_EXPLORE_REQUEST_INCLUSION)) realPacket[4] |= uint8_t(ZWaveTransmitOptions::TransmitNetworkWide);
    }

    realPacket[5] = 0x1; // any

    realPacket[6] = serial->getNextCallbackId();
    Serial::addCrc8(realPacket);

    SetAdminStage(AdminStage::RemoveStart);

    serial->rawSend(realPacket);

    _out.printInfo("Trying to remove node");
}

template<class Serial> void SerialAdmin<Serial>::RemoveFailedNode(uint8_t nodeId)
{
    if (!StartNetworkAdmin()) return;

    _out.printInfo("Remove failed node");

    _adminNodeId = nodeId;
    _networkAdminFunc = RemoveFailed;

    std::vector<uint8_t> realPacket(7);

    realPacket[0] = (uint8_t)ZWaveResponseCodes::SOF;
    realPacket[1] = 5; // length of frame
    realPacket[2] = uint8_t(ZWaveDirection::REQ); // request
    realPacket[3] = (uint8_t)ZWaveFunctionIds::ZW_REMOVE_FAILED_NODE_ID;
    realPacket[4] = nodeId;
    realPacket[5] = serial->getNextCallbackId();

    Serial::addCrc8(realPacket);

    SetAdminStage(AdminStage::RemoveFailedStart);

    serial->rawSend(realPacket);

    _out.printInfo("Trying to remove failed node");
}


template<class Serial> void SerialAdmin<Serial>::ReplaceFailedNode(uint8_t nodeId)
{
    if (!StartNetworkAdmin()) return;

    _out.printInfo("Replace failed node");

    _adminNodeId = nodeId;
    _networkAdminFunc = ReplaceFailed;

    std::vector<uint8_t> realPacket(7);

    realPacket[0] = (uint8_t)ZWaveResponseCodes::SOF;
    realPacket[1] = 5; // length of frame
    realPacket[2] = uint8_t(ZWaveDirection::REQ); // request
    realPacket[3] = (uint8_t)ZWaveFunctionIds::ZW_REPLACE_FAILED_NODE;
    realPacket[4] = nodeId;
    realPacket[5] = serial->getNextCallbackId();
    Serial::addCrc8(realPacket);

    SetAdminStage(AdminStage::ReplaceFailedStart);

    serial->rawSend(realPacket);

    _out.printInfo("Trying to replace failed node");
}

template<class Serial> void SerialAdmin<Serial>::AbortInclusion(uint8_t nodeId)
{
    if (!_networkManagement) return;

    if (AddNode == _networkAdminFunc || AddNodeSecure == _networkAdminFunc || RemoveNode == _networkAdminFunc)
    {
        std::vector<uint8_t> realPacket(7);

        realPacket[0] = (uint8_t)ZWaveResponseCodes::SOF;
        realPacket[1] = 5; // length of frame
        realPacket[2] = uint8_t(ZWaveDirection::REQ); // request
        realPacket[3] = (uint8_t)(_networkAdminFunc == RemoveNode ? ZWaveFunctionIds::ZW_REMOVE_NODE_FROM_NETWORK : ZWaveFunctionIds::ZW_ADD_NODE_TO_NETWORK); // func send data
        realPacket[4] = 0x5; // STOP
        realPacket[5] = nodeId;
        Serial::addCrc8(realPacket);

        serial->rawSend(realPacket);
    }

    if (0xff == nodeId)
        EndNetworkAdmin();
}


template<class Serial> void SerialAdmin<Serial>::RequestIsNodeFailed(uint8_t nodeId)
{
    if (!serial->IsFunctionSupported((int32_t)ZWaveFunctionIds::ZW_IS_FAILED_NODE))
    {
        _out.printInfo("Request is node failed not supported");
        return;
    }

    _out.printInfo("Request is node failed");

    if (!StartNetworkAdmin()) return;

    std::vector<uint8_t> realPacket(6);

    realPacket[0] = (uint8_t)ZWaveResponseCodes::SOF;
    realPacket[1] = 4; // length of frame
    realPacket[2] = uint8_t(ZWaveDirection::REQ); // request
    realPacket[3] = (uint8_t)ZWaveFunctionIds::ZW_IS_FAILED_NODE;
    realPacket[4] = nodeId;
    Serial::addCrc8(realPacket);

    failedNodeId = nodeId; // save the 'failed node' we're asking for, it might not be in the response

    serial->rawSend(realPacket);

    EndNetworkAdmin();
}



template<class Serial> bool SerialAdmin<Serial>::HandleNodeAddFunction(const std::vector<uint8_t>& data)
{
    assert((ZWaveFunctionIds)serial->function(data) == ZWaveFunctionIds::ZW_ADD_NODE_TO_NETWORK);

    uint8_t status = 0;
    if (data.size() > 6) status = data[5];

    if (!_networkManagement && status != 7)
    {
        switch(status)
        {
        case 1:
            _out.printDebug("HandleNodeAdd: Learn Ready but network administration disabled");
            break;
        case 2:
            _out.printDebug("HandleNodeAdd: Node found but network administration disabled");
            break;
        case 3:
            _out.printDebug("HandleNodeAdd: Add Slave but network administration disabled");
            break;
        case 4:
            _out.printDebug("HandleNodeAdd: Add Controller but network administration disabled");
            break;
        case 5:
            _out.printDebug("HandleNodeAdd: Protocol done but network administration disabled");
            break;
        case 6:
            _out.printDebug("HandleNodeAdd: Done but network administration disabled");
            break;
        }

        return false;
    }

    SetStageTime();

    bool isController = false;

    switch(status)
    {
    case 1: // learn ready
        SetAdminStage(AdminStage::AddReady);

        return true;
    case 2: // node found
        SetAdminStage(AdminStage::AddFound);

        return true;

    case 4: // add controller
        SetAdminStage(AdminStage::AddController);

        isController = true;
    case 3: // add slave
    {
        if (3 == status) SetAdminStage(AdminStage::AddSlave);

        uint8_t nodeId = 0;

        if (data.size() > 6) nodeId = data[6];
        if (0 == nodeId || 0xff == nodeId) nodeId = _adminNodeId;
        if (1 == nodeId) nodeId = 0;

        std::unique_lock<std::mutex> lock(_creatingServiceMutex);

        if (nodeId > 1 && nodeId != 0xff)
        {
            _creatingService.isSerial = true;
            _creatingService.nodeid = nodeId;
            _creatingService.isController = isController;

            _creatingService.addr.sin_addr.s_addr = nodeId;
            _creatingService.addr.sin_port = 0;
            _creatingService.isValidAddress = true;

            _creatingService.name = _creatingService.host_name = std::string("SE") + BaseLib::HelperFunctions::getHexString(serial->_homeId) + "00" + BaseLib::HelperFunctions::getHexString(nodeId, 2);
        }

        if (data.size() > 12)
        {
            int len = data[7];
            if (len > 254) len = 254;

            len -= 3;
            if (len > (int)data.size() - 11) len = data.size() - 11;

            _creatingService.basicDeviceClass = data[8];
            _creatingService.info.resize(2 + len);

            std::copy(data.begin() + 9, data.begin() + 11 + len, _creatingService.info.begin());

            _creatingService.AddMandatoryClasses();

            _out.printInfo("Service info: " + BaseLib::HelperFunctions::getHexString(_creatingService.info) + " for adding Node: " + BaseLib::HelperFunctions::getHexString(nodeId));
            if (_creatingService.SupportsSecurity2()) _out.printInfo("Node: 0x" + BaseLib::HelperFunctions::getHexString(nodeId) + " supports S2 security!!!");

            if (_networkAdminFunc != AddNodeSecure)
            {
                _creatingService.RemoveSecurityClassFromNonSecure();
                _creatingService.attemptedAskingForSecurity = true;
            }

            if (_creatingService.IsWakeupDevice())
                _creatingService.mode = ZWAVEService::node_mode_t::MODE_NONLISTENING;
            else
                _creatingService.mode = ZWAVEService::node_mode_t::MODE_ALWAYSLISTENING;
        }
    }

    return true;
    case 5: // protocol done
    {
        SetAdminStage(AdminStage::AddProtocolDone);

        _out.printInfo("Protocol done!");

        uint8_t nodeId = 0;
        if (data.size() > 6) nodeId = data[6];
        if (0 == nodeId || 0xff == nodeId) nodeId = _adminNodeId;
        if (1 == nodeId) nodeId = 0;

        _adminNodeId = nodeId;

        //ZWAVEService addingService;

        {
            std::unique_lock<std::mutex> lock(_creatingServiceMutex);
            //_creatingService.isController = true;
            _creatingService.tryIncludeSecurely = (_networkAdminFunc == AddNodeSecure);
            if (_creatingService.tryIncludeSecurely) _creatingService.attemptedAskingForSecurity = true;
            //addingService = _creatingService;
        }
        //isController = true;

        /*
        if (nodeId > 1)
        {
            std::lock_guard<std::mutex> lock(_servicesMutex);
            services[nodeId] = addingService;
            _out.printInfo("Controller service added");
        }
        */

        AbortInclusion(nodeId);
    }
    return true;
    case 6: // done
    {
        SetAdminStage(AdminStage::AddDone);

        _out.printInfo("Node add done!");

        uint8_t nodeId = 0;
        if (data.size() > 6) nodeId = data[6];
        if (0 == nodeId || 0xff == nodeId) nodeId = _adminNodeId;
        if (1 == nodeId) nodeId = 0;

        _adminNodeId = nodeId;

        bool isWakeup = false;
        isWakeupAdmin = false;
        bool supportsWakeupClass = false;
        bool hasAssociations = false;
        bool supportsSecurity = false;
        bool supportsSecurityS2 = false;
        bool supportsMulti = false;
        bool supportsMultiAssoc = false;
        //bool supportsRoutes = false;

        _out.printInfo("Add done for node ID: " + BaseLib::HelperFunctions::getHexString(nodeId));

        int maxLevelGranted = 0;

        if (nodeId > 1 && nodeId != 0xff)
        {
            ZWAVEService addingService;
            ZWAVEService clearService;
            clearService.isSerial = true;

            {
                std::unique_lock<std::mutex> lock(_creatingServiceMutex);

                _creatingService.tryIncludeSecurely = (_networkAdminFunc == AddNodeSecure);
                if (_creatingService.tryIncludeSecurely) _creatingService.attemptedAskingForSecurity = true;
                //if (isController) _creatingService.isController = true;
                //else
                isController = _creatingService.isController;

                addingService = _creatingService;
                _creatingService = clearService;
                _creatingService.isSerial = true; // to ensure the service will be marked as serial each time
            }

            addingService.nodeid = nodeId;

            addingService.addr.sin_addr.s_addr = nodeId;
            addingService.addr.sin_port = 0;
            addingService.isValidAddress = true;
            //addingService.attemptedAskingForSecurity = true;


            //addingService.isController = isController;

            addingService.name = addingService.host_name = std::string("SE") + BaseLib::HelperFunctions::getHexString(serial->_homeId) + "00" + BaseLib::HelperFunctions::getHexString(nodeId, 2);

            //bool needsProtocolInfoRequest = (addingService.info.size() <= 2);

            isWakeup = isWakeupAdmin = addingService.IsWakeupDevice();
            supportsWakeupClass = addingService.SupportsWakeupClass();
            hasAssociations = addingService.SupportsAssociation();
            supportsSecurity = addingService.SupportsSecurity();
            supportsSecurityS2 = addingService.SupportsSecurity2();
            supportsMulti = addingService.SupportsMulti();
            supportsMultiAssoc = addingService.SupportsMultiAssociation();
            //supportsRoutes = addingService.SupportsRouting();

            {
                std::lock_guard<std::mutex> lock(serial->_servicesMutex);
                serial->services[nodeId] = addingService;
            }

            // just clean it for the next time
            //if (isController) AbortInclusion(nodeId);

            //if (needsProtocolInfoRequest /*&& !isController*/) // always ask for protocol info!
            {
                std::vector<uint8_t> req = std::vector<uint8_t> { 1, 4, 0, (uint8_t)ZWaveFunctionIds::ZW_GET_NODE_PROTOCOL_INFO, nodeId, 0 };
                std::vector<uint8_t> response;

                Serial::addCrc8(req);
                serial->getResponse(0x0141, req, response);
                // now parse it!!!!
                _out.printInfo("Node ID protocol data: " + BaseLib::HelperFunctions::getHexString(response));

                if (response.size())
                {
                    std::lock_guard<std::mutex> lock(serial->_servicesMutex);
                    if (!serial->services[nodeId].ParseSerialResponse(serial->_homeId, nodeId, response))
                    {
                        serial->services.erase(nodeId);

                        return false;
                    }

                    ZWAVEXml::ZWAVEGenericDevice device;
                    ZWAVEXml::ZWAVEDevice specdev;

                    switch(serial->services[nodeId].mode)
                    {
                        case ZWAVEService::node_mode_t::MODE_ALWAYSLISTENING:
                            _out.printInfo("Always listening!");
                            break;
                        case ZWAVEService::node_mode_t::MODE_FREQUENTLYLISTENING:
                            _out.printInfo("Frequently listening!");
                            break;
                        default:
                            _out.printInfo("Wakeup device!");
                            break;
                    }

                    device.key = serial->services[nodeId].info[0];
                    specdev.key = serial->services[nodeId].info[1];

                    auto gendevit = GD::family->_commandClasses->genericDevices.find(device);
                    if(gendevit != GD::family->_commandClasses->genericDevices.end())
                    {
                        auto specdevit = gendevit->specificDevices.find(specdev);
                        if(specdevit != gendevit->specificDevices.end())
                        _out.printInfo("Generic dev: " + gendevit->name + " Specific: " + specdevit->name);
                    }

                    serial->services[nodeId].AddMandatoryClasses();

                    isWakeup = isWakeupAdmin = serial->services[nodeId].IsWakeupDevice();

                    if (!supportsWakeupClass) supportsWakeupClass = serial->services[nodeId].SupportsWakeupClass();
                    if (!hasAssociations) hasAssociations = serial->services[nodeId].SupportsAssociation();
                    if (!supportsSecurity) supportsSecurity = serial->services[nodeId].SupportsSecurity(); // might be already set from 'service info'
                    if (!supportsSecurityS2) supportsSecurityS2 = serial->services[nodeId].SupportsSecurity2();

                    if (supportsSecurity && _networkAdminFunc != AddNodeSecure) serial->services[nodeId].RemoveSecurityClassFromNonSecure();

                    if (!supportsMulti) supportsMulti = serial->services[nodeId].SupportsMulti();
                    if (!supportsMultiAssoc) supportsMultiAssoc = serial->services[nodeId].SupportsMultiAssociation();
                    //supportsRoutes = serial->services[nodeId].SupportsRouting();
                }
            }

            uint8_t nodeIdBin = nodeId - 1;
            uint8_t byte = nodeIdBin >> 3;
            uint8_t bit = 1 << (nodeIdBin & 0x7);
            serial->_nodesList[byte] |= bit;


            AbortInclusion(0);

            /*
            if (isController)
            {
                {
                    std::unique_lock<std::mutex> lk(_admRouteFinishedMutex);
                    _admRouteFinished = false;
                }

                _out.printInfo("Assign SUC return route");
                RequestSUCRouteAdd(nodeId, false);

                waitForRoute();
            }
            */


            // Z-Wave Plus Role Type Specification = "When the SIS is present, an including node MUST always assign SIS return route when including a slave type device."
            // details: for PS, LSS, RSS and AOS = portable slave, listening sleeping slave, reporting sleeping slave and always on slave

            if (!isController) {
                admRouteFinishedEvent.ResetFlag();

                _out.printInfo("Assign return route");
                RequestReturnRouteAdd(nodeId, 1, false);

                waitForRoute();
            }

            if (supportsSecurity) _out.printInfo("Node supports S0 security");
            else _out.printInfo("Node does not support S0 security");

            if (supportsSecurityS2) _out.printInfo("Node supports S2 security");
            else _out.printInfo("Node does not support S2 security");

            if (_networkAdminFunc == AddNodeSecure /*&& supportsSecurity*/)
            {
                // this portion is for S2 key exchange tests, will be heavily changed when S2 is finished

                if (supportsSecurityS2 && S2mode)
                {
                    // just for tests now
                    //std::vector<uint8_t> dskTest({ 0xA1, 0x07 }); // this is for the test device

                    // TODO: If this fails, do not try S0, go directly unsecure, S0 won't work because KEX will be canceled!!!!
                    supportsSecurityS2 = serial->Security2.SecurityKeyExchange(nodeId, isWakeup, isController, MaxLevelGranted, /*dskTest*/dskStart, maxLevelGranted, GrantOnlyMaxLevel);
                    MaxLevelGranted = maxLevelGranted;

                    if (supportsSecurityS2 && maxLevelGranted > 0)
                    {
                        supportsSecurity = false;
                        std::lock_guard<std::mutex> lock(serial->_servicesMutex);
                        serial->services[nodeId].security2Level = maxLevelGranted;
                        serial->services[nodeId].isSecured2 = true;
                    }
                    else if (supportsSecurityS2 && 0 == maxLevelGranted)
                    {
                        // only security S0 in fact, so
                        supportsSecurityS2 = false;
                        supportsSecurity = true;
                    }

                    if (!supportsSecurityS2)
                    {
                        std::lock_guard<std::mutex> lock(serial->_servicesMutex);
                        serial->services[nodeId].ClearSecurityInfo();
                    }
                }
                else // don't launch S0 is S2 was executed
                {
                    supportsSecurityS2 = false;
                    supportsSecurity = serial->Security0.SecurityKeySet(nodeId, isWakeup, isController);

                    if (!supportsSecurity)
                    {
                        std::lock_guard<std::mutex> lock(serial->_servicesMutex);
                        serial->services[nodeId].ClearSecurityInfo();
                    }
                }
            }
            else
            {
                supportsSecurity = false;
                supportsSecurityS2 = false;
            }

            if ((supportsSecurity || supportsSecurityS2) && !serial->psk.empty())
            {
                std::lock_guard<std::mutex> lock(serial->_servicesMutex);
                serial->services[nodeId].nrSecureReports = 0;
            }

            //if (!supportsRoutes || !RequestReturnRouteDel(nodeId, false))

            //auto packet = RequestInclusionDonePacket();
            //serial->rawSend(packet);

            EndNetworkAdmin(false);
        }

        serial->HighLevel.SendConfigPackets(supportsSecurity, supportsSecurityS2, maxLevelGranted, nodeId, isWakeup, supportsWakeupClass, hasAssociations, supportsMulti, supportsMultiAssoc);
    }

    return true;
    case 7: // failed
        SetAdminStage(AdminStage::AddFailed);

        AbortInclusion();

        return true;
    default:
        SetAdminStage(AdminStage::AddUnknown);

        _out.printWarning(std::string("Unknown status code received for function: ") + BaseLib::HelperFunctions::getHexString(serial->function(data)) + " status: " + BaseLib::HelperFunctions::getHexString(status));
        break;
    }

    return false;
}

template<class Serial> bool SerialAdmin<Serial>::HandleNodeRemoveFunction(const std::vector<uint8_t>& data)
{
    assert((ZWaveFunctionIds)serial->function(data) == ZWaveFunctionIds::ZW_REMOVE_NODE_FROM_NETWORK);

    uint8_t status = 0;
    if (data.size() > 6) status = data[5];

    if (!_networkManagement && status != 7)
    {
        switch(status)
        {
        case 1: // learn ready
            _out.printDebug("HandleNodeRemove: Ready but network administration disabled");
            break;
        case 2: // node found
            _out.printDebug("HandleNodeRemove: Node found but network administration disabled");
            break;
        case 3: // removing slave
            _out.printDebug("HandleNodeRemove: Removing slave but network administration disabled");
            break;
        case 4: // removing controller
            _out.printDebug("HandleNodeRemove: Removing controller but network administration disabled");
            break;
        case 5: // protocol done
            _out.printDebug("HandleNodeRemove: Removing slave but network administration disabled");
            break;
        case 6: // done
            _out.printDebug("HandleNodeRemove: Done but network administration disabled");
            break;
        }

        return false;
    }

    uint8_t nodeId = 0;

    SetStageTime();

    switch(status)
    {
    case 1: // learn ready
        SetAdminStage(AdminStage::RemoveReady);
        return true;
    case 2: // node found
        SetAdminStage(AdminStage::RemoveFound);
        return true;
    case 3: // removing slave
        SetAdminStage(AdminStage::RemoveSlave); // 'fall through' warning, it's by intent!
    case 4: // removing controller
        if (4 == status) SetAdminStage(AdminStage::RemoveController);

        if (data.size() > 7) nodeId = data[6];
        if (0 == nodeId || 0xff == nodeId) nodeId = _adminNodeId;
        if (1 == nodeId) nodeId = 0;

        return true;
    case 5: // protocol done
         SetAdminStage(AdminStage::RemoveProtocolDone); // 'fall through' warning, it's by intent!

        _out.printInfo("Remove protocol done");
    case 6: // done
        if (6 == status) SetAdminStage(AdminStage::RemoveDone);
        _out.printInfo("Remove done");

        if (data.size() > 7) nodeId = data[6];
        if (0 == nodeId || 0xff == nodeId) nodeId = _adminNodeId;
        if (1 == nodeId) nodeId = 0;

        serial->RemoveNodeFromServices(nodeId);

        /*{
            auto packet = RequestInclusionDonePacket();
            serial->rawSend(packet);
        }*/
        AbortInclusion(0);

        EndNetworkAdmin();

        return true;
    case 7: // failed
        SetAdminStage(AdminStage::RemoveNodeFailed);

        AbortInclusion();

        return true;
    default:
        SetAdminStage(AdminStage::RemoveUnknown);

        _out.printWarning(std::string("Unknown status code received for function: ") + BaseLib::HelperFunctions::getHexString(serial->function(data)) + " status: " + BaseLib::HelperFunctions::getHexString(status));
        break;
    }

    return false;
}


template<class Serial> bool SerialAdmin<Serial>::HandleFailedNodeRemoveFunction(const std::vector<uint8_t>& data)
{
    assert((ZWaveFunctionIds)serial->function(data) == ZWaveFunctionIds::ZW_REMOVE_FAILED_NODE_ID);

    if (!_networkManagement) return false;

    ZWaveDirection direction = ZWaveDirection::REQ;

    if (data.size() > 2) direction = ZWaveDirection(data[2]);

    uint8_t status = 0;
    if (data.size() > 5) status = data[4];



    SetStageTime();

    if (ZWaveDirection::ANS == direction)
    {
        if (status & 0x8) // not found
        {
            // just remove it?
            //RemoveNodeFromServices(_adminNodeId);

            SetAdminStage(AdminStage::RemoveFailedNotFound);

            EndNetworkAdmin();
            return false;
        }

        SetAdminStage(AdminStage::RemoveFailedFound);
    }
    else
    {
        // TODO: check this in other source codes
        if (data.size() > 6) status = data[5];

        switch(status)
        {
        case 1: // removed
            {
                SetAdminStage(AdminStage::RemoveFailedRemoved);

                uint8_t nodeId = 0;
                if (data.size() > 7) nodeId = data[6];
                if (0 == nodeId || 0xff == nodeId) nodeId = _adminNodeId;
                if (1 == nodeId) nodeId = 0;

                serial->RemoveNodeFromServices(nodeId);

                EndNetworkAdmin();
                return true;
            }
        case 0: // node ok
            SetAdminStage(AdminStage::RemoveFailedNodeOk);// 'fall through' warning, it's by intent!
        case 2: // not removed
            if (2 == status) SetAdminStage(AdminStage::RemoveFailedNotRemoved);

            EndNetworkAdmin();
            break;
        default:
            SetAdminStage(AdminStage::RemoveFailedUnknown);

            break;
        }
    }

    return false;
}


template<class Serial> bool SerialAdmin<Serial>::HandleFailedNodeReplaceFunction(const std::vector<uint8_t>& data)
{
    assert((ZWaveFunctionIds)serial->function(data) == ZWaveFunctionIds::ZW_REPLACE_FAILED_NODE);

    if (!_networkManagement) return false;

    ZWaveDirection direction = ZWaveDirection::REQ;
    if (data.size() > 2) direction = ZWaveDirection(data[2]);

    uint8_t status = 0;
    if (data.size() > 5) status = data[4];

    SetStageTime();

    if (ZWaveDirection::ANS == direction)
    {
        if (status)
        {
            SetAdminStage(AdminStage::ReplaceFailedNotFound);

            EndNetworkAdmin();
            return false;
        }

        SetAdminStage(AdminStage::ReplaceFailedFound);

        return true;
    }
    else
    {
        // TODO: check this in other source codes
        if (data.size() > 6) status = data[5];

        switch(status)
        {
        case 0x0: // node ok, do nothing
            SetAdminStage(AdminStage::ReplaceFailedNodeOk);
            EndNetworkAdmin();
            return false;
        case 0x03: // waiting...
            SetAdminStage(AdminStage::ReplaceFailedWaiting);
            return true;
        case 0x04: // done, get node info and so on...
            SetAdminStage(AdminStage::ReplaceFailedReplaced);
            serial->RemoveNodeFromServices(_adminNodeId);
            serial->CreateNode(_adminNodeId);
            serial->retryno = 0;
            serial->RequestNodeInfo(_adminNodeId);
            EndNetworkAdmin();
            return true;
        case 0x05: // failed
            SetAdminStage(AdminStage::ReplaceFailedNotReplaced);
            EndNetworkAdmin();
            return false;
        default:
            SetAdminStage(AdminStage::ReplaceFailedUnknown);
            return false;
        }
    }

    return false;
}


#ifdef NETWORK_UPDATE

template<class Serial> void SerialAdmin<Serial>::NetworkUpdate()
{
    if (!serial->IsFunctionSupported((int32_t)ZWaveFunctionIds::ZW_REQUEST_NETWORK_UPDATE))
    {
        _out.printInfo("Network update function not supported");
        return;
    }

    bool enterNetworkAdmin = true;
    if (_networkManagement && Heal == _networkAdminFunc) enterNetworkAdmin = false;

    _out.printInfo("Network update");

    if (enterNetworkAdmin)
    {
        if (!StartNetworkAdmin()) return;
        _networkAdminFunc = Update;
    }

    _adminNodeId = 1;

    SetStageTime();

    std::vector<uint8_t> realPacket(6);

    realPacket[0] = (uint8_t)ZWaveResponseCodes::SOF;
    realPacket[1] = 4; // length of frame
    realPacket[2] = uint8_t(ZWaveDirection::REQ); // request
    realPacket[3] = (uint8_t)ZWaveFunctionIds::ZW_REQUEST_NETWORK_UPDATE;
    realPacket[4] = serial->getNextCallbackId();
    Serial::addCrc8(realPacket);

    serial->rawSend(realPacket);
}


template<class Serial> bool SerialAdmin<Serial>::HandleNetworkUpdateFunction(const std::vector<uint8_t>& data)
{
    assert((ZWaveFunctionIds)serial->function(data) == ZWaveFunctionIds::ZW_REQUEST_NETWORK_UPDATE);

    if (!_networkManagement) return false;

    ZWaveDirection direction = ZWaveDirection::REQ;
    if (data.size() > 2) direction = ZWaveDirection(data[2]);

    uint8_t status = 0;
    if (data.size() > 5) status = data[4];

    SetStageTime();

    if (ZWaveDirection::ANS == direction)
    {
        if (status != 0)
        {
            _out.printInfo("Network update failed");

            if (Heal != _networkAdminFunc) EndNetworkAdmin();
            return false;
        }

        _out.printInfo("Network update in progress");

        return true;
    }
    else
    {
        // TODO: check this in other source codes
        if (data.size() > 6) status = data[5];

        switch(status)
        {
        case 0x0: // done

            _out.printInfo("Network update done");

            if (Heal != _networkAdminFunc)
            {
                serial->queues.CleanCmdQueues();
                serial->startListening();
                EndNetworkAdmin();
            }

            return true;
        case 0x01: // abort
            _out.printInfo("Network update abort");

            if (Heal == _networkAdminFunc)
                NotifyHealAdmFinished();
            else EndNetworkAdmin();

            return false;
        case 0x02: // wait
            _out.printInfo("Network update wait");

            return true;
        case 0x03: // disabled
            _out.printInfo("Network update disabled");

            if (Heal == _networkAdminFunc)
                NotifyHealAdmFinished();
            else EndNetworkAdmin();

            return false;
        case 0x4: // overflow
            _out.printInfo("Network update overflow");

            serial->queues.CleanCmdQueues();
            serial->startListening();

            if (Heal == _networkAdminFunc)
                NotifyHealAdmFinished();
            else EndNetworkAdmin();

            return false;
        default:
            _out.printInfo("Network update unknown code");

            if (Heal == _networkAdminFunc)
                NotifyHealAdmFinished();
            else EndNetworkAdmin();

            return false;
        }
    }

    return false;
}

#endif

#ifdef ZWAVE_LEARN

template<class Serial> void SerialAdmin<Serial>::SetLearnMode(bool on)
{
    if (!serial->IsFunctionSupported((int32_t)ZWaveFunctionIds::ZW_SET_LEARN_MODE))
    {
        _out.printInfo("Learn mode not supported");
        return;
    }

    if (on)
    {
        _out.printInfo("Set learn mode on");

        if (!StartNetworkAdmin()) return;

        _adminNodeId = 1;
        _networkAdminFunc = Learn;
    }
    else _out.printInfo("Set learn mode off");

    SetStageTime();

    std::vector<uint8_t> realPacket(on ? 7 : 6);

    realPacket[0] = (uint8_t)ZWaveResponseCodes::SOF;
    realPacket[1] = 4; // length of frame
    realPacket[2] = uint8_t(ZWaveDirection::REQ); // request
    realPacket[3] = (uint8_t)ZWaveFunctionIds::ZW_SET_LEARN_MODE;
    realPacket[4] = 0xff; // 0x80 + mode, actually

    if (on) realPacket[5] = serial->getNextCallbackId();

    Serial::addCrc8(realPacket);

    serial->rawSend(realPacket);

    if (!on) EndNetworkAdmin();
}

template<class Serial> bool SerialAdmin<Serial>::HandleLearnModeFunction(const std::vector<uint8_t>& data)
{
    assert((ZWaveFunctionIds)serial->function(data) == ZWaveFunctionIds::ZW_SET_LEARN_MODE);

    if (!_networkManagement) return false;

    _out.printInfo("Learn mode packet received");

    ZWaveDirection direction = ZWaveDirection::REQ;
    if (data.size() > 2) direction = ZWaveDirection(data[2]);

    uint8_t status = 0;
    if (data.size() > 5) status = data[4];

    SetStageTime();

    if (ZWaveDirection::REQ == direction)
    {
        // TODO: check this in other source codes
        if (data.size() > 6) status = data[5];

        switch(status)
        {
        case 0x01: // started
            _out.printInfo("Learn mode started");
            return true;
        case 0x06: // done
            serial->queues.CleanCmdQueues();
            SetLearnMode(false);
            _networkManagement.exchange(true);
            _adminNodeId = 1;
            _networkAdminFunc = Learn;
            serial->queues.CleanCmdQueues();
            serial->startListening();
            EndNetworkAdmin();

            _out.printInfo("Learn mode done");

            return true;
        case 0x07: // failed
            serial->queues.CleanCmdQueues();
            SetLearnMode(false);
            _networkManagement.exchange(true);
            _adminNodeId = 1;
            _networkAdminFunc = Learn;
            serial->queues.CleanCmdQueues();
            serial->startListening();
            EndNetworkAdmin();

            _out.printInfo("Learn mode failed");

            return false;
        case 0x80: //deleted
           _out.printInfo("Learn mode deleted");

        default:
            SetLearnMode(false);
            return false;
        }
    }

    return false;
}

#endif


template<class Serial> bool SerialAdmin<Serial>::HandleIsFailedNodeFunction(const std::vector<uint8_t>& data)
{
    assert((ZWaveFunctionIds)serial->function(data) == ZWaveFunctionIds::ZW_IS_FAILED_NODE);

    SetStageTime();

    ZWaveDirection direction = ZWaveDirection::REQ;
    if (data.size() > 2) direction = ZWaveDirection(data[2]);

    uint8_t status = 0;
    if (data.size() > 5) status = data[4];

    uint8_t nodeId = 0xff;
    if (data.size() > 6) nodeId = data[5];
    else nodeId = failedNodeId;

    _out.printInfo("Received ZW_IS_FAILED_NODE, direction: " + std::string(direction == ZWaveDirection::REQ ? "Request" : "Response") + " status: " + std::to_string(int(status)) + " node id: " + std::to_string(int(nodeId)));

    // status == 1 means node failed
    serial->setFailedNode(nodeId, 1 == status);

    return true;
}


template<class Serial> void SerialAdmin<Serial>::NetworkReset()
{
    if (!serial->IsFunctionSupported((uint8_t)ZWaveFunctionIds::ZW_SET_DEFAULT))
    {
        _out.printInfo("Reset function not supported");
        return;
    }

    if (!StartNetworkAdmin()) return;

    SetStageTime();

    _out.printInfo("Reset network");

    SetAdminStage(AdminStage::StickReset);

    _adminNodeId = 1;
    _networkAdminFunc = Reset;

    serial->ResetStick();

    serial->queues.CleanCmdQueues();
    serial->startListening();

    EndNetworkAdmin();
}






template<class Serial> void SerialAdmin<Serial>::EndNetworkAdmin(bool trySending)
{
    const uint8_t adminNode = _adminNodeId;
    const NetworkAdminFunction admin = _networkAdminFunc;
    const bool isWakeup = isWakeupAdmin;

    _networkAdminFunc = NoAdmin;
    _adminNodeId = 0;
    _networkManagement = false;
    isWakeupAdmin = false;

    _out.printInfo("End network admin");

    if (trySending)
    {
        if (admin == AddNode || admin == AddNodeSecure) serial->tryToSend(adminNode, isWakeup, true);
        else serial->tryToSend(0, false);
    }

    SetStageTime();
}


template<class Serial> void SerialAdmin<Serial>::RequestNeighborList(uint8_t nodeId, bool includeDead, bool onlyRepeaters)
{
    if (!serial->IsFunctionSupported((int32_t)ZWaveFunctionIds::GET_ROUTING_TABLE_LINE))
    {
        _out.printInfo("Request routing table not supported");

        if (Heal == _networkAdminFunc) NotifyHealAdmFinished();

        return;
    }

    _out.printInfo("Request routing table");

    _adminNodeId = nodeId;

    std::vector<uint8_t> realPacket(9);

    realPacket[0] = (uint8_t)ZWaveResponseCodes::SOF;
    realPacket[1] = 7; // length of frame
    realPacket[2] = uint8_t(ZWaveDirection::REQ); // request
    realPacket[3] = (uint8_t)ZWaveFunctionIds::GET_ROUTING_TABLE_LINE;
    realPacket[4] = nodeId;
    realPacket[5] = includeDead ? 0 : 1; // 0 = don't remove bad nodes
    realPacket[6] = onlyRepeaters ? 1 : 0; // 0 = don't remove non repeaters
    realPacket[7] = 0;
    Serial::addCrc8(realPacket);

    serial->rawSend(realPacket);
}


template<class Serial> void SerialAdmin<Serial>::RequestNeighborUpdate(uint8_t nodeId)
{
    if (!serial->IsFunctionSupported((int32_t)ZWaveFunctionIds::ZW_REQUEST_NODE_NEIGHBOR_UPDATE) && !serial->IsFunctionSupported((int32_t)ZWaveFunctionIds::ZW_REQUEST_NODE_NEIGHBOR_UPDATE_OPTIONS))
    {
        _out.printInfo("Request neighbor update not supported");

        if (Heal == _networkAdminFunc) NotifyHealAdmFinished();

        return;
    }

    _out.printInfo("Request neighbor update table for node: 0x" + BaseLib::HelperFunctions::getHexString(nodeId));

    _adminNodeId = nodeId;

    bool useRequestNodeNeighborUpdateOptions = nodeId > 0 && serial->IsFunctionSupported((int32_t)ZWaveFunctionIds::ZW_REQUEST_NODE_NEIGHBOR_UPDATE_OPTIONS);
    if (!serial->IsFunctionSupported((int32_t)ZWaveFunctionIds::ZW_REQUEST_NODE_NEIGHBOR_UPDATE) && 1 == nodeId) useRequestNodeNeighborUpdateOptions = true; // unlikely, but better be safe

    std::vector<uint8_t> realPacket(useRequestNodeNeighborUpdateOptions ? 8 : 7);

    realPacket[0] = (uint8_t)ZWaveResponseCodes::SOF;
    realPacket[1] = (useRequestNodeNeighborUpdateOptions ? 6 : 5); // length of frame
    realPacket[2] = uint8_t(ZWaveDirection::REQ); // request
    realPacket[3] = (uint8_t)(useRequestNodeNeighborUpdateOptions ? ZWaveFunctionIds::ZW_REQUEST_NODE_NEIGHBOR_UPDATE_OPTIONS : ZWaveFunctionIds::ZW_REQUEST_NODE_NEIGHBOR_UPDATE);
    realPacket[4] = nodeId;

    if (useRequestNodeNeighborUpdateOptions)
    {
        // options might be something different!!!!
        realPacket[5] = uint8_t(ZWaveTransmitOptions::TransmitACK) | uint8_t(ZWaveTransmitOptions::TransmitAutoRoute) | uint8_t(ZWaveTransmitOptions::TransmitExplore);
        realPacket[6] = serial->getNextCallbackId();
    }
    else realPacket[5] = serial->getNextCallbackId();

    Serial::addCrc8(realPacket);

    serial->rawSend(realPacket);
}


template<class Serial> void SerialAdmin<Serial>::RequestRediscoveryNeeded(uint8_t nodeId)
{
    if (!serial->IsFunctionSupported((int32_t)ZWaveFunctionIds::ZW_REDISCOVERY_NEEDED))
    {
        _out.printInfo("Rediscovery needed not supported");

        if (Heal == _networkAdminFunc) NotifyHealAdmFinished();

        return;
    }

    _out.printInfo("Rediscovery needed for node: 0x" + BaseLib::HelperFunctions::getHexString(nodeId));

    _adminNodeId = nodeId;

    std::vector<uint8_t> realPacket(7);

    realPacket[0] = (uint8_t)ZWaveResponseCodes::SOF;
    realPacket[1] = 5; // length of frame
    realPacket[2] = uint8_t(ZWaveDirection::REQ); // request
    realPacket[3] = (uint8_t)ZWaveFunctionIds::ZW_REDISCOVERY_NEEDED;
    realPacket[4] = nodeId;
    realPacket[5] = serial->getNextCallbackId();

    Serial::addCrc8(realPacket);
    serial->rawSend(realPacket);
}

template<class Serial> bool SerialAdmin<Serial>::RequestReturnRouteAdd(uint8_t nodeId, uint8_t rNode, bool enterNetworkAdmin)
{
    if (!serial->IsFunctionSupported((int32_t)ZWaveFunctionIds::ZW_ASSIGN_RETURN_ROUTE))
    {
        _out.printInfo("Return route add not supported");

        if (Heal == _networkAdminFunc) NotifyHealAdmFinished();

        return false;
    }

    _out.printInfo("Request return route add");

    if (Heal == _networkAdminFunc) enterNetworkAdmin = false;

    if (enterNetworkAdmin && _networkManagement.exchange(true)) return false;

    if (enterNetworkAdmin)
    {
        _out.printInfo("Entering network management");

        WaitForSerial();
        StartWaitingThread();
    }
    _adminNodeId = nodeId;
    routeNodeId = rNode;

    std::vector<uint8_t> realPacket(8);

    realPacket[0] = (uint8_t)ZWaveResponseCodes::SOF;
    realPacket[1] = 6; // length of frame
    realPacket[2] = uint8_t(ZWaveDirection::REQ); // request
    realPacket[3] = (uint8_t)ZWaveFunctionIds::ZW_ASSIGN_RETURN_ROUTE;
    realPacket[4] = nodeId;
    realPacket[5] = rNode;
    realPacket[6] = serial->getNextCallbackId();
    Serial::addCrc8(realPacket);

    serial->rawSend(realPacket);

    return true;
}



template<class Serial> bool SerialAdmin<Serial>::RequestReturnRouteDel(uint8_t nodeId, bool enterNetworkAdmin)
{
    if (!serial->IsFunctionSupported((int32_t)ZWaveFunctionIds::ZW_DELETE_RETURN_ROUTE))
    {
        _out.printInfo("Delete return route not supported");

        if (Heal == _networkAdminFunc) NotifyHealAdmFinished();

        return false;
    }

    _out.printInfo("Request delete return route");

    if (Heal == _networkAdminFunc) enterNetworkAdmin = false;

    if (enterNetworkAdmin && _networkManagement.exchange(true)) return false;

    if (enterNetworkAdmin)
    {
        _out.printInfo("Entering network management");

        WaitForSerial();
        StartWaitingThread();
    }
    _adminNodeId = nodeId;

    std::vector<uint8_t> realPacket(7);

    realPacket[0] = (uint8_t)ZWaveResponseCodes::SOF;
    realPacket[1] = 5; // length of frame
    realPacket[2] = uint8_t(ZWaveDirection::REQ); // request
    realPacket[3] = (uint8_t)ZWaveFunctionIds::ZW_DELETE_RETURN_ROUTE;
    realPacket[4] = nodeId;
    realPacket[5] = serial->getNextCallbackId();
    Serial::addCrc8(realPacket);

    serial->rawSend(realPacket);

    return true;
}


template<class Serial> bool SerialAdmin<Serial>::RequestSUCRouteAdd(uint8_t nodeId, bool enterNetworkAdmin)
{
    if (!serial->IsFunctionSupported((int32_t)ZWaveFunctionIds::ZW_ASSIGN_SUC_RETURN_ROUTE))
    {
        _out.printInfo("SUC return route add not supported");

        if (Heal == _networkAdminFunc) NotifyHealAdmFinished();

        return false;
    }

    _out.printInfo("Request SUC return route add");

    if (Heal == _networkAdminFunc) enterNetworkAdmin = false;

    if (enterNetworkAdmin && _networkManagement.exchange(true)) return false;

    if (enterNetworkAdmin)
    {
        _out.printInfo("Entering network management");

        WaitForSerial();
        StartWaitingThread();
    }
    _adminNodeId = nodeId;

    std::vector<uint8_t> realPacket(8);

    realPacket[0] = (uint8_t)ZWaveResponseCodes::SOF;
    realPacket[1] = 6; // length of frame
    realPacket[2] = uint8_t(ZWaveDirection::REQ); // request
    realPacket[3] = (uint8_t)ZWaveFunctionIds::ZW_ASSIGN_SUC_RETURN_ROUTE;
    realPacket[4] = nodeId;
    realPacket[5] = serial->getNextCallbackId();
    realPacket[6] = serial->getNextCallbackId();
    Serial::addCrc8(realPacket);

    serial->rawSend(realPacket);

    return true;
}

template<class Serial> bool SerialAdmin<Serial>::RequestSUCRouteDel(uint8_t nodeId, bool enterNetworkAdmin)
{
    if (!serial->IsFunctionSupported((int32_t)ZWaveFunctionIds::ZW_DELETE_SUC_RETURN_ROUTE))
    {
        _out.printInfo("SUC return route add not supported");

        if (Heal == _networkAdminFunc) NotifyHealAdmFinished();

        return false;
    }

    _out.printInfo("Request SUC return route add");

    if (Heal == _networkAdminFunc) enterNetworkAdmin = false;

    if (enterNetworkAdmin && _networkManagement.exchange(true)) return false;

    if (enterNetworkAdmin)
    {
        _out.printInfo("Entering network management");

        WaitForSerial();
        StartWaitingThread();
    }
    _adminNodeId = nodeId;

    std::vector<uint8_t> realPacket(7);

    realPacket[0] = (uint8_t)ZWaveResponseCodes::SOF;
    realPacket[1] = 5; // length of frame
    realPacket[2] = uint8_t(ZWaveDirection::REQ); // request
    realPacket[3] = (uint8_t)ZWaveFunctionIds::ZW_DELETE_SUC_RETURN_ROUTE;
    realPacket[4] = nodeId;
    realPacket[5] = serial->getNextCallbackId();
    Serial::addCrc8(realPacket);

    serial->rawSend(realPacket);

    return true;
}

template<class Serial> void SerialAdmin<Serial>::StartWaitingThread()
{
    serial->_bl->threadManager.join(waitThread);
    serial->_bl->threadManager.start(waitThread, true, &SerialAdmin::waitForTimeoutThread, this);
}

template<class Serial> void SerialAdmin<Serial>::waitForTimeoutThread()
{
    if (!admFinishedEvent.WaitSeconds(60))
        // was a timeout
        EndNetworkAdmin();
}

template<class Serial> bool SerialAdmin<Serial>::HandleNeighborListFunction(const std::vector<uint8_t>& data)
{
    assert((ZWaveFunctionIds)serial->function(data) == ZWaveFunctionIds::GET_ROUTING_TABLE_LINE);

    //ZWaveDirection direction = ZWaveDirection::REQ;
    //if (data.size() > 2) direction = ZWaveDirection(data[2]);

    if (data.size() < 4 + 29)
    {
        _out.printInfo("Neighbor list failed");

        if (_networkManagement)
        {
            if (Heal == _networkAdminFunc)
                NotifyHealAdmFinished();
        }

        return false;
    }

    std::vector<uint8_t> nodes;

    for (unsigned int byte = 0; byte < 29; ++byte)
    {
        for (unsigned int bit = 0; bit < 8; ++bit)
        {
            if(data.at(4 + byte) & (0x01 << bit))
            {
                const uint8_t nodeID = 8 * byte + bit + 1;

                if (!serial->VirtualNode(nodeID))
                    nodes.push_back(nodeID);
            }
        }
    }

    _out.printInfo("Received neighbor list");

    serial->setNeighborList(_adminNodeId, nodes);

    if (_networkManagement && Heal == _networkAdminFunc)
    {
        _neighborsReceived = true;
        NotifyHealAdmFinished();
    }

    return true;
}

template<class Serial> bool SerialAdmin<Serial>::HandleNeighborUpdateFunction(const std::vector<uint8_t>& data)
{
    assert((ZWaveFunctionIds)serial->function(data) == ZWaveFunctionIds::ZW_REQUEST_NODE_NEIGHBOR_UPDATE || (ZWaveFunctionIds)serial->function(data) == ZWaveFunctionIds::ZW_REQUEST_NODE_NEIGHBOR_UPDATE_OPTIONS);

    ZWaveDirection direction = ZWaveDirection::REQ;
    if (data.size() > 2) direction = ZWaveDirection(data[2]);

    if (ZWaveDirection::REQ == direction)
    {
        uint8_t status = 0;
        if (data.size() > 6) status = data[5];
        // code 0x21 - started, 0x22 - done, 0x23 - failed

        switch(status)
        {
        case 0x21:
             _out.printInfo("Neighbor update in progress");
            return true;
        case 0x22:
             _out.printInfo("Neighbor update finished");

            RequestNeighborList(_adminNodeId);

            failure = false;

            return true;
        case 0x23:
        default:
            _out.printInfo("Neighbor update failed");

            //if (Heal == _networkAdminFunc)
            //    RequestNeighborList(_adminNodeId);

            if (_networkManagement)
            {
                if (Heal == _networkAdminFunc)
                    NotifyHealAdmFinished();
            }

            return false;
        }
    }

    return false;
}

template<class Serial> bool SerialAdmin<Serial>::HandleReturnRouteAddFunction(const std::vector<uint8_t>& data)
{
    assert((ZWaveFunctionIds)serial->function(data) == ZWaveFunctionIds::ZW_ASSIGN_RETURN_ROUTE);

    ZWaveDirection direction = ZWaveDirection::REQ;
    if (data.size() > 2) direction = ZWaveDirection(data[2]);

    uint8_t status = 0;
    if (data.size() >= 5) status = data[4];

    if (ZWaveDirection::ANS == direction)
    {
        if (status)
        {
            _out.printInfo("Route Add in progress");
        }
        else
        {
            // failed
            _out.printInfo("Route Add failed");

            if (_networkManagement)
            {
                if (Heal == _networkAdminFunc)
                    NotifyHealAdmFinished();
                else NotifyRouteAdmFinished();
            }

            return false;
        }
    }
    else
    {
        // TODO: check this in other source codes
        // data[4] is a callback id

        if (data.size() >= 6) status = data[5];

        bool result;

        if (status) // failed
        {
            result = false;

            _out.printInfo("Route Add failed");
        }
        else
        {
            result = true;

            _out.printInfo("Route Add succeeded");

            serial->routeAdd(_adminNodeId, routeNodeId);

            failure = false;
        }

        if (_networkManagement)
        {
            if (Heal == _networkAdminFunc)
                NotifyHealAdmFinished();
            else NotifyRouteAdmFinished();
        }

        return result;
    }

    return true;
}

template<class Serial> bool SerialAdmin<Serial>::HandleReturnRouteDelFunction(const std::vector<uint8_t>& data)
{
    assert((ZWaveFunctionIds)serial->function(data) == ZWaveFunctionIds::ZW_DELETE_RETURN_ROUTE);

    ZWaveDirection direction = ZWaveDirection::REQ;
    if (data.size() > 2) direction = ZWaveDirection(data[2]);

    uint8_t status = 0;
    if (data.size() >= 5) status = data[4];

    if (ZWaveDirection::ANS == direction) // 0x01
    {
        if (status)
        {
            _out.printInfo("Route Del in progress");
        }
        else
        {
            // failed
            _out.printInfo("Route Del failed");

            if (_networkManagement)
            {
                if (Heal == _networkAdminFunc)
                    NotifyHealAdmFinished();
            }

            return false;
        }
    }
    else
    {
        // TODO: check this in other source codes
        if (data.size() >= 6) status = data[5];

        bool result;

        if (status) // failed
        {
            result = false;

            _out.printInfo("Route Del failed");
        }
        else
        {
            result = true;

            _out.printInfo("Route Del succeeded");

            serial->routeDel(_adminNodeId);

            failure = false;
        }

        if (_networkManagement)
        {
            if (Heal == _networkAdminFunc)
                NotifyHealAdmFinished();
        }

        return result;
    }

    return true;
}

template<class Serial> bool SerialAdmin<Serial>::StatusRouteOpp(const std::vector<uint8_t>& data)
{
    if (data.size() > 2)
    {
        ZWaveDirection direction = ZWaveDirection(data[2]);

        if (ZWaveDirection::REQ == direction)
        {
            if (data.size() >= 6)
            {
                const uint8_t status = data[5];

                return 0 == status;
            }
        }
        else
        {
            if (data.size() >= 5)
            {
                const uint8_t status = data[4];

                return status != 0; // the status meaning is reversed between request and response
            }
        }
    }

    return false;
}


template<class Serial> bool SerialAdmin<Serial>::HandleSUCRouteAddFunction(const std::vector<uint8_t>& data)
{
    assert((ZWaveFunctionIds)serial->function(data) == ZWaveFunctionIds::ZW_ASSIGN_SUC_RETURN_ROUTE);

    ZWaveDirection direction = ZWaveDirection::REQ;
    if (data.size() > 2) direction = ZWaveDirection(data[2]);

    uint8_t status = 0;
    if (data.size() >= 5) status = data[4];

    if (ZWaveDirection::ANS == direction)
    {
        if (status)
        {
            _out.printInfo("SUC Route Add in progress");
        }
        else
        {
            // failed
            _out.printInfo("SUC Route Add failed");

            if (_networkManagement)
            {
                if (Heal == _networkAdminFunc)
                    NotifyHealAdmFinished();
            }

            return false;
        }
    }
    else
    {
        if (data.size() >= 6) status = data[5];

        bool result;

        if (status) // failed
        {
            result = false;

            _out.printInfo("SUC Route Add failed");
        }
        else
        {
            result = true;

            _out.printInfo("SUC Route Add succeeded");
        }

        if (_networkManagement)
        {
            if (Heal == _networkAdminFunc)
                NotifyHealAdmFinished();
        }

        return result;
    }

    return true;
}

template<class Serial> bool SerialAdmin<Serial>::HandleSUCRouteDelFunction(const std::vector<uint8_t>& data)
{
    assert((ZWaveFunctionIds)serial->function(data) == ZWaveFunctionIds::ZW_DELETE_SUC_RETURN_ROUTE);

    ZWaveDirection direction = ZWaveDirection::REQ;
    if (data.size() > 2) direction = ZWaveDirection(data[2]);

    uint8_t status = 0;
    if (data.size() >= 5) status = data[4];

    if (ZWaveDirection::ANS == direction)
    {
        if (status)
        {
            _out.printInfo("SUC Route Del in progress");
        }
        else
        {
            // failed
            _out.printInfo("SUC Route Del failed");

            if (_networkManagement)
            {
                if (Heal == _networkAdminFunc)
                    NotifyHealAdmFinished();
            }

            return false;
        }
    }
    else
    {
        if (data.size() >= 6) status = data[5];

        bool result;

        if (status) // failed
        {
            result = false;

            _out.printInfo("SUC Route Del failed");
        }
        else
        {
            result = true;

            _out.printInfo("SUC Route Del succeeded");
        }

        if (_networkManagement)
        {
            if (Heal == _networkAdminFunc)
                NotifyHealAdmFinished();
        }

        return result;
    }

    return true;
}


template<class Serial> bool SerialAdmin<Serial>::HandleRediscoveryNeededFunction(const std::vector<uint8_t>& data)
{
    assert((ZWaveFunctionIds)serial->function(data) == ZWaveFunctionIds::ZW_REDISCOVERY_NEEDED);

    ZWaveDirection direction = ZWaveDirection::REQ;
    if (data.size() > 2) direction = ZWaveDirection(data[2]);

    uint8_t status = 0;
    if (data.size() >= 5) status = data[4];

    if (ZWaveDirection::ANS == direction) // 0x01
    {
        if (status)
        {
            _out.printInfo("Rediscovery needed in progress");
        }
        else
        {
            // failed
            _out.printInfo("Rediscovery needed failed");

            if (_networkManagement)
            {
                if (Heal == _networkAdminFunc)
                    NotifyHealAdmFinished();
            }

            return false;
        }
    }
    else
    {
        // TODO: check this in other source codes
        if (data.size() >= 6) status = data[5];

        bool result;

        // 'lost accept' = 0x5, 'lost failed' = 0x4, 'update abort' = 0x1, 'update done' = 0x0
        if (status) // failed???
        {
            result = false;

            _out.printInfo("Rediscovery needed failed");
        }
        else
        {
            result = true;

            _out.printInfo("Rediscovery needed succeeded");

            RequestNeighborList(_adminNodeId);

            failure = false;
        }

        if (_networkManagement)
        {
            if (Heal == _networkAdminFunc)
                NotifyHealAdmFinished();
        }

        return result;
    }

    return true;
}

template<class Serial> void SerialAdmin<Serial>::waitForHeal(unsigned int numSeconds)
{
    admHealFinishedEvent.WaitSeconds(numSeconds);
}

template<class Serial> void SerialAdmin<Serial>::waitForRoute(unsigned int numSeconds)
{
    admRouteFinishedEvent.WaitSeconds(numSeconds);
}


template<class Serial> void SerialAdmin<Serial>::HealNetwork(bool onlyOnline)
{
    if (!StartNetworkAdmin()) return;

    _networkAdminFunc = Heal;

    SetStageTime();

    SetAdminStage(AdminStage::NetworkHealing);

    std::set<uint8_t> routesDeleted;
    std::set<uint8_t> unvisited; // all nodes not having the routes set yet

    {
        std::lock_guard<std::mutex> lock(serial->_servicesMutex);
        for (uint8_t i = 2; i < 0xff; ++i)
        {
             if (serial->services.find(i) == serial->services.end()) continue;
             const ZWAVEService& s = serial->services[i];

             if (s.GetEndPointID() || (onlyOnline && s.IsWakeupDevice())) continue;

             unvisited.insert(i);
        }
    }

    std::vector<uint8_t> nrRoutes(0xff, 0);

    // start from root node and go down through the neighbors, Breadth-First style
    std::list<uint8_t> parent;
    parent.push_back(1);

    if (!_networkManagement || Heal != _networkAdminFunc)
        return;// something stopped network management

    SetRoutes(parent, 1, unvisited, nrRoutes, routesDeleted, onlyOnline);

    if (!_networkManagement || Heal != _networkAdminFunc)
        return;// something stopped network management

    // whatever nodes remain in 'unvisited' because a route could be found to them
    // there is another chance now the network is partially healed, maybe they can be reached
    // for try to heal them here
    for (uint8_t u : unvisited)
    {
        bool supportsRouting = false;
        bool isController = false;
        {
            std::lock_guard<std::mutex> lock(serial->_servicesMutex);
            ZWAVEService& nservice = serial->services[u];
            if (onlyOnline && nservice.IsWakeupDevice()) continue;

            if (!nservice.IsWakeupDevice() && nservice.IsRoutingSlave())
                supportsRouting = true;

            if (nservice.IsController())
                isController = true;
        }

        //if (1 == u) Rediscovery(1, 5);
        //else
        NeighborUpdate(u, 5);

        if (!_networkManagement || Heal != _networkAdminFunc)
            return;// something stopped network management

        if (routesDeleted.find(u) == routesDeleted.end())
        {
            DeleteRoute(u, supportsRouting || isController ? 5 : 3);

            if (!_networkManagement || Heal != _networkAdminFunc)
                return;// something stopped network management

            if (isController) DeleteSUCRoute(u, 3);
        }

        if (!_networkManagement || Heal != _networkAdminFunc)
            return;// something stopped network management

        RouteAdd(u, 1, supportsRouting || isController ? 5 : 3);

        if (!_networkManagement || Heal != _networkAdminFunc)
            return;// something stopped network management

        if (isController) RouteSUCAdd(u, 5);

        if (!_networkManagement || Heal != _networkAdminFunc)
            return;// something stopped network management
    }

    // don't end some other network admin going on
    if (Heal == _networkAdminFunc) EndNetworkAdmin();
}

// what I tried here before was almost valid, but it needed 'assign priority route' and/or 'set priority route'
// I might try those in the future

template<class Serial> void SerialAdmin<Serial>::SetRoutes(std::list<uint8_t>& parents, uint8_t level, std::set<uint8_t>& unvisited, std::vector<uint8_t>& nrRoutes, std::set<uint8_t>& routesDeleted, bool onlineOnly)
{
    if (!_networkManagement || Heal != _networkAdminFunc)
            return;// something stopped network management

    if (parents.empty()) return;

    std::list<uint8_t> routingNeighbors;

    // one could actually use a single queue for 'parents', avoiding recursion
    // but this separates levels better
    // since the allowed depth is small, the recursion is not a big deal

    for (uint8_t parent : parents)
    {
        {
            std::lock_guard<std::mutex> lock(serial->_servicesMutex);
            ZWAVEService& service = serial->services[parent];
            if (onlineOnly && service.IsWakeupDevice()) continue;
        }

        // do refreshing neighbors here, instead of separately, a much better chance to have a route to the node now!!!!!

        //if (1 == parent) Rediscovery(1, 5);
        //else
        NeighborUpdate(parent, 5);

        std::vector<uint8_t> neighbors;
        {
            std::lock_guard<std::mutex> lock(serial->_servicesMutex);
            ZWAVEService& service = serial->services[parent];
            neighbors = service.neighbors;
        }

        // now the 'parent' network neighbors are available (hopefully refreshed)

        // ******************************************************************************

        for (uint8_t n : neighbors)
        {
            if (!_networkManagement || Heal != _networkAdminFunc)
                return;// something stopped network management

            // if the neighbor is not existing in the service list or if it was already handled (meaning: already has a route to it), just skip it
            if (unvisited.find(n) == unvisited.end() || serial->services.find(n) == serial->services.end()) continue;

            bool supportsRouting = false;
            bool isController = false;
            bool isWakeup = false;
            {
                std::lock_guard<std::mutex> lock(serial->_servicesMutex);
                ZWAVEService& nservice = serial->services[n];
                isWakeup = nservice.IsWakeupDevice();
                if (onlineOnly && isWakeup) continue;

                if (!isWakeup && nservice.IsRoutingSlave())
                    supportsRouting = true;
                if (nservice.IsController())
                    isController = true;
            }

            // now it's visited
            unvisited.erase(n);


            // don't add route to parent if n already in the list of parents (that is, it is reachable with a shorter path)
            // currently this shouldn't happen, since now n is erased from unvisited, above, but I'll let it here just in case that will change
            /*
            bool inParents = false;
            for (uint8_t p : parents) // there cannot be many of those, so this is not so slow, but it could be optimized using a set
                if (n == p)
                {
                    inParents = true;
                    break;
                }
            */

            // delete the old routes if first time and set the new routes
            // *************************************************************************************************************

            // ******************************************************************************************************
            // delete routes
            // only the first time - might add more return routes to the same node, I don't want to delete routes each time, it will end up with a single route, the last one set
            if (routesDeleted.find(n) == routesDeleted.end())
            {
                DeleteRoute(n, supportsRouting || isController ? 5 : 3);

                if (!_networkManagement || Heal != _networkAdminFunc)
                    return;// something stopped network management

                if (isController) DeleteSUCRoute(n, 3);

                if (!_networkManagement || Heal != _networkAdminFunc)
                    return;// something stopped network management

                routesDeleted.insert(n);
            }
            // ******************************************************************************************************


            if (!_networkManagement || Heal != _networkAdminFunc)
                return;// something stopped network management

            //if (!inParents)
            {
                RouteAdd(n, 1, supportsRouting || isController ? 5 : 3);

                if (!_networkManagement || Heal != _networkAdminFunc)
                    return;// something stopped network management

                if (isController) RouteSUCAdd(n, 5);


                // if it's a controller, use send sucid?

                // *************************************************************************************************************

                // either will deal with it at next level if it's routing or controller type
                // or just refresh its neighbors here, otherwise
                // now it's supposed to have the route to it available
                if ((supportsRouting || (isController && !isWakeup)) && level < 5)
                    routingNeighbors.push_back(n);
                else NeighborUpdate(n, 5);
            }
        }
    }

    // erase the already checked nodes at this level from unvisited, I don't want routes with bigger depth than those already set above
    // now this is not needed, since children are erased from unvisited in the loop above, I'll let the code here just in case that will change
    /*
    {
        std::lock_guard<std::mutex> lock(serial->_servicesMutex);
        for (uint8_t parent : parents)
        {
            ZWAVEService& service = serial->services[parent];
            for (uint8_t n : service.neighbors)
            {
                if (!_networkManagement || Heal != _networkAdminFunc)
                    return;// something stopped network management

                // now erase it, I don't want it existing at the next level
                // this ensures that loops won't occur and also no longer routes to the same node (the network might have several routes to a node, but only of the same depth)
                unvisited.erase(n);
            }
        }
    }
    */

    parents.clear(); // don't need them anymore

    if (level < 5) // zwave is a 4 hops network
        SetRoutes(routingNeighbors, level + 1, unvisited, nrRoutes, routesDeleted, onlineOnly);
}


template<class Serial> void SerialAdmin<Serial>::Rediscovery(uint8_t node, int retries)
{
    //if (1 != node) // not allowed to controller own id!!!!!! ??? Must check this!!!! If not, how to refresh the neighbors list?
    {
        for (int i = 0; i < retries; ++i)
        {
            if (!_networkManagement || Heal != _networkAdminFunc)
                return;// something stopped network management

            admFinishedEvent.ResetFlag();

            _neighborsReceived = false;
            failure = true;
            _adminNodeId = node;
            RequestRediscoveryNeeded(node);

            // no matter if it is a success or failure, a request is sent for the neighbor list
            waitForHeal();

            if (!failure) break;
        }
    }
    //else _neighborsReceived = false;

    if (!_neighborsReceived && _networkManagement && Heal == _networkAdminFunc) // this is just a fallback, just in case no notification for success or failure is received until timeout, so no request for neighbors is sent, or no reply to it came yet
    {
        _out.printInfo("Node 0x" + BaseLib::HelperFunctions::getHexString(node) + " did not issue rediscovery, getting the neighbors table nevertheless");

        for (int i = 0; i < (1 == node ? 5 : 3); ++i)
        {
            if (!_networkManagement || Heal != _networkAdminFunc)
                return;// something stopped network management

            admFinishedEvent.ResetFlag();

            _neighborsReceived = false;
            _adminNodeId = node;

            RequestNeighborList(node); // still try to get it - should I retry several times???
            waitForHeal();

            if (_neighborsReceived) break;
        }
    }
}


template<class Serial> void SerialAdmin<Serial>::NeighborUpdate(uint8_t node, int retries)
{
    //if (1 != node) // not allowed to controller own id!!!!!! ??? Must check this!!!! If not, how to refresh the neighbors list?
    {
        for (int i = 0; i < (1 == node ? 5 : retries); ++i)
        {
            if (!_networkManagement || Heal != _networkAdminFunc)
                return;// something stopped network management

            admFinishedEvent.ResetFlag();

            _neighborsReceived = false;
            failure = true;
            _adminNodeId = node;
            RequestNeighborUpdate(node);

            // no matter if it is a success or failure, a request is sent for the neighbor list
            waitForHeal();

            if (!failure) break;
        }
    }
    //else _neighborsReceived = false;

    if (!_neighborsReceived && _networkManagement && Heal == _networkAdminFunc) // this is just a fallback, just in case no notification for success or failure is received until timeout, so no request for neighbors is sent, or no reply to it came yet
    {
        _out.printInfo("Node 0x" + BaseLib::HelperFunctions::getHexString(node) + " did not refresh the neighbors, getting the neighbors table nevertheless");

        for (int i = 0; i < (1 == node ? 5 : 3); ++i)
        {
            if (!_networkManagement || Heal != _networkAdminFunc)
                return;// something stopped network management

            admFinishedEvent.ResetFlag();

            _neighborsReceived = false;
            _adminNodeId = node;

            RequestNeighborList(node); // still try to get it - should I retry several times???
            waitForHeal();

            if (_neighborsReceived) break;
        }
    }
}

template<class Serial> void SerialAdmin<Serial>::RouteAdd(uint8_t node, uint8_t dst, int retries)
{
    for (int i = 0; i < retries; ++i)
    {
        if (!_networkManagement || Heal != _networkAdminFunc)
            return;// something stopped network management

        admFinishedEvent.ResetFlag();

        failure = true;
        RequestReturnRouteAdd(node, dst, false); // should I attempt more if it fails?
        waitForHeal();

        if (!failure) break;
    }
}


template<class Serial> void SerialAdmin<Serial>::RouteSUCAdd(uint8_t dst, int retries)
{
    for (int i = 0; i < retries; ++i)
    {
        if (!_networkManagement || Heal != _networkAdminFunc)
            return;// something stopped network management

        admFinishedEvent.ResetFlag();

        failure = true;
        RequestSUCRouteAdd(dst, false); // should I attempt more if it fails?
        waitForHeal();

        if (!failure) break;
    }
}


template<class Serial> void SerialAdmin<Serial>::DeleteRoute(uint8_t node, int retries)
{
    // some nodes misbehave, they only send 'in progress' but no 'finished' status!
    for (int i = 0; i < retries; ++i)
    {
        if (!_networkManagement || Heal != _networkAdminFunc)
            return;// something stopped network management

        admFinishedEvent.ResetFlag();

        failure = true;
        RequestReturnRouteDel(node, false); // should I attempt more if it fails?
        waitForHeal();

        if (!failure) break;
    }
}


template<class Serial> void SerialAdmin<Serial>::DeleteSUCRoute(uint8_t node, int retries)
{
    // some nodes misbehave, they only send 'in progress' but no 'finished' status!
    for (int i = 0; i < retries; ++i)
    {
        if (!_networkManagement || Heal != _networkAdminFunc)
            return;// something stopped network management

        admFinishedEvent.ResetFlag();

        failure = true;
        RequestSUCRouteDel(node, false); // should I attempt more if it fails?
        waitForHeal();

        if (!failure) break;
    }
}


template<class Serial> void SerialAdmin<Serial>::AbortHeal()
{
    if (_networkAdminFunc == NoAdmin) return; // already aborted

    _out.printInfo("Aborting healing");
    EndNetworkAdmin();
}

/*
template<class Serial> void SerialAdmin<Serial>::StartBackup(const std::string& fileName)
{
    backupStream.open(GD::bl->settings.databaseBackupPath() + fileName, std::ios::out | std::ios::binary | std::ios::trunc);

    if (!backupStream.good())
    {
        _out.printDebug("Backup: Could not open the backup file: " + GD::bl->settings.databaseBackupPath() + fileName);
        return;
    }
    if (!StartNetworkAdmin()) return;

    _networkAdminFunc = Backup;

    SetStageTime();

    SetAdminStage(AdminStage::BackupSave);

    // backup is easy, just open then read until there is no more data, then close
    backupPos = 0;
    finalBackupPart = false;
    backupFileName = fileName;
    OpenBackupRestore();
    ReadBackupData(0, 20);
}


template<class Serial> void SerialAdmin<Serial>::StartRestore(const std::string& fileName)
{
    restoreStream.open(GD::bl->settings.databaseBackupPath() + fileName, std::ios::in | std::ios::binary);

    if (!restoreStream.good())
    {
        _out.printDebug("Restore: Could not open the backup file: " + GD::bl->settings.databaseBackupPath() + fileName);
        return;
    }

    restoreStream.seekg(0, std::ios::end);
    restoreLength = restoreStream.tellg();
    restoreStream.seekg(0, std::ios::beg);

    if (!StartNetworkAdmin()) return;

    _networkAdminFunc = Restore;

    SetStageTime();

    SetAdminStage(AdminStage::RestoreRead);


    // this has some issues, because it needs a soft reset
    // I tried it before and it does not work as expected
    // I should try it more

    // first, a stick reset is needed
    // then open, then write until all the data is written
    // then close

    // then the nasty part, soft reset the stick
    // this is supposed to be done with the usb closing and re-opening after some time

    backupPos = 0;
    backupFileName = fileName;
    finalBackupPart = false;

    serial->ResetStick();

    OpenBackupRestore();

    static const unsigned int buflen = 20;
    std::vector<uint8_t> data(buflen);

    const unsigned int sz = (backupPos + buflen < restoreLength) ? buflen : restoreLength - backupPos;
    restoreStream.read((char*)data.data(), sz);
    const unsigned int savePos = backupPos;
    backupPos += sz;
    WriteRestoreData(savePos, data);
}

template<class Serial> bool SerialAdmin<Serial>::HandleBackupFunction(const std::vector<uint8_t>& data)
{
    assert((ZWaveFunctionIds)serial->function(data) == ZWaveFunctionIds::FUNC_ID_NVM_BACKUP_RESTORE);

    if (!_networkManagement || (Backup != _networkAdminFunc && Restore != _networkAdminFunc))
        return false;

    ZWaveDirection direction = ZWaveDirection::REQ;
    if (data.size() > 2) direction = ZWaveDirection(data[2]);

    if (ZWaveDirection::ANS == direction)
    {
        // return value
        if (data.size() > 4)
        {
            const uint8_t ret = data[4];
            if (0 == ret)
            {
                // ok
                unsigned short int pos = 0;
                uint8_t len = 0;
                if (data.size() > 4) len = data[4];
                if (data.size() > 6)
                {
                    pos = data[5];
                    pos <<= 8;
                    pos |= data[6];
                }

                if (Backup == _networkAdminFunc)
                {
                    if (len)
                    {
                        if (backupPos == pos)
                        {
                            if (len <= data.size() - 7)
                            {
                                backupStream.write((const char*)data.data() + 7, len);
                                pos += len;
                                backupPos = pos;
                                ReadBackupData(pos, 20);
                            }
                            else
                            {
                                _out.printDebug("Backup: Less data received than reported");

                                backupStream.close();
                                //std::remove(backupFileName);
                                BaseLib::Io::deleteFile(backupFileName);
                                if (Backup == _networkAdminFunc || Restore == _networkAdminFunc) EndNetworkAdmin();

                                return false;
                            }
                        }
                        else
                        {
                            _out.printDebug("Backup: Wrong position in the backup file");

                            backupStream.close();
                            //std::remove(backupFileName);
                            BaseLib::Io::deleteFile(backupFileName);
                            if (Backup == _networkAdminFunc || Restore == _networkAdminFunc) EndNetworkAdmin();

                            return false;
                        }
                    }
                    else if (finalBackupPart)
                    {
                        if (Backup == _networkAdminFunc || Restore == _networkAdminFunc) EndNetworkAdmin();

                        return true;
                    }
                }
                else if (Restore == _networkAdminFunc)
                {
                    if (restoreStream.good() && !restoreStream.eof())
                    {
                        static const unsigned int buflen = 20;
                        std::vector<uint8_t> data(buflen);

                        const unsigned int sz = (backupPos + buflen < restoreLength) ? buflen : restoreLength - backupPos;
                        restoreStream.read((char*)data.data(), sz);
                        const unsigned int savePos = backupPos;
                        backupPos += sz;
                        WriteRestoreData(savePos, data);
                    }
                    else if (finalBackupPart)
                    {
                        // soft reset the stick, close and reopen it, too
                        serial->queues.CleanCmdQueues();
                        serial->startListening();
                        if (Backup == _networkAdminFunc || Restore == _networkAdminFunc) EndNetworkAdmin();
                    }
                    else
                    {
                        CloseBackupRestore();
                    }
                }
            }
            else if (1 == ret)
            {
                // error
                if (Backup == _networkAdminFunc || Restore == _networkAdminFunc) EndNetworkAdmin();

                return false;
            }
            else if (0xFF == ret)
            {
                // end of file
                if (Backup == _networkAdminFunc)
                    backupStream.close();
                else
                    restoreStream.close();

                CloseBackupRestore();
            }
            else
            {
                _out.printDebug("Unknown code received for backup/restore: " + std::to_string(ret));

                if (Backup == _networkAdminFunc)
                    backupStream.close();
                else
                    restoreStream.close();

                if (Backup == _networkAdminFunc || Restore == _networkAdminFunc) EndNetworkAdmin();

                return false;
            }
        }
    }
    else
    {
        _out.printDebug("Unexpected REQ received for backup/restore");

        if (Backup == _networkAdminFunc || Restore == _networkAdminFunc) EndNetworkAdmin();

        return false;
    }

    return true;
}


template<class Serial> void SerialAdmin<Serial>::OpenBackupRestore()
{
    std::vector<uint8_t> realPacket(7);

    realPacket[0] = (uint8_t)ZWaveResponseCodes::SOF;
    realPacket[1] = 5; // length of frame
    realPacket[2] = uint8_t(ZWaveDirection::REQ); // request
    realPacket[3] = (uint8_t)(ZWaveFunctionIds::FUNC_ID_NVM_BACKUP_RESTORE);
    realPacket[4] = 0x0; // Operatipn = open
    realPacket[5] = 0; // length 0
    //realPacket[6] = 0;
    //realPacket[7] = 0;
    Serial::addCrc8(realPacket);

    serial->rawSendWaitAck(realPacket);
}

template<class Serial> void SerialAdmin<Serial>::CloseBackupRestore()
{
    finalBackupPart = true;

    std::vector<uint8_t> realPacket(7);

    realPacket[0] = (uint8_t)ZWaveResponseCodes::SOF;
    realPacket[1] = 5; // length of frame
    realPacket[2] = uint8_t(ZWaveDirection::REQ); // request
    realPacket[3] = (uint8_t)(ZWaveFunctionIds::FUNC_ID_NVM_BACKUP_RESTORE);
    realPacket[4] = 0x03; // Operatipn = close
    realPacket[5] = 0; // length 0
    Serial::addCrc8(realPacket);

    serial->rawSendWaitAck(realPacket);
}

template<class Serial> void SerialAdmin<Serial>::ReadBackupData(unsigned short int pos, uint8_t len)
{
    std::vector<uint8_t> realPacket(9);

    realPacket[0] = (uint8_t)ZWaveResponseCodes::SOF;
    realPacket[1] = 7; // length of frame
    realPacket[2] = uint8_t(ZWaveDirection::REQ); // request
    realPacket[3] = (uint8_t)(ZWaveFunctionIds::FUNC_ID_NVM_BACKUP_RESTORE);
    realPacket[4] = 0x01; // Operatipn = read
    realPacket[5] = len;
    realPacket[6] = uint8_t((pos >> 8) & 0xff);
    realPacket[7] = uint8_t(pos & 0xff);
    Serial::addCrc8(realPacket);

    serial->rawSend(realPacket);
}

template<class Serial> void SerialAdmin<Serial>::WriteRestoreData(unsigned short int pos, const std::vector<uint8_t>& data)
{
    std::vector<uint8_t> realPacket(9 + data.size());

    realPacket[0] = (uint8_t)ZWaveResponseCodes::SOF;
    realPacket[1] = 7; // length of frame
    realPacket[2] = uint8_t(ZWaveDirection::REQ); // request
    realPacket[3] = (uint8_t)(ZWaveFunctionIds::FUNC_ID_NVM_BACKUP_RESTORE);
    realPacket[4] = 0x02; // Operatipn = write
    realPacket[5] = data.size();
    realPacket[6] = uint8_t((pos >> 8) & 0xff);
    realPacket[7] = uint8_t(pos & 0xff);

    std::copy(data.begin(), data.end(), realPacket.begin() + 8);

    Serial::addCrc8(realPacket);

    serial->rawSend(realPacket);
}
*/

}
