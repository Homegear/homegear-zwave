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

#include "ZWavePeer.h"

#include "GD.h"
#include "ZWave.h"
#include "ZWavePacket.h"
#include "ZWaveCentral.h"
#include "ZWAVEDevicesDescription.h"
#include "zwave/Cmd.h"

#include <homegear-base/Variable.h>

#include <cassert>
#include <iomanip>

namespace ZWave
{

std::shared_ptr<BaseLib::Systems::ICentral> ZWavePeer::getCentral()
{
    try
    {
        if(_central)
            return _central;
        _central = GD::family->getCentral();
        return _central;
    }
    catch(const std::exception& ex)
    {
        GD::out.printEx(__FILE__, __LINE__, __PRETTY_FUNCTION__, ex.what());
    }

    return std::shared_ptr<BaseLib::Systems::ICentral>();
}

ZWavePeer::ZWavePeer(uint32_t parentID, IPeerEventSink* eventHandler)
    : BaseLib::Systems::Peer(GD::bl, parentID, eventHandler), newlyAdded(false),
      zwavePlusInfoSent(false), zwavePlusInfoReceived(false),
      getVerPacketsSent(false), getVerPacketsFinished(false), getPacketsSent(false), _shuttingDown(false)
{
    init();
}

ZWavePeer::ZWavePeer(int32_t id, std::string serialNumber, uint32_t parentID, IPeerEventSink* eventHandler)
    : BaseLib::Systems::Peer(GD::bl, id, -1, serialNumber, parentID, eventHandler), newlyAdded(false),
      zwavePlusInfoSent(false), zwavePlusInfoReceived(false),
      getVerPacketsSent(false), getVerPacketsFinished(false), getPacketsSent(false), _shuttingDown(false)
{
    init();
}

ZWavePeer::~ZWavePeer()
{
    try
    {
        if (getThread.joinable())
            _bl->threadManager.join(getThread);
        dispose();
    }
    catch(const std::exception& ex)
    {
        GD::out.printEx(__FILE__, __LINE__, __PRETTY_FUNCTION__, ex.what());
    }
}

void ZWavePeer::worker()
{
    try
    {
        if(_disposing)
            return;

        std::lock_guard<std::mutex> lock(serviceMessagesMutex);
        if(serviceMessages && _rpcDevice)
            serviceMessages->checkUnreach(_rpcDevice->timeout, getLastPacketReceived());
    }
    catch(const std::exception& ex)
    {
        GD::out.printEx(__FILE__, __LINE__, __PRETTY_FUNCTION__, ex.what());
    }
}

void ZWavePeer::init()
{
    raiseAddWebserverEventHandler(this);
}

void ZWavePeer::dispose()
{
    if(_disposing)
        return;
    Peer::dispose();
}

void ZWavePeer::removeHooks()
{
    raiseRemoveWebserverEventHandler();
}

void ZWavePeer::homegearStarted()
{
    try
    {
        Peer::homegearStarted();
        raiseAddWebserverEventHandler(this);
    }
    catch(const std::exception& ex)
    {
        GD::out.printEx(__FILE__, __LINE__, __PRETTY_FUNCTION__, ex.what());
    }
}

void ZWavePeer::homegearShuttingDown()
{
    try
    {
        _shuttingDown = true;
        Peer::homegearShuttingDown();
        removeHooks();
    }
    catch(const std::exception& ex)
    {
        GD::out.printEx(__FILE__, __LINE__, __PRETTY_FUNCTION__, ex.what());
    }
}

std::string ZWavePeer::handleCliCommand(std::string command)
{
    try
    {
        std::ostringstream stringStream;

        if(command == "help")
        {
            stringStream << "List of commands:" << std::endl << std::endl;
            stringStream << "For more information about the individual command type: COMMAND help" << std::endl << std::endl;
            stringStream << "unselect\t\tUnselect this peer" << std::endl;
            stringStream << "channel count\t\tPrint the number of channels of this peer" << std::endl;
            stringStream << "config print\t\tPrints all configuration parameters and their values" << std::endl;
            return stringStream.str();
        }
        if(command.compare(0, 13, "channel count") == 0)
        {
            std::stringstream stream(command);
            std::string element;
            int32_t index = 0;
            while(std::getline(stream, element, ' '))
            {
                if(index < 2)
                {
                    index++;
                    continue;
                }
                else if(index == 2)
                {
                    if(element == "help")
                    {
                        stringStream << "Description: This command prints this peer's number of channels." << std::endl;
                        stringStream << "Usage: channel count" << std::endl << std::endl;
                        stringStream << "Parameters:" << std::endl;
                        stringStream << "  There are no parameters." << std::endl;
                        return stringStream.str();
                    }
                }
                index++;
            }

            stringStream << "Peer has " << _rpcDevice->functions.size() << " channels." << std::endl;
            return stringStream.str();
        }
        else if(command.compare(0, 12, "config print") == 0)
        {
            std::stringstream stream(command);
            std::string element;
            int32_t index = 0;
            while(std::getline(stream, element, ' '))
            {
                if(index < 2)
                {
                    index++;
                    continue;
                }
                else if(index == 2)
                {
                    if(element == "help")
                    {
                        stringStream << "Description: This command prints all configuration parameters of this peer. The values are in BidCoS packet format." << std::endl;
                        stringStream << "Usage: config print" << std::endl << std::endl;
                        stringStream << "Parameters:" << std::endl;
                        stringStream << "  There are no parameters." << std::endl;
                        return stringStream.str();
                    }
                }
                index++;
            }

            return printConfig();
        }
        else
            return "Unknown command.\n";
    }
    catch(const std::exception& ex)
    {
        GD::out.printEx(__FILE__, __LINE__, __PRETTY_FUNCTION__, ex.what());
    }

    return "Error executing command. See log file for more details.\n";
}

std::string ZWavePeer::printConfig()
{
    try
    {
        std::ostringstream stringStream;
        stringStream << "MASTER" << std::endl;
        stringStream << "{" << std::endl;
        for(std::unordered_map<uint32_t, std::unordered_map<std::string, BaseLib::Systems::RpcConfigurationParameter>>::iterator i = configCentral.begin(); i != configCentral.end(); ++i)
        {
            stringStream << "\t" << "Channel: " << std::dec << i->first << std::endl;
            stringStream << "\t{" << std::endl;
            for(std::unordered_map<std::string, BaseLib::Systems::RpcConfigurationParameter>::iterator j = i->second.begin(); j != i->second.end(); ++j)
            {
                stringStream << "\t\t[" << j->first << "]: ";
                if(!j->second.rpcParameter)
                    stringStream << "(No RPC parameter) ";

                auto element = j->second.getLogicalData();
                if (!element || element->type != VariableType::tString || element->stringValue.empty())
                {
                    std::vector<uint8_t> data = j->second.getBinaryData();
                    for(std::vector<uint8_t>::const_iterator k = data.begin(); k != data.end(); ++k)
                    {
                        stringStream << std::hex << std::setfill('0') << std::setw(2) << (int32_t)*k << " ";
                    }

                }
                else
                    stringStream << element->stringValue;

                stringStream << std::endl;
            }
            stringStream << "\t}" << std::endl;
        }
        stringStream << "}" << std::endl << std::endl;

        stringStream << "VALUES" << std::endl;
        stringStream << "{" << std::endl;
        for(std::unordered_map<uint32_t, std::unordered_map<std::string, BaseLib::Systems::RpcConfigurationParameter>>::iterator i = valuesCentral.begin(); i != valuesCentral.end(); ++i)
        {
            stringStream << "\t" << "Channel: " << std::dec << i->first << std::endl;
            stringStream << "\t{" << std::endl;
            for(std::unordered_map<std::string, BaseLib::Systems::RpcConfigurationParameter>::iterator j = i->second.begin(); j != i->second.end(); ++j)
            {
                stringStream << "\t\t[" << j->first << "]: ";
                if(!j->second.rpcParameter)
                    stringStream << "(No RPC parameter) ";

                auto element = j->second.getLogicalData();
                if (!element || element->type != VariableType::tString || element->stringValue.empty())
                {
                    std::vector<uint8_t> data = j->second.getBinaryData();
                    for(std::vector<uint8_t>::const_iterator k = data.begin(); k != data.end(); ++k)
                    {
                        stringStream << std::hex << std::setfill('0') << std::setw(2) << (int32_t)*k << " ";
                    }
                }
                else
                    stringStream << element->stringValue;

                stringStream << std::endl;
            }
            stringStream << "\t}" << std::endl;
        }
        stringStream << "}" << std::endl << std::endl;

        return stringStream.str();
    }
    catch(const std::exception& ex)
    {
        GD::out.printEx(__FILE__, __LINE__, __PRETTY_FUNCTION__, ex.what());
    }

    return "";
}


std::string ZWavePeer::getPhysicalInterfaceId()
{
    if(_physicalInterfaceId.empty())
        setPhysicalInterfaceId(GD::interfaces->getDefaultInterface()->getID());
    return _physicalInterfaceId;
}

void ZWavePeer::setPhysicalInterfaceId(std::string id)
{
    if(id.empty() || GD::interfaces->hasInterface(id))
    {
        _physicalInterfaceId = id;
        setPhysicalInterface(id.empty() ? GD::interfaces->getDefaultInterface() : GD::interfaces->getInterface(_physicalInterfaceId));
        saveVariable(19, _physicalInterfaceId);
    }
    else
    {
        setPhysicalInterface(GD::interfaces->getDefaultInterface());
        saveVariable(19, _physicalInterfaceId);
    }
}

void ZWavePeer::setPhysicalInterface(std::shared_ptr<IZWaveInterface> interface)
{
    try
    {
        if(!interface)
            return;
        _physicalInterface = interface;
    }
    catch(const std::exception& ex)
    {
        GD::out.printEx(__FILE__, __LINE__, __PRETTY_FUNCTION__, ex.what());
    }
}



void ZWavePeer::loadVariables(BaseLib::Systems::ICentral* central, std::shared_ptr<BaseLib::Database::DataTable>& rows)
{
    try
    {
        if(!rows)
            rows = _bl->db->getPeerVariables(_peerID);

        Peer::loadVariables(central, rows);

        std::lock_guard<std::mutex> serviceLock(serviceMutex);

        for(BaseLib::Database::DataTable::iterator row = rows->begin(); row != rows->end(); ++row)
        {
            switch(row->second.at(2)->intValue)
            {
            case 19:
                _physicalInterfaceId = row->second.at(4)->textValue;
                if(GD::interfaces->hasInterface(_physicalInterfaceId))
                    setPhysicalInterface(GD::interfaces->getInterface(_physicalInterfaceId));
                break;
            case 20:
                service.name = row->second.at(4)->textValue;
                break;
            case 21:
                service.host_name = row->second.at(4)->textValue;
                break;
            case 22:
                service.info.clear();
                service.info.insert(service.info.begin(), row->second.at(5)->binaryValue->begin(), row->second.at(5)->binaryValue->end());
                break;
            case 23:
                service.aggregated.clear();
                service.aggregated.insert(service.aggregated.begin(), row->second.at(5)->binaryValue->begin(), row->second.at(5)->binaryValue->end());
                break;
            case 24:
                service.mode = (ZWAVEService::node_mode_t)row->second.at(3)->intValue;
                break;
            case 25:
                service.flags = row->second.at(3)->intValue;
                break;
            case 26:
                service.manufacturerID = row->second.at(3)->intValue;
                break;
            case 27:
                service.productType = row->second.at(3)->intValue;
                break;
            case 28:
                service.productID = row->second.at(3)->intValue;
                break;
            case 29:
                service.idsValid = (bool)row->second.at(3)->intValue;
                break;
            case 30:
                service.securityClasses = row->second.at(3)->intValue;
                break;
            case 31:
                service.addr.sin_addr.s_addr = row->second.at(3)->intValue;
                break;
            case 32:
                service.addr.sin_port = row->second.at(3)->intValue;
                break;
            case 33:
                service.nodeid = row->second.at(3)->intValue;
                break;
            case 34:
                service.epid = row->second.at(3)->intValue;
                break;
            case 35:
                service.isValidAddress = (bool)row->second.at(3)->intValue;
                break;
            case 36:
                service.isAdded = (bool)row->second.at(3)->intValue;
                break;
            case 37:
                service.versions.clear();
                service.versions.insert(service.versions.begin(), row->second.at(5)->binaryValue->begin(), row->second.at(5)->binaryValue->end());
                break;
            case 38:
                service.versionsRetrieved.clear();
                service.versionsRetrieved.insert(service.versionsRetrieved.begin(), row->second.at(5)->binaryValue->begin(), row->second.at(5)->binaryValue->end());
                break;
            case 39:
                service.basicDeviceClass = row->second.at(3)->intValue;
                break;
            case 40:
                service.supportsSecurity = (bool)row->second.at(3)->intValue;
                break;
            case 41:
                service.isSecured = (bool)row->second.at(3)->intValue;
                break;
            case 42:
                service.isController = (bool)row->second.at(3)->intValue;
                break;
            case 43:
                service.secureClasses.clear();
                service.secureClasses.insert(service.secureClasses.begin(), row->second.at(5)->binaryValue->begin(), row->second.at(5)->binaryValue->end());
                break;
            case 44:
                service.secureVersions.clear();
                service.secureVersions.insert(service.secureVersions.begin(), row->second.at(5)->binaryValue->begin(), row->second.at(5)->binaryValue->end());
                break;
            case 45:
                service.secureVersionsRetrieved.clear();
                service.secureVersionsRetrieved.insert(service.secureVersionsRetrieved.begin(), row->second.at(5)->binaryValue->begin(), row->second.at(5)->binaryValue->end());
                break;
            case 46:
                service.isSerial = (bool)row->second.at(3)->intValue;
                break;
            case 47:
                service.nrEndpoints = row->second.at(3)->intValue;
                break;
            case 48:
                service.isFailed = (bool)row->second.at(3)->intValue;
                break;
            case 49:
                service.neighbors.clear();
                service.neighbors.insert(service.neighbors.begin(), row->second.at(5)->binaryValue->begin(), row->second.at(5)->binaryValue->end());
                break;
            case 50:
                service.routeNodes.clear();
                service.routeNodes.insert(service.routeNodes.begin(), row->second.at(5)->binaryValue->begin(), row->second.at(5)->binaryValue->end());
                break;
            case 51:
                service.versionReport.LibraryType = row->second.at(3)->intValue;
                break;
            case 52:
                service.versionReport.ProtocolVersion = row->second.at(3)->intValue;
                break;
            case 53:
                service.versionReport.ProtocolSubversion = row->second.at(3)->intValue;
                break;
            case 54:
                service.versionReport.ApplicationVersion = row->second.at(3)->intValue;
                break;
            case 55:
                service.versionReport.ApplicationSubversion = row->second.at(3)->intValue;
                break;
            case 56:
                service.versionReport.HardwareVersion = row->second.at(3)->intValue;
                break;
            case 57:
            {
                service.versionReport.firmwareVersions.clear();
                std::vector<uint8_t> versions;
                versions.insert(versions.begin(), row->second.at(5)->binaryValue->begin(), row->second.at(5)->binaryValue->end());

                service.versionReport.firmwareVersions.reserve(versions.size()/2);
                for (int i = 0; i < int(versions.size()) - 1; i += 2)
                {
                    const uint8_t ver = versions[i];
                    const uint8_t subver = versions[i + 1];
                    service.versionReport.firmwareVersions.push_back(std::make_pair(ver, subver));
                }

                service.versionReport.NumberOfFirmwareTargets = service.versionReport.firmwareVersions.size();
            }
            break;
            case 58:
                service.routing = (bool)row->second.at(3)->intValue;
                break;
            case 59:
                service.beaming = (bool)row->second.at(3)->intValue;
                break;
            case 60:
                service.routingSlave = (bool)row->second.at(3)->intValue;
                break;
            case 61:
                service.isSecured2 = row->second.at(3)->intValue;
                break;
            case 62:
                service.security2Level = row->second.at(3)->intValue;
                break;
            }
        }


        setAddress(service.GetFakeAddress());

        if (!service.epid)
            service.AddMandatoryClasses(); // not needed, but better be sure

        if(!_physicalInterface)
            _physicalInterface = GD::interfaces->getDefaultInterface();

        service.versionReport.commandVersion = (service.versionReport.NumberOfFirmwareTargets || service.versionReport.HardwareVersion) ? 2 : 1;

        if (!service.isSecured && !service.isSecured2) // don't need them
        {
            service.secureClasses.clear();
            service.secureVersions.clear();
            service.secureVersionsRetrieved.clear();
        }

        service.RemoveSecurityClassFromNonSecure(); // just in case it was added by mandatory classes to non secure

        if (service.AreAllVersionsRetrieved())
        {
            zwavePlusInfoSent = true;
            zwavePlusInfoReceived = true;
            getVerPacketsFinished = true;
            getVerPacketsSent = true;
            setServiceVariable("CONFIG_PENDING");

            if(GD::bl->debugLevel >= 4)
                GD::out.printInfo("Peer " + std::to_string(_peerID) + " has command class versions already retrieved");
        }
        else
        {
            // retrieve them all again just to be sure
            zwavePlusInfoSent = false;
            zwavePlusInfoReceived = false;
            getVerPacketsFinished = false;
            getVerPacketsSent = false;
            service.versionsRetrieved.clear();
            service.versions.clear();

            service.secureVersionsRetrieved.clear();
            service.secureVersions.clear();

            setServiceVariable("CONFIG_PENDING");

            if(GD::bl->debugLevel >= 4)
                GD::out.printInfo("Peer " + std::to_string(_peerID) + " has command class versions not retrieved yet");
        }

        uint32_t version = service.versionReport.ApplicationVersion;
        version <<= 8;
        version |= service.versionReport.ApplicationSubversion;
        _firmwareVersion = version;

        _deviceType = GD::family->createDeviceForService(&service);

        if (_physicalInterface) _physicalInterface->LoadedService(&service);

        _rpcDevice = GD::family->getRpcDevices()->find(_deviceType, _firmwareVersion, -1);
        if(!_rpcDevice)
        {
            GD::out.printDebug("Could not find the rpc device for peer: " + std::to_string(_peerID));
            return;
        }

        //initializeServiceVariables();
    }
    catch(const std::exception& ex)
    {
        GD::out.printEx(__FILE__, __LINE__, __PRETTY_FUNCTION__, ex.what());
    }
}

bool ZWavePeer::load(BaseLib::Systems::ICentral* central)
{
    try
    {
        std::shared_ptr<BaseLib::Database::DataTable> rows;

        loadVariables(central, rows);
        if(!_rpcDevice)
        {
            GD::out.printError("Error loading peer " + std::to_string(_peerID) + ": Device type not found: 0x" + BaseLib::HelperFunctions::getHexString(_deviceType) + " Firmware version: " + std::to_string(_firmwareVersion));
            return false;
        }

        initializeTypeString();

        loadConfig();
        initializeCentralConfig();

        {
            std::lock_guard<std::mutex> lock(serviceMessagesMutex);
            serviceMessages = std::make_shared<BaseLib::Systems::ServiceMessages>(_bl, _peerID, _serialNumber, this);
            serviceMessages->load();
        }

        std::lock_guard<std::mutex> serviceLock(serviceMutex);
        initializeServiceVariables();

        return true;
    }
    catch(const std::exception& ex)
    {
        GD::out.printEx(__FILE__, __LINE__, __PRETTY_FUNCTION__, ex.what());
    }

    return false;
}

void ZWavePeer::RefreshDeviceDescription()
{
    try
    {
        if(_disposing)
            return;
        std::shared_ptr<ZWaveCentral> central = std::dynamic_pointer_cast<ZWaveCentral>(getCentral());
        if (!central)
            return;

        if(GD::bl->debugLevel >= 4)
            GD::out.printInfo("Refresh device description for peer: " + std::to_string(_peerID));

        std::shared_ptr<ZWavePeer> peer = central->getPeer(_peerID); // save it here, to be added back

        if (!central->RemovePeerFromArrays(_peerID))
            return;
        if (!central->WaitForPeer(peer, 2)) // use_count is 2 because here there is a smart pointer used and one is used by central's onPacketReceived
        {
            central->AddPeerIntoArrays(peer); // add it back, it can be useful even withouth refreshing
            return;
        }

        deleting = true;

        auto peerParameters = _bl->db->getPeerParameters(_peerID);

        for (auto row = peerParameters->begin(); row != peerParameters->end(); ++row)
        {
            BaseLib::Database::DataRow data;
            data.push_back(std::make_shared<BaseLib::Database::DataColumn>(_peerID));
            data.push_back(std::make_shared<BaseLib::Database::DataColumn>(row->second.at(0)->intValue));
            _bl->db->deletePeerParameter(_peerID, data);
        }

        //deleteFromDatabase();

        configCentral.clear();
        valuesCentral.clear();
        _rpcDevice.reset();

        deleting = false;

        {
            std::lock_guard<std::mutex> serviceLock(serviceMutex);

            // TODO: delete the old _deviceType from data structures?
            uint32_t _oldDeviceType = _deviceType;
            uint32_t _oldVersion = _firmwareVersion;

            _deviceType = GD::family->createDeviceForService(&service);

            std::shared_ptr<ZWAVEDevicesDescription> devices = std::dynamic_pointer_cast<ZWAVEDevicesDescription>(GD::family->getRpcDevices());

            if (devices)
            {
                setRpcDevice(devices->find(_deviceType, _firmwareVersion, -1));
                if (_oldDeviceType)
                    devices->RemoveDeviceType(_oldDeviceType, _oldVersion);
            }

            if(!_rpcDevice)
            {
                central->AddPeerIntoArrays(peer); // add it as it is, might help with diagnosing
                return;
            }
        }

        initializeCentralConfig();

        {
            std::lock_guard<std::mutex> serviceLock(serviceMutex);

            if(GD::bl->debugLevel >= 4)
                GD::out.printInfo("Initialize service variables for peer: " + std::to_string(_peerID));

            initializeServiceVariables();
        }

        central->AddPeerIntoArrays(peer);

        save(true, true, false);

        if(GD::bl->debugLevel >= 4)
            GD::out.printInfo("Refreshed device for peer: " + std::to_string(_peerID));

        //Todo: Call RPCUpdateDevice here as the peer was only updated
        raiseRPCUpdateDevice(_peerID, 0, _serialNumber + ":" + std::to_string(0), 0);
    }
    catch(const std::exception& ex)
    {
        GD::out.printEx(__FILE__, __LINE__, __PRETTY_FUNCTION__, ex.what());
    }
}

void ZWavePeer::saveVersionReport()
{
    saveVariable(51, (int)service.versionReport.LibraryType);
    saveVariable(52, (int)service.versionReport.ProtocolVersion);
    saveVariable(53, (int)service.versionReport.ProtocolSubversion);
    saveVariable(54, (int)service.versionReport.ApplicationVersion);
    saveVariable(55, (int)service.versionReport.ApplicationSubversion);
    saveVariable(56, (int)service.versionReport.HardwareVersion);

    std::vector<uint8_t> versions;
    versions.reserve(2 * service.versionReport.firmwareVersions.size());
    for (const auto &p : service.versionReport.firmwareVersions)
    {
        versions.push_back(p.first);
        versions.push_back(p.second);
    }
    saveVariable(57, versions);
}

void ZWavePeer::saveVariables()
{
    try
    {
        if(_peerID == 0)
            return;
        Peer::saveVariables();

        saveVariable(19, _physicalInterfaceId);

        std::lock_guard<std::mutex> serviceLock(serviceMutex);

        saveVariable(20, service.name);
        saveVariable(21, service.host_name);
        saveVariable(22, service.info);
        saveVariable(23, service.aggregated);
        saveVariable(24, (int)service.mode);
        saveVariable(25, service.flags);
        saveVariable(26, service.manufacturerID);
        saveVariable(27, service.productType);
        saveVariable(28, service.productID);
        saveVariable(29, service.idsValid);
        saveVariable(30, service.securityClasses);
        saveVariable(31, (int)service.addr.sin_addr.s_addr);
        saveVariable(32, service.addr.sin_port);
        saveVariable(33, service.nodeid);
        saveVariable(34, service.epid);
        saveVariable(35, service.isValidAddress);
        saveVariable(36, service.isAdded);
        saveVariable(37, service.versions);
        saveVariable(38, service.versionsRetrieved);
        saveVariable(39, service.basicDeviceClass);
        saveVariable(40, service.supportsSecurity);
        saveVariable(41, service.isSecured);
        saveVariable(42, service.isController);
        saveVariable(43, service.secureClasses);
        saveVariable(44, service.secureVersions);
        saveVariable(45, service.secureVersionsRetrieved);
        saveVariable(46, service.isSerial);
        saveVariable(47, (int)service.nrEndpoints);
        saveVariable(48, service.isFailed);
        saveVariable(49, service.neighbors);
        saveVariable(50, service.routeNodes);

        saveVersionReport();

        saveVariable(58, service.routing);
        saveVariable(59, service.beaming);
        saveVariable(60, service.routingSlave);

        saveVariable(61, service.isSecured2);
        saveVariable(62, service.security2Level);
    }
    catch(const std::exception& ex)
    {
        GD::out.printEx(__FILE__, __LINE__, __PRETTY_FUNCTION__, ex.what());
    }
}

PParameterGroup ZWavePeer::getParameterSet(int32_t channel, ParameterGroup::Type::Enum type)
{
    try
    {
        PFunction rpcChannel = _rpcDevice->functions.at(channel);
        if(type == ParameterGroup::Type::Enum::variables)
            return rpcChannel->variables;
        else if(type == ParameterGroup::Type::Enum::config)
            return rpcChannel->configParameters;
        else if(type == ParameterGroup::Type::Enum::link)
            return rpcChannel->linkParameters;
    }
    catch(const std::exception& ex)
    {
        GD::out.printEx(__FILE__, __LINE__, __PRETTY_FUNCTION__, ex.what());
    }

    return PParameterGroup();
}



PVariable ZWavePeer::getDeviceInfo(BaseLib::PRpcClientInfo clientInfo, std::map<std::string, bool> fields)
{
    try
    {
        PVariable info(Peer::getDeviceInfo(clientInfo, fields));
        return info;
    }
    catch(const std::exception& ex)
    {
        GD::out.printEx(__FILE__, __LINE__, __PRETTY_FUNCTION__, ex.what());
    }

    return PVariable();
}


void ZWavePeer::getValuesFromPacket(PZWavePacket packet, std::vector<FrameValues>& frameValues)
{
    try
    {
        if(!_rpcDevice)
            return;

        const uint32_t packetType = packet->getType();

        GD::out.printInfo("getValuesFromPacket, packet type: 0x" + BaseLib::HelperFunctions::getHexString(packetType));

        //GD::out.printInfo("getValuesFromPacket, there are: " + std::to_string(_rpcDevice->packetsByMessageType.size()) + " packets in the map");

        //for (PacketsByMessageType::iterator i =  _rpcDevice->packetsByMessageType.begin(); i !=  _rpcDevice->packetsByMessageType.end(); ++i)
        //    GD::out.printInfo("getValuesFromPacket, packet type in multimap: 0x" + BaseLib::HelperFunctions::getHexString(i->first));

        std::pair<BaseLib::DeviceDescription::PacketsByMessageType::iterator, BaseLib::DeviceDescription::PacketsByMessageType::iterator> range = _rpcDevice->packetsByMessageType.equal_range(packetType);

        for (BaseLib::DeviceDescription::PacketsByMessageType::iterator i = range.first; i != range.second; ++i)
        {
            //GD::out.printInfo("getValuesFromPacket, checking a frame");

            const std::shared_ptr<ZWAVEDescPacket> tframe = std::dynamic_pointer_cast<ZWAVEDescPacket>(i->second);
            if (tframe)
            {
                //GD::out.printInfo("getValuesFromPacket, skipping dynamic frame");
                continue; // if it's dynamically added, it's handled later
            }

            //GD::out.printInfo("getValuesFromPacket, found a static frame");

            PPacket frame(i->second);
            if(!frame)
                continue;

            std::vector<uint8_t> erpPacket = packet->getData();
            //if(erpPacket.empty()) break; // might be an empty frame that still contains some zero length fake 'variable'

            const uint32_t erpPacketBitSize = erpPacket.size() * 8;

            int32_t channel = -1;
            if(frame->channel > -1)
                channel = frame->channel;
            if(channel == -1)
                continue;

            FrameValues currentFrameValues;
            currentFrameValues.frameID = frame->id;

            bool abort = false;

            GD::out.printInfo("getValuesFromPacket, found a frame for data (hex): " + BaseLib::HelperFunctions::getHexString(erpPacket));

            //if (frame->binaryPayloads.empty()) GD::out.printInfo("getValuesFromPacket, frame has no binary payloads");

            for(BinaryPayloads::iterator j = frame->binaryPayloads.begin(); j != frame->binaryPayloads.end(); ++j)
            {
                GD::out.printInfo("getValuesFromPacket, checking binary payload, bit index: " + std::to_string((*j)->bitIndex) + " bit size: " + std::to_string((*j)->bitSize) + " constant: " + std::to_string((*j)->constValueInteger));

                std::vector<uint8_t> data;
                if((*j)->bitSize > 0 && (*j)->bitIndex >= 0)
                {
                    if((*j)->bitIndex >= erpPacketBitSize)
                        continue;

                    data = packet->getBitPosition((*j)->bitIndex, (*j)->bitSize);

                    GD::out.printInfo("getValuesFromPacket, parameter: " + (*j)->parameterId + " binary payload (hex): " + BaseLib::HelperFunctions::getHexString(data) + " const value integer: 0x" + BaseLib::HelperFunctions::getHexString((*j)->constValueInteger));

                    if((*j)->constValueInteger > -1)
                    {
                        int32_t intValue = 0;
                        _bl->hf.memcpyBigEndian(intValue, data);
                        if(intValue != (*j)->constValueInteger)
                        {
                            //GD::out.printInfo("getValuesFromPacket, constant does not match");
                            abort = true;
                            break;
                        }
                        else if((*j)->parameterId.empty())
                            continue;
                    }
                }
                else if((*j)->constValueInteger > -1)
                {
                    _bl->hf.memcpyBigEndian(data, (*j)->constValueInteger);
                }
                else if(0 == (*j)->bitSize)
                {
                    static const int32_t constVal = 1;
                    _bl->hf.memcpyBigEndian(data, constVal);
                }
                else
                    continue;

                //if (frame->associatedVariables.empty()) GD::out.printInfo("getValuesFromPacket, frame has no associated variables");

                for(std::vector<PParameter>::iterator k = frame->associatedVariables.begin(); k != frame->associatedVariables.end(); ++k)
                {
                    GD::out.printInfo("getValuesFromPacket, checking associated variable: " + (*k)->physical->groupId);

                    if((*k)->physical->groupId != (*j)->parameterId)
                        continue;

                    currentFrameValues.parameterSetType = (*k)->parent()->type();
                    bool setValues = false;
                    if(currentFrameValues.paramsetChannels.empty()) //Fill paramsetChannels
                    {
                        int32_t startChannel = (channel < 0) ? 0 : channel;
                        int32_t endChannel;
                        //When fixedChannel is -2 (means '*') cycle through all channels
                        if(frame->channel == -2)
                        {
                            startChannel = 0;
                            endChannel = _rpcDevice->functions.rbegin()->first;
                        }
                        else
                            endChannel = startChannel;
                        for(int32_t l = startChannel; l <= endChannel; ++l)
                        {
                            Functions::iterator functionIterator = _rpcDevice->functions.find(l);
                            if(functionIterator == _rpcDevice->functions.end())
                                continue;
                            PParameterGroup parameterGroup = functionIterator->second->getParameterGroup(currentFrameValues.parameterSetType);
                            if(!parameterGroup || parameterGroup->parameters.find((*k)->id) == parameterGroup->parameters.end())
                                continue;
                            currentFrameValues.paramsetChannels.push_back(l);
                            currentFrameValues.values[(*k)->id].channels.push_back(l);
                            setValues = true;
                        }
                    }
                    else //Use paramsetChannels
                    {
                        for(std::list<uint32_t>::const_iterator l = currentFrameValues.paramsetChannels.begin(); l != currentFrameValues.paramsetChannels.end(); ++l)
                        {
                            Functions::iterator functionIterator = _rpcDevice->functions.find(*l);
                            if(functionIterator == _rpcDevice->functions.end())
                                continue;
                            PParameterGroup parameterGroup = functionIterator->second->getParameterGroup(currentFrameValues.parameterSetType);
                            if(!parameterGroup || parameterGroup->parameters.find((*k)->id) == parameterGroup->parameters.end())
                                continue;
                            currentFrameValues.values[(*k)->id].channels.push_back(*l);
                            setValues = true;
                        }
                    }
                    if(setValues)
                        currentFrameValues.values[(*k)->id].value = data;
                }
            }

            if(abort)
                continue;
            if(!currentFrameValues.values.empty())
                frameValues.push_back(currentFrameValues);
        }
    }
    catch(const std::exception& ex)
    {
        GD::out.printEx(__FILE__, __LINE__, __PRETTY_FUNCTION__, ex.what());
    }
}


bool ZWavePeer::ParsePacketStatic(PZWavePacket packet, std::map<uint32_t, std::shared_ptr<std::vector<std::string>>>& valueKeys, std::map<uint32_t, std::shared_ptr<std::vector<PVariable>>>& rpcValues, bool fromNode)
{
    try
    {
        if (!packet)
            return false;

        uint32_t addr = 0;
        unsigned int port = 0;
        uint8_t epid = 0;

        if (fromNode)
            GetPeerAddrAndPort(addr, port, epid);

        std::vector<FrameValues> frameValues;
        getValuesFromPacket(packet, frameValues);

        //Loop through all matching frames
        for(std::vector<FrameValues>::iterator frameValIt = frameValues.begin(); frameValIt != frameValues.end(); ++frameValIt)
        {
            PPacket frame;
            if(!frameValIt->frameID.empty())
                frame = _rpcDevice->packetsById.at(frameValIt->frameID);
            if(!frame)
                continue;

            /*
            {
            	std::lock_guard<std::mutex> requestsGuard(_rpcRequestsMutex);
            	auto rpcRequestIterator = _rpcRequests.find(frameValIt->frameID);
            	if(rpcRequestIterator != _rpcRequests.end()) rpcRequestIterator->second->conditionVariable.notify_all();
            	else
            	{
            		rpcRequestIterator = _rpcRequests.find("ANY");
            		if(rpcRequestIterator != _rpcRequests.end()) rpcRequestIterator->second->conditionVariable.notify_all();
            	}
            }
            */

            for(std::map<std::string, FrameValue>::iterator valIt = frameValIt->values.begin(); valIt != frameValIt->values.end(); ++valIt)
            {
                for(std::list<uint32_t>::const_iterator chanIt = frameValIt->paramsetChannels.begin(); chanIt != frameValIt->paramsetChannels.end(); ++chanIt)
                {
                    if(std::find(valIt->second.channels.begin(), valIt->second.channels.end(), *chanIt) == valIt->second.channels.end())
                        continue;

                    BaseLib::Systems::RpcConfigurationParameter& parameter = valuesCentral[*chanIt][valIt->first];

                    // TODO: should I do this? Does not seem right, one might want a notification even if nothing changes, for example if the same button is pressed again
                    //if(parameter.equals(valIt->second.value))
                    //    continue;

                    if(_rpcDevice->functions.find(*chanIt) == _rpcDevice->functions.end())
                    {
                        GD::out.printWarning("Warning: Can't set value of parameter " + valIt->first + " for channel " + std::to_string(*chanIt) + ". Channel not found.");
                        continue;
                    }
                    PParameterGroup parameterSet = getParameterSet(*chanIt, frameValIt->parameterSetType);
                    if(!parameterSet)
                    {
                        GD::out.printWarning("Warning: Can't set value of parameter " + valIt->first + " for channel " + std::to_string(*chanIt) + ". Value parameter set not found.");
                        continue;
                    }
                    PParameter currentParameter = parameterSet->getParameter(valIt->first);
                    if(!currentParameter)
                    {
                        GD::out.printWarning("Warning: Can't set value of parameter " + valIt->first + " for channel " + std::to_string(*chanIt) + ". Value parameter set not found.");
                        continue;
                    }

                    parameter.setBinaryData(valIt->second.value);
                    if (parameter.rpcParameter)
                    {
                        PVariable variable = parameter.rpcParameter->convertFromPacket(valIt->second.value, parameter.mainRole(), true);
                        parameter.setLogicalData(variable);
                    }

                    if(parameter.databaseId > 0)
                        saveParameter(parameter.databaseId, valIt->second.value);
                    else
                        saveParameter(0, ParameterGroup::Type::Enum::variables, *chanIt, valIt->first, valIt->second.value);

                    if(_bl->debugLevel >= 4)
                        GD::out.printInfo("Info: " + valIt->first + " on channel " + std::to_string(*chanIt) + " of peer " + std::to_string(_peerID) + " with serial number " + _serialNumber  + " was set to 0x" + BaseLib::HelperFunctions::getHexString(valIt->second.value) + ".");

                    if(parameter.rpcParameter)
                    {
                        //Process service messages
                        if(parameter.rpcParameter->service && !valIt->second.value.empty())
                        {
                            if(parameter.rpcParameter->logical->type == ILogical::Type::Enum::tEnum)
                            {
                                serviceMessages->set(valIt->first, valIt->second.value.at(0), *chanIt);
                            }
                            else if(parameter.rpcParameter->logical->type == ILogical::Type::Enum::tBoolean)
                            {
                                serviceMessages->set(valIt->first, (bool)valIt->second.value.at(0));
                            }
                        }

                        AddValueForEvents(valueKeys, rpcValues, *chanIt, valIt->first, parameter.getLogicalData());
                    }

                    if (fromNode)
                    {
                        std::unique_lock<std::mutex> accessLock(_getValueFromDeviceInfo.accessMutex);
                        if(_getValueFromDeviceInfo.requested && *chanIt == uint32_t(_getValueFromDeviceInfo.channel) && valIt->first == _getValueFromDeviceInfo.variableName)
                        {
                            _getValueFromDeviceInfo.requested = false;
                            PVariable variable;
                            if (parameter.rpcParameter)
                                variable = rpcValues[*chanIt]->back();
                            else
                                variable = std::make_shared<Variable>(valIt->second.value);

                            _getValueFromDeviceInfo.value = variable;
                            accessLock.unlock();

                            {
                                std::lock_guard<std::mutex> conditionLock(_getValueFromDeviceInfo.conditionMutex);
                                _getValueFromDeviceInfo.mutexReady = true;
                            }

                            if(GD::bl->debugLevel >= 4)
                                GD::out.printInfo("Notifying about: " + _getValueFromDeviceInfo.variableName);

                            _getValueFromDeviceInfo.conditionVariable.notify_all();
                        }
                    }
                }
            }

            if(fromNode && !frame->responseTypeId.empty())
            {
                PacketsById::iterator packetIterator = _rpcDevice->packetsById.find(frame->responseTypeId);
                if(packetIterator == _rpcDevice->packetsById.end())
                    GD::out.printError("Error: Response packet with ID \"" + frame->responseTypeId + "\" not found.");
                else
                {
                    PPacket responseFrame = packetIterator->second;
                    if(responseFrame->subtype == -1)
                        responseFrame->subtype = 1;

                    std::vector<uint8_t> data;
                    data.reserve(3);

                    data.push_back(frame->type >> 8);
                    data.push_back(frame->type & 0xff);

                    PZWavePacket packetSend = std::make_shared<ZWavePacket>(data);

                    packetSend->setSenderAddress(_physicalInterface->getAddress());
                    packetSend->setDestinationAddress(addr);
                    packetSend->port = port;
                    packetSend->endPoint = epid;
                    packetSend->expectsResponse = false;

                    for(BinaryPayloads::iterator i = responseFrame->binaryPayloads.begin(); i != responseFrame->binaryPayloads.end(); ++i)
                    {
                        if((*i)->constValueInteger > -1)
                        {
                            std::vector<uint8_t> dataBin;
                            _bl->hf.memcpyBigEndian(dataBin, (*i)->constValueInteger);
                            packetSend->setBitPosition((*i)->bitIndex, (*i)->bitSize, dataBin);
                            continue;
                        }
                        bool paramFound = false;
                        for(std::unordered_map<std::string, BaseLib::Systems::RpcConfigurationParameter>::iterator j = valuesCentral[responseFrame->channel].begin(); j != valuesCentral[responseFrame->channel].end(); ++j)
                        {
                            //Only compare id. Till now looking for value_id was not necessary.
                            if((*i)->parameterId == j->second.rpcParameter->physical->groupId)
                            {
                                std::vector<uint8_t> dataBin = j->second.getBinaryData();
                                packetSend->setBitPosition((*i)->bitIndex, (*i)->bitSize, dataBin);
                                paramFound = true;
                                break;
                            }
                        }
                        if(!paramFound)
                            GD::out.printError("Error constructing packet. param \"" + (*i)->parameterId + "\" not found. Peer: " + std::to_string(_peerID) + " Serial number: " + _serialNumber + " Frame: " + responseFrame->id);
                    }

                    _physicalInterface->sendPacket(packetSend);
                }
            }
        }

        return true;
    }
    catch(const std::exception& ex)
    {
        GD::out.printEx(__FILE__, __LINE__, __PRETTY_FUNCTION__, ex.what());
    }

    return false;
}


bool ZWavePeer::ParsePacketDynamic(PZWavePacket packet, std::map<uint32_t, std::shared_ptr<std::vector<std::string>>>& valueKeys, std::map<uint32_t, std::shared_ptr<std::vector<PVariable>>>& rpcValues, bool fromNode)
{
    try
    {
        if (!packet)
            return false;

        std::shared_ptr<ZWAVEXml::ZWAVECmdClasses> decoder = GD::family->_commandClasses;
        if (decoder)
        {
            int pos = packet->getHeaderSize();

            DecodedPacket decoded = ZWAVEXml::ZWAVECmdClasses::Decode(decoder, packet->payload(), pos, GetSupportedClassVersion(packet->commandClass()));

            if (GD::bl->debugLevel >= 4)
            {
                GD::out.printInfo("Packet decoded");

                if (GD::bl->debugLevel >= 5)
                    decoded.PrintDecoded();
            }

            if (decoded.cmdClass && decoded.cmd)
            {
                std::string packetId = decoded.cmdClass->name + "." + decoded.cmd->name;

                if(GD::bl->debugLevel >= 4)
                    GD::out.printInfo("Packet id: " + packetId);

                auto packetIterator = _rpcDevice->packetsById.find(packetId);

                if (packetIterator != _rpcDevice->packetsById.end())
                {
                    PPacket frame = _rpcDevice->packetsById.at(packetId);
                    int channel = frame->channel;

                    bool isConfig = (ZWAVEXml::ZWAVECmdClasses::IsConfigClass(decoded.cmdClass->key) || decoded.cmd->IsConfigCommand());

                    bool channelFound = false;
                    std::unordered_map<uint32_t, std::unordered_map<std::string, Systems::RpcConfigurationParameter>>::iterator channelIterator;
                    if (isConfig)
                    {
                        channelIterator = configCentral.find(channel);
                        if (channelIterator != configCentral.end())
                            channelFound = true;
                    }
                    else
                    {
                        channelIterator = valuesCentral.find(channel);
                        if (channelIterator != valuesCentral.end())
                            channelFound = true;
                    }

                    if (channelFound)
                    {
                        if (decoded.parameters.empty()) // empty packet, it's an 'action'
                        {
                            // this might be a notification packet
                            std::string valueKey = decoded.cmd->name + ".ACTION";

                            auto parameterIterator = channelIterator->second.find(valueKey);
                            if (parameterIterator != channelIterator->second.end())
                            {
                                std::vector<uint8_t> val(1, 0xff);
                                parameterIterator->second.setBinaryData(val);

                                if(parameterIterator->second.databaseId > 0)
                                    saveParameter(parameterIterator->second.databaseId, val);
                                else
                                    saveParameter(0, isConfig ? ParameterGroup::Type::Enum::config : ParameterGroup::Type::Enum::variables, channel, valueKey, val);

                                BaseLib::PVariable pvalue = std::make_shared<BaseLib::Variable>(true);

                                if (parameterIterator->second.rpcParameter && parameterIterator->second.hasRoles())
                                    pvalue = parameterIterator->second.rpcParameter->convertFromPacket(val, parameterIterator->second.mainRole(), true);

                                parameterIterator->second.setLogicalData(pvalue);

                                AddValueForEvents(valueKeys, rpcValues, channel, valueKey, pvalue);

                                if(_bl->debugLevel >= 4)
                                    GD::out.printInfo("Info: packetReceived: Setting event for " + valueKey + " of peer " + std::to_string(_peerID) + " with serial number " + _serialNumber + ":" + std::to_string(channel));
                            }
                            else
                                GD::out.printDebug("packetReceived: action parameter not found in the channel");
                        }
                        else // packet contains values
                        {
                            // don't iterate here, the variant group code and the regular parameter code will iterate there to the next one
                            for (auto paramit = decoded.parameters.begin(); paramit != decoded.parameters.end();)
                            {
                                if (paramit->info)
                                {
                                    const ZWAVEXml::ZWAVECmdParam *info = paramit->info;

                                    // the parameter might be part of a variant group
                                    std::string valueKey = (decoded.cmd->IsGetSetReport() ? decoded.cmd->GetBaseName() : decoded.cmd->name) + "." + ZWAVEXml::ZWAVECmdClasses::TransformNameToHomegear(paramit->vg ? paramit->vg->name : paramit->info->name);

                                    auto parameterIterator = channelIterator->second.find(valueKey);
                                    if (parameterIterator != channelIterator->second.end())
                                    {
                                        BaseLib::PVariable pvalue;

                                        int savepos = paramit->pos;
                                        int endpos = savepos;

                                        if (paramit->vg) // special case, it's in a variant group
                                        {
                                            // it's a variant group, it needs special handling!
                                            BaseLib::PArray parray = std::make_shared<BaseLib::Array>();

                                            const ZWAVEXml::ZWAVECmdParam* vg = paramit->vg;

                                            // there are two cases, either the structure has a single 'param'

                                            if (vg->parameters.size() == 1) // only one element in the variant group structure
                                            {
                                                for (; paramit != decoded.parameters.end() && vg == paramit->vg; ++paramit)
                                                {
                                                    BaseLib::PVariable variable = paramit->GetValueAsVariable(decoder);

                                                    if (BaseLib::VariableType::tFloat == variable->type)
                                                    {
                                                        // scale it!
                                                        const int div = decoded.GetScale(paramit);
                                                        variable->floatValue /= div;
                                                    }

                                                    parray->push_back(variable);
                                                    endpos = paramit->endpos;
                                                }
                                            }
                                            else
                                            {
                                                // or it's a more complex structure in the variant group element
                                                int counter = paramit->counter;

                                                // while the parameters belong to the same variant group, parse and add structure elements
                                                // the elements are counted
                                                while (paramit != decoded.parameters.end() && vg == paramit->vg)
                                                {
                                                    BaseLib::PStruct pstructure = std::make_shared<BaseLib::Struct>();

                                                    // parse the parameters that have the same counter, they belong to the same structure element
                                                    for (; paramit != decoded.parameters.end() && vg == paramit->vg && counter == paramit->counter; ++paramit)
                                                    {
                                                        BaseLib::PVariable variable = paramit->GetValueAsVariable(decoder);

                                                        if (BaseLib::VariableType::tFloat == variable->type)
                                                        {
                                                            // scale it!
                                                            const int div = decoded.GetScale(paramit);
                                                            variable->floatValue /= div;
                                                        }

                                                        pstructure->insert(std::make_pair(ZWAVEXml::ZWAVECmdClasses::TransformNameToHomegear(paramit->info->name), variable));
                                                        endpos = paramit->endpos;
                                                    }

                                                    // switch to the next counter
                                                    if (paramit != decoded.parameters.end() && vg == paramit->vg)
                                                        counter = paramit->counter;

                                                    parray->push_back(std::make_shared<BaseLib::Variable>(pstructure));
                                                }
                                            }

                                            pvalue = std::make_shared<BaseLib::Variable>(parray);
                                        }
                                        else // regular case: it's not in a variant group case
                                        {
                                            pvalue = paramit->GetValueAsVariable(decoder);

                                            if (pvalue && BaseLib::VariableType::tFloat == pvalue->type)
                                            {
                                                // scale it!
                                                const int div = decoded.GetScale(paramit);
                                                pvalue->floatValue /= div;
                                            }

                                            endpos = paramit->endpos;

                                            ++paramit;
                                        }


                                        parameterIterator->second.setLogicalData(pvalue);

                                        if (endpos <= savepos) AddValueForEvents(valueKeys, rpcValues, channel, valueKey, pvalue); // no advance

                                        if (endpos > savepos) // did the algorithm advance over data in the packet?
                                        {
                                            std::vector<uint8_t> val(packet->payload().begin() + savepos, packet->payload().begin() + endpos);

                                            if (parameterIterator->second.rpcParameter && parameterIterator->second.hasRoles())
                                            {
                                                pvalue = parameterIterator->second.rpcParameter->convertFromPacket(val, parameterIterator->second.mainRole(), true);

                                                parameterIterator->second.setLogicalData(pvalue);
                                            }

                                            parameterIterator->second.setBinaryData(val);

                                            AddValueForEvents(valueKeys, rpcValues, channel, valueKey, pvalue);

                                            if(_bl->debugLevel >= 4)
                                            {
                                                std::vector<uint8_t> data = parameterIterator->second.getBinaryData();
                                                GD::out.printInfo("Info: packetReceived: Setting value for " + valueKey + " of peer " + std::to_string(_peerID) + " with serial number " + _serialNumber + ":" + std::to_string(channel)
                                                                  + " to value: " + BaseLib::HelperFunctions::getHexString(data));
                                            }

                                            if(parameterIterator->second.databaseId > 0)
                                                saveParameter(parameterIterator->second.databaseId, val);
                                            else
                                                saveParameter(0, isConfig ? ParameterGroup::Type::Enum::config : ParameterGroup::Type::Enum::variables, channel, valueKey, val);

                                            // now deal with subparams:
                                            // ******************************************************************************************************************************************

                                            if (info->HasSubparams() && parameterIterator->second.rpcParameter)
                                            {
                                                // for now, but it will get more complex and maybe will need moving out in a different function
                                                const auto id = parameterIterator->second.rpcParameter->id;
                                                if (ZWAVEXml::ZWAVECmdParam::Type::STRUCT_BYTE == info->type && 1 == val.size())
                                                {
                                                    const uint8_t v = val[0];

                                                    for (auto &prm : info->parameters) // parameters are 'bit params': either bit 'fields', bit flags, or field 'enums'
                                                    {
                                                        if (prm.name == "Res"|| prm.name.substr(0, 8) == "Reserved")
                                                            continue;

                                                        const std::string subValueKey = id + "__" + ZWAVEXml::ZWAVECmdClasses::TransformNameToHomegear(prm.name);

                                                        auto subParameterIterator = channelIterator->second.find(subValueKey);
                                                        if (subParameterIterator != channelIterator->second.end())
                                                        {
                                                            // now set the value
                                                            const uint8_t ev = (v & prm.mask) >> prm.shifter;

                                                            std::vector<uint8_t> subvalb(1, ev);
                                                            subParameterIterator->second.setBinaryData(subvalb);

                                                            BaseLib::PVariable subval = std::make_shared<BaseLib::Variable>(ev);

                                                            if (subParameterIterator->second.rpcParameter && subParameterIterator->second.hasRoles())
                                                                subval = subParameterIterator->second.rpcParameter->convertFromPacket(subvalb, subParameterIterator->second.mainRole(), true);

                                                            subParameterIterator->second.setLogicalData(subval);

                                                            AddValueForEvents(valueKeys, rpcValues, channel, subValueKey, subval);


                                                            if(_bl->debugLevel >= 4)
                                                            {
                                                                std::vector<uint8_t> data = subParameterIterator->second.getBinaryData();
                                                                GD::out.printInfo("Info: packetReceived: Setting value for " + subValueKey + " of peer " + std::to_string(_peerID) + " with serial number " + _serialNumber + ":" + std::to_string(channel)
                                                                                  + " to value: " + BaseLib::HelperFunctions::getHexString(data));
                                                            }

                                                            if(subParameterIterator->second.databaseId > 0)
                                                                saveParameter(subParameterIterator->second.databaseId, subvalb);
                                                            else
                                                                saveParameter(0, isConfig ? ParameterGroup::Type::Enum::config : ParameterGroup::Type::Enum::variables, channel, subValueKey, subvalb);
                                                        }
                                                    }
                                                }
                                            }

                                            // ******************************************************************************************************************************************
                                        }

                                        if (fromNode)
                                        {
                                            std::unique_lock<std::mutex> accessLock(_getValueFromDeviceInfo.accessMutex);
                                            if(_getValueFromDeviceInfo.requested && channel == _getValueFromDeviceInfo.channel && valueKey == _getValueFromDeviceInfo.variableName)
                                            {
                                                _getValueFromDeviceInfo.requested = false;
                                                _getValueFromDeviceInfo.value = pvalue;
                                                accessLock.unlock();

                                                {
                                                    std::lock_guard<std::mutex> conditionLock(_getValueFromDeviceInfo.conditionMutex);
                                                    _getValueFromDeviceInfo.mutexReady = true;
                                                }

                                                if(GD::bl->debugLevel >= 4)
                                                    GD::out.printInfo("Notifying about: " + _getValueFromDeviceInfo.variableName);

                                                _getValueFromDeviceInfo.conditionVariable.notify_all();
                                            }
                                        }
                                    } // end if parameter found in channel
                                    else
                                        GD::out.printDebug("packetReceived: parameter not found in the channel");
                                } // end if parameter has 'info' set
                                else
                                    GD::out.printDebug("packetReceived: parameter had no information set");
                            } // end for each parameter in the decoded packet
                        } // end packet contains values

                        return true;
                    } // end if channel found
                    else
                        GD::out.printDebug("packetReceived: channel for packet not found");
                } // end if packet found
                else if(GD::bl->debugLevel >= 4)
                    GD::out.printInfo("Info: packetReceived: packet not found: " + packetId);
            } // end if class and cmd found
        } // end if decoder
    }
    catch(const std::exception& ex)
    {
        GD::out.printEx(__FILE__, __LINE__, __PRETTY_FUNCTION__, ex.what());
    }

    return false;
}

void ZWavePeer::packetReceived(PZWavePacket packet)
{
    try
    {
        if(_disposing || !packet || !_rpcDevice || packet->payload().size() < packet->getHeaderSize() + 2 || packet->senderAddress() != (int32_t)service.GetIpAddress())
            return;

        std::shared_ptr<ZWaveCentral> central = std::dynamic_pointer_cast<ZWaveCentral>(getCentral());
        if(!central)
            return;

        if(GD::bl->debugLevel >= 4)
            GD::out.printInfo("Entering packet received");

        setLastPacketReceived();
        {
            std::lock_guard<std::mutex> lock(serviceMessagesMutex);
            serviceMessages->endUnreach();
        }


        // from here deal with special cases to be handled

        {
            ZWAVECommands::BatteryReport batteryReport;

            if (packet->commandClass() == batteryReport.GetClass() && packet->commandCode() == batteryReport.GetCmd())
            {
                if (batteryReport.Decode(packet->payload()))
                {
                    std::lock_guard<std::mutex> lock(serviceMessagesMutex);
                    serviceMessages->set("LOWBAT", batteryReport.IsBatteryLow());
                }
            }
        }


        // until here

        std::map<uint32_t, std::shared_ptr<std::vector<std::string>>> valueKeys;
        std::map<uint32_t, std::shared_ptr<std::vector<PVariable>>> rpcValues;

        // handling of packets specified in the 'model' xml file
        // ***********************************************************************************************************************************************************

        ParsePacketStatic(packet, valueKeys, rpcValues, true);

        // ***********************************************************************************************************************************************************
        // From here, generic handling

        ParsePacketDynamic(packet, valueKeys, rpcValues, true);

        //if(!rpcValues.empty() && !resendPacket)

        if(!rpcValues.empty())
        {
            DealWithStaticSpecialParams(valueKeys, rpcValues);

            for(std::map<uint32_t, std::shared_ptr<std::vector<std::string>>>::iterator j = valueKeys.begin(); j != valueKeys.end(); ++j)
            {
                if(j->second->empty())
                    continue;

                std::string eventSource = "device-" + std::to_string(_peerID);
                std::string address(_serialNumber + ":" + std::to_string(j->first));
                raiseEvent(eventSource, _peerID, j->first, j->second, rpcValues.at(j->first));
                raiseRPCEvent(eventSource, _peerID, j->first, address, j->second, rpcValues.at(j->first));
            }
        }

        HandleSpecialPacket(packet);
    }
    catch(const std::exception& ex)
    {
        GD::out.printEx(__FILE__, __LINE__, __PRETTY_FUNCTION__, ex.what());
    }
}

bool ZWavePeer::DealWithStaticSpecialParams(std::map<uint32_t, std::shared_ptr<std::vector<std::string>>>& valueKeys, std::map<uint32_t, std::shared_ptr<std::vector<PVariable>>>& rpcValues)
{
    bool valueSet = false;

    for(std::map<uint32_t, std::shared_ptr<std::vector<std::string>>>::iterator j = valueKeys.begin(); j != valueKeys.end(); ++j)
    {
        if(j->second->empty())
            continue;

        if (j->first != 1)
            continue;

        for(std::vector<std::string>::iterator i = j->second->begin(); i != j->second->end(); ++i)
        {
            if(//(*i == "HUE" || *i == "SATURATION" || *i == "LEVEL") //Calculate RGB
                (*i == "RED" || *i == "GREEN" || *i == "BLUE")
                && valuesCentral.at(1).find("RED") != valuesCentral.at(1).end()) //Does this peer support colors?
            {
                // check to see if RGB really exists
                std::unordered_map<uint32_t, std::unordered_map<std::string, BaseLib::Systems::RpcConfigurationParameter>>::iterator channelIterator = valuesCentral.find(1);
                if(channelIterator == valuesCentral.end())
                    return false;

                if(channelIterator->second.find("RGB") == channelIterator->second.end())
                    return false;

                std::vector<uint8_t> parameterData = valuesCentral.at(1).at("RED").getBinaryData();
                const uint8_t red = parameterData.empty() ? 255 : parameterData[0];

                parameterData = valuesCentral.at(1).at("GREEN").getBinaryData();
                const uint8_t green = parameterData.empty() ? 255 : parameterData[0];

                parameterData = valuesCentral.at(1).at("BLUE").getBinaryData();
                const uint8_t blue = parameterData.empty() ? 255 : parameterData[0];

                {
                    if(GD::bl->debugLevel >= 6)
                        GD::out.printInfo("Setting RGB");

                    int RGBint = red;
                    RGBint <<= 8;
                    RGBint |= green;
                    RGBint <<= 8;
                    RGBint |= blue;

                    BaseLib::Systems::RpcConfigurationParameter& rgbParameter = valuesCentral.at(1).at("RGB");
                    parameterData.resize(3);
                    parameterData[0] = red;
                    parameterData[1] = green;
                    parameterData[2] = blue;

                    rgbParameter.setBinaryData(parameterData);
                    PVariable pvalue = rgbParameter.rpcParameter->convertFromPacket(parameterData, rgbParameter.mainRole(), true);
                    rgbParameter.setLogicalData(pvalue);

                    if(GD::bl->debugLevel >= 6)
                        GD::out.printInfo("Value: 0x" + BaseLib::HelperFunctions::getHexString(parameterData));

                    if(rgbParameter.databaseId > 0) saveParameter(rgbParameter.databaseId, parameterData);
                    else saveParameter(0, ParameterGroup::Type::Enum::variables, 1, "RGB", parameterData);

                    AddValueForEvents(valueKeys, rpcValues, 1, "RGB", pvalue);
                }

                // now deal with HSV
                BaseLib::Color::RGB rgb(red, green, blue);
                BaseLib::Color::NormalizedRGB nrgb(rgb);

                BaseLib::Color::HSV hsv = nrgb.toHSV();

                {
                    // the problem is that the brightness from RGB is combined with that from multiswitch/basic 'LEVEL'
                    // when setting RGB LEVEL is set to max, so only that from RGB matters

                    // I'll postpone the LEVEL issue for later, for now I'll deal only with the HUE and SATURATION

                    if(channelIterator->second.find("HUE") == valuesCentral[1].end())
                        return false;

                    if(GD::bl->debugLevel >= 6)
                        GD::out.printInfo("Setting HUE");

                    BaseLib::Systems::RpcConfigurationParameter& hueParameter = valuesCentral.at(1).at("HUE");
                    parameterData.resize(2);
                    const int hue = static_cast<int>(hsv.getHue());
                    parameterData[0] = (hue >> 8);
                    parameterData[1] = (hue & 0xFF);

                    hueParameter.setBinaryData(parameterData);
                    PVariable pvalue = hueParameter.rpcParameter->convertFromPacket(parameterData, hueParameter.mainRole(), true);
                    hueParameter.setLogicalData(pvalue);

                    if(GD::bl->debugLevel >= 6)
                        GD::out.printInfo("Value: 0x" + BaseLib::HelperFunctions::getHexString(parameterData));

                    if(hueParameter.databaseId > 0) saveParameter(hueParameter.databaseId, parameterData);
                    else saveParameter(0, ParameterGroup::Type::Enum::variables, 1, "HUE", parameterData);

                    AddValueForEvents(valueKeys, rpcValues, 1, "HUE", pvalue);
                }

                {
                    if(channelIterator->second.find("SATURATION") == valuesCentral[1].end())
                        return false;

                    if(GD::bl->debugLevel >= 6)
                        GD::out.printInfo("Setting SATURATION");

                    BaseLib::Systems::RpcConfigurationParameter& satParameter = valuesCentral.at(1).at("SATURATION");
                    parameterData.resize(1);
                    const int saturation = static_cast<int>(255. * hsv.getSaturation());
                    parameterData[0] = saturation;

                    satParameter.setBinaryData(parameterData);

                    PVariable pvalue = satParameter.rpcParameter->convertFromPacket(parameterData, satParameter.mainRole(), true);
                    satParameter.setLogicalData(pvalue);

                    if(GD::bl->debugLevel >= 6)
                        GD::out.printInfo("Value: 0x" + BaseLib::HelperFunctions::getHexString(parameterData));

                    if(satParameter.databaseId > 0) saveParameter(satParameter.databaseId, parameterData);
                    else saveParameter(0, ParameterGroup::Type::Enum::variables, 1, "SATURATION", parameterData);

                    AddValueForEvents(valueKeys, rpcValues, 1, "SATURATION", pvalue);
                }

            }

            valueSet = true;
            break;
        }
    }

    return valueSet;
}

void ZWavePeer::AddValueForEvents(std::map<uint32_t, std::shared_ptr<std::vector<std::string>>>& valueKeys, std::map<uint32_t, std::shared_ptr<std::vector<PVariable>>>& rpcValues, int channel, const std::string& valueKey, PVariable variable)
{
    if (!variable) return;

    if(!valueKeys[channel] || !rpcValues[channel])
    {
        valueKeys[channel].reset(new std::vector<std::string>());
        rpcValues[channel].reset(new std::vector<PVariable>());
    }

    for(unsigned int i = 0; i < valueKeys[channel]->size(); ++i)
    {
        if (valueKey == valueKeys[channel]->at(i))
        {
            // it's already added, replace the value
            (*rpcValues[channel])[i] = variable;
            return;
        }
    }

    valueKeys[channel]->push_back(valueKey);
    rpcValues[channel]->push_back(variable);
}


bool ZWavePeer::HandleSpecialPacket(const PZWavePacket& packet)
{
    try
    {
        if (ZWAVEXml::ZWAVECmdClasses::IsWakeupPacket(packet->commandClass(), packet->commandCode()))
        {
            _bl->threadManager.start(getThread, false, getVerPacketsSent ? &ZWavePeer::SendAllGetPackets : &ZWavePeer::SendAllGetVerPackets, this, true);

            return true;
        }
        else if (ZWAVEXml::ZWAVECmdClasses::IsZWAVEPlusInfoReportPacket(packet->commandClass(), packet->commandCode()) && !zwavePlusInfoReceived)
        {
            ZWAVECommands::ZWAVEPlusInfoReport report;

            if (report.Decode(packet->payload(), packet->getHeaderSize()))
            {
                bool isWakeup = false;

                {
                    std::lock_guard<std::mutex> serviceLock(serviceMutex);

                    if (0 == service.epid)
                    {
                        if(GD::bl->debugLevel >= 4)
                            GD::out.printInfo("Received zwave plus info, adding mandatory classes...");

                        isWakeup = service.IsWakeupDevice();
                        service.AddZwavePlusMandatoryClasses(report.roleType, report.userIconType);
                    }
                }

                zwavePlusInfoSent = true; // just in case
                zwavePlusInfoReceived = true;

                _bl->threadManager.start(getThread, false, getVerPacketsSent ? &ZWavePeer::SendAllGetPackets : &ZWavePeer::SendAllGetVerPackets, this, isWakeup);

                return true;
            }
        }
        else if (ZWAVEXml::ZWAVECmdClasses::IsVersionCommandReportPacket(packet->commandClass(), packet->commandCode())) // a version report packet
        {
            ZWAVECommands::VersionCommandClassReport report;
            if (report.Decode(packet->payload(), packet->getHeaderSize()))
            {
                if(GD::bl->debugLevel >= 4)
                    GD::out.printInfo("Received command class version, adding to service...");

                uint32_t servaddr = 0;
                uint8_t epid = 0;

                bool allRetrieved = false;
                bool wakeupDevice = false;

                uint8_t theclass = report.GetValue();
                uint8_t thever = report.GetVersion();
                if (0 == thever)
                    thever = 1; // some might report back '0'

                // check for a bug
                //static int versionCount = 0;
                //if (0x85 == theclass && ++versionCount == 2) exit(1);

                {
                    std::lock_guard<std::mutex> serviceLock(serviceMutex);
                    service.SetVersionForClass(theclass, thever);
                    servaddr = service.GetIpAddress();
                    allRetrieved = service.AreAllVersionsRetrieved();
                    wakeupDevice = service.IsWakeupDevice();
                    epid = service.GetEndPointID();
                }

                // now set it into the interface services, to have there the updated value, too
                _physicalInterface->SetVersionForClass(servaddr, theclass, thever, epid);

                if (allRetrieved)
                {
                    if(GD::bl->debugLevel >= 4)
                        GD::out.printInfo("This was the last command class version, refreshing device...");
                    // got the version for the last requested class
                    // now it's time to refresh the metadata then send the 'get' packets

                    // first refresh the metadata
                    RefreshDeviceDescription();
                    getVerPacketsFinished = true;

                    setServiceVariable("CONFIG_PENDING");

                    _bl->threadManager.start(getThread, false, &ZWavePeer::SendAllGetPackets, this, wakeupDevice);
                    //SendAllGetPackets(wakeupDevice);
                }

                return true;
            }
        }
        else if (ZWAVEXml::ZWAVECmdClasses::IsVersionReportPacket(packet->commandClass(), packet->commandCode())) // a version report packet
        {
            // this is also saved in the interface service because it's parsed there, too
            ZWAVECommands::VersionReport report;
            if (report.Decode(packet->payload(), packet->getHeaderSize()))
            {
                if(GD::bl->debugLevel >= 4)
                    GD::out.printInfo("Received version report...");

                {
                    std::lock_guard<std::mutex> serviceLock(serviceMutex);

                    service.versionReport = report;

                    uint32_t version = service.versionReport.ApplicationVersion;
                    version <<= 8;
                    version |= service.versionReport.ApplicationSubversion;
                    _firmwareVersion = version;
                }

                RefreshDeviceDescription();

                setServiceVariable("LIBRARY_TYPE");
                setServiceVariable("PROTOCOL_VERSION");
                setServiceVariable("PROTOCOL_SUBVERSION");
                setServiceVariable("APPLICATION_VERSION");
                setServiceVariable("APPLICATION_SUBVERSION");
                setServiceVariable("HARDWARE_VERSION");

                saveVersionReport();

                return true;
            }
        }
    }
    catch(const std::exception& ex)
    {
        GD::out.printEx(__FILE__, __LINE__, __PRETTY_FUNCTION__, ex.what());
    }

    return false;
}



PVariable ZWavePeer::getParamset(BaseLib::PRpcClientInfo clientInfo, int32_t channel, ParameterGroup::Type::Enum type, uint64_t remoteID, int32_t remoteChannel, bool checkAcls)
{
    try
    {
        if(_disposing)
            return Variable::createError(-32500, "Peer is disposing.");
        if(channel < 0)
            channel = 0;
        if(remoteChannel < 0)
            remoteChannel = 0;
        Functions::iterator functionIterator = _rpcDevice->functions.find(channel);
        if(functionIterator == _rpcDevice->functions.end())
            return Variable::createError(-2, "Unknown channel.");
        if(type == ParameterGroup::Type::none)
            type = ParameterGroup::Type::link;
        PFunction rpcFunction = functionIterator->second;
        PParameterGroup parameterGroup = rpcFunction->getParameterGroup(type);
        if(!parameterGroup)
            return Variable::createError(-3, "Unknown parameter set.");
        PVariable variables = std::make_shared<Variable>(VariableType::tStruct);

        auto central = getCentral();
        if(!central)
            return Variable::createError(-32500, "Could not get central.");

        for(Parameters::iterator i = parameterGroup->parameters.begin(); i != parameterGroup->parameters.end(); ++i)
        {
            if(!i->second || i->second->id.empty() || !i->second->visible)
                continue;
            if(!i->second->visible && !i->second->service && !i->second->internal && !i->second->transform)
            {
                GD::out.printDebug("Debug: Omitting parameter " + i->second->id + " because of it's ui flag.");
                continue;
            }
            PVariable element;
            if(type == ParameterGroup::Type::Enum::variables)
            {
                if(checkAcls && !clientInfo->acls->checkVariableReadAccess(central->getPeer(_peerID), channel, i->first))
                    continue;

                if(!i->second->readable)
                    continue;
                if(valuesCentral.find(channel) == valuesCentral.end())
                    continue;
                if(valuesCentral[channel].find(i->second->id) == valuesCentral[channel].end())
                    continue;

                if (0 == channel)
                    element = getChannelZeroVariable(i->second->id);

                if (!element)
                {
                    element = valuesCentral[channel][i->second->id].getLogicalData();
                    if (!element || element->type == VariableType::tVoid)
                    {
                        auto& parameter = valuesCentral[channel][i->second->id];
                        std::vector<uint8_t> data = parameter.getBinaryData();
                        if(!convertFromPacketHook(parameter, data, element))
                            element = i->second->convertFromPacket(data, parameter.mainRole(), false);

                        if (!element || element->type == VariableType::tVoid)
                            element = i->second->logical->getDefaultValue();
                    }
                }
            }
            else if(type == ParameterGroup::Type::Enum::config)
            {
                if(configCentral.find(channel) == configCentral.end())
                    continue;
                if(configCentral[channel].find(i->second->id) == configCentral[channel].end())
                    continue;

                if (0 == channel)
                    element = getChannelZeroVariable(i->second->id);

                if (!element)
                {
                    element = configCentral[channel][i->second->id].getLogicalData();

                    if (!element || element->type == VariableType::tVoid)
                    {
                        auto& parameter = configCentral[channel][i->second->id];
                        std::vector<uint8_t> data = parameter.getBinaryData();
                        if (!convertFromPacketHook(parameter, data, element))
                            element = i->second->convertFromPacket(data, parameter.mainRole(), false);

                        if (!element || element->type == VariableType::tVoid)
                            element = i->second->logical->getDefaultValue();
                    }
                }
            }
            else if(type == ParameterGroup::Type::Enum::link)
            {
                return Variable::createError(-3, "Parameter set type is not supported.");
            }

            if(!element)
                continue;

            if(i->second->password)
                element = std::make_shared<BaseLib::Variable>(element->type);
            if(element->type == VariableType::tVoid)
                continue;
            variables->structValue->insert(StructElement(i->second->id, element));
        }

        return variables;
    }
    catch(const std::exception& ex)
    {
        GD::out.printEx(__FILE__, __LINE__, __PRETTY_FUNCTION__, ex.what());
    }

    return Variable::createError(-32500, "Unknown application error.");
}

PVariable ZWavePeer::getParamsetDescription(BaseLib::PRpcClientInfo clientInfo, int32_t channel, ParameterGroup::Type::Enum type, uint64_t remoteID, int32_t remoteChannel, bool checkAcls)
{
    try
    {
        if(_disposing)
            return Variable::createError(-32500, "Peer is disposing.");
        if(channel < 0)
            channel = 0;
        Functions::iterator functionIterator = _rpcDevice->functions.find(channel);
        if(functionIterator == _rpcDevice->functions.end())
            return Variable::createError(-2, "Unknown channel");
        PParameterGroup parameterGroup = functionIterator->second->getParameterGroup(type);
        if(!parameterGroup)
            return Variable::createError(-3, "Unknown parameter set");
        if(type == ParameterGroup::Type::link && remoteID > 0)
        {
            std::shared_ptr<BaseLib::Systems::BasicPeer> remotePeer = getPeer(channel, remoteID, remoteChannel);
            if(!remotePeer)
                return Variable::createError(-2, "Unknown remote peer.");
        }

        return Peer::getParamsetDescription(clientInfo, channel, parameterGroup, checkAcls);
    }
    catch(const std::exception& ex)
    {
        GD::out.printEx(__FILE__, __LINE__, __PRETTY_FUNCTION__, ex.what());
    }

    return Variable::createError(-32500, "Unknown application error.");
}


PVariable ZWavePeer::getConfigParameter(PRpcClientInfo clientInfo, uint32_t channel, std::string name)
{
    try
    {
        if(_disposing)
            return Variable::createError(-32500, "Peer is disposing.");
        if(!_rpcDevice)
            return Variable::createError(-32500, "Unknown application error.");

        auto channelIterator = configCentral.find(channel);
        if(channelIterator == configCentral.end())
            return Variable::createError(-2, "Unknown channel.");
        auto parameterIterator = channelIterator->second.find(name);
        if(parameterIterator == channelIterator->second.end())
            return Variable::createError(-5, "Unknown parameter.");

        //Check if channel still exists in device description
        Functions::iterator functionIterator = _rpcDevice->functions.find(channel);
        if(functionIterator == _rpcDevice->functions.end())
            return Variable::createError(-2, "Unknown channel (2).");

        PParameterGroup parameterGroup = getParameterSet(channel, ParameterGroup::Type::Enum::config);
        PParameter parameter = parameterGroup->parameters.at(name);
        if(!parameter)
            return Variable::createError(-5, "Unknown parameter.");
        if(!parameter->readable)
            return Variable::createError(-6, "Parameter is not readable.");

        PVariable variable = configCentral[channel][parameter->id].getLogicalData();

        if (!variable || variable->type == VariableType::tVoid)
        {
            std::vector<uint8_t> parameterData = parameterIterator->second.getBinaryData();
            if(!convertFromPacketHook(parameterIterator->second, parameterData, variable))
                variable = parameter->convertFromPacket(parameterData, parameterIterator->second.mainRole(), false);

            if (!variable || variable->type == VariableType::tVoid)
                variable = parameter->logical->getDefaultValue();
        }

        if(parameter->password)
            variable = std::make_shared<Variable>(variable->type);

        return variable;
    }
    catch(const std::exception& ex)
    {
        _bl->out.printEx(__FILE__, __LINE__, __PRETTY_FUNCTION__, ex.what());
    }

    return Variable::createError(-32500, "Unknown application error.");
}


PZWavePacket ZWavePeer::ConstructSetOrGetPacket(uint32_t addr, unsigned int port, uint8_t epid, PPacket frame, uint32_t channel, std::unordered_map<uint32_t, std::unordered_map<std::string, BaseLib::Systems::RpcConfigurationParameter>>::iterator channelIterator, const ZWAVEXml::ZWAVECmd* pcmd)
{
    std::vector<uint8_t> data;
    data.reserve(3);

    data.push_back(frame->type >> 8);
    data.push_back(frame->type & 0xff);

    PZWavePacket packet = std::make_shared<ZWavePacket>(data);
    if (_disposing)
        return packet;

    packet->setSenderAddress(_physicalInterface->getAddress());
    packet->setDestinationAddress(addr);
    packet->port = port;
    packet->endPoint = epid;

    if (pcmd && frame->binaryPayloads.empty())
        ConstructPacket(packet, channel, channelIterator, pcmd);

    return packet;
}


PVariable ZWavePeer::getValueFromDevice(std::shared_ptr<Parameter>& parameter, int32_t channel, bool asynchronous)
{
    try
    {
        if(!parameter)
            return Variable::createError(-32500, "parameter is nullptr.");

        bool isConfig = false;

        std::unordered_map<uint32_t, std::unordered_map<std::string, BaseLib::Systems::RpcConfigurationParameter>>::iterator channelIterator = valuesCentral.find(channel);
        if(channelIterator == valuesCentral.end())
        {
            channelIterator = configCentral.find(channel);
            if (channelIterator == configCentral.end())
                return Variable::createError(-2, "Unknown channel.");
            else
                isConfig = true;
        }

        std::unordered_map<std::string, BaseLib::Systems::RpcConfigurationParameter>::iterator valuesIterator = channelIterator->second.find(parameter->id);
        if(!isConfig && (valuesIterator == valuesCentral[channel].end() || !valuesIterator->second.rpcParameter))
        {
            // maybe it's a config value, try to find it
            channelIterator = configCentral.find(channel);
            if (channelIterator == configCentral.end() || !valuesIterator->second.rpcParameter)
                return Variable::createError(-5, "Unknown parameter.");

            valuesIterator = channelIterator->second.find(parameter->id);
            if (valuesIterator == configCentral[channel].end() || !valuesIterator->second.rpcParameter)
                return Variable::createError(-5, "Unknown parameter.");
            else
                isConfig = true;
        }
        else if (isConfig && (valuesIterator == configCentral[channel].end() || !valuesIterator->second.rpcParameter))
            return Variable::createError(-5, "Unknown parameter.");

        bool wakeupDev = wakeupDevice();

        if (wakeupDev && !asynchronous)
            return Variable::createError(-6, "Parameter can't be requested actively, because the device isn't reachable all the time.");

        std::vector<std::shared_ptr<Parameter::Packet>> getRequests;
        std::vector<std::shared_ptr<Parameter::Packet>> getRequestsXml; // xml file ones

        uint32_t addr;
        unsigned int port;
        uint8_t epid;
        GetPeerAddrAndPort(addr, port, epid);

        for(std::vector<std::shared_ptr<Parameter::Packet>>::iterator i = parameter->getPackets.begin(); i != parameter->getPackets.end(); ++i)
        {
            PacketsById::iterator packetIterator = _rpcDevice->packetsById.find((*i)->id);
            if (packetIterator == _rpcDevice->packetsById.end())
            {
                GD::out.printError("Error: Get packet with ID \"" + (*i)->id + "\" not found.");
                continue;
            }

            std::shared_ptr<ZWAVEDescPacket> p = std::dynamic_pointer_cast<ZWAVEDescPacket>(packetIterator->second);
            if (p)
                getRequests.push_back(*i);
            else if (BaseLib::DeviceDescription::Packet::Direction::toCentral != packetIterator->second->direction) // ignore packets that are marked as incoming, they cannot be 'get'
                getRequestsXml.push_back(*i);
        }

        const ZWAVEXml::ZWAVECmd* pcmd = nullptr;

        if (!getRequests.empty())
        {
            std::shared_ptr<Parameter::Packet> getRequest = getRequests[0];
            PacketsById::iterator packetIterator = _rpcDevice->packetsById.find(getRequest->id);

            if(packetIterator != _rpcDevice->packetsById.end())
            {
                PPacket frame = packetIterator->second;

                uint8_t theclass = frame->type >> 8;

                std::shared_ptr<ZWAVEXml::ZWAVECmdClasses> encoder = GD::family->_commandClasses;

                const ZWAVEXml::ZWAVECmdClass* pclass = encoder->GetClass(theclass, frame->subtype);

                if (pclass)
                {
                    const uint8_t thecommand = frame->type & 0xff;
                    auto cmdit = pclass->cmdKeyMap.find(thecommand);
                    if (cmdit != pclass->cmdKeyMap.end() && cmdit->second && cmdit->second->IsGet())
                        pcmd = cmdit->second;
                }
            }
        }

        if (getRequests.empty() && getRequestsXml.empty())
            return Variable::createError(-6, "No frame was found for parameter " + parameter->id);

        // *******************************************

        std::unique_lock<std::mutex> getValueLock(_getValueFromDeviceInfo.getValueMutex, std::defer_lock);
        std::unique_lock<std::mutex> accessLock(_getValueFromDeviceInfo.accessMutex, std::defer_lock);
        if (!asynchronous)
        {
            getValueLock.lock();
            accessLock.lock();
            _getValueFromDeviceInfo.channel = channel;
            _getValueFromDeviceInfo.variableName = parameter->id;
            _getValueFromDeviceInfo.requested = true;
            _getValueFromDeviceInfo.mutexReady = false;
            _getValueFromDeviceInfo.value = std::make_shared<Variable>(VariableType::tVoid);
            accessLock.unlock();
        }


        for(std::shared_ptr<Parameter::Packet> getRequest : getRequestsXml)
        {
            PacketsById::iterator packetIterator = _rpcDevice->packetsById.find(getRequest->id);
            if(packetIterator == _rpcDevice->packetsById.end())
                return Variable::createError(-6, "No frame was found for parameter " + parameter->id);
            PPacket frame = packetIterator->second;

            if(frame->subtype == -1)
                frame->subtype = 1;

            std::vector<uint8_t> data;
            data.reserve(3);

            data.push_back(frame->type >> 8);
            data.push_back(frame->type & 0xff);

            PZWavePacket packet = std::make_shared<ZWavePacket>(data);

            packet->setSenderAddress(_physicalInterface->getAddress());
            packet->setDestinationAddress(addr);
            packet->port = port;
            packet->endPoint = epid;
            packet->expectsResponse = true;

            for(BinaryPayloads::iterator i = frame->binaryPayloads.begin(); i != frame->binaryPayloads.end(); ++i)
            {
                if((*i)->constValueInteger > -1)
                {
                    std::vector<uint8_t> dataBin;
                    _bl->hf.memcpyBigEndian(dataBin, (*i)->constValueInteger);
                    packet->setBitPosition((*i)->bitIndex, (*i)->bitSize, dataBin);
                    continue;
                }

                //We can't just search for param, because it is ambiguous
                if((*i)->parameterId == parameter->physical->groupId)
                {
                    std::vector<uint8_t> dataBin = valuesIterator->second.getBinaryData();
                    packet->setBitPosition((*i)->bitIndex, (*i)->bitSize, dataBin);
                }
                //Search for all other parameters
                else
                {
                    bool paramFound = false;
                    for(std::unordered_map<std::string, BaseLib::Systems::RpcConfigurationParameter>::iterator j = valuesCentral[channel].begin(); j != valuesCentral[channel].end(); ++j)
                    {
                        //Only compare id. Till now looking for value_id was not necessary.
                        if((*i)->parameterId == j->second.rpcParameter->physical->groupId)
                        {
                            std::vector<uint8_t> dataBin = j->second.getBinaryData();
                            packet->setBitPosition((*i)->bitIndex, (*i)->bitSize, dataBin);
                            paramFound = true;
                            break;
                        }
                    }
                    if(!paramFound)
                        GD::out.printError("Error constructing packet. param \"" + (*i)->parameterId + "\" not found. Peer: " + std::to_string(_peerID) + " Serial number: " + _serialNumber + " Frame: " + frame->id);
                }
            }

            _physicalInterface->enqueuePacket(packet, wakeupDev);
        }

        for (std::shared_ptr<Parameter::Packet> getRequest : getRequests)
        {
            PacketsById::iterator packetIterator = _rpcDevice->packetsById.find(getRequest->id);
            if(packetIterator == _rpcDevice->packetsById.end())
                return Variable::createError(-6, "No frame was found for parameter " + parameter->metadata);
            PPacket frame = packetIterator->second;

            if(frame->subtype == -1)
                frame->subtype = 1;
            PZWavePacket packet = ConstructSetOrGetPacket(addr, port, epid, frame, channel, channelIterator, pcmd);

            _physicalInterface->enqueuePacket(packet, wakeupDev);
        }

        if (!getRequests.empty() || !getRequestsXml.empty())
        {
            _physicalInterface->tryToSend(addr, wakeupDev);
        }

        if (asynchronous)
            return std::make_shared<Variable>(VariableType::tVoid);

        // wait for the packet to be sent
        auto when = std::chrono::steady_clock::now() + std::chrono::milliseconds(2000);

        std::unique_lock<std::mutex> conditionLock(_getValueFromDeviceInfo.conditionMutex);

        for(;;)
        {
            if (_getValueFromDeviceInfo.conditionVariable.wait_until(conditionLock, when) == std::cv_status::timeout)
            {
                break;
            }
            else if (_getValueFromDeviceInfo.mutexReady)
            {
                break;
            }
            // else it's spurious, ignore it
        }

        if (!_getValueFromDeviceInfo.mutexReady)
        {
            GD::out.printDebug("Debug: Waiting for device response failed");

            return std::make_shared<Variable>(VariableType::tVoid);
        }

        return _getValueFromDeviceInfo.value;
    }
    catch(const std::exception& ex)
    {
        GD::out.printEx(__FILE__, __LINE__, __PRETTY_FUNCTION__, ex.what());
    }

    return Variable::createError(-32500, "Unknown application error.");
}

PVariable ZWavePeer::getChannelZeroVariable(std::string valueKey)
{
    if(valueKey == "IP_ADDRESS")
        return std::make_shared<Variable>(_ip);
    else if(valueKey == "PEER_ID")
        return std::make_shared<Variable>((int32_t)_peerID);
    else if (valueKey == "SERVICE_NAME")
    {
        std::lock_guard<std::mutex> serviceLock(serviceMutex);
        return std::make_shared<Variable>(service.name);
    }
    else if (valueKey == "SERVICE_HOSTNAME")
    {
        std::lock_guard<std::mutex> serviceLock(serviceMutex);
        return std::make_shared<Variable>(service.host_name);
    }
    else if (valueKey == "MANUFACTURER_ID")
    {
        std::lock_guard<std::mutex> serviceLock(serviceMutex);
        return std::make_shared<Variable>((int32_t)service.manufacturerID);
    }
    else if (valueKey == "PRODUCT_TYPE")
    {
        std::lock_guard<std::mutex> serviceLock(serviceMutex);
        return std::make_shared<Variable>((int32_t)service.productType);
    }
    else if (valueKey == "PRODUCT_ID")
    {
        std::lock_guard<std::mutex> serviceLock(serviceMutex);
        return std::make_shared<Variable>((int32_t)service.productID);
    }
    else if (valueKey == "NODE_PORT")
    {
        std::lock_guard<std::mutex> serviceLock(serviceMutex);
        return std::make_shared<Variable>((int32_t)service.addr.sin_port);
    }
    else if (valueKey == "NODE_ID")
    {
        std::lock_guard<std::mutex> serviceLock(serviceMutex);
        return std::make_shared<Variable>((int32_t)service.nodeid);
    }
    else if (valueKey == "ENDPOINT_ID")
    {
        std::lock_guard<std::mutex> serviceLock(serviceMutex);
        return std::make_shared<Variable>((int32_t)service.epid);
    }
    else if (valueKey == "SECURE")
    {
        std::lock_guard<std::mutex> serviceLock(serviceMutex);
        return std::make_shared<Variable>(service.SupportsSecurity() && (service.isSecured || !service.isSerial));
    }
    else if (valueKey == "SECURE2")
    {
        std::lock_guard<std::mutex> serviceLock(serviceMutex);
        return std::make_shared<Variable>(service.SupportsSecurity2() && (service.isSecured2 || !service.isSerial));
    }
    else if (valueKey == "SUPPORTSECURITY2")
    {
        std::lock_guard<std::mutex> serviceLock(serviceMutex);
        return std::make_shared<Variable>(service.SupportsSecurity2());
    }
    else if (valueKey == "SECURE2LEVEL")
    {
        std::lock_guard<std::mutex> serviceLock(serviceMutex);
        return std::make_shared<Variable>(service.security2Level);
    }
    else if (valueKey == "LISTENING")
    {
        std::lock_guard<std::mutex> serviceLock(serviceMutex);
        return std::make_shared<Variable>(!service.IsWakeupDevice());
    }
    else if (valueKey == "CONFIG_PENDING")
    {
        return std::make_shared<Variable>(isConfigPending());
    }
    else if (valueKey == "BASIC_DEVICE_TYPE")
    {
        std::lock_guard<std::mutex> serviceLock(serviceMutex);
        return std::make_shared<Variable>((int32_t)service.basicDeviceClass);
    }
    else if (valueKey == "GENERIC_DEVICE_TYPE")
    {
        std::lock_guard<std::mutex> serviceLock(serviceMutex);
        return std::make_shared<Variable>((int32_t)service.GetGenericDevice());
    }
    else if (valueKey == "SPECIFIC_DEVICE_TYPE")
    {
        std::lock_guard<std::mutex> serviceLock(serviceMutex);
        return std::make_shared<Variable>((int32_t)service.GetSpecificDevice());
    }
    else if (valueKey == "BASIC_DEVICE_NAME")
    {
        std::shared_ptr<ZWAVEXml::ZWAVECmdClasses> encoder = GD::family->_commandClasses;

        ZWAVEXml::ZWAVEDevice basedev;
        {
            std::lock_guard<std::mutex> serviceLock(serviceMutex);
            basedev.key = service.basicDeviceClass;
        }

        auto gendevit = encoder->baseDevices.find(basedev);
        if (gendevit != encoder->baseDevices.end())
        {
            return std::make_shared<Variable>(gendevit->name);
        }
    }
    else if (valueKey == "GENERIC_DEVICE_NAME")
    {
        std::shared_ptr<ZWAVEXml::ZWAVECmdClasses> encoder = GD::family->_commandClasses;

        ZWAVEXml::ZWAVEGenericDevice device;
        {
            std::lock_guard<std::mutex> serviceLock(serviceMutex);
            device.key = service.GetGenericDevice();
        }

        auto gendevit = encoder->genericDevices.find(device);
        if (gendevit != encoder->genericDevices.end())
        {
            return std::make_shared<Variable>(gendevit->name);
        }
    }
    else if (valueKey == "SPECIFIC_DEVICE_NAME")
    {
        std::shared_ptr<ZWAVEXml::ZWAVECmdClasses> encoder = GD::family->_commandClasses;

        ZWAVEXml::ZWAVEGenericDevice device;
        {
            std::lock_guard<std::mutex> serviceLock(serviceMutex);
            device.key = service.GetGenericDevice();
        }

        auto gendevit = encoder->genericDevices.find(device);
        if (gendevit != encoder->genericDevices.end())
        {
            ZWAVEXml::ZWAVEDevice specdev;
            {
                std::lock_guard<std::mutex> serviceLock(serviceMutex);
                specdev.key = service.GetSpecificDevice();
            }

            auto specdevit = gendevit->specificDevices.find(specdev);
            if (specdevit != gendevit->specificDevices.end())
            {
                return std::make_shared<Variable>(specdevit->name);
            }
        }
    }
    else if (valueKey == "BASIC_DEVICE_DESC")
    {
        std::shared_ptr<ZWAVEXml::ZWAVECmdClasses> encoder = GD::family->_commandClasses;

        ZWAVEXml::ZWAVEDevice basedev;
        {
            std::lock_guard<std::mutex> serviceLock(serviceMutex);
            basedev.key = service.basicDeviceClass;
        }

        auto gendevit = encoder->baseDevices.find(basedev);
        if (gendevit != encoder->baseDevices.end())
        {
            return std::make_shared<Variable>(gendevit->help.empty() ? gendevit->comment : gendevit->help);
        }
    }
    else if (valueKey == "GENERIC_DEVICE_DESC")
    {
        std::shared_ptr<ZWAVEXml::ZWAVECmdClasses> encoder = GD::family->_commandClasses;

        ZWAVEXml::ZWAVEGenericDevice device;
        {
            std::lock_guard<std::mutex> serviceLock(serviceMutex);
            device.key = service.GetGenericDevice();
        }

        auto gendevit = encoder->genericDevices.find(device);
        if (gendevit != encoder->genericDevices.end())
        {
            return std::make_shared<Variable>(gendevit->help.empty() ? gendevit->comment : gendevit->help);
        }
    }
    else if (valueKey == "SPECIFIC_DEVICE_DESC")
    {
        std::shared_ptr<ZWAVEXml::ZWAVECmdClasses> encoder = GD::family->_commandClasses;

        ZWAVEXml::ZWAVEGenericDevice device;
        {
            std::lock_guard<std::mutex> serviceLock(serviceMutex);
            device.key = service.GetGenericDevice();
        }

        auto gendevit = encoder->genericDevices.find(device);
        if (gendevit != encoder->genericDevices.end())
        {
            ZWAVEXml::ZWAVEDevice specdev;
            {
                std::lock_guard<std::mutex> serviceLock(serviceMutex);
                specdev.key = service.GetSpecificDevice();
            }

            auto specdevit = gendevit->specificDevices.find(specdev);
            if (specdevit != gendevit->specificDevices.end())
            {
                return std::make_shared<Variable>(specdevit->help.empty() ? specdevit->comment : specdevit->help);
            }
        }
    }
    else if (valueKey == "MULTI_CHANNEL")
    {
        std::lock_guard<std::mutex> serviceLock(serviceMutex);
        return std::make_shared<Variable>(service.SupportsMulti());
    }
    else if (valueKey == "CHANNELS")
    {
        std::lock_guard<std::mutex> serviceLock(serviceMutex);
        return std::make_shared<Variable>((int32_t)service.nrEndpoints);
    }
    else if (valueKey == "LIBRARY_TYPE")
    {
        std::lock_guard<std::mutex> serviceLock(serviceMutex);
        return std::make_shared<Variable>((int32_t)service.versionReport.LibraryType);
    }
    else if (valueKey == "PROTOCOL_VERSION")
    {
        std::lock_guard<std::mutex> serviceLock(serviceMutex);
        return std::make_shared<Variable>((int32_t)service.versionReport.ProtocolVersion);
    }
    else if (valueKey == "PROTOCOL_SUBVERSION")
    {
        std::lock_guard<std::mutex> serviceLock(serviceMutex);
        return std::make_shared<Variable>((int32_t)service.versionReport.ProtocolSubversion);
    }
    else if (valueKey == "APPLICATION_VERSION")
    {
        std::lock_guard<std::mutex> serviceLock(serviceMutex);
        return std::make_shared<Variable>((int32_t)service.versionReport.ApplicationVersion);
    }
    else if (valueKey == "APPLICATION_SUBVERSION")
    {
        std::lock_guard<std::mutex> serviceLock(serviceMutex);
        return std::make_shared<Variable>((int32_t)service.versionReport.ApplicationSubversion);
    }
    else if (valueKey == "HARDWARE_VERSION")
    {
        std::lock_guard<std::mutex> serviceLock(serviceMutex);
        return std::make_shared<Variable>((int32_t)service.versionReport.HardwareVersion);
    }

    PVariable empty;

    return empty;
}


PVariable ZWavePeer::getValue(BaseLib::PRpcClientInfo clientInfo, uint32_t channel, std::string valueKey, bool requestFromDevice, bool asynchronous)
{
    try
    {
        if(_disposing)
            return Variable::createError(-32500, "Peer is disposing.");
        else if(!_rpcDevice)
            return Variable::createError(-32500, "Unknown application error.");
        else if(valueKey.empty())
            return Variable::createError(-5, "Value key is empty.");

        if (0 == channel)
        {
            PVariable value = getChannelZeroVariable(valueKey);

            if (value)
                return value;
        }

        std::shared_ptr<ZWaveCentral> central = std::dynamic_pointer_cast<ZWaveCentral>(getCentral());
        if(!central)
            return Variable::createError(-32500, "Could not get central object.");;

        bool isConfig = false;

        std::unordered_map<uint32_t, std::unordered_map<std::string, BaseLib::Systems::RpcConfigurationParameter>>::iterator channelIterator = valuesCentral.find(channel);
        if(channelIterator == valuesCentral.end())
        {
            channelIterator = configCentral.find(channel);
            if (channelIterator == configCentral.end())
                return Variable::createError(-2, "Unknown channel.");
            else
                isConfig = true;
        }

        std::unordered_map<std::string, BaseLib::Systems::RpcConfigurationParameter>::iterator parameterIterator = channelIterator->second.find(valueKey);

        // the 0 channel might have both config and regular values
        if (0 == channel && parameterIterator == channelIterator->second.end())
        {
            if (isConfig)
                channelIterator = valuesCentral.find(0);
            else
                channelIterator = configCentral.find(0);

            isConfig = !isConfig;
        }

        if(!isConfig && parameterIterator == channelIterator->second.end())
        {
            // maybe it's a config value, try to find it
            channelIterator = configCentral.find(channel);
            if (channelIterator == configCentral.end())
                return Variable::createError(-5, "Unknown parameter.");

            parameterIterator = channelIterator->second.find(valueKey);
            if (parameterIterator == channelIterator->second.end())
                return Variable::createError(-5, "Unknown parameter.");
            else
                isConfig = true;
        }
        else if (isConfig && parameterIterator == channelIterator->second.end())
            return Variable::createError(-5, "Unknown parameter.");


        //Check if channel still exists in device description
        Functions::iterator functionIterator = _rpcDevice->functions.find(channel);
        if(functionIterator == _rpcDevice->functions.end())
            return Variable::createError(-2, "Unknown channel (2).");

        PParameterGroup parameterGroup = getParameterSet(channel, isConfig ? ParameterGroup::Type::Enum::config : ParameterGroup::Type::Enum::variables);
        PParameter parameter = parameterGroup->parameters.at(valueKey);
        if(!parameter)
            return Variable::createError(-5, "Unknown parameter.");


        if(!parameter->readable)
            return Variable::createError(-6, "Parameter is not readable.");

        if (1 == channel && (valueKey == "RGB" || valueKey == "SATURATION" || valueKey == "HUE"))
        {
            PVariable result = getValue(clientInfo, 1, "RED", requestFromDevice, asynchronous);
            if(result->errorStruct) return result;

            result = getValue(clientInfo, 1, "GREEN", requestFromDevice, asynchronous);
            if(result->errorStruct) return result;

            result =  getValue(clientInfo, 1, "BLUE", requestFromDevice, asynchronous);
            if(result->errorStruct) return result;
        }

        BaseLib::PVariable variable;

        if(requestFromDevice && !parameter->getPackets.empty())
        {
            if(GD::bl->debugLevel >= 4)
                GD::out.printInfo( "Info: getValue request from device");

            variable = getValueFromDevice(parameter, channel, asynchronous);
            if(parameter->password)
                variable = std::make_shared<Variable>(variable->type);
            if((!asynchronous && variable->type != VariableType::tVoid) || variable->errorStruct)
                return variable;
        }

        variable = parameterIterator->second.getLogicalData();

        if (!variable || variable->type == VariableType::tVoid)
        {
            if(GD::bl->debugLevel >= 4)
                GD::out.printInfo( "Info: getValue trying to convert from binary data");
            std::vector<uint8_t> data = parameterIterator->second.getBinaryData();
            if(!convertFromPacketHook(parameterIterator->second, data, variable))
                variable = parameter->convertFromPacket(data, parameterIterator->second.mainRole(), false);

            if (!variable || variable->type == VariableType::tVoid)
                variable = parameter->logical->getDefaultValue();
        }

        if(parameter->password)
            variable = std::make_shared<Variable>(variable->type);

        return variable;
    }
    catch(const std::exception& ex)
    {
        _bl->out.printEx(__FILE__, __LINE__, __PRETTY_FUNCTION__, ex.what());
    }

    return Variable::createError(-32500, "Unknown application error.");
}

void ZWavePeer::AddSetPacketsToMap(std::map<std::string, std::shared_ptr<Parameter::Packet>>& setPacketsMap, const Struct::iterator& variable, BaseLib::Systems::RpcConfigurationParameter& parameter)
{
    bool hasSetPacket = false;
    for(std::vector<std::shared_ptr<Parameter::Packet>>::iterator p = parameter.rpcParameter->setPackets.begin(); p != parameter.rpcParameter->setPackets.end(); ++p)
    {
        if((*p)->conditionOperator != Parameter::Packet::ConditionOperator::none)
        {
            int32_t intValue = variable->second->integerValue;
            if(parameter.rpcParameter->logical->type == BaseLib::DeviceDescription::ILogical::Type::Enum::tBoolean)
                intValue = variable->second->booleanValue;
            if(!(*p)->checkCondition(intValue))
                continue;
        }
        setPacketsMap[(*p)->id] = *p;
        hasSetPacket = true;
    }

    if (!hasSetPacket)
        for(std::vector<std::shared_ptr<Parameter::Packet>>::iterator p = parameter.rpcParameter->eventPackets.begin(); p != parameter.rpcParameter->eventPackets.end(); ++p)
        {
            if((*p)->conditionOperator != Parameter::Packet::ConditionOperator::none)
            {
                int32_t intValue = variable->second->integerValue;
                if(parameter.rpcParameter->logical->type == BaseLib::DeviceDescription::ILogical::Type::Enum::tBoolean)
                    intValue = variable->second->booleanValue;
                if(!(*p)->checkCondition(intValue))
                    continue;
            }
            setPacketsMap[(*p)->id] = *p;
        }
}

PVariable ZWavePeer::putParamset(BaseLib::PRpcClientInfo clientInfo, int32_t channel, ParameterGroup::Type::Enum type, uint64_t remoteID, int32_t remoteChannel, PVariable variables, bool checkAcls, bool onlyPushing)
{
    if(GD::bl->debugLevel >= 6)
        GD::out.printInfo("Info: Entering putParamset...");

    try
    {
        if(_disposing)
            return Variable::createError(-32500, "Peer is disposing.");
        if(channel < 0)
            channel = 0;
        if(remoteChannel < 0)
            remoteChannel = 0;

        Functions::iterator functionIterator = _rpcDevice->functions.find(channel);
        if(functionIterator == _rpcDevice->functions.end())
            return Variable::createError(-2, "Unknown channel.");
        if(type == ParameterGroup::Type::none)
            type = ParameterGroup::Type::link;
        PParameterGroup parameterGroup = functionIterator->second->getParameterGroup(type);
        if(!parameterGroup)
            return Variable::createError(-3, "Unknown parameter set.");
        if(variables->structValue->empty())
            return std::make_shared<Variable>(VariableType::tVoid);

        auto central = getCentral();
        if(!central)
            return Variable::createError(-32500, "Could not get central.");

        std::map<std::string, std::shared_ptr<Parameter::Packet>> setPacketsMap;
        std::unordered_map<uint32_t, std::unordered_map<std::string, BaseLib::Systems::RpcConfigurationParameter>>::iterator channelIterator;

        bool wakeupDev = wakeupDevice();

        if(type == ParameterGroup::Type::Enum::config)
        {
            if(GD::bl->debugLevel >= 6)
                GD::out.printInfo("Info: putParamset: CONFIG");

            channelIterator = configCentral.find(channel);
            if(channelIterator == configCentral.end())
                return Variable::createError(-2, "Unknown channel.");

            bool anyKnown = false;
            for(Struct::iterator i = variables->structValue->begin(); i != variables->structValue->end(); ++i)
            {
                if(i->first.empty() || !i->second)
                    continue;
                else if(configCentral[channel].find(i->first) == configCentral[channel].end())
                    continue;
                anyKnown = true; // found one, break out
                break;
            }
            if (!anyKnown)
                return Variable::createError(-5, "Unknown parameter.");


            bool atLeastOneGoodResult = false;
            PVariable lastError;

            for(Struct::iterator i = variables->structValue->begin(); i != variables->structValue->end(); ++i)
            {
                if(i->first.empty() || !i->second)
                    continue;
                if(configCentral[channel].find(i->first) == configCentral[channel].end())
                    continue;

                BaseLib::Systems::RpcConfigurationParameter& parameter = configCentral[channel][i->first];
                if(!parameter.rpcParameter)
                    continue;
                if(parameter.rpcParameter->password && i->second->stringValue.empty())
                    continue; //Don't safe password if empty

                PVariable result = setValue(clientInfo, channel, i->first, i->second, false, false);
                if (result)
                {
                    if (result->errorStruct)
                        lastError = result;
                    else
                        atLeastOneGoodResult = true;
                }

                AddSetPacketsToMap(setPacketsMap, i, parameter);
            }

            if (atLeastOneGoodResult)
                raiseRPCUpdateDevice(_peerID, channel, _serialNumber + ":" + std::to_string(channel), 0);
            else
                return lastError;
        }
        else if(type == ParameterGroup::Type::Enum::variables)
        {
            if(GD::bl->debugLevel >= 6)
                GD::out.printInfo("Info: putParamset: VARIABLES");

            channelIterator = valuesCentral.find(channel);
            if(channelIterator == valuesCentral.end())
                return Variable::createError(-2, "Unknown channel.");

            bool anyKnown = false;
            for(Struct::iterator i = variables->structValue->begin(); i != variables->structValue->end(); ++i)
            {
                if(i->first.empty() || !i->second)
                    continue;
                else if(valuesCentral[channel].find(i->first) == valuesCentral[channel].end())
                    continue;
                anyKnown = true; // found one, break out
                break;
            }
            if (!anyKnown)
                return Variable::createError(-5, "Unknown parameter.");

            bool atLeastOneGoodResult = false;
            PVariable lastError;

            for(Struct::iterator i = variables->structValue->begin(); i != variables->structValue->end(); ++i)
            {
                if(i->first.empty() || !i->second)
                    continue;

                if(checkAcls && !clientInfo->acls->checkVariableWriteAccess(central->getPeer(_peerID), channel, i->first))
                    continue;

                if(valuesCentral[channel].find(i->first) == valuesCentral[channel].end())
                    continue;
                BaseLib::Systems::RpcConfigurationParameter& parameter = valuesCentral[channel][i->first];
                if(!parameter.rpcParameter)
                    continue;
                if(parameter.rpcParameter->password && i->second->stringValue.empty())
                    continue; //Don't safe password if empty

                PVariable result = setValue(clientInfo, channel, i->first, i->second, false, false);
                if (result)
                {
                    if (result->errorStruct)
                        lastError = result;
                    else
                        atLeastOneGoodResult = true;
                }

                AddSetPacketsToMap(setPacketsMap, i, parameter);
            }

            if (!atLeastOneGoodResult)
                return lastError;
        }
        else
        {
            return Variable::createError(-3, "Parameter set type is not supported.");
        }


        uint32_t addr;
        unsigned int port;
        uint8_t epid;
        GetPeerAddrAndPort(addr, port, epid);

        // TODO: this should be enough if setValue syncs values between static and dynamic definitions, in this case, static->dynamic is needing sync

        for(auto setRequestElem : setPacketsMap)
        {
            std::shared_ptr<Parameter::Packet> setRequest = setRequestElem.second;

            PacketsById::iterator packetIterator = _rpcDevice->packetsById.find(setRequest->id);
            if(packetIterator != _rpcDevice->packetsById.end())
            {
                PPacket frame = packetIterator->second;

                if(frame->subtype == -1)
                    frame->subtype = 1;

                const uint8_t theclass = frame->type >> 8;

                std::shared_ptr<ZWAVEXml::ZWAVECmdClasses> encoder = GD::family->_commandClasses;

                const ZWAVEXml::ZWAVECmdClass* pclass = encoder->GetClass(theclass, frame->subtype);
                const ZWAVEXml::ZWAVECmd* pcmd = nullptr;

                if (pclass)
                {
                    const uint8_t thecommand = frame->type & 0xff;
                    auto cmdit = pclass->cmdKeyMap.find(thecommand);
                    if (cmdit != pclass->cmdKeyMap.end() && cmdit->second && (cmdit->second->IsSet() || cmdit->second->IsNotification()))
                    {
                        pcmd = cmdit->second;

                        PZWavePacket packet = ConstructSetOrGetPacket(addr, port, epid, frame, channel, channelIterator, pcmd);

                        _physicalInterface->enqueuePacket(packet, wakeupDev);
                    }
                }
            }
        }

        if (!setPacketsMap.empty())
        {
            _physicalInterface->tryToSend(addr, wakeupDev);
        }

        return std::make_shared<Variable>(VariableType::tVoid);
    }
    catch(const std::exception& ex)
    {
        GD::out.printEx(__FILE__, __LINE__, __PRETTY_FUNCTION__, ex.what());
    }

    return Variable::createError(-32500, "Unknown application error.");
}


void ZWavePeer::AddParamToPacket(PZWavePacket packet, int& pos, int startPos, std::vector<uint8_t>& data, const ZWAVEXml::ZWAVECmdParam* param, DecodedPacket& decodedPacketToEncode, const ZWAVEXml::ZWAVECmdParam* prevParam)
{
    assert(param);

    // save position, might be needed to go back to set 'length' parameter into the packet
    int savedPos = pos;

    ZWAVECmdParamValue paramValue;
    paramValue.info = param;
    paramValue.pos = pos;

    unsigned int paramsize = data.size();

    // here the paramsize should be limited to max size
    // for example max bitmask is 32
    switch(param->type)
    {
    // fixed length
    case ZWAVEXml::ZWAVECmdParam::Type::BYTE:
    case ZWAVEXml::ZWAVECmdParam::Type::CONST:
    case ZWAVEXml::ZWAVECmdParam::Type::ENUM:

    case ZWAVEXml::ZWAVECmdParam::Type::WORD:
    case ZWAVEXml::ZWAVECmdParam::Type::DWORD:
    case ZWAVEXml::ZWAVECmdParam::Type::BIT_24:

    case ZWAVEXml::ZWAVECmdParam::Type::STRUCT_BYTE:
    case ZWAVEXml::ZWAVECmdParam::Type::MULTI_ARRAY:

        paramsize = ZWAVEXml::ZWAVECmdParam::GetTypeStaticSize(param->type);
        if (data.size() < paramsize)
            data.resize(paramsize, 0);
        break;

    // arrays, they either have a fixed length specified in command definition or they go until the end of the packet
    case ZWAVEXml::ZWAVECmdParam::Type::ARRAY:
        if (param->length < 255)
            paramsize = param->length;
        if (data.size() < paramsize)
            data.resize(paramsize, 0);
        break;

    case ZWAVEXml::ZWAVECmdParam::Type::MARKER:
        if (param->length)
            paramsize = param->length;
        else
            paramsize = 1; // marker size not specified, default to 1

        if (data.size() < paramsize)
            data.resize(paramsize, 0);
        break;


    case ZWAVEXml::ZWAVECmdParam::Type::BITMASK:
        if (param->lengthLocation < 255)
        {
            if (param->lengthLocationMask)
                paramsize &= (param->lengthLocationMask >> param->lengthLocationOffs);
        }
        else if (param->length > 0 && param->length <= 32)
            paramsize = param->length;

        if (paramsize > 32)
            paramsize = 32;

        if (data.size() < paramsize)
            data.resize(paramsize, 0);
        break;

    case ZWAVEXml::ZWAVECmdParam::Type::ENUM_ARRAY: // just like ENUM, but has several bytes, there is a single case in the xml file, goes until the end of the packet
    case ZWAVEXml::ZWAVECmdParam::Type::VARIANT_GROUP: // this is the most ugly case
    case ZWAVEXml::ZWAVECmdParam::Type::VARIANT: // WARNING!!!!! VARIANT might need setting the count somewhere else in the packet
    default:
        break;
    }

    if (paramsize < data.size())
        data.resize(paramsize);

    if (ZWAVEXml::ZWAVECmdParam::Type::MARKER != param->type)
    {
        if(GD::bl->debugLevel >= 6)
            GD::out.printInfo("Setting data " + BaseLib::HelperFunctions::getHexString(data) + " at position: " + std::to_string(pos) + " in packet");

        packet->setPosition(pos, data);
        pos += paramsize;
    }

    // here two things must be checked/added
    // 1. Sometimes the block must be terminated with a 'marker', in such case add the marker and increment pos
    unsigned int marker_size = param->marker.size();
    if (marker_size > 0)
    {
        if(GD::bl->debugLevel >= 6)
            GD::out.printInfo("Setting data (for a marker) " + BaseLib::HelperFunctions::getHexString(data) + " at position: " + std::to_string(pos) + " in packet");

        packet->setPosition(pos, param->marker);
        pos += marker_size;
    }
    // was already terminated with a marker? Note: the else here is safe because a marker cannot have a marker
    else if (prevParam && prevParam->marker.size() > 0 && ZWAVEXml::ZWAVECmdParam::Type::MARKER == param->type)
    {
        pos -= prevParam->marker.size();
    }

    if (ZWAVEXml::ZWAVECmdParam::Type::MARKER == param->type && 0 == marker_size)
    {
        if(GD::bl->debugLevel >= 6)
            GD::out.printInfo("Setting data (for a marker) " + BaseLib::HelperFunctions::getHexString(data) + " at position: " + std::to_string(pos) + " in packet");

        packet->setPosition(pos, data);
        pos += paramsize;
    }


    paramValue.endpos = pos;

    // set the value inside
    paramValue.SetValueFromParamData(data);

    decodedPacketToEncode.parameters.push_back(paramValue);

    // 2. The size (accumulated if needed) must be set somewhere else in some cases - for example for some variants
    // update the packet value by setting the proper size


    // types that might have a length specified at another location:
    // VARIANT_GROUP, VARIANT, BITMASK

    int goBack = 0;

    if (ZWAVEXml::ZWAVECmdParam::Type::VARIANT_GROUP == param->type)
    {
        if (param->lengthLocation < 255/* && param->lengthLocationMask*/)
        {
            // TODO: param length might not be fixed (for example in the variant group there are variants of different lengths, not fixed)
            // find out vgcount in some other way!!!!
            // also fix the 'length location'


            unsigned int vgcount = (param->length > 0 && param->length < 255) ? (unsigned int)data.size()/param->length : 0;

            if (0 == param->length || 255 == param->length)
            {
                // count them the hard way
                for (unsigned int offs = 0; offs < data.size(); offs += paramValue.ComputeSizeFromData(data, decodedPacketToEncode, offs))
                    ++vgcount;
            }

            goBack = decodedPacketToEncode.GetOffset(param, nullptr, savedPos);

            if (goBack < startPos)
                goBack = savedPos - 1;
            if (goBack < startPos)
                goBack = savedPos;

            vgcount <<= param->lengthLocationOffs;
            if (param->lengthLocationMask)
                vgcount &= param->lengthLocationMask;

            if(GD::bl->debugLevel >= 4)
                GD::out.printInfo("Setting variant group length to: " + std::to_string(vgcount) + " at position " + std::to_string(goBack));

            if (param->lengthLocationMask)
            {
                packet->payload().at(goBack) &= ~param->lengthLocationMask; // clear the bits for length first
                packet->payload().at(goBack) |= (uint8_t)vgcount;
            }
            else
                packet->payload().at(goBack) = (uint8_t)vgcount;
        }
    }
    else if (ZWAVEXml::ZWAVECmdParam::Type::VARIANT == param->type)
    {
        // TODO: fix the 'length location' issue
        if (param->lengthLocation < 255 || param->sizeChange != 0)
        {
            goBack = decodedPacketToEncode.GetOffset(param, nullptr, savedPos);

            if (goBack < startPos)
                goBack = savedPos - 1;
            if (goBack < startPos)
                goBack = savedPos;

            int lngth = data.size();
            lngth -= param->sizeChange;

            lngth <<= param->lengthLocationOffs;
            lngth &= param->lengthLocationMask;

            packet->payload().at(goBack) &= ~param->lengthLocationMask; // clear the bits for length first
            packet->payload().at(goBack) |= (uint8_t)lngth;
        }
    }
    else if (ZWAVEXml::ZWAVECmdParam::Type::BITMASK == param->type)
    {
        if (255 != param->lengthLocation)
        {
            goBack = decodedPacketToEncode.GetOffset(param, nullptr, savedPos);

            if (goBack < startPos)
                goBack = savedPos - 1;
            if (goBack < startPos)
                goBack = savedPos;

            int lngth = data.size();

            lngth <<= param->lengthLocationOffs;

            packet->payload().at(goBack) |= (uint8_t)lngth;
        }
    }


    // ENUM_ARRAY can go up to the end of the packet

    // MARKER, BYTE, CONST, ENUM, BYTE, WORD, DWORD, BIT_24, STRUCT_BYTE, MULTI_ARRAY have fixed length
    // ARRAY also has a fixed length specified in 'length'
}


bool ZWavePeer::convertFromPacketHook(BaseLib::Systems::RpcConfigurationParameter& parameter, std::vector<uint8_t>& data, PVariable& result)
{
    if (!parameter.rpcParameter)
        return false;

    // ignore the passed data and use the logical data for the parameter instead

    std::shared_ptr<ZWAVEParameter> param = std::dynamic_pointer_cast<ZWAVEParameter>(parameter.rpcParameter);
    if (!param)
        return false;


    std::unordered_map<uint32_t, std::unordered_map<std::string, BaseLib::Systems::RpcConfigurationParameter>>& central = (param->isConfig ? configCentral : valuesCentral);

    if(central.find(param->channelNo) == central.end())
        return false;
    else if(central[param->channelNo].find(param->id) == central[param->channelNo].end())
        return false;

    if(_bl->debugLevel >= 6)
        GD::out.printInfo("Info: convertFromPacketHook: " + param->id);

    result = central[param->channelNo][param->id].getLogicalData();
    if (!result || result->type == VariableType::tVoid)
    {
        // the last chance is to convert from binary data
        // it might be the case that it was loaded from database
        // and still no logical value is available for the variable - no 'report' packet received yet
        result = ZWAVECmdParamValue::GetVariableFromBinary(param->m_param, data);

        if (result && BaseLib::VariableType::tFloat == result->type)
        {
            int Precision = 2;
            std::string pairKey = ZWAVEDevicesDescription::GetBaseHomegearName(param->id) + "." + ZWAVEXml::ZWAVECmdClasses::TransformNameToHomegear(param->m_param->precisionSizeScaleParam->name);

            if(_bl->debugLevel >= 4)
                GD::out.printInfo("Info: Retrieving value for paired parameter, for convertFromPacketHook: " + pairKey);

            BaseLib::PRpcClientInfo clientInfo = std::make_shared<BaseLib::RpcClientInfo>();
            PVariable pairValue = getValue(clientInfo, param->channelNo, pairKey, false, false);

            if (pairValue && BaseLib::VariableType::tStruct == pairValue->type)
            {
                for (auto val : *(pairValue->structValue))
                {
                    if (ZWAVEParameter::IsPrecisionName(val.first))
                    {
                        Precision = val.second->integerValue;

                        if(_bl->debugLevel >= 4)
                            GD::out.printInfo("Info: Precision: " + std::to_string(Precision));

                        break;
                    }
                }
            }

            int divisor = 1;
            for (; Precision > 0; --Precision)
                divisor *= 10;

            result->floatValue /= divisor;
        }

        if (!result || result->type == VariableType::tVoid)
            return false;
    }

    return true;
}

void ZWavePeer::ConstructPacket(PZWavePacket packet, uint32_t channel, std::unordered_map<uint32_t, std::unordered_map<std::string, BaseLib::Systems::RpcConfigurationParameter>>::iterator channelIterator, const ZWAVEXml::ZWAVECmd* pcmd)
{
    try
    {
        if (!pcmd)
            return;

        // will accumulate the parameter values, including offsets, needed during constructing the packet
        DecodedPacket decodedPacketToEncode;

        decodedPacketToEncode.theclasses = GD::family->_commandClasses; // probably not needed, but better set it
        decodedPacketToEncode.cmdClass = pcmd->parent;
        decodedPacketToEncode.cmd = pcmd;


        int pos = 2; // class and cmd take two bytes
        const int startPos = 2;

        if (pcmd->IsGet())
            packet->expectsResponse = true;
        else
            packet->expectsResponse = false;

        const std::string cmdname = pcmd->IsGetSetReport() ? pcmd->GetBaseName() : pcmd->name;
        // this is going to be quite complex, but for now for a simple test it should do


        if(GD::bl->debugLevel >= 4)
            GD::out.printInfo("Construct packet for command: " + cmdname);

        // here pos will be incremented accordingly, previous parameters adjusted as needed and so on

        const ZWAVEXml::ZWAVECmdParam* prevParam = nullptr;
        std::vector<uint8_t> prevData;

        for (const auto& param : pcmd->parameters)
        {
            std::string valueKey =  cmdname + "." + ZWAVEXml::ZWAVECmdClasses::TransformNameToHomegear(param.name);

            if(GD::bl->debugLevel >= 4)
                GD::out.printInfo("Parameter: " + valueKey);

            auto parameterIterator = channelIterator->second.find(valueKey);
            if (parameterIterator != channelIterator->second.end())
            {
                // I have a parameter to get the data from
                BaseLib::Systems::RpcConfigurationParameter& rpcparam = parameterIterator->second;

                std::vector<uint8_t> data = rpcparam.getBinaryData();

                // another special handling - to delete all nodes from a group, pass one node with zero id - in this case, the group id will not be followed by a node id, which means 'delete all'
                const bool IsSpecialCaseOfGroupIdFollowedByZeroNodeId = (prevParam && prevParam->IsGroupID() && param.IsNodeEncapsulationType() && param.marker.empty() && data.size() == 1 && 0 == data[0]);
                if (!IsSpecialCaseOfGroupIdFollowedByZeroNodeId)
                {
                    AddParamToPacket(packet, pos, startPos, data, &param, decodedPacketToEncode, prevParam);
                    if (!data.empty())
                        prevParam = &param;
                }

                prevData = data;
            }
            else
            {
                // for a parameter that does not exist in the channel
                // some default value must be set

                if(GD::bl->debugLevel >= 4 && !(ZWAVEXml::ZWAVECmdParam::Type::MARKER == param.type && 1 == param.enums.size()))
                    GD::out.printInfo("Parameter " + valueKey + " does not exist in channel!");

                unsigned int param_size = ZWAVEXml::ZWAVECmdParam::GetTypeStaticSize(param.type);
                if (0 == param_size)
                    param_size = 1;

                std::vector<uint8_t> data(param_size, 0);
                if (ZWAVEXml::ZWAVECmdParam::Type::MARKER == param.type && 1 == param.enums.size())
                {
                    data[0] = param.enums[0].value;
                    if(GD::bl->debugLevel >= 4)
                        GD::out.printInfo("Parameter " + valueKey + " does not exist in channel, but it's a marker, setting the default value...");

                    // **********************************************************************************************************************************************************
                    // unfortunately it looks like I'll have to do those sorts of things a lot, I should find a better way

                    // very special handling, check if the node ID was 0
                    // this allows to set odd packets like multi channel association ones
                    if (prevParam && prevParam->IsNodeEncapsulationType())
                    {
                        if(GD::bl->debugLevel >= 4)
                            GD::out.printInfo("Setting a marker after a Node ID value...");

                        const int paramsize = ZWAVEXml::ZWAVECmdParam::GetTypeStaticSize(prevParam->type);
                        if (paramsize <= 1 && prevParam->CanHaveVariableLength() && prevData.size() == 1 && 0 == prevData[0])
                        {
                            --pos; // erase the value just set, it was a zero node, probably the marker is set, then some (at least one) multi channels follow
                            packet->resize(pos);

                            if(GD::bl->debugLevel >= 4)
                                GD::out.printInfo("Removing a zero node id from the packet...");
                        }
                    }

                    // ***********************************************************************************************************************************************************
                }

                AddParamToPacket(packet, pos, startPos, data, &param, decodedPacketToEncode, prevParam);
                prevParam = &param;
            }


        }

        // if last param was a marker, remove it
        if (prevParam && ZWAVEXml::ZWAVECmdParam::Type::MARKER == prevParam->type && 1 == prevParam->enums.size() && pos >= 4)
        {
            if(GD::bl->debugLevel >= 4)
                GD::out.printInfo("Removing a marker from the packet because it was on the last position...");
            packet->resize(pos-1);
        }


        if(GD::bl->debugLevel >= 4)
            GD::out.printInfo("Constructed Packet: " + BaseLib::HelperFunctions::getHexString(packet->payload()) + " for peer: " + std::to_string(_peerID) + ", address: 0x" + BaseLib::HelperFunctions::getHexString(packet->destinationAddress()) + " and end point: " + std::to_string(packet->endPoint));
    }
    catch(const std::exception& ex)
    {
        GD::out.printEx(__FILE__, __LINE__, __PRETTY_FUNCTION__, ex.what());
    }

}

// this is the last chance (except convertToPacket, which is not overloaded) to convert to 'packet value' the binary data, when setting a value
// it should not reach here, this is a fallback

bool ZWavePeer::ConvertComplexValue(const std::string& valueKey, PVariable value, BaseLib::VariableType type, bool recursive)
{
    if (BaseLib::VariableType::tArray == type && value->arrayValue) // should also deal with tStruct?
    {
        bool converted = true;

        std::vector<uint8_t> data;
        for (const auto item : *value->arrayValue)
        {
            // usually it's a string or integer, but later should deal with more types
            if (BaseLib::VariableType::tString == item->type)
                data.insert(data.end(), item->stringValue.begin(), item->stringValue.end());
            else if (BaseLib::VariableType::tInteger == item->type)
                data.push_back(uint8_t(item->integerValue));
            else if (BaseLib::VariableType::tBoolean == item->type)
                data.push_back(item->booleanValue ? 0xff : 0);
            else if (BaseLib::VariableType::tBinary == item->type)
                data.insert(data.end(), item->binaryValue.begin(), item->binaryValue.end());
            else if (BaseLib::VariableType::tArray == item->type)
            {
                for (auto arritem : *item->arrayValue)
                {
                    converted &= ConvertComplexValue(valueKey, arritem, BaseLib::VariableType::tArray, true);
                    data.insert(data.end(), arritem->binaryValue.begin(), arritem->binaryValue.end());
                }
            }
            else
                converted = false;
        }

        if(GD::bl->debugLevel >= 6 && !recursive)
            GD::out.printInfo("Info: SetValue: Converted value for: " + valueKey + " to value: " + BaseLib::HelperFunctions::getHexString(data));

        value->type = BaseLib::VariableType::tBinary;
        value->binaryValue = data;

        return converted;
    }
    else if (BaseLib::VariableType::tString == type && !value->stringValue.empty())
    {
        std::vector<uint8_t> data;

        data.insert(data.end(), value->stringValue.begin(), value->stringValue.end());

        value->type = BaseLib::VariableType::tBinary;
        value->binaryValue = data;
    }
    else if(GD::bl->debugLevel >= 6 && !recursive)
        GD::out.printInfo("Info: SetValue: ConvertComplexValue called for: " + valueKey + " did not convert the value");

    return true; // consider everything else as converted
}

void ZWavePeer::WaitForPacket(const PZWavePacket& packet, bool& packetSent, bool& receivedAck)
{
    // wait until the packet is sent but up to 30 seconds
    for (int i = 0; i < 150; ++i)
    {
        std::this_thread::sleep_for(std::chrono::milliseconds(200));
        if (packet->sendCount > 0)
        {
            packetSent = true;
            break;
        }
    }

    // wait up to 3 seconds
    for (int i = 0; i < 15; ++i)
    {
        std::this_thread::sleep_for(std::chrono::milliseconds(200));
        if (packet->ack > 0)
        {
            receivedAck = true;
            break;
        }
    }
}

PVariable ZWavePeer::setValue(BaseLib::PRpcClientInfo clientInfo, uint32_t channel, std::string valueKey, PVariable value, bool wait, bool sendPackets)
{
    try
    {
        if(GD::bl->debugLevel >= 4)
            GD::out.printInfo("Info: Entering SetValue...");

        if(!clientInfo)
            clientInfo = std::make_shared<BaseLib::RpcClientInfo>();

        if (BaseLib::VariableType::tBoolean == value->type)
        {
            value->type = BaseLib::VariableType::tInteger;
            value->integerValue = (value->booleanValue ? 0xff : 0x0);
        }

        BaseLib::VariableType savedType = value->type; // setValue might change the type, so save it first

        const bool wakeupDev = wakeupDevice();
        if (wakeupDev) wait = false; // don't wait if it's a wakeup device

        Peer::setValue(clientInfo, channel, valueKey, value, wait); //Ignore result, otherwise setHomegerValue might not be executed

        // if the type was changed, convert the value, too

        if (savedType != value->type)
        {
            if (BaseLib::VariableType::tFloat == value->type)
            {
                if (BaseLib::VariableType::tInteger == savedType)
                    value->floatValue = value->integerValue;
                else if (BaseLib::VariableType::tInteger64 == savedType)
                    value->floatValue = value->integerValue64;
            }
            else if (BaseLib::VariableType::tString == savedType)
            {
                if (BaseLib::VariableType::tFloat == value->type)
                    value->floatValue = std::stod(value->stringValue);
                else
                {
                    bool converted = false;
                    if (value->stringValue.size() > 1 && value->stringValue[0] == '#')
                    {
                        const std::string val = value->stringValue.substr(1);

                        value->integerValue = std::stoi(val, 0, 16);
                        value->integerValue64 = std::stoll(val, 0, 16);

                        converted = true;
                    }
                    else if (value->stringValue.size() > 2)
                    {
                        const std::string pre = value->stringValue.substr(0, 2);
                        if (pre == "0x" || pre == "0X")
                        {
                            value->integerValue = std::stoi(value->stringValue, 0, 16);
                            value->integerValue64 = std::stoll(value->stringValue, 0, 16);

                            converted = true;
                        }
                        else if (1 == channel && valueKey == "RGB" && value->stringValue.find(',') != std::string::npos) // check this only if it's the special RGB value
                        {
                            std::stringstream sstr(value->stringValue);

                            int r, g, b;
                            bool rconv, gconv, bconv;

                            r = g = b = 0;
                            rconv = gconv = bconv = false;

                            std::string val;
                            if (std::getline(sstr, val, ','))
                            {
                                r = std::stoi(val);
                                rconv = true;
                            }
                            if (std::getline(sstr, val, ','))
                            {
                                g = std::stoi(val);
                                gconv = true;
                            }
                            if (std::getline(sstr, val, ','))
                            {
                                b = std::stoi(val);
                                bconv = true;
                            }

                            if (rconv && bconv && gconv && r <= 255 && g <= 255 && b <= 255)
                            {
                                const int rgb = (r << 16) | (g << 8) | b;
                                value->integerValue = rgb;
                                value->integerValue64 = rgb;
                                converted = true;
                            }
                        }
                    }

                    if (!converted)
                    {
                        value->integerValue = std::stoi(value->stringValue);
                        value->integerValue64 = std::stoll(value->stringValue);
                    }
                }
            }
        }

        if (BaseLib::VariableType::tFloat == savedType)
        {
            value->integerValue64 = value->integerValue = int32_t(value->floatValue);
        }

        if(_disposing)
            return Variable::createError(-32500, "Peer is disposing.");

        std::shared_ptr<ZWaveCentral> central = std::dynamic_pointer_cast<ZWaveCentral>(getCentral());
        if(!central)
            return Variable::createError(-32500, "Could not get central object.");
        else if(valueKey.empty())
            return Variable::createError(-5, "Value key is empty.");

        if(channel == 0)
        {
            std::lock_guard<std::mutex> lock(serviceMessagesMutex);
            if (serviceMessages->set(valueKey, value->booleanValue))
                return std::make_shared<Variable>(VariableType::tVoid);
        }

        bool isConfig = false;

        std::unordered_map<uint32_t, std::unordered_map<std::string, BaseLib::Systems::RpcConfigurationParameter>>::iterator channelIterator = valuesCentral.find(channel);
        if(channelIterator == valuesCentral.end())
        {
            channelIterator = configCentral.find(channel);
            if (channelIterator == configCentral.end())
                return Variable::createError(-2, "Unknown channel.");
            else
                isConfig = true;
        }

        std::unordered_map<std::string, BaseLib::Systems::RpcConfigurationParameter>::iterator parameterIterator = channelIterator->second.find(valueKey);
        if(!isConfig && parameterIterator == valuesCentral[channel].end())
        {
            // maybe it's a config value, try to find it
            channelIterator = configCentral.find(channel);
            if (channelIterator == configCentral.end())
                return Variable::createError(-5, "Unknown parameter.");

            parameterIterator = channelIterator->second.find(valueKey);
            if (parameterIterator == configCentral[channel].end())
                return Variable::createError(-5, "Unknown parameter.");
            else
                isConfig = true;
        }
        else if (isConfig && parameterIterator == configCentral[channel].end())
            return Variable::createError(-5, "Unknown parameter.");


        BaseLib::Systems::RpcConfigurationParameter& parameter = parameterIterator->second;

        PParameter rpcParameter = parameter.rpcParameter;
        if(!rpcParameter)
            return Variable::createError(-5, "Unknown parameter.");

        if(rpcParameter->logical->type == ILogical::Type::tAction && !value->booleanValue)
            return Variable::createError(-5, "Parameter of type action cannot be set to \"false\".");

        std::map<uint32_t, std::shared_ptr<std::vector<std::string>>> valueKeys;
        std::map<uint32_t, std::shared_ptr<std::vector<PVariable>>> rpcValues;

        if(rpcParameter->readable)
            AddValueForEvents(valueKeys, rpcValues, channel, valueKey, value);

        if (1 == channel)
        {
            if (valueKey == "RGB")
            {
                const uint32_t irgb = static_cast<uint32_t>(value->integerValue);
                const uint8_t red = ((irgb >> 16) & 0xFF);
                const uint8_t green = ((irgb >> 8) & 0xFF);
                const uint8_t blue = (irgb & 0xFF);

                PVariable result;

                // TODO: check! Apparently if those remain at some value different than zero, they will prevent setting colors!!!!
                result = setValue(clientInfo, 1, "COLD_WHITE", PVariable(new Variable(0)), wait, sendPackets);
                // some light bulbs do not like being sent commands immediately one after another, so wait a little
                std::this_thread::sleep_for(std::chrono::milliseconds(50));

                result = setValue(clientInfo, 1, "WARM_WHITE", PVariable(new Variable(0)), wait, sendPackets);
                // some light bulbs do not like being sent commands immediately one after another, so wait a little
                std::this_thread::sleep_for(std::chrono::milliseconds(50));

                result = setValue(clientInfo, 1, "RED", PVariable(new Variable((int32_t)red)), wait, sendPackets);
                if(result->errorStruct) return result;

                // some light bulbs do not like being sent commands immediately one after another, so wait a little
                std::this_thread::sleep_for(std::chrono::milliseconds(50));
                result = setValue(clientInfo, 1, "GREEN", PVariable(new Variable((int32_t)green)), wait, sendPackets);
                if(result->errorStruct) return result;

                // some light bulbs do not like being sent commands immediately one after another, so wait a little
                std::this_thread::sleep_for(std::chrono::milliseconds(50));

                result = setValue(clientInfo, 1, "BLUE", PVariable(new Variable((int32_t)blue)), wait, sendPackets);
                if(result->errorStruct) return result;


                // some light bulbs do not like being sent commands immediately one after another, so wait a little
                std::this_thread::sleep_for(std::chrono::milliseconds(50));

                result = setValue(clientInfo, 1, "LEVEL", PVariable(new Variable(99)), wait, sendPackets);
                if(result->errorStruct) return result;

                parameter.setLogicalData(value);

                std::vector<uint8_t> parameterData{ red, green, blue};

                if (parameter.rpcParameter && parameter.hasRoles())
                    parameter.rpcParameter->convertToPacket(value, parameter.mainRole(), parameterData);

                parameter.setBinaryData(parameterData);

                if(parameter.databaseId > 0) saveParameter(parameter.databaseId, parameterData);
                else saveParameter(0, ParameterGroup::Type::Enum::variables, channel, valueKey, parameterData);

                AddValueForEvents(valueKeys, rpcValues, channel, valueKey, value);

                std::string address(_serialNumber + ":" + std::to_string(channel));

                raiseEvent(clientInfo->initInterfaceId, _peerID, channel, valueKeys[channel], rpcValues[channel]);
                raiseRPCEvent(clientInfo->initInterfaceId, _peerID, channel, address, valueKeys[channel], rpcValues[channel]);

                return PVariable(new Variable(VariableType::tVoid));
            }
            else if (valueKey == "HUE" || valueKey == "SATURATION")
            {
                // problem... how to compose the full hsv value?
                // the problematic value is the LEVEL (value/luminosity)

                std::vector<uint8_t> parameterData = valuesCentral.at(1).at("RED").getBinaryData();
                const uint8_t red = parameterData.empty() ? 255 : parameterData[0];

                parameterData = valuesCentral.at(1).at("GREEN").getBinaryData();
                const uint8_t green = parameterData.empty() ? 255 : parameterData[0];

                parameterData = valuesCentral.at(1).at("BLUE").getBinaryData();
                const uint8_t blue = parameterData.empty() ? 255 : parameterData[0];

                // now deal with HSV

                BaseLib::Color::RGB rgb(red, green, blue);
                BaseLib::Color::NormalizedRGB nrgb(rgb);

                BaseLib::Color::HSV hsv = nrgb.toHSV();

                // now set hue or saturation, whatever is requested
                if (valueKey == "HUE")
                {
                    hsv.setHue(value->integerValue);
                }
                else
                {
                    hsv.setSaturation(value->floatValue);
                }

                hsv.setBrightness(1.); // for now
                rgb = hsv.toRGB();

                // now set the new values, probably should change only the changed ones!
                PVariable result;

                // TODO: check! Apparently if those remain at some value different than zero, they will prevent setting colors!!!!
                result = setValue(clientInfo, 1, "COLD_WHITE", PVariable(new Variable(0)), wait, sendPackets);
                // some light bulbs do not like being sent commands immediately one after another, so wait a little
                std::this_thread::sleep_for(std::chrono::milliseconds(50));

                result = setValue(clientInfo, 1, "WARM_WHITE", PVariable(new Variable(0)), wait, sendPackets);
                // some light bulbs do not like being sent commands immediately one after another, so wait a little
                std::this_thread::sleep_for(std::chrono::milliseconds(50));

                //if (rgb.getRed() != red)
                {
                    result = setValue(clientInfo, 1, "RED", PVariable(new Variable((int32_t)rgb.getRed())), wait, sendPackets);
                    if(result->errorStruct) return result;
                }

                //if (rgb.getGreen() != green)
                {
                    // some light bulbs do not like being sent commands immediately one after another, so wait a little
                    std::this_thread::sleep_for(std::chrono::milliseconds(50));
                    result = setValue(clientInfo, 1, "GREEN", PVariable(new Variable((int32_t)rgb.getGreen())), wait, sendPackets);
                    if(result->errorStruct) return result;
                }

                //if (rgb.getBlue() != blue)
                {
                    // some light bulbs do not like being sent commands immediately one after another, so wait a little
                    std::this_thread::sleep_for(std::chrono::milliseconds(50));

                    result = setValue(clientInfo, 1, "BLUE", PVariable(new Variable((int32_t)rgb.getBlue())), wait, sendPackets);
                    if(result->errorStruct) return result;
                }

                // some light bulbs do not like being sent commands immediately one after another, so wait a little
                std::this_thread::sleep_for(std::chrono::milliseconds(50));

                result = setValue(clientInfo, 1, "LEVEL", PVariable(new Variable(99)), wait, sendPackets);
                if(result->errorStruct) return result;


                if (valueKey == "HUE")
                {
                    parameterData.resize(2);
                    parameterData[0] = (value->integerValue >> 8);
                    parameterData[1] = (value->integerValue & 0xFF);

                    if(GD::bl->debugLevel >= 6)
                        GD::out.printInfo("HUE Value: 0x" + BaseLib::HelperFunctions::getHexString(parameterData));
                }
                else
                {
                    parameterData.resize(1);
                    parameterData[0] = static_cast<int32_t>(value->floatValue * 255);

                    if(GD::bl->debugLevel >= 6)
                        GD::out.printInfo("SATURATION Value: 0x" + BaseLib::HelperFunctions::getHexString(parameterData));
                }

                if (parameter.rpcParameter && parameter.hasRoles())
                    parameter.rpcParameter->convertToPacket(value, parameter.mainRole(), parameterData);

                parameter.setBinaryData(parameterData);

                if(parameter.databaseId > 0) saveParameter(parameter.databaseId, parameterData);
                else saveParameter(0, ParameterGroup::Type::Enum::variables, channel, valueKey, parameterData);

                parameter.setLogicalData(value);

                AddValueForEvents(valueKeys, rpcValues, channel, valueKey, value);

                std::string address(_serialNumber + ":" + std::to_string(channel));

                raiseEvent(clientInfo->initInterfaceId, _peerID, channel, valueKeys[channel], rpcValues[channel]);
                raiseRPCEvent(clientInfo->initInterfaceId, _peerID, channel, address, valueKeys[channel], rpcValues[channel]);

                return PVariable(new Variable(VariableType::tVoid));
            }
        }

        if(rpcParameter->physical->operationType != IPhysical::OperationType::Enum::store && rpcParameter->physical->operationType != IPhysical::OperationType::Enum::command)
            return Variable::createError(-6, "Parameter is not settable.");
        else if(rpcParameter->setPackets.empty() && rpcParameter->eventPackets.empty() && rpcParameter->getPackets.empty())
            return Variable::createError(-6, "parameter is read only");

        std::vector<std::shared_ptr<Parameter::Packet>> setRequests; // the 'dynamic' ones
        std::vector<std::shared_ptr<Parameter::Packet>> setRequestsXml; // xml file ones

        std::vector<std::shared_ptr<Parameter::Packet>> getRequests; // allow setting here the 'get' values, too

        bool firstTime = true;
        std::vector<uint8_t> physicalValue;

        for(std::vector<std::shared_ptr<Parameter::Packet>>::iterator i = rpcParameter->setPackets.begin(); i != rpcParameter->setPackets.end(); ++i)
        {
            PacketsById::iterator packetIterator = _rpcDevice->packetsById.find((*i)->id);
            if(packetIterator == _rpcDevice->packetsById.end())
            {
                GD::out.printDebug("Debug: Could not find a packet for: " + (*i)->id);
                continue;
            }

            std::shared_ptr<ZWAVEDescPacket> p = std::dynamic_pointer_cast<ZWAVEDescPacket>(packetIterator->second);
            if (p)
            {
                if((*i)->conditionOperator != Parameter::Packet::ConditionOperator::none)
                {
                    int32_t intValue = value->integerValue;
                    if(parameter.rpcParameter->logical->type == BaseLib::DeviceDescription::ILogical::Type::Enum::tBoolean)
                        intValue = value->booleanValue;

                    if(!(*i)->checkCondition(intValue))
                        continue;
                }

                setRequests.push_back(*i);
            }
            else if (BaseLib::DeviceDescription::Packet::Direction::toCentral != packetIterator->second->direction) // ignore packets that are marked as incoming, those cannot be 'set' packets
            {
                if (firstTime)
                {
                    rpcParameter->convertToPacket(value, parameter.mainRole(), physicalValue);
                    firstTime = false;
                }
                if((*i)->conditionOperator != Parameter::Packet::ConditionOperator::none)
                {
                    int32_t intValue = 0;
                    _bl->hf.memcpyBigEndian(intValue, physicalValue);
                    if(!(*i)->checkCondition(intValue))
                        continue;
                }
                setRequestsXml.push_back(*i);
            }
        }

        // allow sending event packets, too
        for(std::vector<std::shared_ptr<Parameter::Packet>>::iterator i = rpcParameter->eventPackets.begin(); i != rpcParameter->eventPackets.end(); ++i)
        {
            PacketsById::iterator packetIterator = _rpcDevice->packetsById.find((*i)->id);
            if(packetIterator == _rpcDevice->packetsById.end())
            {
                GD::out.printError("Error: Get/event packet with ID \"" + (*i)->id + "\" not found.");
                continue;
            }

            std::shared_ptr<ZWAVEDescPacket> p = std::dynamic_pointer_cast<ZWAVEDescPacket>(packetIterator->second);
            if (p)
            {
                if((*i)->conditionOperator != Parameter::Packet::ConditionOperator::none)
                {
                    int32_t intValue = value->integerValue;
                    if(parameter.rpcParameter->logical->type == BaseLib::DeviceDescription::ILogical::Type::Enum::tBoolean)
                        intValue = value->booleanValue;
                    if(!(*i)->checkCondition(intValue))
                        continue;
                }

                if (setRequests.empty())
                    setRequests.push_back(*i);
            }
            else if (BaseLib::DeviceDescription::Packet::Direction::toCentral != packetIterator->second->direction) // ignore packets that are marked as incoming, those cannot be 'set' packets
            {
                if (firstTime)
                {
                    rpcParameter->convertToPacket(value, parameter.mainRole(), physicalValue);
                    firstTime = false;
                }
                if((*i)->conditionOperator != Parameter::Packet::ConditionOperator::none)
                {
                    int32_t intValue = 0;
                    _bl->hf.memcpyBigEndian(intValue, physicalValue);
                    if(!(*i)->checkCondition(intValue))
                        continue;
                }
                setRequestsXml.push_back(*i);
            }
        }


        for(std::vector<std::shared_ptr<Parameter::Packet>>::iterator i = rpcParameter->getPackets.begin(); i != rpcParameter->getPackets.end(); ++i)
        {
            PacketsById::iterator packetIterator = _rpcDevice->packetsById.find((*i)->id);
            if(packetIterator == _rpcDevice->packetsById.end())
            {
                GD::out.printError("Error: Get packet with ID \"" + (*i)->id + "\" not found.");
                continue;
            }

            std::shared_ptr<ZWAVEDescPacket> p = std::dynamic_pointer_cast<ZWAVEDescPacket>(packetIterator->second);
            if (p)
            {
                if((*i)->conditionOperator != Parameter::Packet::ConditionOperator::none)
                {
                    int32_t intValue = value->integerValue;
                    if(parameter.rpcParameter->logical->type == BaseLib::DeviceDescription::ILogical::Type::Enum::tBoolean)
                        intValue = value->booleanValue;
                    if(!(*i)->checkCondition(intValue))
                        continue;
                }

                if (getRequests.empty())
                    getRequests.push_back(*i);
            }
        }



        if(setRequests.empty() && setRequestsXml.empty() && getRequests.empty() && rpcParameter->physical->operationType == IPhysical::OperationType::Enum::store)
        {
            parameter.setLogicalData(value);
            parameter.lock();
            try
            {
                rpcParameter->convertToPacket(value, parameter.mainRole(), parameter.getBinaryDataReference());
            }
            catch(...) {}
            parameter.unlock();

            std::vector<uint8_t> data = parameter.getBinaryData();
            if(parameter.databaseId > 0)
                saveParameter(parameter.databaseId, data);
            else
                saveParameter(0, isConfig ? ParameterGroup::Type::Enum::config : ParameterGroup::Type::Enum::variables, channel, valueKey, data);

            if(valueKeys[channel] && !valueKeys[channel]->empty())
            {
                std::string address(_serialNumber + ":" + std::to_string(channel));
                raiseEvent(clientInfo->initInterfaceId, _peerID, channel, valueKeys[channel], rpcValues[channel]);
                raiseRPCEvent(clientInfo->initInterfaceId, _peerID, channel, address, valueKeys[channel], rpcValues[channel]);
            }
            return std::make_shared<Variable>(VariableType::tVoid);
        }


        if(setRequests.empty() && setRequestsXml.empty() && getRequests.empty())
            return Variable::createError(-6, "No frame was found for parameter " + valueKey);
        else if (setRequests.size() > 1)
            return Variable::createError(-6, "More than one frame was found for parameter " + valueKey);

        bool packetSent = false;
        bool receivedAck = false;

        // from here, deal with xml device defined packets

        if (!setRequestsXml.empty())
        {
            uint32_t addr;
            unsigned int port;
            uint8_t epid;
            GetPeerAddrAndPort(addr, port, epid);

            parameter.setLogicalData(value);

            // only if there is a role set on it
            if (parameter.rpcParameter && parameter.hasRoles())
                parameter.rpcParameter->convertToPacket(value, parameter.mainRole(), physicalValue);

            parameter.setBinaryData(physicalValue);

            if(parameter.databaseId > 0)
                saveParameter(parameter.databaseId, physicalValue);
            else
                saveParameter(0, isConfig ? ParameterGroup::Type::Enum::config : ParameterGroup::Type::Enum::variables, channel, valueKey, physicalValue);
            if(_bl->debugLevel > 4)
                GD::out.printDebug("Debug: " + valueKey + " of peer " + std::to_string(_peerID) + " with serial number " + _serialNumber + ":" + std::to_string(channel) + " was set to " + BaseLib::HelperFunctions::getHexString(physicalValue) + ".");

            if(rpcParameter->physical->operationType == IPhysical::OperationType::Enum::store)
            {
                if(valueKeys[channel] && !valueKeys[channel]->empty())
                {
                    std::string address(_serialNumber + ":" + std::to_string(channel));
                    raiseEvent(clientInfo->initInterfaceId, _peerID, channel, valueKeys[channel], rpcValues[channel]);
                    raiseRPCEvent(clientInfo->initInterfaceId, _peerID, channel, address, valueKeys[channel], rpcValues[channel]);
                }
                return PVariable(new Variable(VariableType::tVoid));
            }


            for(std::shared_ptr<Parameter::Packet> setRequest : setRequestsXml)
            {
                PacketsById::iterator packetIterator = _rpcDevice->packetsById.find(setRequest->id);
                if(packetIterator == _rpcDevice->packetsById.end())
                    return Variable::createError(-6, "No frame was found for parameter " + valueKey);
                PPacket frame = packetIterator->second;

                if(frame->subtype == -1)
                    frame->subtype = 1;

                std::vector<uint8_t> data;
                data.reserve(3);

                data.push_back(frame->type >> 8);
                data.push_back(frame->type & 0xff);

                PZWavePacket packet = std::make_shared<ZWavePacket>(data);

                packet->setSenderAddress(_physicalInterface->getAddress());
                packet->setDestinationAddress(addr);
                packet->port = port;
                packet->endPoint = epid;
                packet->expectsResponse = false;
                packet->packetID = setRequest->id;

                for(BinaryPayloads::iterator i = frame->binaryPayloads.begin(); i != frame->binaryPayloads.end(); ++i)
                {
                    if((*i)->constValueInteger > -1)
                    {
                        std::vector<uint8_t> dataBin;
                        _bl->hf.memcpyBigEndian(dataBin, (*i)->constValueInteger);
                        packet->setBitPosition((*i)->bitIndex, (*i)->bitSize, dataBin);
                        GD::out.printInfo("Set bit index: " + std::to_string((*i)->bitIndex) + " bit size: " + std::to_string((*i)->bitSize) + " data: " + BaseLib::HelperFunctions::getHexString(dataBin));
                        continue;
                    }
                    //We can't just search for param, because it is ambiguous
                    if((*i)->parameterId == rpcParameter->physical->groupId)
                    {
                        std::vector<uint8_t> dataBin = parameter.getBinaryData();
                        packet->setBitPosition((*i)->bitIndex, (*i)->bitSize, dataBin);
                        GD::out.printInfo("Set bit index: " + std::to_string((*i)->bitIndex) + " bit size: " + std::to_string((*i)->bitSize) + " data: " + BaseLib::HelperFunctions::getHexString(dataBin));
                    }
                    //Search for all other parameters
                    else
                    {
                        bool paramFound = false;
                        for(std::unordered_map<std::string, BaseLib::Systems::RpcConfigurationParameter>::iterator j = valuesCentral[channel].begin(); j != valuesCentral[channel].end(); ++j)
                        {
                            //Only compare id. Till now looking for value_id was not necessary.
                            if((*i)->parameterId == j->second.rpcParameter->physical->groupId)
                            {
                                std::vector<uint8_t> dataBin = j->second.getBinaryData();
                                packet->setBitPosition((*i)->bitIndex, (*i)->bitSize, dataBin);
                                GD::out.printInfo("Set bit index: " + std::to_string((*i)->bitIndex) + " bit size: " + std::to_string((*i)->bitSize) + " data: " + BaseLib::HelperFunctions::getHexString(dataBin));
                                paramFound = true;
                                break;
                            }
                        }
                        if(!paramFound)
                            GD::out.printError("Error constructing packet. param \"" + (*i)->parameterId + "\" not found. Peer: " + std::to_string(_peerID) + " Serial number: " + _serialNumber + " Frame: " + frame->id);
                    }
                }

                GD::out.printInfo("Info: Set packet is: " + BaseLib::HelperFunctions::getHexString(packet->payload()));

                // packet was generated from a setValue for a static parameter, parse the packet to sync the static ones that might be affected
                ParsePacketDynamic(packet, valueKeys, rpcValues, false);

                // TODO: what to do if the values are reset afterwards????

                if(!setRequest->autoReset.empty())
                {
                    for(std::vector<std::string>::iterator j = setRequest->autoReset.begin(); j != setRequest->autoReset.end(); ++j)
                    {
                        std::unordered_map<std::string, BaseLib::Systems::RpcConfigurationParameter>::iterator resetParameterIterator = channelIterator->second.find(*j);
                        if(resetParameterIterator == channelIterator->second.end())
                            continue;
                        PVariable logicalDefaultValue = resetParameterIterator->second.rpcParameter->logical->getDefaultValue();
                        std::vector<uint8_t> defaultValue;
                        resetParameterIterator->second.rpcParameter->convertToPacket(logicalDefaultValue, resetParameterIterator->second.mainRole(), defaultValue);
                        if(!resetParameterIterator->second.equals(defaultValue))
                        {
                            resetParameterIterator->second.setBinaryData(defaultValue);
                            if(resetParameterIterator->second.databaseId > 0)
                                saveParameter(resetParameterIterator->second.databaseId, defaultValue);
                            else
                                saveParameter(0, ParameterGroup::Type::Enum::variables, channel, *j, defaultValue);
                            GD::out.printInfo( "Info: Parameter \"" + *j + "\" was reset to " + BaseLib::HelperFunctions::getHexString(defaultValue) + ". Peer: " + std::to_string(_peerID) + " Serial number: " + _serialNumber + " Frame: " + frame->id);

                            if(rpcParameter->readable)
                                AddValueForEvents(valueKeys, rpcValues, channel, *j, logicalDefaultValue);
                        }
                    }
                }

                if (sendPackets)
                {
                    if(GD::bl->debugLevel >= 4)
                        GD::out.printInfo( "Info: SetValue sending packet...");

                    _physicalInterface->sendPacket(packet, wakeupDev);

                    if(setRequest->delay > 0)
                        std::this_thread::sleep_for(std::chrono::milliseconds(setRequest->delay));

                    if (wait && !wakeupDev)
                        WaitForPacket(packet, packetSent, receivedAck);
                }
            }
        }


        // From here, deal with 'dynamic' packets

        // !!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!
        // this must be done in a reverse way as when receiving a packet

        if (!setRequests.empty() || !getRequests.empty())
        {
            std::shared_ptr<Parameter::Packet> setRequest = setRequests.empty() ? getRequests[0] : setRequests[0];

            PacketsById::iterator packetIterator = _rpcDevice->packetsById.find(setRequest->id);
            if(packetIterator == _rpcDevice->packetsById.end())
                return Variable::createError(-6, "No frame was found for parameter " + valueKey);
            PPacket frame = packetIterator->second;

            uint8_t theclass = frame->type >> 8;

            std::shared_ptr<ZWAVEXml::ZWAVECmdClasses> encoder = GD::family->_commandClasses;

            const ZWAVEXml::ZWAVECmdClass* pclass = encoder->GetClass(theclass, frame->subtype);
            bool decoded = false;

            const ZWAVEXml::ZWAVECmd* pcmd = nullptr;

            if (pclass)
            {
                if(_bl->debugLevel >= 6)
                    GD::out.printInfo("Info: SetValue: ZWAVE class found: " + pclass->name + ", for parameter: " + valueKey);

                uint8_t thecommand = frame->type & 0xff;
                auto cmdit = pclass->cmdKeyMap.find(thecommand);
                if (cmdit != pclass->cmdKeyMap.end() && cmdit->second && (cmdit->second->IsSet() || cmdit->second->IsGet() || cmdit->second->IsNotification()))
                {
                    pcmd = cmdit->second;

                    if(_bl->debugLevel >= 6)
                        GD::out.printInfo("Info: SetValue: ZWAVE command found: " + pcmd->name + ", for parameter: " + valueKey);

                    uint8_t paramkey = rpcParameter->physical->startIndex;

                    // there is a better way, the startIndex can be wrong in the cases of merged parameters from get/set/report commands:
                    if (0 != channel)
                    {
                        std::shared_ptr<ZWAVEParameter> param = std::dynamic_pointer_cast<ZWAVEParameter>(rpcParameter);

                        if (param && param->m_param)
                        {
                            for (unsigned int i = 0; i < pcmd->parameters.size(); ++i)
                                if (pcmd->parameters[i].name == param->m_param->name)
                                {
                                    paramkey = pcmd->parameters[i].key;
                                    break;
                                }
                        }
                        else if(_bl->debugLevel >= 6 && (cmdit->second->IsSet() || cmdit->second->IsGet()))
                            GD::out.printInfo("Info: SetValue: Odd, could not find the zwave item key that corresponds to the parameter " + valueKey + ", reason: " + (param ? "pointer not set" : "conversion issue"));
                    }

                    auto paramit = pcmd->paramsKeyMap.find(paramkey);
                    if (paramit != pcmd->paramsKeyMap.end())
                    {
                        const ZWAVEXml::ZWAVECmdParam* zwaveparam = paramit->second;
                        PVariable pairValue;
                        std::string pairKey;
                        bool valueChanged = false;

// ********************************************************* double setting, use already set size/precision (or set a default one if not set) **************************************************************************************

                        const int sz = zwaveparam->GetTypeStaticSize();
                        int Size = 0 == sz ? 2 : sz;
                        int Precision = 2;

                        if (_bl->debugLevel >= 4 && zwaveparam->precisionSizeScaleParam && !(BaseLib::VariableType::tFloat == value->type || BaseLib::VariableType::tInteger == value->type || BaseLib::VariableType::tInteger64 == value->type))
                            GD::out.printInfo("Info: SetValue: Trying to set a value that is not double or integer for a paired value");

                        if (zwaveparam->precisionSizeScaleParam && (BaseLib::VariableType::tFloat == value->type || BaseLib::VariableType::tInteger == value->type || BaseLib::VariableType::tInteger64 == value->type))
                        {

                            // we use the double value here, ensure it's properly set
                            if (BaseLib::VariableType::tInteger == value->type)
                            {
                                value->type = BaseLib::VariableType::tFloat;
                                value->floatValue = value->integerValue;
                            }
                            else if (BaseLib::VariableType::tInteger64 == value->type)
                            {
                                value->type = BaseLib::VariableType::tFloat;
                                value->floatValue = value->integerValue64;
                            }

                            if(_bl->debugLevel >= 4)
                                GD::out.printInfo("Info: Setting value: " + std::to_string(value->floatValue));

                            // now get them

                            // first, locate the 'precisionSizeParam' parameter, too
                            // for now, simply use getValue

                            // use the valueKey to make the name for the size/param
                            pairKey = ZWAVEDevicesDescription::GetBaseHomegearName(valueKey) + "." + ZWAVEXml::ZWAVECmdClasses::TransformNameToHomegear(zwaveparam->precisionSizeScaleParam->name);

                            if(_bl->debugLevel >= 4)
                                GD::out.printInfo("Info: Retrieving value for paired parameter: " + pairKey);

                            pairValue = getValue(clientInfo, channel, pairKey, false, false);

                            // there are two cases:
                            if (pairValue && BaseLib::VariableType::tStruct == pairValue->type)
                            {
                                // 1
                                // size and precision values already set (in some parameter before this one), use the set ones
                                // perhaps adjust and also modify the Size if bigger size is needed than already set
                                bool foundPrecisionValue = false;
                                bool foundSizeValue = false;
                                int neededSize = 0 == sz ? ZWAVECmdParamValue::GetNeededSize(value->floatValue, Precision) : sz;

                                for (auto val : *(pairValue->structValue))
                                {
                                    if (ZWAVEParameter::IsPrecisionName(val.first))
                                    {
                                        Precision = val.second->integerValue;
                                        foundPrecisionValue = true;

                                        if(_bl->debugLevel >= 4)
                                            GD::out.printInfo("Info: Precision: " + std::to_string(Precision));

                                        if (zwaveparam->GetTypeStaticSize() > 0)
                                        {
                                            foundSizeValue = true; // also mark it as found, because it is known
                                            break;
                                        }
                                    }
                                    else if (ZWAVEParameter::IsSizeName(val.first))
                                    {
                                        Size = val.second->integerValue;
                                        if(_bl->debugLevel >= 4)
                                            GD::out.printInfo("Info: Size: " + std::to_string(Size));

                                        if (neededSize > Size)
                                        {
                                            Size = neededSize;
                                            val.second->integerValue = Size;
                                            valueChanged = true;
                                            if(_bl->debugLevel >= 4)
                                                GD::out.printInfo("Info: Adjusted Size: " + std::to_string(Size));
                                        }
                                        foundSizeValue = true;
                                    }
                                }

                                if (!foundPrecisionValue || !foundSizeValue) // despite having the structure set, one of the needed members was not set, so insert the default value
                                {
                                    if(_bl->debugLevel >= 4)
                                        GD::out.printInfo("Info: Could not find either the precision or size member (or both)");

                                    for (const auto& structpar : zwaveparam->precisionSizeScaleParam->parameters)
                                    {
                                        std::string structparname = ZWAVEXml::ZWAVECmdClasses::TransformNameToHomegear(structpar.name);

                                        if (!foundPrecisionValue && ZWAVEParameter::IsPrecisionName(structparname))
                                            pairValue->structValue->insert(std::make_pair(ZWAVEXml::ZWAVECmdClasses::TransformNameToHomegear(structparname), std::make_shared<BaseLib::Variable>(Precision)));
                                        else if (!foundSizeValue && ZWAVEParameter::IsSizeName(structparname))
                                            pairValue->structValue->insert(std::make_pair(ZWAVEXml::ZWAVECmdClasses::TransformNameToHomegear(structparname), std::make_shared<BaseLib::Variable>(Size)));
                                    }
                                    valueChanged = true;
                                }
                            }
                            else
                            {
                                // 2
                                // values not set
                                // use 2 for precision, get the needed size
                                // also set them into the parameter
                                if(_bl->debugLevel >= 4)
                                    GD::out.printInfo("Could not find size/precision parameter value, setting some default values");

                                // try to obtain the needed size only if the float parameter has a variable size
                                Size = 0 == sz ? ZWAVECmdParamValue::GetNeededSize(value->floatValue, Precision) : sz;

                                BaseLib::PStruct pstructure = std::make_shared<BaseLib::Struct>();

                                for (const auto& structpar : zwaveparam->precisionSizeScaleParam->parameters)
                                {
                                    std::string structparname = ZWAVEXml::ZWAVECmdClasses::TransformNameToHomegear(structpar.name);

                                    if (ZWAVEParameter::IsPrecisionName(structparname))
                                    {
                                        pstructure->insert(std::make_pair(ZWAVEXml::ZWAVECmdClasses::TransformNameToHomegear(structparname), std::make_shared<BaseLib::Variable>(Precision)));
                                        if (zwaveparam->GetTypeStaticSize())
                                            break; // bail out, the size is fixed
                                    }
                                    else if (ZWAVEParameter::IsSizeName(structparname))
                                        pstructure->insert(std::make_pair(ZWAVEXml::ZWAVECmdClasses::TransformNameToHomegear(structparname), std::make_shared<BaseLib::Variable>(Size)));
                                }

                                pairValue = std::make_shared<BaseLib::Variable>(pstructure);
                            }

                            // save the possibly modified structure back
                            if (valueChanged)
                            {
                                setValue(clientInfo, channel, pairKey, pairValue, false, false);
                                valueChanged = false;
                            }
                        }

// ************************************************** size/precision setting, the stored double needs adjustment to fit the new setting *****************************************************************

                        else if (zwaveparam->doubleParam)
                        {
                            // it's the size + precision parameter
                            // change it but also adjust the corresponding double according with the change

                            // if the size/precision parameter value will not be actually changed, no need to adjust the double value format, it stays the same
                            auto precisionValue = getValue(clientInfo, channel, valueKey, false, false);
                            if (*precisionValue != *value)
                            {
                                // use the valueKey to make the name for the double value
                                pairKey = ZWAVEDevicesDescription::GetBaseHomegearName(valueKey) + "." + ZWAVEXml::ZWAVECmdClasses::TransformNameToHomegear(zwaveparam->doubleParam->name);
                                pairValue = getValue(clientInfo, channel, pairKey, false, false);

                                // only if the double value was already set
                                if (BaseLib::VariableType::tFloat == pairValue->type)
                                    valueChanged = true;
                            }
                        }

// ********************************************************************************************************************************************************************************************************

                        if (BaseLib::VariableType::tInteger == savedType && zwaveparam && 1 == ZWAVEXml::ZWAVECmdParam::GetTypeStaticSize(zwaveparam->type))
                        {
                            value->type = BaseLib::VariableType::tInteger; // probably can be handled as is
                        }

                        parameter.setLogicalData(value);

                        parameter.lock();
                        try
                        {
                            if(_bl->debugLevel >= 6)
                                GD::out.printInfo("Info: SetValue: Trying to set binary data for: " + valueKey);

                            parameter.getBinaryDataReference().clear();
                            decoded = ZWAVECmdParamValue::SetDataFromVariable(zwaveparam, value, parameter.getBinaryDataReference(), Precision, Size);
                            if(_bl->debugLevel >= 6)
                            {
                                if (decoded)
                                    GD::out.printInfo("Info: SetValue: Decoded value for: " + valueKey + " set to value: " + BaseLib::HelperFunctions::getHexString(parameter.getBinaryDataReference()));
                                else
                                    GD::out.printInfo("Info: SetValue: Failed to decode: " + valueKey);
                            }
                        }
                        catch(const std::exception& ex)
                        {
                            if(_bl->debugLevel >= 6)
                                GD::out.printInfo("Info: SetValue: Failed to decode: " + valueKey + " an exception was thrown: " + ex.what());
                        }
                        parameter.unlock();

                        // Take care of sub-parameters

                        std::shared_ptr<ZWAVEParameter> zparam = std::dynamic_pointer_cast<ZWAVEParameter>(parameter.rpcParameter);
                        if (zparam && zparam->m_param)
                        {
                            // check to see if it's either a sub-parameter or it has sub-parameters to be also set
                            if (zparam->parentParameter && zparam->parentParameter->m_param)
                            {
                                //it's a subparam, deal with it
                                //*************************************************************************************************************************************************************************************************

                                std::unordered_map<std::string, BaseLib::Systems::RpcConfigurationParameter>::iterator pit = channelIterator->second.find(zparam->parentParameter->id);

                                if (pit != channelIterator->second.end() && (value->type == BaseLib::VariableType::tBoolean || value->type == BaseLib::VariableType::tInteger || value->type == BaseLib::VariableType::tInteger64) && ZWAVEXml::ZWAVECmdParam::Type::STRUCT_BYTE == zparam->parentParameter->m_param->type)
                                {
                                    int val = value->type == BaseLib::VariableType::tInteger ? value->integerValue : (value->type == BaseLib::VariableType::tBoolean ? (true == value->booleanValue ? 0x1 : 0x0) : int(value->integerValue64));

                                    val <<= zparam->m_param->shifter;
                                    val &= zparam->m_param->mask;

                                    auto& parentparam = pit->second;

                                    auto variable = parentparam.getLogicalData();
                                    if (variable && variable->type == BaseLib::VariableType::tInteger)
                                    {
                                        if(_bl->debugLevel >= 6)
                                            GD::out.printInfo("Info: SetValue: Trying to set logical value for: " + parentparam.rpcParameter->id);

                                        variable->integerValue = (variable->integerValue & ~zparam->m_param->mask) | val;
                                        parentparam.setLogicalData(variable);

                                        AddValueForEvents(valueKeys, rpcValues, channel, zparam->parentParameter->id, variable);

                                    }
                                    else if (!variable)
                                    {
                                        if(_bl->debugLevel >= 6)
                                            GD::out.printInfo("Info: SetValue: Trying to set fresh logical value for: " + parentparam.rpcParameter->id);

                                        BaseLib::PVariable valparent = std::make_shared<BaseLib::Variable>(val);
                                        parentparam.setLogicalData(valparent);

                                        AddValueForEvents(valueKeys, rpcValues, channel, zparam->parentParameter->id, valparent);
                                    }
                                    else
                                        GD::out.printDebug("STRUCT_BYTE variable is not integer: " + valueKey);

                                    parentparam.lock();
                                    try
                                    {
                                        if(_bl->debugLevel >= 6)
                                            GD::out.printInfo("Info: SetValue: Trying to set binary data for: " + valueKey);

                                        if (parentparam.getBinaryDataReference().empty())
                                            parentparam.getBinaryDataReference().push_back(uint8_t(val));
                                        else
                                            parentparam.getBinaryDataReference()[0] = (parentparam.getBinaryDataReference()[0] & ~zparam->m_param->mask) | val;

                                        if(_bl->debugLevel >= 6)
                                        {
                                            if (decoded)
                                                GD::out.printInfo("Info: SetValue: Decoded value for: " + valueKey + " set to value: " + BaseLib::HelperFunctions::getHexString(parentparam.getBinaryDataReference()));
                                            else
                                                GD::out.printInfo("Info: SetValue: Failed to decode: " + valueKey);
                                        }
                                    }
                                    catch(const std::exception& ex)
                                    {
                                        if(_bl->debugLevel >= 6)
                                            GD::out.printInfo("Info: SetValue: Failed to decode: " + valueKey + " an exception was thrown: " + ex.what());
                                    }

                                    // only if there is a role set on it
                                    if (parentparam.rpcParameter && parentparam.hasRoles())
                                        parentparam.rpcParameter->convertToPacket(parentparam.getLogicalData(), parentparam.mainRole(), parentparam.getBinaryDataReference());

                                    parentparam.unlock();

                                    std::vector<uint8_t> data = parentparam.getBinaryData();

                                    if(parentparam.databaseId > 0)
                                        saveParameter(parentparam.databaseId, data);
                                    else
                                        saveParameter(0, isConfig ? ParameterGroup::Type::Enum::config : ParameterGroup::Type::Enum::variables, channel, parentparam.rpcParameter->id, data);
                                }
                                else
                                {
                                    if (pit == channelIterator->second.end())
                                        GD::out.printDebug("Couldn't find parent parameter for: " + valueKey);
                                    else
                                        GD::out.printDebug("Unsupported type for: " + valueKey);
                                }
                                //*************************************************************************************************************************************************************************************************
                            }
                            else if (zparam->m_param->HasSubparams())
                            {
                                if (ZWAVEXml::ZWAVECmdParam::Type::STRUCT_BYTE == zparam->m_param->type)
                                {
                                    const uint8_t val = value->type == BaseLib::VariableType::tInteger ? uint8_t(value->integerValue) : (value->type == BaseLib::VariableType::tBoolean ? uint8_t(true == value->booleanValue ? 0x1 : 0x0) : uint8_t(value->integerValue64));

                                    for (auto &prm : zparam->m_param->parameters) // parameters are 'bit params': either bit 'fields', bit flags, or field 'enums'
                                    {
                                        if (prm.name == "Res"|| prm.name.substr(0, 8) == "Reserved")
                                            continue;

                                        const std::string subValueKey = valueKey + "__" + ZWAVEXml::ZWAVECmdClasses::TransformNameToHomegear(prm.name);

                                        auto subParameterIterator = channelIterator->second.find(subValueKey);
                                        if (subParameterIterator != channelIterator->second.end())
                                        {
                                            // now set the value
                                            const uint8_t ev = (val & prm.mask) >> prm.shifter;
                                            BaseLib::PVariable subval = std::make_shared<BaseLib::Variable>(ev);
                                            subParameterIterator->second.setLogicalData(subval);

                                            AddValueForEvents(valueKeys, rpcValues, channel, subValueKey, subval);

                                            std::vector<uint8_t> subvalb(1, ev);

                                            // only if there is a role set on it
                                            if (subParameterIterator->second.rpcParameter && subParameterIterator->second.hasRoles())
                                                subParameterIterator->second.rpcParameter->convertToPacket(subval, subParameterIterator->second.mainRole(), subvalb);

                                            subParameterIterator->second.setBinaryData(subvalb);

                                            if(_bl->debugLevel >= 4)
                                            {
                                                std::vector<uint8_t> data = subParameterIterator->second.getBinaryData();
                                                GD::out.printInfo("Info: setValue: Setting value for " + subValueKey + " of peer " + std::to_string(_peerID) + " with serial number " + _serialNumber + ":" + std::to_string(channel)
                                                                  + " to value: " + BaseLib::HelperFunctions::getHexString(data));
                                            }

                                            if(subParameterIterator->second.databaseId > 0)
                                                saveParameter(subParameterIterator->second.databaseId, subvalb);
                                            else
                                                saveParameter(0, isConfig ? ParameterGroup::Type::Enum::config : ParameterGroup::Type::Enum::variables, channel, subValueKey, subvalb);
                                        }
                                    }
                                }
                            }
                        }

                        // if the size/precision changed, here the double value will be set back, using the new values for format
                        if (valueChanged)
                            setValue(clientInfo, channel, pairKey, pairValue, false, false);
                    }
                    else if(_bl->debugLevel >= 6)
                        GD::out.printInfo("Info: SetValue: Odd, could not find the zwave item that corresponds to the parameter " + valueKey + " key: " + std::to_string(int(paramkey)));
                }
                else if(_bl->debugLevel >= 6)
                    GD::out.printInfo("Info: SetValue: Odd, could not find the zwave command that contains the parameter " + valueKey);
            }
            else if(_bl->debugLevel >= 6)
                GD::out.printInfo("Info: SetValue: Odd, could not find the zwave class that contains the parameter " + valueKey);

            // should not resort to this, but here just in case for now
            if (!decoded)
            {
                // parameters that do not have a 'set' packet should not be converted like that
                if (!rpcParameter->setPackets.empty())
                    ConvertComplexValue(valueKey, value, savedType);

                parameter.lock();
                try
                {
                    rpcParameter->convertToPacket(value, parameter.mainRole(), parameter.getBinaryDataReference());
                    if(_bl->debugLevel >= 6)
                        GD::out.printInfo("Info: SetValue: Undecoded value for: " + valueKey + " set to value: " + BaseLib::HelperFunctions::getHexString(parameter.getBinaryDataReference()));
                }
                catch(...) {}
                parameter.unlock();
            }

            // !!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!

            std::vector<uint8_t> data = parameter.getBinaryData();

            if(parameter.databaseId > 0)
                saveParameter(parameter.databaseId, data);
            else
                saveParameter(0, isConfig ? ParameterGroup::Type::Enum::config : ParameterGroup::Type::Enum::variables, channel, valueKey, data);

            if(_bl->debugLevel >= 4)
                GD::out.printInfo("Info: SetValue: " + valueKey + " of peer " + std::to_string(_peerID) + " with serial number " + _serialNumber + ":" + std::to_string(channel) + " was set to 0x" + BaseLib::HelperFunctions::getHexString(data) + ".");

            uint32_t addr;
            unsigned int port;
            uint8_t epid;
            GetPeerAddrAndPort(addr, port, epid);

            for(std::shared_ptr<Parameter::Packet> setReq : setRequests)
            {
                packetIterator = _rpcDevice->packetsById.find(setReq->id);
                if(packetIterator == _rpcDevice->packetsById.end())
                    return Variable::createError(-6, "No frame was found for parameter " + valueKey);
                frame = packetIterator->second;

                if(frame->subtype == -1)
                    frame->subtype = 1;

                PZWavePacket packet = ConstructSetOrGetPacket(addr, port, epid, frame, channel, channelIterator, pcmd);

                // packet was generated from a setValue for a dynamic parameter, parse the packet to sync the static ones that might be affected
                ParsePacketStatic(packet, valueKeys, rpcValues, false);

                if (IPhysical::OperationType::Enum::command == rpcParameter->physical->operationType && sendPackets)
                {
                    if(GD::bl->debugLevel >= 4)
                        GD::out.printInfo( "Info: SetValue sending set packet...");

                    _physicalInterface->sendPacket(packet, wakeupDev);

                    if(setReq->delay > 0)
                        std::this_thread::sleep_for(std::chrono::milliseconds(setReq->delay));

                    if (wait && !wakeupDev)
                        WaitForPacket(packet, packetSent, receivedAck);
                }
            }

            // identical with above, but for 'get'

            for(std::shared_ptr<Parameter::Packet> getReq : getRequests)
            {
                packetIterator = _rpcDevice->packetsById.find(getReq->id);
                if(packetIterator == _rpcDevice->packetsById.end())
                    return Variable::createError(-6, "No frame was found for parameter " + valueKey);
                frame = packetIterator->second;

                if(frame->subtype == -1)
                    frame->subtype = 1;

                PZWavePacket packet = ConstructSetOrGetPacket(addr, port, epid, frame, channel, channelIterator, pcmd);

                // packet was generated from a setValue for a dynamic parameter, parse the packet to sync the static ones that might be affected
                ParsePacketStatic(packet, valueKeys, rpcValues, false);

                if (IPhysical::OperationType::Enum::command == rpcParameter->physical->operationType && sendPackets)
                {
                    if(GD::bl->debugLevel >= 4)
                        GD::out.printInfo( "Info: SetValue sending get packet...");

                    _physicalInterface->sendPacket(packet, wakeupDev);

                    if(getReq->delay > 0)
                        std::this_thread::sleep_for(std::chrono::milliseconds(getReq->delay));

                    if (wait && !wakeupDev)
                        WaitForPacket(packet, packetSent, receivedAck);
                }
            }

        } // end handling 'dynamic' set value


        if(!rpcValues.empty())
        {
            DealWithStaticSpecialParams(valueKeys, rpcValues);

            for(std::map<uint32_t, std::shared_ptr<std::vector<std::string>>>::iterator j = valueKeys.begin(); j != valueKeys.end(); ++j)
            {
                if(j->second->empty())
                    continue;

                std::string address(_serialNumber + ":" + std::to_string(channel));
                raiseEvent(clientInfo->initInterfaceId, _peerID, j->first, j->second, rpcValues.at(j->first));
                raiseRPCEvent(clientInfo->initInterfaceId, _peerID, j->first, address, j->second, rpcValues.at(j->first));
            }
        }

        if (wait && !wakeupDev && sendPackets && !receivedAck)
        {
            if (packetSent)
                return Variable::createError(-100, "No ACK answer from device.");
            else
                return Variable::createError(-100, "Packet was not sent yet, wait timeout.");
        }

        return std::make_shared<Variable>(VariableType::tVoid);
    }
    catch(const std::exception& ex)
    {
        GD::out.printEx(__FILE__, __LINE__, __PRETTY_FUNCTION__, ex.what());
    }

    return Variable::createError(-32500, "Unknown application error. See error log for more details.");
}


PVariable ZWavePeer::setValue(BaseLib::PRpcClientInfo clientInfo, uint32_t channel, std::string valueKey, PVariable value, bool wait)
{
    return setValue(clientInfo, channel, valueKey, value, wait, true);
}


void ZWavePeer::MakeAndEnqueueVersionRequestForClass(uint8_t cls, uint32_t addr, unsigned int port, uint8_t epid, bool wakeupDevice)
{
    ZWAVECommands::VersionCommandClassGet versionGet;
    versionGet.SetValue(cls);

    PZWavePacket packet = std::make_shared<ZWavePacket>(versionGet.GetEncoded());
    packet->setSenderAddress(_physicalInterface->getAddress());

    packet->setDestinationAddress(addr);
    packet->port = port;
    packet->endPoint = epid;

    packet->expectsResponse = true;

    if(GD::bl->debugLevel >= 4)
        GD::out.printInfo( "Info: Enqueing get version packet for class: " + BaseLib::HelperFunctions::getHexString(cls));

    _physicalInterface->enqueuePacket(packet, wakeupDevice);

    if(GD::bl->debugLevel >= 4)
        GD::out.printInfo( "Info: Enqueued get version packet for class: " + BaseLib::HelperFunctions::getHexString(cls));
}

void ZWavePeer::MakeAndEnqueueZWaveInfoPlusRequest(uint32_t addr, unsigned int port, uint8_t epid,  bool wakeupDevice)
{
    ZWAVECommands::ZWAVEPlusInfoGet infoGet;

    PZWavePacket packet = std::make_shared<ZWavePacket>(infoGet.GetEncoded());
    packet->setSenderAddress(_physicalInterface->getAddress());

    packet->setDestinationAddress(addr);
    packet->port = port;
    packet->endPoint = epid;

    packet->expectsResponse = true;

    if(GD::bl->debugLevel >= 4)
        GD::out.printInfo( "Info: Enqueing zwave info get packet");

    _physicalInterface->enqueuePacket(packet, wakeupDevice);

    if(GD::bl->debugLevel >= 4)
        GD::out.printInfo( "Info: Enqueued zwave plus info get packet");
}


void ZWavePeer::MakeAndEnqueueVersionGetRequest(uint32_t addr, unsigned int port, uint8_t epid, bool wakeupDevice)
{
    ZWAVECommands::VersionGet versionGet;

    PZWavePacket packet = std::make_shared<ZWavePacket>(versionGet.GetEncoded());
    packet->setSenderAddress(_physicalInterface->getAddress());

    packet->setDestinationAddress(addr);
    packet->port = port;
    packet->endPoint = epid;

    packet->expectsResponse = true;

    if(GD::bl->debugLevel >= 4)
        GD::out.printInfo( "Info: Enqueing version get packet");

    _physicalInterface->enqueuePacket(packet, wakeupDevice);

    if(GD::bl->debugLevel >= 4)
        GD::out.printInfo( "Info: Enqueued version get packet");
}

void ZWavePeer::MakeAndEnqueueConfigSetRequest(uint32_t addr, unsigned int port, uint8_t epid, bool wakeupDevice, int index, int value, int sz)
{
    ZWAVECommands::ConfigurationSet configSet;
    configSet.SetParamNumber(index);
    configSet.SetValue(value);

    int minSize = 1;

    if (sz < 0)
    {
        if (value & 0xFFFF0000)
            minSize = 4;
        else if (value & 0xFF00)
            minSize = 2;
    }

    if(GD::bl->debugLevel >= 4)
        GD::out.printInfo( "Info: Enqueing zwave config set packet, config parameter no: " + std::to_string(index) + " value: " + std::to_string(value));

    if (sz < 0 || 4 == sz)
    {
        configSet.SetType(ZWAVECommands::ConfigurationSet::SIZE32);

        PZWavePacket packet = std::make_shared<ZWavePacket>(configSet.GetEncoded());
        packet->setSenderAddress(_physicalInterface->getAddress());
        packet->setDestinationAddress(addr);
        packet->port = port;
        packet->endPoint = epid;

        packet->expectsResponse = false; // set packets do not expect a response back
        _physicalInterface->enqueuePacket(packet, wakeupDevice);
    }

    // try all variants, some devices refuse to set if the parameter is not set to what it wants
    if (minSize < 4 || 2 == sz)
    {
        configSet.SetType(ZWAVECommands::ConfigurationSet::SIZE16);

        PZWavePacket packet = std::make_shared<ZWavePacket>(configSet.GetEncoded());
        packet->setSenderAddress(_physicalInterface->getAddress());
        packet->setDestinationAddress(addr);
        packet->port = port;
        packet->endPoint = epid;

        packet->expectsResponse = false; // set packets do not expect a response back
        _physicalInterface->enqueuePacket(packet, wakeupDevice);
    }

    if (1 == minSize || 1 == sz)
    {
        configSet.SetType(ZWAVECommands::ConfigurationSet::SIZE8);

        PZWavePacket packet = std::make_shared<ZWavePacket>(configSet.GetEncoded());
        packet->setSenderAddress(_physicalInterface->getAddress());
        packet->setDestinationAddress(addr);
        packet->port = port;
        packet->endPoint = epid;

        packet->expectsResponse = false; // set packets do not expect a response back
        _physicalInterface->enqueuePacket(packet, wakeupDevice);
    }

    if(GD::bl->debugLevel >= 4)
        GD::out.printInfo( "Info: Enqueued zwave config set packet, config parameter no: " + std::to_string(index) + " value: " + std::to_string(value));
}


bool ZWavePeer::SendConfigSetPackets(bool wakeupDevice)
{
    if (!service.SupportsConfig())
        return false;

    try
    {
        const std::string xmlConfigFile = GD::bl->settings.deviceDescriptionPath() + std::to_string(ZWAVE_FAMILY_ID) + "/conf/conf-" + BaseLib::HelperFunctions::getHexString(int(service.manufacturerID)) + "-" + BaseLib::HelperFunctions::getHexString(int(service.productType)) + "-" + BaseLib::HelperFunctions::getHexString(int(service.productID)) + ".xml";

        if(GD::bl->debugLevel >= 6)
            GD::out.printInfo( "Info: Looking for a configuration file: " + xmlConfigFile);

        std::ifstream in(xmlConfigFile);
        if(!in.is_open())
            return false;

        if(GD::bl->debugLevel >= 6)
            GD::out.printInfo( "Info: Configuration file opened...");

        std::stringstream buffer;
        buffer << in.rdbuf();
        in.close();

        const std::string contents(buffer.str());

        // now parse it
        rapidxml::xml_document doc;    // character type defaults to char

        doc.parse<0>((char*)contents.data());    // 0 means default parse flags

        if(GD::bl->debugLevel >= 6)
            GD::out.printInfo( "Info: Configuration file parsed...");

        uint32_t addr = service.GetIpAddress();
        uint8_t epid = service.GetEndPointID();
        unsigned int port = service.addr.sin_port;

        for (rapidxml::xml_node *rnode = doc.first_node(); rnode; rnode = rnode->next_sibling())
        {
            if (rnode->type() != rapidxml::node_element)
                continue;

            std::string name = rnode->name();

            if (name == "config_values")
            {
                for (rapidxml::xml_node *node = rnode->first_node(); node; node = node->next_sibling())
                {
                    if (node->type() != rapidxml::node_element)
                        continue;

                    const std::string nodename = node->name();

                    if (nodename == "config_value")
                    {
                        int iv = -1;
                        int sz = -1;

                        for (rapidxml::xml_attribute *attr = node->first_attribute(); attr; attr = attr->next_attribute())
                        {
                            const std::string attrname = attr->name();
                            if (attrname == "index")
                            {
                                const std::string indvalue = attr->value();

                                iv = std::stoi(indvalue);
                            }
                            else if (attrname == "length" || attrname == "size")
                            {
                                const std::string szvalue = attr->value();

                                sz = std::stoi(szvalue);
                            }
                        }

                        if (iv >= 0)
                        {
                            const std::string value = node->value();
                            const int v = std::stoi(value);

                            MakeAndEnqueueConfigSetRequest(addr, port, epid, wakeupDevice, iv, v, sz);
                        }
                    }
                }
            }
        }

        // don't try to send from here, the service is locked!
        // at the stage this is done, a tryToSend will follow anyway, at least from get versions & send gets, but there are still other config packets to be sent...
    }
    catch(const std::exception& ex)
    {
        GD::out.printEx(__FILE__, __LINE__, __PRETTY_FUNCTION__, ex.what());
    }

    return true;
}

int ZWavePeer::SendConfigurationPackets(bool wakeupDevice)
{
    int cnt = 0;
    uint32_t addr = service.GetIpAddress();
    uint8_t epid = service.GetEndPointID();
    unsigned int port = service.addr.sin_port;

    std::vector<uint8_t> packetdata;

    // set to receive wakeup notifications
    if (wakeupDevice && 0 == epid)
    {
        ZWAVECommands::WakeUpIntervalSet wakeNotifyCmd;
        wakeNotifyCmd.SetNodeId(1);
        wakeNotifyCmd.SetSeconds(/*86400*/43200);
        packetdata = wakeNotifyCmd.GetEncoded();

        PZWavePacket packet = std::make_shared<ZWavePacket>(packetdata);
        packet->setDestinationAddress(addr);
        packet->port = port;
        packet->endPoint = epid;
        packet->expectsResponse = false;

        if(GD::bl->debugLevel >= 4)
            GD::out.printInfo( "Info: Enqueing wakeup interval set configuration packet");

        _physicalInterface->enqueuePacket(packet, true);
        ++cnt;
    }

    if (service.SupportsAssociation())
    {
        ZWAVECommands::AssociationSet assoccmd;

        packetdata = assoccmd.GetEncoded();

        PZWavePacket packet = std::make_shared<ZWavePacket>(packetdata);
        packet->setDestinationAddress(addr);
        packet->port = port;
        packet->endPoint = epid;
        packet->expectsResponse = false;

        if(GD::bl->debugLevel >= 4)
            GD::out.printInfo( "Info: Enqueing association set configuration packet");

        _physicalInterface->enqueuePacket(packet, wakeupDevice);
        ++cnt;
    }

    /*
    if (service.SupportsMulti())
    {
        ZWAVECommands::MultiChannelEndpointGet multiCmd;
        packetdata = multiCmd.GetEncoded();

        PZWavePacket packet = std::make_shared<ZWavePacket>(packetdata);
        packet->setDestinationAddress(addr);
        packet->port = port;
        packet->endPoint = epid;

        packet->expectsResponse = true;

        if(GD::bl->debugLevel >= 4) GD::out.printInfo( "Info: Enqueing multi channel endpoint get configuration packet");

        _physicalInterface->enqueuePacket(packet, wakeupDevice);
        ++cnt;
    }
    */

    if (service.SupportsMultiAssociation())
    {
        packetdata.resize(4);
        packetdata[0] = 0x8E; // class = multi channel association
        packetdata[1] = 0x01; // association set cmd
        packetdata[2] = 1; // group id = lifeline group
        packetdata[3] = 1; // node id

        PZWavePacket packet = std::make_shared<ZWavePacket>(packetdata);
        packet->setDestinationAddress(addr);
        packet->port = port;
        packet->endPoint = epid;
        packet->expectsResponse = false;

        if(GD::bl->debugLevel >= 4)
            GD::out.printInfo( "Info: Enqueing multi association configuration packet");

        _physicalInterface->enqueuePacket(packet, wakeupDevice);
        ++cnt;
    }

    return cnt;
}


//#define TEST_TRANSPORT_GETVER 1

// Test does not appear to work.
// I'll let the code here just in case there will be a test device that supports multi cmd, allowing this test
// For the test device, this generated a 'multi cmd' packet of 30 bytes
// S2 was used to encap it, so it ended up with something like 42 bytes ( + 2 class & cmd, + 2 seqnum & properties, + 8 signature)
// that is less than 45 bytes max threshold, so transport was not used
// the device did not reply back, though - that's probably because it does not support mult cmd (0x8f class)
// I checked, the test device reports in NIF the following classes 5E989F558673858E59725A8084307131706C7A - starts with zwave+, security S0, security S2, transport
// the S2 supported ones are 8673858E59725A8084307131707A basically all from above except those that cannot be securely encapsulated, and except the 0x6C 'supervision' class which is to be encapsulated nevertheless if security is supported

void ZWavePeer::SendAllGetVerPackets(bool wakeupDevice)
{
    try
    {
        if (_disposing)
            return;

#ifdef TEST_TRANSPORT_GETVER
        std::vector<std::vector<uint8_t>> packets;
#endif // TEST_TRANSPORT

        int cnt = 0;
        uint32_t addr = 0;
        uint8_t epid = 0;
        unsigned int port = 0;

        GetPeerAddrAndPort(addr, port, epid);

        if (!zwavePlusInfoSent.exchange(true))
        {
            {
                std::unique_lock<std::mutex> serviceLock(serviceMutex);

                if (!service.isSerial && !service.IsMainGateway())
                {
                    // try to configure the node
                    serviceLock.unlock();
                    cnt = SendConfigurationPackets(wakeupDevice);
                }
                else if (service.isSerial && wakeupDevice && 0 == epid)
                {
                    serviceLock.unlock();

                    // send wakeup interval again, just to be sure

                    ZWAVECommands::WakeUpIntervalSet wakeNotifyCmd;
                    wakeNotifyCmd.SetNodeId(1);
                    wakeNotifyCmd.SetSeconds(/*86400*/43200);

                    PZWavePacket packet = std::make_shared<ZWavePacket>(wakeNotifyCmd.GetEncoded());
                    packet->setDestinationAddress(addr);
                    packet->port = port;
                    packet->endPoint = epid;
                    packet->expectsResponse = false;

                    if(GD::bl->debugLevel >= 4)
                        GD::out.printInfo( "Info: Enqueing wakeup interval set configuration packet");

                    _physicalInterface->enqueuePacket(packet, true);

                    cnt = 1;
                }
            }

            if (0 == epid)
            {
                bool supportsZWavePlus = false;

                {
                    std::lock_guard<std::mutex> serviceLock(serviceMutex);
                    if (service.SupportsZWAVEPlusInfo())
                        supportsZWavePlus = true;
                }

                if (supportsZWavePlus)
                {
                    // request zwave plus info
                    MakeAndEnqueueZWaveInfoPlusRequest(addr, port, epid, wakeupDevice);

                    _physicalInterface->tryToSend(addr, wakeupDevice);

                    return;
                }
                else
                    zwavePlusInfoReceived = true; // mark it as received, to not bother anymore
            }
            else
                zwavePlusInfoReceived = true; // mark it as received, to not bother anymore
        }
        else if (!zwavePlusInfoReceived)
            return;

        if (getVerPacketsSent.exchange(true))
            return;


        std::shared_ptr<ZWAVEXml::ZWAVECmdClasses> encoder = GD::family->_commandClasses;


        //if (0 == epid) // do not send 'get ver' to individual end points
        {
            std::unique_lock<std::mutex> serviceLock(serviceMutex);

            if(GD::bl->debugLevel >= 4)
                GD::out.printInfo( "Info: Sending get version packets...");

            for (unsigned int i = 2; i < service.info.size(); ++i)
            {
                uint8_t key = service.info[i];
                if (0xEF == key)
                    break; // do not care for control classes

                if (service.IsClassVersionRetrieved(key))
                    continue; // already retrieved

                // no need to send a 'get ver' packet if we have only one version in the xml file
                // also for some reason the gateway does not reply for the 0x85 class - COMMAND_CLASS_ASSOCIATION
                if (encoder->HasMoreVersions(key) && !(service.IsGateway() && 0x85 == key))
                {
                    if (ZWAVEXml::ZWAVECmdClasses::ShouldBeExposed(key)) // don't retrieve version for classes that are not exposed
                    {
#ifdef TEST_TRANSPORT_GETVER
                        ZWAVECommands::VersionCommandClassGet versionGet;
                        versionGet.SetValue(key);

                        packets.push_back(versionGet.GetEncoded());
#else

                        serviceLock.unlock();
                        MakeAndEnqueueVersionRequestForClass(key, addr, port, epid, wakeupDevice);
                        serviceLock.lock();

#endif // TEST_TRANSPORT

                        ++cnt;
                    }
                    else
                        service.SetVersionForClass(key, 1); // don't let it zero, though
                }
                else
                {
                    int thever = 1;

                    const ZWAVEXml::ZWAVECmdClass* theclass = encoder->GetClass(key);
                    if (theclass)
                        thever = theclass->version;

                    service.SetVersionForClass(key, thever);
                }

                if (!service.isSerial)
                    i += ZWAVEService::NumberOfFollowingParams(key);
            }

            // secure classes
            for (unsigned int i = 0; i < service.secureClasses.size(); ++i)
            {
                uint8_t key = service.secureClasses[i];
                if (0xEF == key)
                    break; // do not care for control classes

                if (service.SupportsCommandClassNonSecure(key))
                    continue; // this 'get ver' was already sent/set for the non secure class, do not send it again

                if (service.IsSecureClassVersionRetrieved(key))
                    continue; // already retrieved

                // no need to send a 'get ver' packet if we have only one version in the xml file
                // also for some reason the gateway does not reply for the 0x85 class - COMMAND_CLASS_ASSOCIATION
                if (encoder->HasMoreVersions(key) && !(service.IsGateway() && 0x85 == key))
                {
                    if (ZWAVEXml::ZWAVECmdClasses::ShouldBeExposed(key)) // don't retrieve version for classes that are not exposed
                    {
#ifdef TEST_TRANSPORT_GETVER
                        ZWAVECommands::VersionCommandClassGet versionGet;
                        versionGet.SetValue(key);

                        packets.push_back(versionGet.GetEncoded());
#else
                        serviceLock.unlock();
                        MakeAndEnqueueVersionRequestForClass(key, addr, port, epid, wakeupDevice);
                        serviceLock.lock();
#endif // TEST_TRANSPORT

                        ++cnt;
                    }
                    else
                        service.SetVersionForClass(key, 1); // don't let it zero, though
                }
                else
                {
                    int thever = 1;

                    const ZWAVEXml::ZWAVECmdClass* theclass = encoder->GetClass(key);
                    if (theclass)
                        thever = theclass->version;

                    service.SetVersionForClass(key, thever);
                }

                if (!service.isSerial)
                    i += ZWAVEService::NumberOfFollowingParams(key);
            }


            if (newlyAdded.exchange(false) && 0 == epid)
            {
                // sometimes sending a packet once does not set them
                SendConfigSetPackets(wakeupDevice);
                SendConfigSetPackets(wakeupDevice);
                //if (!wakeupDevice) SendConfigSetPackets(wakeupDevice); // three times for online devices, it takes longer but it's safer
                //++cnt;
            }
        }

        if (0 == cnt)
        {
            // no 'get ver' packets were sent, it means that all needed versions were already there - all supported classes have only one version in the xml file - unlikely, but it could happen
            getVerPacketsFinished = true;
            setServiceVariable("CONFIG_PENDING");

            SendAllGetPackets(wakeupDevice);
        }
        else
        {
#ifdef TEST_TRANSPORT_GETVER
            ZWAVECommands::MultiCmd multiCmd;

            multiCmd.SetPackets(packets);

            PZWavePacket packet = std::make_shared<ZWavePacket>(multiCmd.GetEncoded());
            packet->setSenderAddress(_physicalInterface->getAddress());

            packet->setDestinationAddress(addr);
            packet->port = port;
            packet->endPoint = epid;

            packet->expectsResponse = true;

            if(GD::bl->debugLevel >= 4)
                GD::out.printInfo( "Info: Enqueing get version multi cmd packet");

            _physicalInterface->enqueuePacket(packet, wakeupDevice);
#endif // TEST_TRANSPORT
            _physicalInterface->tryToSend(addr, wakeupDevice);
        }
    }
    catch(const std::exception& ex)
    {
        GD::out.printEx(__FILE__, __LINE__, __PRETTY_FUNCTION__, ex.what());
    }
}

void ZWavePeer::SendAllGetPackets(bool wakeupDevice)
{
    try
    {
        if (_disposing || isConfigPending())
            return;
        else if (getPacketsSent.exchange(true))
            return;

        // the first commands here should be those very important
        // like those for finding info about the service/peer - for example supported command class versions

        if(GD::bl->debugLevel >= 4)
            GD::out.printInfo( "Info: Sending get packets...");

        std::shared_ptr<HomegearDevice> rpcDevice = _rpcDevice; // copy it in case it is replaced while this thread executes

        uint32_t addr;
        unsigned int port;
        uint8_t epid;
        bool controller;
        GetPeerAddrAndPortAndCtrl(addr, port, epid, controller);

        bool hasGetsToSend = false;

        if (0 == epid) // send only to root device
        {
            MakeAndEnqueueVersionGetRequest(addr, port, 0, wakeupDevice);

            hasGetsToSend = true;
        }

        for(PacketsById::iterator packetIterator = rpcDevice->packetsById.begin(); packetIterator != rpcDevice->packetsById.end(); ++packetIterator)
        {
            PPacket frame = packetIterator->second;

            // ignore 'report' and 'set' packets ('set' packets do not have a response set if they have a corresponding 'report' packet)
            if (Packet::Direction::toCentral == frame->direction || -1 == frame->responseType)
                continue;

            uint8_t theclass = frame->type >> 8;
            uint8_t thecommand = frame->type & 0xff;

            if (ZWAVEXml::ZWAVECmdClasses::ShouldNotSendGet(theclass) ||
                    // some association classes and so on should not be queried - to some the gateway does not reply, to some will reply with some gets, trying to find more info
                    // I guess in the future some classes could be exposed from homegear, supporting some associations and others
                    ((0x20 == theclass || 0x85 == theclass || 0x59 == theclass || 0x5C == theclass) && controller) ||
                    (0x72 == theclass && 0x06 == thecommand) || (0x75 == theclass && 0x07 == thecommand) || (0x75 == theclass && 0x0A == thecommand))
                continue;

            std::shared_ptr<ZWAVEXml::ZWAVECmdClasses> encoder = GD::family->_commandClasses;

            const ZWAVEXml::ZWAVECmdClass* pclass = encoder->GetClass(theclass, frame->subtype);
            const ZWAVEXml::ZWAVECmd* pcmd = nullptr;

            if (pclass)
            {
                auto cmdit = pclass->cmdKeyMap.find(thecommand);
                if (cmdit != pclass->cmdKeyMap.end() && cmdit->second && cmdit->second->IsGet())
                {
                    pcmd = cmdit->second;
                }
            }

            if (!pclass || !pcmd)
                continue;

            bool isConfig = (ZWAVEXml::ZWAVECmdClasses::IsConfigClass(pclass->key) || pcmd->IsConfigCommand());

            // now deal with 'get' packets
            int channel = frame->channel;

            bool found = false;
            std::unordered_map<uint32_t, std::unordered_map<std::string, Systems::RpcConfigurationParameter>>::iterator channelIterator;

            if (isConfig)
            {
                channelIterator = configCentral.find(channel);
                if(channelIterator != configCentral.end())
                    found = true;
            }
            else
            {
                channelIterator = valuesCentral.find(channel);
                if(channelIterator != valuesCentral.end())
                    found = true;
            }

            if (!found)
            {
                if (isConfig)
                    GD::out.printDebug( "Channel not found for existing config frame");
                else
                    GD::out.printDebug( "Channel not found for existing values frame");
                continue;
            }

            if(frame->subtype == -1)
                frame->subtype = 1;

            PZWavePacket packet = ConstructSetOrGetPacket(addr, port, epid, frame, channel, channelIterator, pcmd);

            assert(packet->expectsResponse);

            _physicalInterface->enqueuePacket(packet, wakeupDevice);

            hasGetsToSend = true;
        }

        // experimental, send nop operation
        /*
        if (0 == epid)
        {
            ZWAVECommands::NoOperation nop;

            std::vector<uint8_t> packetdata = nop.GetEncoded();

            PZWavePacket packet = std::make_shared<ZWavePacket>(packetdata);
            packet->setDestinationAddress(addr);
            packet->port = port;
            packet->endPoint = 0;
            packet->expectsResponse = false;

            if(GD::bl->debugLevel >= 4) GD::out.printInfo( "Info: Enqueing nop packet");

            _physicalInterface->enqueuePacket(packet, wakeupDevice);

            hasGetsToSend = true;
        }
        */


        // experimental, put to sleep the device after all gets are sent
        if (wakeupDevice && 0 == epid) // only the end point zero should get it?
        {
            ZWAVECommands::WakeUpNoMoreInformation noMore;
            std::vector<uint8_t> packetdata = noMore.GetEncoded();

            PZWavePacket packet = std::make_shared<ZWavePacket>(packetdata);
            packet->setDestinationAddress(addr);
            packet->port = port;
            packet->endPoint = 0;
            packet->expectsResponse = false;

            if(GD::bl->debugLevel >= 4)
                GD::out.printInfo( "Info: Enqueing wakeup no more information packet");

            _physicalInterface->enqueuePacket(packet, true);

            hasGetsToSend = true;
        }

        if (hasGetsToSend)
        {
            _physicalInterface->tryToSend(addr, wakeupDevice);
        }
    }
    catch(const std::exception& ex)
    {
        GD::out.printEx(__FILE__, __LINE__, __PRETTY_FUNCTION__, ex.what());
    }
}

uint8_t ZWavePeer::GetSupportedClassVersion(uint8_t classkey)
{
    std::lock_guard<std::mutex> serviceLock(serviceMutex);

    return service.GetSupportedClassVersion(classkey);
}


void ZWavePeer::setServiceVariable(const std::string& id)
{
    std::unordered_map<uint32_t, std::unordered_map<std::string, BaseLib::Systems::RpcConfigurationParameter>>::iterator channelIterator = configCentral.find(0);
    if (channelIterator == configCentral.end())
    {
        channelIterator = valuesCentral.find(0);
        if (channelIterator == valuesCentral.end())
            return;
    }

    std::unordered_map<std::string, BaseLib::Systems::RpcConfigurationParameter>::iterator parameterIterator = channelIterator->second.find(id);
    if (parameterIterator == channelIterator->second.end())
    {
        channelIterator = valuesCentral.find(0);
        if (channelIterator == valuesCentral.end())
            return;
        parameterIterator = channelIterator->second.find(id);
        if (parameterIterator == channelIterator->second.end())
            return;
    }


    BaseLib::Systems::RpcConfigurationParameter& parameter = parameterIterator->second;

    PParameter rpcParameter = parameterIterator->second.rpcParameter;
    if(!rpcParameter)
        return;

    PVariable element;

    if(id == "IP_ADDRESS")
        element = std::make_shared<Variable>((int32_t)service.addr.sin_addr.s_addr);
    else if(id == "PEER_ID")
        element = std::make_shared<Variable>((int32_t)_peerID);
    else if (id == "SERVICE_NAME")
        element = std::make_shared<Variable>(service.name);
    else if (id == "SERVICE_HOSTNAME")
        element = std::make_shared<Variable>(service.host_name);
    else if (id == "MANUFACTURER_ID")
        element = std::make_shared<Variable>((int32_t)service.manufacturerID);
    else if (id == "PRODUCT_TYPE")
        element = std::make_shared<Variable>((int32_t)service.productType);
    else if (id == "PRODUCT_ID")
        element = std::make_shared<Variable>((int32_t)service.productID);
    else if (id == "NODE_PORT")
        element = std::make_shared<Variable>((int32_t)service.addr.sin_port);
    else if (id == "NODE_ID")
        element = std::make_shared<Variable>((int32_t)service.nodeid);
    else if (id == "ENDPOINT_ID")
        element = std::make_shared<Variable>((int32_t)service.epid);
    else if (id == "SECURE")
        element = std::make_shared<Variable>(service.SupportsSecurity() && (service.isSecured || !service.isSerial));
    else if (id == "SECURE2")
        element = std::make_shared<Variable>(service.SupportsSecurity2() && (service.isSecured2 || !service.isSerial));
    else if (id == "SUPPORTSECURITY2")
        element = std::make_shared<Variable>(service.SupportsSecurity2());
    else if (id == "SECURE2LEVEL")
        element = std::make_shared<Variable>(service.security2Level);
    else if (id == "LISTENING")
        element = std::make_shared<Variable>(!service.IsWakeupDevice());
    else if (id == "CONFIG_PENDING")
    {
        const bool isPending = isConfigPending();
        element = std::make_shared<Variable>(isPending);

        {
            std::lock_guard<std::mutex> lock(serviceMessagesMutex);
            if (serviceMessages)
                serviceMessages->setConfigPending(isPending);
        }

        std::shared_ptr<ZWaveCentral> central = std::dynamic_pointer_cast<ZWaveCentral>(getCentral());
        if(central)
            central->AddPairingState(getID(), "success", "l10n.zwave.pairing.retrievedVersions");
    }
    else if (id == "BASIC_DEVICE_TYPE")
    {
        element = std::make_shared<Variable>((int32_t)service.basicDeviceClass);
    }
    else if (id == "GENERIC_DEVICE_TYPE")
    {
        element = std::make_shared<Variable>((int32_t)service.GetGenericDevice());
    }
    else if (id == "SPECIFIC_DEVICE_TYPE")
    {
        element = std::make_shared<Variable>((int32_t)service.GetSpecificDevice());
    }
    else if (id == "BASIC_DEVICE_NAME")
    {
        std::shared_ptr<ZWAVEXml::ZWAVECmdClasses> encoder = GD::family->_commandClasses;

        ZWAVEXml::ZWAVEDevice basedev;
        basedev.key = service.basicDeviceClass;

        auto gendevit = encoder->baseDevices.find(basedev);
        if (gendevit != encoder->baseDevices.end())
        {
            element = std::make_shared<Variable>(gendevit->name);
        }
    }
    else if (id == "GENERIC_DEVICE_NAME")
    {
        std::shared_ptr<ZWAVEXml::ZWAVECmdClasses> encoder = GD::family->_commandClasses;

        ZWAVEXml::ZWAVEGenericDevice device;
        device.key = service.GetGenericDevice();

        auto gendevit = encoder->genericDevices.find(device);
        if (gendevit != encoder->genericDevices.end())
        {
            element = std::make_shared<Variable>(gendevit->name);
        }
    }
    else if (id == "SPECIFIC_DEVICE_NAME")
    {
        std::shared_ptr<ZWAVEXml::ZWAVECmdClasses> encoder = GD::family->_commandClasses;

        ZWAVEXml::ZWAVEGenericDevice device;
        device.key = service.GetGenericDevice();

        auto gendevit = encoder->genericDevices.find(device);
        if (gendevit != encoder->genericDevices.end())
        {
            ZWAVEXml::ZWAVEDevice specdev;
            specdev.key = service.GetSpecificDevice();

            auto specdevit = gendevit->specificDevices.find(specdev);
            if (specdevit != gendevit->specificDevices.end())
            {
                element = std::make_shared<Variable>(specdevit->name);
            }
        }
    }
    else if (id == "BASIC_DEVICE_DESC")
    {
        std::shared_ptr<ZWAVEXml::ZWAVECmdClasses> encoder = GD::family->_commandClasses;

        ZWAVEXml::ZWAVEDevice basedev;
        basedev.key = service.basicDeviceClass;

        auto gendevit = encoder->baseDevices.find(basedev);
        if (gendevit != encoder->baseDevices.end())
        {
            element = std::make_shared<Variable>(gendevit->help.empty() ? gendevit->comment : gendevit->help);
        }
    }
    else if (id == "GENERIC_DEVICE_DESC")
    {
        std::shared_ptr<ZWAVEXml::ZWAVECmdClasses> encoder = GD::family->_commandClasses;

        ZWAVEXml::ZWAVEGenericDevice device;
        device.key = service.GetGenericDevice();

        auto gendevit = encoder->genericDevices.find(device);
        if (gendevit != encoder->genericDevices.end())
        {
            element = std::make_shared<Variable>(gendevit->help.empty() ? gendevit->comment : gendevit->help);
        }
    }
    else if (id == "SPECIFIC_DEVICE_DESC")
    {
        std::shared_ptr<ZWAVEXml::ZWAVECmdClasses> encoder = GD::family->_commandClasses;

        ZWAVEXml::ZWAVEGenericDevice device;
        device.key = service.GetGenericDevice();

        auto gendevit = encoder->genericDevices.find(device);
        if (gendevit != encoder->genericDevices.end())
        {
            ZWAVEXml::ZWAVEDevice specdev;
            specdev.key = service.GetSpecificDevice();

            auto specdevit = gendevit->specificDevices.find(specdev);
            if (specdevit != gendevit->specificDevices.end())
            {
                element = std::make_shared<Variable>(specdevit->help.empty() ? specdevit->comment : specdevit->help);
            }
        }
    }
    else if (id == "MULTI_CHANNEL")
        element = std::make_shared<Variable>(service.SupportsMulti());
    else if (id == "CHANNELS")
        element = std::make_shared<Variable>((int32_t)service.nrEndpoints);
    else if (id == "LIBRARY_TYPE")
        element = std::make_shared<Variable>((int32_t)service.versionReport.LibraryType);
    else if (id == "PROTOCOL_VERSION")
        element = std::make_shared<Variable>((int32_t)service.versionReport.ProtocolVersion);
    else if (id == "PROTOCOL_SUBVERSION")
        element = std::make_shared<Variable>((int32_t)service.versionReport.ProtocolSubversion);
    else if (id == "APPLICATION_VERSION")
        element = std::make_shared<Variable>((int32_t)service.versionReport.ApplicationVersion);
    else if (id == "APPLICATION_SUBVERSION")
        element = std::make_shared<Variable>((int32_t)service.versionReport.ApplicationSubversion);
    else if (id == "HARDWARE_VERSION")
        element = std::make_shared<Variable>((int32_t)service.versionReport.HardwareVersion);

    parameter.lock();
    try
    {
        parameter.setLogicalData(element);
        rpcParameter->convertToPacket(element, parameter.mainRole(), parameter.getBinaryDataReference());
    }
    catch(...) {}
    parameter.unlock();
}

void ZWavePeer::initializeServiceVariables()
{
    setServiceVariable("IP_ADDRESS");
    setServiceVariable("PEER_ID");
    setServiceVariable("SERVICE_NAME");
    setServiceVariable("SERVICE_HOSTNAME");
    setServiceVariable("MANUFACTURER_ID");
    setServiceVariable("PRODUCT_TYPE");
    setServiceVariable("PRODUCT_ID");
    setServiceVariable("NODE_PORT");
    setServiceVariable("NODE_ID");
    setServiceVariable("ENDPOINT_ID");

    setServiceVariable("SECURE");
    setServiceVariable("SECURE2");
    setServiceVariable("SUPPORTSECURITY2");
    setServiceVariable("SECURE2LEVEL");

    setServiceVariable("LISTENING");
    setServiceVariable("CONFIG_PENDING");

    setServiceVariable("BASIC_DEVICE_TYPE");
    setServiceVariable("GENERIC_DEVICE_TYPE");
    setServiceVariable("SPECIFIC_DEVICE_TYPE");
    setServiceVariable("BASIC_DEVICE_NAME");
    setServiceVariable("GENERIC_DEVICE_NAME");
    setServiceVariable("SPECIFIC_DEVICE_NAME");
    setServiceVariable("BASIC_DEVICE_DESC");
    setServiceVariable("GENERIC_DEVICE_DESC");
    setServiceVariable("SPECIFIC_DEVICE_DESC");

    setServiceVariable("MULTI_CHANNEL");
    setServiceVariable("CHANNELS");

    setServiceVariable("LIBRARY_TYPE");
    setServiceVariable("PROTOCOL_VERSION");
    setServiceVariable("PROTOCOL_SUBVERSION");
    setServiceVariable("APPLICATION_VERSION");
    setServiceVariable("APPLICATION_SUBVERSION");
    setServiceVariable("HARDWARE_VERSION");
}


}
