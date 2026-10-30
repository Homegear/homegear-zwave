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

#include "ZWaveCentral.h"
#include "GD.h"
#include "ZWave.h"

#include "zwave/ZWAVEService.h"
#include "zwave/ZWAVEServices.h"

#include "ZWAVEDevicesDescription.h"

#include <iomanip>

namespace ZWave
{

ZWaveCentral::ZWaveCentral(ICentralEventSink* eventHandler)
    : BaseLib::Systems::ICentral(ZWAVE_FAMILY_ID, GD::bl, eventHandler), _stopWorkerThread(false), _allowDeletePeer(false), _deviceTypeCounter(1),
      _highPowerAdmin(false)
#ifdef ZWAVE_LEARN
    , _learnMode(false)
#endif // ZWAVE_LEARN
    , _healOn(false)
{
    init();
}

ZWaveCentral::ZWaveCentral(uint32_t deviceID, std::string serialNumber, ICentralEventSink* eventHandler)
    : BaseLib::Systems::ICentral(ZWAVE_FAMILY_ID, GD::bl, deviceID, serialNumber, -1, eventHandler), _stopWorkerThread(false), _allowDeletePeer(false), _deviceTypeCounter(1),
      _highPowerAdmin(false)
    , _healOn(false)
{
    init();
}

ZWaveCentral::~ZWaveCentral()
{
    dispose();
}

void ZWaveCentral::dispose(bool wait)
{
    try
    {
        if(_disposing)
            return;
        _disposing = true;

        _stopWorkerThread = true;
        GD::bl->threadManager.join(_workerThread);
        _stopPairingModeThread = true;
        GD::bl->threadManager.join(_pairingModeThread);

        GD::out.printDebug("Removing device " + std::to_string(_deviceId) + " from physical device's event queue...");
        GD::interfaces->removeEventHandlers();

        //for(std::map<std::string, std::shared_ptr<IZWaveInterface>>::iterator i = GD::physicalInterfaces.begin(); i != GD::physicalInterfaces.end(); ++i)
        //{
            //Just to make sure cycle through all physical devices. If event handler is not removed => segfault
        //    i->second->removeEventHandler(_physicalInterfaceEventhandlers[i->first]);
        //}
    }
    catch(const std::exception& ex)
    {
        GD::out.printEx(__FILE__, __LINE__, __PRETTY_FUNCTION__, ex.what());
    }
}

void ZWaveCentral::init()
{
    try
    {
        if(_initialized)
            return; //Prevent running init two times
        _initialized = true;

        //for(std::map<std::string, std::shared_ptr<IZWaveInterface>>::iterator i = GD::physicalInterfaces.begin(); i != GD::physicalInterfaces.end(); ++i)
        //{
        //    _physicalInterfaceEventhandlers[i->first] = i->second->addEventHandler((BaseLib::Systems::IPhysicalInterface::IPhysicalInterfaceEventSink*)this);
        //}
        GD::interfaces->addEventHandlers((BaseLib::Systems::IPhysicalInterface::IPhysicalInterfaceEventSink*)this);

        _bl->threadManager.start(_workerThread, true, _bl->settings.workerThreadPriority(), _bl->settings.workerThreadPolicy(), &ZWaveCentral::worker, this);
    }
    catch(const std::exception& ex)
    {
        GD::out.printEx(__FILE__, __LINE__, __PRETTY_FUNCTION__, ex.what());
    }
}


void ZWaveCentral::worker()
{
    try
    {
        std::chrono::milliseconds sleepingTime(10);
        uint32_t counter = 0;
        uint32_t interfaceCounter = 0;
        uint64_t lastPeer = 0;
        //One loop on the Raspberry Pi takes about 30Âµs
        while(!_stopWorkerThread)
        {
            try
            {
                std::this_thread::sleep_for(sleepingTime);
                if(_stopWorkerThread)
                    return;

                ++interfaceCounter;
                if (sleepingTime.count() * interfaceCounter >= 30000)
                {
                    interfaceCounter = 0;
                    // hopefully does not hurt - if somehow the tryToSend loop is broken, this wakes it up
                    // only for online devices, the wakeup are waked up by a wakup notification packet
                    GD::interfaces->tryToSend();

                    //for (auto &physInt : GD::physicalInterfaces)
                    //    physInt.second->tryToSend(0, false);
                }

                if(counter > 10000)
                {
                    counter = 0;
                    std::lock_guard<std::mutex> lock(_peersMutex);
                    if(_peersById.size() > 0)
                    {
                        int32_t windowTimePerPeer = _bl->settings.workerThreadWindow() / _peersById.size();
                        if(windowTimePerPeer > 2)
                            windowTimePerPeer -= 2;
                        sleepingTime = std::chrono::milliseconds(windowTimePerPeer);
                    }
                }

                {
                    std::lock_guard<std::mutex> lock(_peersMutex);
                    if(!_peersById.empty())
                    {
                        std::map<uint64_t, std::shared_ptr<BaseLib::Systems::Peer>>::iterator nextPeer = _peersById.find(lastPeer);
                        if(nextPeer != _peersById.end())
                        {
                            ++nextPeer;
                            if(nextPeer == _peersById.end())
                                nextPeer = _peersById.begin();
                        }
                        else
                            nextPeer = _peersById.begin();
                        lastPeer = nextPeer->first;
                    }
                }

                std::shared_ptr<ZWavePeer> peer(getPeer(lastPeer));
                if(peer && !peer->deleting)
                    peer->worker();

                GD::interfaces->worker();

                counter++;
            }
            catch(const std::exception& ex)
            {
                GD::out.printEx(__FILE__, __LINE__, __PRETTY_FUNCTION__, ex.what());
            }
        }
    }
    catch(const std::exception& ex)
    {
        GD::out.printEx(__FILE__, __LINE__, __PRETTY_FUNCTION__, ex.what());
    }
}

void ZWaveCentral::loadPeers()
{
    try
    {
        std::shared_ptr<BaseLib::Database::DataTable> rows = _bl->db->getPeers(_deviceId);
        for(BaseLib::Database::DataTable::iterator row = rows->begin(); row != rows->end(); ++row)
        {
            int32_t peerID = row->second.at(0)->intValue;
            GD::out.printMessage("Loading ZWave peer " + std::to_string(peerID));
            std::shared_ptr<ZWavePeer> peer = std::make_shared<ZWavePeer>(peerID, row->second.at(3)->textValue, _deviceId, this);
            if(!peer->load(this))
                continue;
            if(!peer->getRpcDevice())
                continue;

            {
                std::lock_guard<std::mutex> lock(_peersMutex);
                if(!peer->getSerialNumber().empty())
                    _peersBySerial[peer->getSerialNumber()] = peer;
                _peersById[peerID] = peer;
                _peers[peer->getAddress()] = peer;
            }
        }
    }
    catch(const std::exception& ex)
    {
        GD::out.printEx(__FILE__, __LINE__, __PRETTY_FUNCTION__, ex.what());
    }
}

std::shared_ptr<ZWavePeer> ZWaveCentral::getPeer(uint64_t id)
{
    try
    {
        std::lock_guard<std::mutex> lock(_peersMutex);
        if(_peersById.find(id) != _peersById.end())
        {
            std::shared_ptr<ZWavePeer> peer(std::dynamic_pointer_cast<ZWavePeer>(_peersById.at(id)));
            return peer;
        }
    }
    catch(const std::exception& ex)
    {
        GD::out.printEx(__FILE__, __LINE__, __PRETTY_FUNCTION__, ex.what());
    }

    return std::shared_ptr<ZWavePeer>();
}

std::shared_ptr<ZWavePeer> ZWaveCentral::getPeer(uint32_t addr)
{
    try
    {
        std::lock_guard<std::mutex> lock(_peersMutex);
        if(_peers.find(addr) != _peers.end())
        {
            std::shared_ptr<ZWavePeer> peer(std::dynamic_pointer_cast<ZWavePeer>(_peers.at(addr)));
            return peer;
        }
    }
    catch(const std::exception& ex)
    {
        GD::out.printEx(__FILE__, __LINE__, __PRETTY_FUNCTION__, ex.what());
    }

    return std::shared_ptr<ZWavePeer>();
}

std::shared_ptr<ZWavePeer> ZWaveCentral::getPeer(std::string serialNumber)
{
    try
    {
        std::lock_guard<std::mutex> lock(_peersMutex);
        if(_peersBySerial.find(serialNumber) != _peersBySerial.end())
        {
            std::shared_ptr<ZWavePeer> peer(std::dynamic_pointer_cast<ZWavePeer>(_peersBySerial.at(serialNumber)));
            return peer;
        }
    }
    catch(const std::exception& ex)
    {
        GD::out.printEx(__FILE__, __LINE__, __PRETTY_FUNCTION__, ex.what());
    }

    return std::shared_ptr<ZWavePeer>();
}

void ZWaveCentral::savePeers(bool full)
{
    try
    {
        std::lock_guard<std::mutex> lock(_peersMutex);
        for(std::map<uint64_t, std::shared_ptr<BaseLib::Systems::Peer>>::iterator i = _peersById.begin(); i != _peersById.end(); ++i)
        {
            //Necessary, because peers can be assigned to multiple virtual devices
            if(i->second->getParentID() != _deviceId)
                continue;
            //We are always printing this, because the init script needs it
            GD::out.printMessage("(Shutdown) => Saving ZWave peer " + std::to_string(i->second->getID()));
            i->second->save(full, full, full);
        }
    }
    catch(const std::exception& ex)
    {
        GD::out.printEx(__FILE__, __LINE__, __PRETTY_FUNCTION__, ex.what());
    }
}

void ZWaveCentral::deletePeer(uint64_t id)
{
    try
    {
        if(_disposing)
            return;

        std::shared_ptr<ZWavePeer> peer(getPeer(id));
        if(!peer)
            return;
        peer->deleting = true;
        peer->removeHooks();

        PVariable deviceAddresses = std::make_shared<Variable>(VariableType::tArray);
        deviceAddresses->arrayValue->push_back(std::make_shared<Variable>(peer->getSerialNumber()));

        PVariable deviceInfo= std::make_shared<Variable>(VariableType::tStruct);
        deviceInfo->structValue->insert(StructElement("ID", std::make_shared<Variable>((int32_t)peer->getID())));
        PVariable channels = std::make_shared<Variable>(VariableType::tArray);
        deviceInfo->structValue->insert(StructElement("CHANNELS", channels));

        for(Functions::iterator i = peer->getRpcDevice()->functions.begin(); i != peer->getRpcDevice()->functions.end(); ++i)
        {
            deviceAddresses->arrayValue->push_back(std::make_shared<Variable>(peer->getSerialNumber() + ":" + std::to_string(i->first)));
            channels->arrayValue->push_back(std::make_shared<Variable>(i->first));
        }

        std::vector<uint64_t> deletedIds{ id };
        raiseRPCDeleteDevices(deletedIds, deviceAddresses, deviceInfo);

        peer->deleteFromDatabase();

        {
            std::lock_guard<std::mutex> lock(_peersMutex);
            _peersBySerial.erase(peer->getSerialNumber());
            _peersById.erase(id);
            _peers.erase(peer->getAddress());
        }
        GD::out.printMessage("Removed ZWave peer " + std::to_string(peer->getID()));
    }
    catch(const std::exception& ex)
    {
        GD::out.printEx(__FILE__, __LINE__, __PRETTY_FUNCTION__, ex.what());
    }
}

std::string ZWaveCentral::handleCliCommand(std::string command)
{
    try
    {
        std::vector<std::string> arguments;
        bool showHelp = false;
        std::ostringstream stringStream;
        if(BaseLib::HelperFunctions::checkCliCommand(command, "help", "h", "", 0, arguments, showHelp))
        {
            stringStream << "List of commands:" << std::endl << std::endl;
            stringStream << "For more information about the individual command type: COMMAND help" << std::endl << std::endl;
            stringStream << "peers list (ls)           List all peers" << std::endl;
#ifdef NETWORK_UPDATE
            stringStream << "update (upd)              Network update" << std::endl;
#endif
            stringStream << "reset (res)               Network reset" << std::endl;
            stringStream << "pairing on (pon)          Enables pairing mode" << std::endl;
            stringStream << "secpairing on (spon)      Enables secure pairing mode" << std::endl;
            stringStream << "sec2pairing0 on (s2pon0)  Enables S2 secure pairing mode, max/only granted: S0 legacy mode" << std::endl;
            stringStream << "sec2pairing1 on (s2pon1)  Enables S2 secure pairing mode, max granted: Unauthenticated mode" << std::endl;
            stringStream << "sec2pairing2 on (s2pon2)  Enables S2 secure pairing mode, max granted: Authenticated mode" << std::endl;
            stringStream << "sec2pairing3 on (s2pon3)  Enables S2 secure pairing mode, max granted: Access Control mode" << std::endl;
            stringStream << "sec2pairing1e on (s2pon1e)  Enables S2 secure pairing mode, only granted: Unauthenticated mode" << std::endl;
            stringStream << "sec2pairing2e on (s2pon2e)  Enables S2 secure pairing mode, only granted: Authenticated mode" << std::endl;
            stringStream << "sec2pairing3e on (s2pon3e)  Enables S2 secure pairing mode, only granted: Access Control mode" << std::endl;
            stringStream << "remove on (ron)           Enables remove mode" << std::endl;
            stringStream << "remove failed on (rmfon)  Enables remove failed mode" << std::endl;
            stringStream << "replace failed on (rpfon) Enables replace failed mode" << std::endl;
            stringStream << "pairing off (pof)         Disables pairing/remove/replace/update mode" << std::endl;

#ifdef ZWAVE_LEARN
            stringStream << "learn on (lon)            Enables learn mode" << std::endl;
            stringStream << "learn off (lof)           Disables learn mode" << std::endl;
#endif

            stringStream << "highpower on (hpon)       Enables high power pairing mode" << std::endl;
            stringStream << "highpower off (hpof)      Disables high power pairing mode" << std::endl;

            stringStream << "healall on (haon)         Heals all nodes routes" << std::endl;
            stringStream << "healonline on (hoon)      Heals online nodes routes" << std::endl;
            stringStream << "heal off (hoff)           Disables healing" << std::endl;

            stringStream << "peers select (ps)         Select a peer" << std::endl;
            stringStream << "peers setname (pn)        Name a peer" << std::endl;
            stringStream << "unselect (u)              Unselect this device" << std::endl;
            //stringStream << "backup (b)                Backup the usb stick" << std::endl;
            return stringStream.str();
        }
        else if(BaseLib::HelperFunctions::checkCliCommand(command, "peers list", "pl", "ls", 0, arguments, showHelp))
        {
            try
            {
                if(showHelp)
                {
                    stringStream << "Description: This command lists information about all peers." << std::endl;
                    stringStream << "Usage: peers list [FILTERTYPE] [FILTERVALUE]" << std::endl << std::endl;
                    stringStream << "Parameters:" << std::endl;
                    stringStream << "  FILTERTYPE:  See filter types below." << std::endl;
                    stringStream << "  FILTERVALUE: Depends on the filter type. If a number is required, it has to be in hexadecimal format." << std::endl << std::endl;
                    stringStream << "Filter types:" << std::endl;
                    stringStream << "  ID: Filter by id." << std::endl;
                    stringStream << "      FILTERVALUE: The id of the peer to filter (e. g. 513)." << std::endl;
                    stringStream << "  SERIAL: Filter by serial number." << std::endl;
                    stringStream << "      FILTERVALUE: The serial number of the peer to filter (e. g. JEQ0554309)." << std::endl;
                    stringStream << "  ADDRESS: Filter by saddress." << std::endl;
                    stringStream << "      FILTERVALUE: The address of the peer to filter (e. g. 128)." << std::endl;
                    stringStream << "  NAME: Filter by name." << std::endl;
                    stringStream << "      FILTERVALUE: The part of the name to search for (e. g. \"1st floor\")." << std::endl;
                    stringStream << "  TYPE: Filter by device type." << std::endl;
                    stringStream << "      FILTERVALUE: The 2 byte device type in hexadecimal format." << std::endl;
                    return stringStream.str();
                }

                std::string filterType;
                std::string filterValue;

                if(arguments.size() >= 2)
                {
                    filterType = BaseLib::HelperFunctions::toLower(arguments.at(0));
                    filterValue = arguments.at(1);
                    if(filterType == "name")
                        BaseLib::HelperFunctions::toLower(filterValue);
                }

                if(_peersById.empty())
                {
                    stringStream << "No peers are paired to this central." << std::endl;
                    return stringStream.str();
                }
                std::string bar(" │ ");
                const int32_t idWidth = 4;
                const int32_t nameWidth = 31;
                const int32_t serialWidth = 18;
                const int32_t typeWidth1 = 4;
                const int32_t typeWidth2 = 11;
                std::string nameHeader("Name");
                nameHeader.resize(nameWidth, ' ');
                std::string typeStringHeader("Type String");
                typeStringHeader.resize(typeWidth2, ' ');
                stringStream << std::setfill(' ')
                             << std::setw(idWidth) << "ID" << bar
                             << nameHeader << bar
                             << std::setw(serialWidth) << "Serial Number" << bar
                             << std::setw(typeWidth1) << "Type" << bar
                             << typeStringHeader
                             << std::endl;
                stringStream << "─────┼─────────────────────────────────┼────────────────────┼──────┼────────────" << std::endl;
                stringStream << std::setfill(' ')
                             << std::setw(idWidth) << " " << bar
                             << std::setw(nameWidth) << " " << bar
                             << std::setw(serialWidth) << " " << bar
                             << std::setw(typeWidth1) << " " << bar
                             << std::setw(typeWidth2)
                             << std::endl;

                {
                    std::lock_guard<std::mutex> lock(_peersMutex);

                    for(std::map<uint64_t, std::shared_ptr<BaseLib::Systems::Peer>>::iterator i = _peersById.begin(); i != _peersById.end(); ++i)
                    {
                        if(filterType == "id")
                        {
                            uint64_t id = BaseLib::Math::getNumber(filterValue, false);
                            if(i->second->getID() != id)
                                continue;
                        }
                        else if(filterType == "name")
                        {
                            std::string name = i->second->getName();
                            if((signed)BaseLib::HelperFunctions::toLower(name).find(filterValue) == (signed)std::string::npos)
                                continue;
                        }
                        else if(filterType == "serial")
                        {
                            if(i->second->getSerialNumber() != filterValue)
                                continue;
                        }
                        else if(filterType == "type")
                        {
                            int32_t deviceType = BaseLib::Math::getNumber(filterValue, true);
                            if((int32_t)i->second->getDeviceType() != deviceType)
                                continue;
                        }
                        stringStream << std::setw(idWidth) << std::setfill(' ') << std::to_string(i->second->getID()) << bar;
                        std::string name = i->second->getName();
                        size_t nameSize = BaseLib::HelperFunctions::utf8StringSize(name);
                        if(nameSize > (unsigned)nameWidth)
                        {
                            name = BaseLib::HelperFunctions::utf8Substring(name, 0, nameWidth - 3);
                            name += "...";
                        }
                        else
                            name.resize(nameWidth + (name.size() - nameSize), ' ');

                        std::string serial = i->second->getSerialNumber();
                        size_t serialSize = BaseLib::HelperFunctions::utf8StringSize(serial);
                        if(serialSize > (unsigned)serialWidth)
                        {
                            serial = BaseLib::HelperFunctions::utf8Substring(serial, 0, serialWidth - 3);
                            serial += "...";
                        }
                        else
                            serial.resize(serialWidth + (serial.size() - serialSize), ' ');

                        stringStream << std::setw(nameWidth) << name << bar
                                     << std::setw(serialWidth) << serial << bar
                                     << std::setw(typeWidth1) << BaseLib::HelperFunctions::getHexString(i->second->getDeviceType(), 4) << bar;
                        if(i->second->getRpcDevice())
                        {
                            PSupportedDevice type = i->second->getRpcDevice()->getType(i->second->getDeviceType(), i->second->getFirmwareVersion());
                            std::string typeID;
                            if(type)
                                typeID = type->id;
                            if(typeID.size() > (unsigned)typeWidth2)
                            {
                                typeID.resize(typeWidth2 - 3);
                                typeID += "...";
                            }

                            stringStream << std::setw(typeWidth2) << typeID;
                        }
                        else
                            stringStream << std::setw(typeWidth2);
                        stringStream << std::endl << std::dec;
                    }
                }

                stringStream << "─────┴─────────────────────────────────┴────────────────────┴──────┴────────────" << std::endl;

                return stringStream.str();
            }
            catch(const std::exception& ex)
            {
                GD::out.printEx(__FILE__, __LINE__, __PRETTY_FUNCTION__, ex.what());
            }
        }
#ifdef NETWORK_UPDATE
        else if(BaseLib::HelperFunctions::checkCliCommand(command, "update", "upd", "", 0, arguments, showHelp))
        {
            if(showHelp)
            {
                stringStream << "Description: This command issues a network update command." << std::endl;
                stringStream << "Usage: update [DURATION]" << std::endl << std::endl;
                stringStream << "Parameters:" << std::endl;
                stringStream << "  DURATION: Optional duration in seconds to stay in network update mode." << std::endl;
                return stringStream.str();
            }

            int32_t duration = 300;
            if(!arguments.empty())
            {
                duration = BaseLib::Math::getNumber(arguments.at(0), false);
                if(duration < 30 || duration > 3600)
                    return "Invalid duration. Duration has to be greater than 30 and less than 3600.\n";
            }

            setNetworkUpdateMode(nullptr, true, duration, false);
            stringStream << "Network update issued." << std::endl;
            return stringStream.str();
        }
#endif
        else if(BaseLib::HelperFunctions::checkCliCommand(command, "reset", "res", "", 0, arguments, showHelp))
        {
            if(showHelp)
            {
                stringStream << "Description: This command issues a network reset command." << std::endl;
                stringStream << "Usage: reset" << std::endl << std::endl;
                stringStream << "Parameters:" << std::endl;
                stringStream << "  There are no parameters." << std::endl;
                return stringStream.str();
            }

            //for (auto &physInt : GD::physicalInterfaces)
            //{
            //    physInt.second->NetworkReset();
            //}
            GD::interfaces->NetworkReset();

            stringStream << "Network reset issued." << std::endl;
            return stringStream.str();
        }
        else if(BaseLib::HelperFunctions::checkCliCommand(command, "pairing on", "pon", "", 0, arguments, showHelp))
        {
            if(showHelp)
            {
                stringStream << "Description: This command enables pairing mode." << std::endl;
                stringStream << "Usage: pairing on [DURATION]" << std::endl << std::endl;
                stringStream << "Parameters:" << std::endl;
                stringStream << "  DURATION: Optional duration in seconds to stay in pairing mode." << std::endl;
                return stringStream.str();
            }

            int32_t duration = 60;
            if(!arguments.empty())
            {
                duration = BaseLib::Math::getNumber(arguments.at(0), false);
                if(duration < 30 || duration > 300)
                    return "Invalid duration. Duration has to be greater than 30 and less than 300.\n";
            }

            BaseLib::PVariable metadata = std::make_shared<BaseLib::Variable>(BaseLib::VariableType::tStruct);
            metadata->structValue->emplace("secure", std::make_shared<BaseLib::Variable>(false));
            auto error = setInstallMode(nullptr, true, duration, metadata, false);

            if (error->errorStruct && error->type == VariableType::tStruct)
            {
                auto it = error->structValue->find("faultString");
                if (it != error->structValue->end())
                {
                    auto val = it->second;
                    stringStream << val->stringValue << std::endl;
                }
            }
            else
                stringStream << "Pairing mode enabled." << std::endl;

            return stringStream.str();
        }
        else if(BaseLib::HelperFunctions::checkCliCommand(command, "secpairing on", "spon", "", 0, arguments, showHelp))
        {
            if(showHelp)
            {
                stringStream << "Description: This command enables secure pairing mode." << std::endl;
                stringStream << "Usage: secpairing on [DURATION]" << std::endl << std::endl;
                stringStream << "Parameters:" << std::endl;
                stringStream << "  DURATION: Optional duration in seconds to stay in secure pairing mode." << std::endl;
                return stringStream.str();
            }

            int32_t duration = 60;
            if(!arguments.empty())
            {
                duration = BaseLib::Math::getNumber(arguments.at(0), false);
                if(duration < 30 || duration > 300)
                    return "Invalid duration. Duration has to be greater than 30 and less than 300.\n";
            }

            BaseLib::PVariable metadata = std::make_shared<BaseLib::Variable>(BaseLib::VariableType::tStruct);
            metadata->structValue->emplace("secure", std::make_shared<BaseLib::Variable>(true));
            auto error = setInstallMode(nullptr, true, duration, metadata, false);

            if (error->errorStruct && error->type == VariableType::tStruct)
            {
                auto it = error->structValue->find("faultString");
                if (it != error->structValue->end())
                {
                    auto val = it->second;
                    stringStream << val->stringValue << std::endl;
                }
            }
            else
                stringStream << "Secure pairing mode enabled." << std::endl;

            return stringStream.str();
        }
        else if(BaseLib::HelperFunctions::checkCliCommand(command, "sec2pairing0 on", "s2pon0", "", 0, arguments, showHelp))
        {
            if(showHelp)
            {
                stringStream << "Description: This command enables S2 secure pairing, max granted: S0 legacy mode." << std::endl;
                stringStream << "Usage: sec2pairing0 on [DURATION]" << std::endl << std::endl;
                stringStream << "Parameters:" << std::endl;
                stringStream << "  DURATION: Optional duration in seconds to stay in secure pairing mode." << std::endl;
                return stringStream.str();
            }

            int32_t duration = 60;
            if(!arguments.empty())
            {
                duration = BaseLib::Math::getNumber(arguments.at(0), false);
                if(duration < 30 || duration > 300)
                    return "Invalid duration. Duration has to be greater than 30 and less than 300.\n";
            }

            BaseLib::PVariable metadata = std::make_shared<BaseLib::Variable>(BaseLib::VariableType::tStruct);
            metadata->structValue->emplace("secure", std::make_shared<BaseLib::Variable>(true));
            metadata->structValue->emplace("S2", std::make_shared<BaseLib::Variable>(true));
            metadata->structValue->emplace("S2level", std::make_shared<BaseLib::Variable>(0));

            auto error = setInstallMode(nullptr, true, duration, metadata, false);

            if (error->errorStruct && error->type == VariableType::tStruct)
            {
                auto it = error->structValue->find("faultString");
                if (it != error->structValue->end())
                {
                    auto val = it->second;
                    stringStream << val->stringValue << std::endl;
                }
            }
            else
                stringStream << "Secure S2 pairing mode enabled." << std::endl;

            return stringStream.str();
        }
        else if(BaseLib::HelperFunctions::checkCliCommand(command, "sec2pairing1 on", "s2pon1", "", 0, arguments, showHelp))
        {
            if(showHelp)
            {
                stringStream << "Description: This command enables S2 secure pairing, max granted: Unauthenticated mode." << std::endl;
                stringStream << "Usage: sec2pairing1 on [DSK check] [DURATION]" << std::endl << std::endl;
                stringStream << "Parameters:" << std::endl;
                stringStream << "  DSK check: Optional first part of the DSK." << std::endl;
                stringStream << "  DURATION: Optional duration in seconds to stay in secure pairing mode." << std::endl;
                return stringStream.str();
            }

            int32_t duration = 60;
            std::vector<uint8_t> dskCheck;
            if(!arguments.empty())
            {
                int32_t dskNumber = BaseLib::Math::getNumber(arguments.at(0), false);
                dskCheck.resize(2);
                dskCheck[0] = dskNumber >> 8;
                dskCheck[1] = dskNumber & 0xff;

                if (arguments.size() > 1)
                {
                    duration = BaseLib::Math::getNumber(arguments.at(1), false);
                    if(duration < 30 || duration > 300)
                        return "Invalid duration. Duration has to be greater than 30 and less than 300.\n";
                }
            }

            BaseLib::PVariable metadata = std::make_shared<BaseLib::Variable>(BaseLib::VariableType::tStruct);
            metadata->structValue->emplace("secure", std::make_shared<BaseLib::Variable>(true));
            metadata->structValue->emplace("S2", std::make_shared<BaseLib::Variable>(true));
            metadata->structValue->emplace("S2level", std::make_shared<BaseLib::Variable>(1));
            if (!dskCheck.empty()) metadata->structValue->emplace("DSKcheck", std::make_shared<BaseLib::Variable>(dskCheck));

            auto error = setInstallMode(nullptr, true, duration, metadata, false);

            if (error->errorStruct && error->type == VariableType::tStruct)
            {
                auto it = error->structValue->find("faultString");
                if (it != error->structValue->end())
                {
                    auto val = it->second;
                    stringStream << val->stringValue << std::endl;
                }
            }
            else
                stringStream << "Secure S2 pairing mode enabled." << std::endl;

            return stringStream.str();
        }
        else if(BaseLib::HelperFunctions::checkCliCommand(command, "sec2pairing2 on", "s2pon2", "", 0, arguments, showHelp))
        {
            if(showHelp)
            {
                stringStream << "Description: This command enables S2 secure pairing, max granted: Authenticated mode." << std::endl;
                stringStream << "Usage: sec2pairing2 on [DSK check] [DURATION]" << std::endl << std::endl;
                stringStream << "Parameters:" << std::endl;
                stringStream << "  DSK check: First part of the DSK." << std::endl;
                stringStream << "  DURATION: Optional duration in seconds to stay in secure pairing mode." << std::endl;
                return stringStream.str();
            }

            int32_t duration = 60;
            std::vector<uint8_t> dskCheck;
            if(!arguments.empty())
            {
                int32_t dskNumber = BaseLib::Math::getNumber(arguments.at(0), false);
                dskCheck.resize(2);
                dskCheck[0] = dskNumber >> 8;
                dskCheck[1] = dskNumber & 0xff;

                if (arguments.size() > 1)
                {
                    duration = BaseLib::Math::getNumber(arguments.at(1), false);
                    if(duration < 30 || duration > 300)
                        return "Invalid duration. Duration has to be greater than 30 and less than 300.\n";
                }
            }
            else return "DSK check parameter should be supplied.\n";

            BaseLib::PVariable metadata = std::make_shared<BaseLib::Variable>(BaseLib::VariableType::tStruct);
            metadata->structValue->emplace("secure", std::make_shared<BaseLib::Variable>(true));
            metadata->structValue->emplace("S2", std::make_shared<BaseLib::Variable>(true));
            metadata->structValue->emplace("S2level", std::make_shared<BaseLib::Variable>(2));
            metadata->structValue->emplace("DSKcheck", std::make_shared<BaseLib::Variable>(dskCheck));

            auto error = setInstallMode(nullptr, true, duration, metadata, false);

            if (error->errorStruct && error->type == VariableType::tStruct)
            {
                auto it = error->structValue->find("faultString");
                if (it != error->structValue->end())
                {
                    auto val = it->second;
                    stringStream << val->stringValue << std::endl;
                }
            }
            else
                stringStream << "Secure S2 pairing mode enabled." << std::endl;

            return stringStream.str();
        }
        else if(BaseLib::HelperFunctions::checkCliCommand(command, "sec2pairing3 on", "s2pon3", "", 0, arguments, showHelp))
        {
            if(showHelp)
            {
                stringStream << "Description: This command enables S2 secure pairing, max granted: Access Control." << std::endl;
                stringStream << "Usage: sec2pairing3 on [DSK check] [DURATION]" << std::endl << std::endl;
                stringStream << "Parameters:" << std::endl;
                stringStream << "  DSK check: First part of the DSK." << std::endl;
                stringStream << "  DURATION: Optional duration in seconds to stay in secure pairing mode." << std::endl;
                return stringStream.str();
            }

            int32_t duration = 60;
            std::vector<uint8_t> dskCheck;
            if(!arguments.empty())
            {
                int32_t dskNumber = BaseLib::Math::getNumber(arguments.at(0), false);
                dskCheck.resize(2);
                dskCheck[0] = dskNumber >> 8;
                dskCheck[1] = dskNumber & 0xff;

                if (arguments.size() > 1)
                {
                    duration = BaseLib::Math::getNumber(arguments.at(1), false);
                    if(duration < 30 || duration > 300)
                        return "Invalid duration. Duration has to be greater than 30 and less than 300.\n";
                }
            }
            else return "DSK check parameter should be supplied.\n";

            BaseLib::PVariable metadata = std::make_shared<BaseLib::Variable>(BaseLib::VariableType::tStruct);
            metadata->structValue->emplace("secure", std::make_shared<BaseLib::Variable>(true));
            metadata->structValue->emplace("S2", std::make_shared<BaseLib::Variable>(true));
            metadata->structValue->emplace("S2level", std::make_shared<BaseLib::Variable>(3));
            metadata->structValue->emplace("DSKcheck", std::make_shared<BaseLib::Variable>(dskCheck));

            auto error = setInstallMode(nullptr, true, duration, metadata, false);

            if (error->errorStruct && error->type == VariableType::tStruct)
            {
                auto it = error->structValue->find("faultString");
                if (it != error->structValue->end())
                {
                    auto val = it->second;
                    stringStream << val->stringValue << std::endl;
                }
            }
            else
                stringStream << "Secure S2 pairing mode enabled." << std::endl;

            return stringStream.str();
        }
        else if(BaseLib::HelperFunctions::checkCliCommand(command, "sec2pairing1e on", "s2pon1e", "", 0, arguments, showHelp))
        {
            if(showHelp)
            {
                stringStream << "Description: This command enables S2 secure pairing, only granted: Unauthenticated mode." << std::endl;
                stringStream << "Usage: sec2pairing1e on [DSK check] [DURATION]" << std::endl << std::endl;
                stringStream << "Parameters:" << std::endl;
                stringStream << "  DSK check: Optional first part of the DSK." << std::endl;
                stringStream << "  DURATION: Optional duration in seconds to stay in secure pairing mode." << std::endl;
                return stringStream.str();
            }

            int32_t duration = 60;
            std::vector<uint8_t> dskCheck;
            if(!arguments.empty())
            {
                int32_t dskNumber = BaseLib::Math::getNumber(arguments.at(0), false);
                dskCheck.resize(2);
                dskCheck[0] = dskNumber >> 8;
                dskCheck[1] = dskNumber & 0xff;

                if (arguments.size() > 1)
                {
                    duration = BaseLib::Math::getNumber(arguments.at(1), false);
                    if(duration < 30 || duration > 300)
                        return "Invalid duration. Duration has to be greater than 30 and less than 300.\n";
                }
            }

            BaseLib::PVariable metadata = std::make_shared<BaseLib::Variable>(BaseLib::VariableType::tStruct);
            metadata->structValue->emplace("secure", std::make_shared<BaseLib::Variable>(true));
            metadata->structValue->emplace("S2", std::make_shared<BaseLib::Variable>(true));
            metadata->structValue->emplace("GrantOnlyMaxLevel", std::make_shared<BaseLib::Variable>(true));
            metadata->structValue->emplace("S2level", std::make_shared<BaseLib::Variable>(1));
            if (!dskCheck.empty()) metadata->structValue->emplace("DSKcheck", std::make_shared<BaseLib::Variable>(dskCheck));

            auto error = setInstallMode(nullptr, true, duration, metadata, false);

            if (error->errorStruct && error->type == VariableType::tStruct)
            {
                auto it = error->structValue->find("faultString");
                if (it != error->structValue->end())
                {
                    auto val = it->second;
                    stringStream << val->stringValue << std::endl;
                }
            }
            else
                stringStream << "Secure S2 pairing mode enabled." << std::endl;

            return stringStream.str();
        }
        else if(BaseLib::HelperFunctions::checkCliCommand(command, "sec2pairing2e on", "s2pon2e", "", 0, arguments, showHelp))
        {
            if(showHelp)
            {
                stringStream << "Description: This command enables S2 secure pairing, only granted: Authenticated mode." << std::endl;
                stringStream << "Usage: sec2pairing2e on [DSK check] [DURATION]" << std::endl << std::endl;
                stringStream << "Parameters:" << std::endl;
                stringStream << "  DSK check: First part of the DSK." << std::endl;
                stringStream << "  DURATION: Optional duration in seconds to stay in secure pairing mode." << std::endl;
                return stringStream.str();
            }

            int32_t duration = 60;
            std::vector<uint8_t> dskCheck(2);
            if(!arguments.empty())
            {
                int32_t dskNumber = BaseLib::Math::getNumber(arguments.at(0), false);
                dskCheck.resize(2);
                dskCheck[0] = dskNumber >> 8;
                dskCheck[1] = dskNumber & 0xff;

                if (arguments.size() > 1)
                {
                    duration = BaseLib::Math::getNumber(arguments.at(1), false);
                    if(duration < 30 || duration > 300)
                        return "Invalid duration. Duration has to be greater than 30 and less than 300.\n";
                }
            }
            else return "DSK check parameter should be supplied.\n";

            BaseLib::PVariable metadata = std::make_shared<BaseLib::Variable>(BaseLib::VariableType::tStruct);
            metadata->structValue->emplace("secure", std::make_shared<BaseLib::Variable>(true));
            metadata->structValue->emplace("S2", std::make_shared<BaseLib::Variable>(true));
            metadata->structValue->emplace("GrantOnlyMaxLevel", std::make_shared<BaseLib::Variable>(true));
            metadata->structValue->emplace("S2level", std::make_shared<BaseLib::Variable>(2));
            metadata->structValue->emplace("DSKcheck", std::make_shared<BaseLib::Variable>(dskCheck));

            auto error = setInstallMode(nullptr, true, duration, metadata, false);

            if (error->errorStruct && error->type == VariableType::tStruct)
            {
                auto it = error->structValue->find("faultString");
                if (it != error->structValue->end())
                {
                    auto val = it->second;
                    stringStream << val->stringValue << std::endl;
                }
            }
            else
                stringStream << "Secure S2 pairing mode enabled." << std::endl;

            return stringStream.str();
        }
        else if(BaseLib::HelperFunctions::checkCliCommand(command, "sec2pairing3e on", "s2pon3e", "", 0, arguments, showHelp))
        {
            if(showHelp)
            {
                stringStream << "Description: This command enables S2 secure pairing, only granted: Access Control." << std::endl;
                stringStream << "Usage: sec2pairing3e on [DSK check] [DURATION]" << std::endl << std::endl;
                stringStream << "Parameters:" << std::endl;
                stringStream << "  DSK check: First part of the DSK." << std::endl;
                stringStream << "  DURATION: Optional duration in seconds to stay in secure pairing mode." << std::endl;
                return stringStream.str();
            }

            int32_t duration = 60;
            std::vector<uint8_t> dskCheck(2);
            if(!arguments.empty())
            {
                int32_t dskNumber = BaseLib::Math::getNumber(arguments.at(0), false);
                dskCheck.resize(2);
                dskCheck[0] = dskNumber >> 8;
                dskCheck[1] = dskNumber & 0xff;

                if (arguments.size() > 1)
                {
                    duration = BaseLib::Math::getNumber(arguments.at(1), false);
                    if(duration < 30 || duration > 300)
                        return "Invalid duration. Duration has to be greater than 30 and less than 300.\n";
                }
            }
            else return "DSK check parameter should be supplied.\n";

            BaseLib::PVariable metadata = std::make_shared<BaseLib::Variable>(BaseLib::VariableType::tStruct);
            metadata->structValue->emplace("secure", std::make_shared<BaseLib::Variable>(true));
            metadata->structValue->emplace("S2", std::make_shared<BaseLib::Variable>(true));
            metadata->structValue->emplace("GrantOnlyMaxLevel", std::make_shared<BaseLib::Variable>(true));
            metadata->structValue->emplace("S2level", std::make_shared<BaseLib::Variable>(3));
            metadata->structValue->emplace("DSKcheck", std::make_shared<BaseLib::Variable>(dskCheck));

            auto error = setInstallMode(nullptr, true, duration, metadata, false);

            if (error->errorStruct && error->type == VariableType::tStruct)
            {
                auto it = error->structValue->find("faultString");
                if (it != error->structValue->end())
                {
                    auto val = it->second;
                    stringStream << val->stringValue << std::endl;
                }
            }
            else
                stringStream << "Secure S2 pairing mode enabled." << std::endl;

            return stringStream.str();
        }
        else if(BaseLib::HelperFunctions::checkCliCommand(command, "remove on", "ron", "", 0, arguments, showHelp))
        {
            if(showHelp)
            {
                stringStream << "Description: This command enables remove mode." << std::endl;
                stringStream << "Usage: remove on [DURATION]" << std::endl << std::endl;
                stringStream << "Parameters:" << std::endl;
                stringStream << "  DURATION: Optional duration in seconds to stay in remove mode." << std::endl;
                return stringStream.str();
            }

            int32_t duration = 60;
            if(!arguments.empty())
            {
                duration = BaseLib::Math::getNumber(arguments.at(0), false);
                if(duration < 30 || duration > 300)
                    return "Invalid duration. Duration has to be greater than 30 and less than 300.\n";
            }

            auto error = setRemoveMode(nullptr, true, duration, false);

            if (error->errorStruct && error->type == VariableType::tStruct)
            {
                auto it = error->structValue->find("faultString");
                if (it != error->structValue->end())
                {
                    auto val = it->second;
                    stringStream << val->stringValue << std::endl;
                }
            }
            else
                stringStream << "Remove mode enabled." << std::endl;

            return stringStream.str();
        }

#ifdef ZWAVE_LEARN

        else if(BaseLib::HelperFunctions::checkCliCommand(command, "learn on", "lon", "", 0, arguments, showHelp))
        {
            if(showHelp)
            {
                stringStream << "Description: This command enables learn mode." << std::endl;
                stringStream << "Usage: learn on [DURATION]" << std::endl << std::endl;
                stringStream << "Parameters:" << std::endl;
                stringStream << "  DURATION: Optional duration in seconds to stay in remove mode." << std::endl;
                return stringStream.str();
            }

            int32_t duration = 60;
            if(!arguments.empty())
            {
                duration = BaseLib::Math::getNumber(arguments.at(0), false);
                if(duration < 5 || duration > 300)
                    return "Invalid duration. Duration has to be greater than 5 and less than 300.\n";
            }

            auto error = setLearnMode(nullptr, true, duration, false);

            if (error->errorStruct && error->type == VariableType::tStruct)
            {
                auto it = error->structValue->find("faultString");
                if (it != error->structValue->end())
                {
                    auto val = it->second;
                    stringStream << val->stringValue << std::endl;
                }
            }
            else
                stringStream << "Learn mode enabled." << std::endl;

            return stringStream.str();
        }
        else if(BaseLib::HelperFunctions::checkCliCommand(command, "learn off", "lof", "", 0, arguments, showHelp))
        {
            if(showHelp)
            {
                stringStream << "Description: This command disables learn mode." << std::endl;
                stringStream << "Usage: learn off" << std::endl << std::endl;
                stringStream << "Parameters:" << std::endl;
                stringStream << "  There are no parameters." << std::endl;
                return stringStream.str();
            }

            auto error = setLearnMode(nullptr, false, -1, false);

            if (error->errorStruct && error->type == VariableType::tStruct)
            {
                auto it = error->structValue->find("faultString");
                if (it != error->structValue->end())
                {
                    auto val = it->second;
                    stringStream << val->stringValue << std::endl;
                }
            }
            else
                stringStream << "Learn mode disabled." << std::endl;

            return stringStream.str();
        }

#endif // ZWAVE_LEARN

        else if(BaseLib::HelperFunctions::checkCliCommand(command, "remove failed on", "rmfon", "", 0, arguments, showHelp))
        {
            uint8_t nodeID = 0;

            if (arguments.empty())
                showHelp = true;
            else
            {
                uint64_t peerID = BaseLib::Math::getNumber(arguments.at(0), false);
                if(peerID == 0)
                    return "Invalid id.\n";
                if(!peerExists(peerID))
                {
                    return "This peer is not paired to this central.\n";
                }
                else
                {
                    std::shared_ptr<ZWavePeer> peer(getPeer(peerID));
                    std::lock_guard<std::mutex> serviceLock(peer->serviceMutex);
                    nodeID = peer->service.GetNodeID();
                }
            }

            if(showHelp)
            {
                stringStream << "Description: This command enables remove failed mode." << std::endl;
                stringStream << "Usage: remove failed on [PEERID] [DURATION]" << std::endl << std::endl;
                stringStream << "Parameters:" << std::endl;
                stringStream << "  PEERID: The ID of the failed peer to be removed." << std::endl;
                stringStream << "  DURATION: Optional duration in seconds to stay in remove failed mode." << std::endl;
                return stringStream.str();
            }


            int32_t duration = 60;
            if(arguments.size() > 1)
            {
                duration = BaseLib::Math::getNumber(arguments.at(1), false);
                if(duration < 30 || duration > 300)
                    return "Invalid duration. Duration has to be greater than 30 and less than 300.\n";
            }

            auto error = setRemoveFailedMode(nullptr, nodeID, true, duration, false);

            if (error->errorStruct && error->type == VariableType::tStruct)
            {
                auto it = error->structValue->find("faultString");
                if (it != error->structValue->end())
                {
                    auto val = it->second;
                    stringStream << val->stringValue << std::endl;
                }
            }
            else
                stringStream << "Remove failed mode enabled." << std::endl;

            return stringStream.str();
        }
        else if(BaseLib::HelperFunctions::checkCliCommand(command, "replace failed on", "rpfon", "", 0, arguments, showHelp))
        {
            uint8_t nodeID = 0;

            if (arguments.empty())
                showHelp = true;
            else
            {
                uint64_t peerID = BaseLib::Math::getNumber(arguments.at(0), false);
                if(peerID == 0)
                    return "Invalid id.\n";
                if(!peerExists(peerID))
                {
                    return "This peer is not paired to this central.\n";
                }
                else
                {
                    std::shared_ptr<ZWavePeer> peer(getPeer(peerID));
                    std::lock_guard<std::mutex> serviceLock(peer->serviceMutex);
                    nodeID = peer->service.GetNodeID();
                }
            }

            if(showHelp)
            {
                stringStream << "Description: This command enables replace failed mode." << std::endl;
                stringStream << "Usage: replace failed on [PEERID] [DURATION]" << std::endl << std::endl;
                stringStream << "Parameters:" << std::endl;
                stringStream << "  PEERID: The ID of the failed peer to be replaced." << std::endl;
                stringStream << "  DURATION: Optional duration in seconds to stay in replace failed mode." << std::endl;
                return stringStream.str();
            }


            int32_t duration = 60;
            if(arguments.size() > 1)
            {
                duration = BaseLib::Math::getNumber(arguments.at(1), false);
                if(duration < 30 || duration > 300)
                    return "Invalid duration. Duration has to be greater than 30 and less than 300.\n";
            }

            auto error = setReplaceFailedMode(nullptr, nodeID, true, duration, false);

            if (error->errorStruct && error->type == VariableType::tStruct)
            {
                auto it = error->structValue->find("faultString");
                if (it != error->structValue->end())
                {
                    auto val = it->second;
                    stringStream << val->stringValue << std::endl;
                }
            }
            else
                stringStream << "Replace failed mode enabled." << std::endl;

            return stringStream.str();
        }
        else if(BaseLib::HelperFunctions::checkCliCommand(command, "pairing off", "pof", "", 0, arguments, showHelp))
        {
            if(showHelp)
            {
                stringStream << "Description: This command disables pairing/remove/replace mode." << std::endl;
                stringStream << "Usage: pairing off" << std::endl << std::endl;
                stringStream << "Parameters:" << std::endl;
                stringStream << "  There are no parameters." << std::endl;
                return stringStream.str();
            }

            auto error = setInstallMode(nullptr, false, -1, nullptr, false);

            if (error->errorStruct && error->type == VariableType::tStruct)
            {
                auto it = error->structValue->find("faultString");
                if (it != error->structValue->end())
                {
                    auto val = it->second;
                    stringStream << val->stringValue << std::endl;
                }
            }
            else
                stringStream << "Pairing mode disabled." << std::endl;

            return stringStream.str();
        }
        else if(BaseLib::HelperFunctions::checkCliCommand(command, "highpower on", "hpon", "", 0, arguments, showHelp))
        {
            if(showHelp)
            {
                stringStream << "Description: This command enables high power pairing mode." << std::endl;
                stringStream << "Usage: highpower on" << std::endl << std::endl;
                stringStream << "Parameters:" << std::endl;
                stringStream << "  There are no parameters." << std::endl;
                return stringStream.str();
            }

            _highPowerAdmin = true;

            stringStream << "High power mode enabled." << std::endl;
            return stringStream.str();
        }
        else if(BaseLib::HelperFunctions::checkCliCommand(command, "highpower off", "hpof", "", 0, arguments, showHelp))
        {
            if(showHelp)
            {
                stringStream << "Description: This command disables high power pairing mode." << std::endl;
                stringStream << "Usage: highpower off" << std::endl << std::endl;
                stringStream << "Parameters:" << std::endl;
                stringStream << "  There are no parameters." << std::endl;
                return stringStream.str();
            }

            _highPowerAdmin = false;

            stringStream << "High power mode disabled." << std::endl;
            return stringStream.str();
        }
        else if(BaseLib::HelperFunctions::checkCliCommand(command, "healall on", "haon", "", 0, arguments, showHelp))
        {
            if(showHelp)
            {
                stringStream << "Description: This command starts healing all nodes, including the sleeping ones." << std::endl;
                stringStream << "Description: You will have to wake them up manually." << std::endl;
                stringStream << "Usage: healall on [DURATION]" << std::endl << std::endl;
                stringStream << "Parameters:" << std::endl;
                stringStream << "  DURATION: Optional duration in seconds to stay in heal mode." << std::endl;
                return stringStream.str();
            }

            int32_t duration = 300;
            if(!arguments.empty())
            {
                duration = BaseLib::Math::getNumber(arguments.at(0), false);
                if(duration < 60 || duration > 10800)
                    return "Invalid duration. Duration has to be greater than 60 and less than 10800.\n";
            }

            auto error = setHealMode(true, duration, true, false);

            if (error->errorStruct && error->type == VariableType::tStruct)
            {
                auto it = error->structValue->find("faultString");
                if (it != error->structValue->end())
                {
                    auto val = it->second;
                    stringStream << val->stringValue << std::endl;
                }
            }
            else
                stringStream << "Heal all enabled." << std::endl;

            return stringStream.str();
        }
        else if(BaseLib::HelperFunctions::checkCliCommand(command, "healonline on", "hoon", "", 0, arguments, showHelp))
        {
            if(showHelp)
            {
                stringStream << "Description: This command starts healing listening nodes." << std::endl;
                stringStream << "Usage: healonline on [DURATION]" << std::endl << std::endl;
                stringStream << "Parameters:" << std::endl;
                stringStream << "  DURATION: Optional duration in seconds to stay in heal mode." << std::endl;
                return stringStream.str();
            }

            int32_t duration = 300;
            if(!arguments.empty())
            {
                duration = BaseLib::Math::getNumber(arguments.at(0), false);
                if(duration < 60 || duration > 10800)
                    return "Invalid duration. Duration has to be greater than 60 and less than 10800.\n";
            }

            auto error = setHealMode(true, duration, false, false);

            if (error->errorStruct && error->type == VariableType::tStruct)
            {
                auto it = error->structValue->find("faultString");
                if (it != error->structValue->end())
                {
                    auto val = it->second;
                    stringStream << val->stringValue << std::endl;
                }
            }
            else
                stringStream << "Heal online enabled." << std::endl;

            return stringStream.str();
        }
        else if(BaseLib::HelperFunctions::checkCliCommand(command, "heal off", "hoff", "", 0, arguments, showHelp))
        {
            if(showHelp)
            {
                stringStream << "Description: This command disables healing." << std::endl;
                stringStream << "Usage: heal off" << std::endl << std::endl;
                stringStream << "Parameters:" << std::endl;
                stringStream << "  There are no parameters." << std::endl;
                return stringStream.str();
            }

            auto error = setHealMode(false, -1, true, false);

            if (error->errorStruct && error->type == VariableType::tStruct)
            {
                auto it = error->structValue->find("faultString");
                if (it != error->structValue->end())
                {
                    auto val = it->second;
                    stringStream << val->stringValue << std::endl;
                }
            }
            else
                stringStream << "Heal disabled." << std::endl;

            return stringStream.str();
        }
        else if(command.compare(0, 13, "peers setname") == 0 || command.compare(0, 2, "pn") == 0)
        {
            uint64_t peerID = 0;
            std::string name;

            std::stringstream stream(command);
            std::string element;
            int32_t offset = (command.at(1) == 'n') ? 0 : 1;
            int32_t index = 0;
            while(std::getline(stream, element, ' '))
            {
                if(index < 1 + offset)
                {
                    index++;
                    continue;
                }
                else if(index == 1 + offset)
                {
                    if(element == "help")
                        break;
                    else
                    {
                        peerID = BaseLib::Math::getNumber(element, false);
                        if(peerID == 0)
                            return "Invalid id.\n";
                    }
                }
                else if(index == 2 + offset)
                    name = element;
                else
                    name += ' ' + element;
                index++;
            }
            if(index == 1 + offset)
            {
                stringStream << "Description: This command sets or changes the name of a peer to identify it more easily." << std::endl;
                stringStream << "Usage: peers setname PEERID NAME" << std::endl << std::endl;
                stringStream << "Parameters:" << std::endl;
                stringStream << "  PEERID:\tThe id of the peer to set the name for. Example: 513" << std::endl;
                stringStream << "  NAME:\tThe name to set. Example: \"1st floor light switch\"." << std::endl;
                return stringStream.str();
            }

            if(!peerExists(peerID))
                stringStream << "This peer is not paired to this central." << std::endl;
            else
            {
                std::shared_ptr<ZWavePeer> peer(getPeer(peerID));
                peer->setName(name);
                stringStream << "Name set to \"" << name << "\"." << std::endl;
            }
            return stringStream.str();
        }
        /*
        else if(BaseLib::HelperFunctions::checkCliCommand(command, "backup", "b", "", 0, arguments, showHelp))
        {
            if(showHelp)
            {
                stringStream << "Description: This command makes a backup for the usb stick (local only)." << std::endl;
                stringStream << "Usage: backup" << std::endl << std::endl;
                stringStream << "Parameters:" << std::endl;
                stringStream << "  There are no parameters." << std::endl;
                return stringStream.str();
            }

            auto error = setBackupMode(false);

            if (error->errorStruct && error->type == VariableType::tStruct)
            {
                auto it = error->structValue->find("faultString");
                if (it != error->structValue->end())
                {
                    auto val = it->second;
                    stringStream << val->stringValue << std::endl;
                }
            }
            else
                stringStream << "Backup finished." << std::endl;

            return stringStream.str();
        }
        */
        else
            return "Unknown command.\n";
    }
    catch(const std::exception& ex)
    {
        GD::out.printEx(__FILE__, __LINE__, __PRETTY_FUNCTION__, ex.what());
    }

    return "Error executing command. See log file for more details.\n";
}


std::shared_ptr<ZWavePeer> ZWaveCentral::createPeer(uint32_t deviceType, int32_t address, std::string serialNumber, bool save)
{
    try
    {
        if(_disposing)
            return std::shared_ptr<ZWavePeer>();
        std::shared_ptr<ZWavePeer> peer = std::make_shared<ZWavePeer>(_deviceId, this);
        peer->setDeviceType(deviceType);
        peer->setAddress(address);
        peer->setSerialNumber(serialNumber);
        peer->setRpcDevice(GD::family->getRpcDevices()->find(deviceType, 0x0, -1));
        if(!peer->getRpcDevice())
            return std::shared_ptr<ZWavePeer>();
        if(save)
            peer->save(true, true, false); //Save and create peerID
        return peer;
    }
    catch(const std::exception& ex)
    {
        GD::out.printEx(__FILE__, __LINE__, __PRETTY_FUNCTION__, ex.what());
    }

    return std::shared_ptr<ZWavePeer>();
}



uint32_t ZWaveCentral::createDeviceForService(const ZWAVEService *service)
{
    if (!service) return 0;

    const uint64_t type = service->GetDeviceType(); // contains the end point number and node id
    const uint64_t modelType = (type >> 16) | (service->GetEndPointID() ? 0x8000000000000000 : 0); // end point number and node id eliminated, but 0x8000... added for end points

    // will be used for
    uint32_t deviceType = 0;
    bool fillDevicesMap = false;
    std::shared_ptr<ZWAVEDevicesDescription> devices = std::dynamic_pointer_cast<ZWAVEDevicesDescription>(GD::family->getRpcDevices());
    if (!devices)
    {
        GD::out.printDebug("The RPC devices are not set");

        return 0;
    }

    if (_deviceTypeCounter <= 1)
    {
        _deviceTypeCounter = devices->getMaxDeviceType();
        fillDevicesMap = true;
        // TODO: should I leave some room here for the device counter to be able to distinguish from the generated ones and the ones loaded from xml files?
    }

    uint32_t version = service->versionReport.ApplicationVersion;
    version <<= 8;
    version |= service->versionReport.ApplicationSubversion;

    std::shared_ptr<HomegearDevice> modelDevice;

    {
        std::lock_guard<std::mutex> lock(_devicesTypeMutex);

        if (fillDevicesMap)
            devices->FillDevicesMap(_devicesTypeMap);

        //auto devTypePair = _devicesTypeMap.find(type);

        // since the devices can have different firmware versions even if they are the same type and model, supporting different classes and especially class versions, better create a new one each time

        //if (devTypePair == _devicesTypeMap.end())
        {
            deviceType = _deviceTypeCounter++;

            // new device type addition, here the device should be also dynamically specified
            GD::out.printInfo("Creating device with id: " + std::to_string(deviceType) + " device type: 0x" + BaseLib::HelperFunctions::getHexString(type));

            //_devicesTypeMap[type].insert(std::make_pair(version, deviceType)); // if there is one already there with the same version, it is not inserted
            //_devicesTypeMap[type][version] = deviceType; // no need to save it, will not be used as a model, only those that come from device xml files will be used, the dynamically generated ones will not
        }
        /*
        else
        {
            deviceType = devTypePair->second;

            GD::out.printInfo("Using device with id: " + std::to_string(deviceType) + " device type: " + std::to_string(type));
        }
        */

        auto devTypeModelVersions = _devicesTypeMap.find(modelType);
        if (devTypeModelVersions == _devicesTypeMap.end())
        {
            // new device type addition, here the device should be also dynamically specified
            GD::out.printInfo("Did not find a model for device with id: " + std::to_string(deviceType) + " device type: 0x" + BaseLib::HelperFunctions::getHexString(modelType) + " using default");
            modelDevice = GD::family->GetModelDevice();
        }
        else
        {
            uint32_t foundId = 0;

            auto devTypeModelVersion = devTypeModelVersions->second.find(version);
            if (devTypeModelVersion == devTypeModelVersions->second.end())
            {
                for (const auto& VerTypePair : devTypeModelVersions->second)
                {
                    if (VerTypePair.first == version)
                    {
                        foundId = VerTypePair.second;
                        break;
                    }
                    else
                    {
                        const uint16_t minVersion = VerTypePair.first & 0xffff;
                        const uint16_t maxVersion = VerTypePair.first >> 16;

                        if (version >= minVersion && (0 == maxVersion || version <= maxVersion))
                        {
                            foundId = VerTypePair.second;
                            break;
                        }
                    }
                }
            }
            else
            {
                foundId = devTypeModelVersion->second;
            }

            if (foundId) modelDevice = devices->find(foundId, version);

            if (modelDevice)
                GD::out.printInfo("Found a model for device with id: " + std::to_string(deviceType) + " device type: 0x" + BaseLib::HelperFunctions::getHexString(modelType) + " Id for device model: " + std::to_string(foundId));
            else
                modelDevice = GD::family->GetModelDevice();
        }
    }

    if (_disposing)
        return deviceType;


    GD::out.printInfo("Adding device...");

    // the 'type' is unique for each device, not the best thing if there are many identical devices
    std::shared_ptr<HomegearDevice> device = devices->AddDevice(type, deviceType, service, modelDevice, GD::family->_commandClasses);

    GD::out.printInfo("Device added, checking...");

    // check the device for correctness, maybe should call this only in debug mode?
    devices->CheckDevice(device);

    return deviceType;
}


void ZWaveCentral::updatePeer(ZWAVEService *service, const std::string& interfaceID)
{
    if (_disposing || !service || service->host_name.empty() || !service->IsValid()/*|| service->mode == ZWAVEService::MODE_PROBING*/)
        return;

    std::shared_ptr<ZWavePeer> peer;

    //std::unique_lock<std::mutex> lockGuard(_pairMutex);

    const bool wakeupDev = service->IsWakeupDevice();

    auto it = _peersBySerial.find(service->host_name);
    if (_peersBySerial.end() == it)
    {
        BaseLib::PRpcClientInfo clientInfo;

        if (service->isSecured2)
            GD::out.printMessage("Creating secure S2 peer with serial: " + service->host_name);
        else if (service->isSecured)
            GD::out.printMessage("Creating secure S0 peer with serial: " + service->host_name);
        else
            GD::out.printMessage("Creating non-secure peer with serial: " + service->host_name);

        uint32_t deviceType = createDeviceForService(service);

        GD::out.printInfo("Created device for service: " + service->host_name);

        createDevice(clientInfo, deviceType, service->host_name, service->GetFakeAddress(), 0, interfaceID);

        GD::out.printInfo("Created device: " + service->host_name);

        peer = getPeer(service->host_name);
        if (peer)
        {
            //if(_peersBySerial.find(peer->getSerialNumber()) != _peersBySerial.end()) _peersBySerial.erase(peer->getSerialNumber());
            //if(_peersById.find(peer->getID()) != _peersById.end()) _peersById.erase(peer->getID());
            //lockGuard.unlock();

            peer->newlyAdded = true;
            peer->setName(service->name);
        }
    }
    else
    {
        if (service->isSecured2)
            GD::out.printMessage("Updating secure S2 peer with serial: " + service->host_name);
        else if (service->isSecured)
            GD::out.printMessage("Updating secure S0 peer with serial: " + service->host_name);
        else
            GD::out.printMessage("Updating non-secure peer with serial: " + service->host_name);

        peer = getPeer(service->host_name);
    }

    if (peer)
    {
        //if(_peersBySerial.find(peer->getSerialNumber()) != _peersBySerial.end()) _peersBySerial.erase(peer->getSerialNumber());
        //if(_peersById.find(peer->getID()) != _peersById.end()) _peersById.erase(peer->getID());
        //lockGuard.unlock();

        {
            std::lock_guard<std::mutex> lock(peer->serviceMutex);

            if (peer->service.info.size())
            {
                service->info = peer->service.info;
                if (!service->epid)
                    service->AddMandatoryClasses(); //not needed, but be sure
                if (peer->service.isSecured)
                    service->RemoveSecurityClassFromNonSecure();
            }


            if (peer->service.aggregated.size())
                service->aggregated = peer->service.aggregated;

            if (peer->service.versions.size())
            {
                service->versions = peer->service.versions; // already has some version info in it
                service->versionsRetrieved = peer->service.versionsRetrieved;
            }
            if (peer->service.secureClasses.size() && service->secureClasses.empty())
            {
                service->secureClasses = peer->service.secureClasses;
            }
            if (peer->service.secureVersions.size())
            {
                service->secureVersions = peer->service.secureVersions;
                service->secureVersionsRetrieved = peer->service.secureVersionsRetrieved;
            }
            if (peer->service.manufacturerID && !service->manufacturerID)
                service->manufacturerID = peer->service.manufacturerID;
            if (peer->service.productType && !service->productType)
                service->productType = peer->service.productType;
            if (peer->service.productID && !service->productID)
                service->productID = peer->service.productID;

            if (peer->service.supportsSecurity)
                service->supportsSecurity = true;
            if (peer->service.isSecured)
                service->isSecured = true;

            if (peer->service.isSecured2)
                service->isSecured2 = true;

            if (peer->service.security2Level > 0)
                service->security2Level = peer->service.security2Level;

            if (peer->service.isController)
                service->isController = true;
            if (peer->service.isAdded)
                service->isAdded = true;

            if (peer->service.versionReport.IsValid())
                service->versionReport = peer->service.versionReport;

            peer->service = *service;
            peer->initializeServiceVariables();
        }

        /*
        if (service->addr.sin_addr.s_addr && service->addr.sin_addr.s_addr != (uint32_t)peer->getAddress())
        {
            uint32_t oldAddr = service->addr.sin_addr.s_addr;

            peer->setAddress(service->addr.sin_addr.s_addr);

            std::lock_guard<std::mutex> lock(_peersMutex);
            _peers.erase(oldAddr);
            _peers[peer->getAddress()] = peer;
        }
        */

        peer->save(true, true, false);
    }

    /*
    if (peer)
    {
        lockGuard.lock();
        _peersBySerial[peer->getSerialNumber()] = peer;
        _peersById[peer->getID()] = peer;
        lockGuard.unlock();
    }
    */


#ifdef HAS_ZIP

    if (service->IsMainGateway() && service->GetIpAddress())
    {
        if (!service->IsGateway())
            GD::out.printError("Node 1 is not the gateway!");

        // will have to change this to handle multiple interfaces
        char addrbuf[INET6_ADDRSTRLEN];
        inet_ntop(AF_INET, &service->addr.sin_addr, addrbuf, INET6_ADDRSTRLEN);

        for (auto &physInt : GD::physicalInterfaces)
        {
            if (physInt.second->isIP)
            {
                std::shared_ptr<IZWaveIPInterface> ipInterf = std::dynamic_pointer_cast<IZWaveIPInterface>(physInt.second);
                ipInterf->ConnectToGateway(addrbuf, service->addr.sin_port);
            }
        }
    }

#endif

    if (peer)
    {
        if (service->GetIpAddress() &&
                (!peer->getVerPacketsSent || (!peer->getPacketsSent && peer->getVerPacketsFinished)))
        {
            _bl->threadManager.start(peer->getThread, false, peer->getVerPacketsSent ? &ZWavePeer::SendAllGetPackets : &ZWavePeer::SendAllGetVerPackets, peer, wakeupDev);
        }
    }

    if (service->isSecured2)
        GD::out.printMessage("Updated secure S2 peer with serial: " + service->host_name);
    else if (service->isSecured)
        GD::out.printMessage("Updated secure S0 peer with serial: " + service->host_name);
    else
        GD::out.printMessage("Updated non-secure peer with serial: " + service->host_name);
}

void ZWaveCentral::deletePeer(const ZWAVEService *service)
{
    if (_disposing || !service || !_allowDeletePeer)
        return;

    GD::out.printMessage("Deleting peer with serial: " + service->host_name);

    BaseLib::PRpcClientInfo clientInfo;

    deleteDevice(clientInfo, service->host_name, 0);
}

void  ZWaveCentral::deletePeerByAddr(uint32_t addr)
{
    if (_disposing || addr <= 1 || addr == 0xff)
        return;

    std::shared_ptr<ZWavePeer> peer(getPeer(addr));
    if(!peer)
        return;

    GD::out.printMessage("Deleting peer with addr: " + std::to_string(addr));

    BaseLib::PRpcClientInfo clientInfo;

    deleteDevice(clientInfo, peer->getID(), 0);
}


void ZWaveCentral::refreshPeers(ZWAVEServices* services, const std::string& interfaceID)
{
    if (_disposing || !services)
        return;

    for (auto& serv : services->services)
    {
        updatePeer(&serv.second, interfaceID);
    }
}


PVariable ZWaveCentral::createDevice(BaseLib::PRpcClientInfo clientInfo, int32_t deviceType, std::string serialNumber, int32_t address, int32_t firmwareVersion, std::string interfaceId)
{
    try
    {
        if(peerExists(serialNumber))
            return Variable::createError(-5, "This peer is already paired to this central.");

        std::shared_ptr<ZWavePeer> peer = createPeer(deviceType, address, serialNumber, false);
        if(!peer || !peer->getRpcDevice())
            return Variable::createError(-6, "Unknown device type.");

        try
        {
            peer->save(true, true, false);
            peer->initializeCentralConfig();
            peer->setPhysicalInterfaceId(interfaceId);

            std::lock_guard<std::mutex> lock(_peersMutex);
            _peers[peer->getAddress()] = peer;
            _peersById[peer->getID()] = peer;
            if(!peer->getSerialNumber().empty())
                _peersBySerial[peer->getSerialNumber()] = peer;
        }
        catch(const std::exception& ex)
        {
            GD::out.printEx(__FILE__, __LINE__, __PRETTY_FUNCTION__, ex.what());
        }

        PVariable deviceDescriptions = std::make_shared<Variable>(VariableType::tArray);
        deviceDescriptions->arrayValue = peer->getDeviceDescriptions(clientInfo, true, std::map<std::string, bool>());
        std::vector<uint64_t> newIds{ peer->getID() };
        raiseRPCNewDevices(newIds, deviceDescriptions);


        AddPairingState(peer->getID(), "success", "l10n.zwave.pairing.peerAddSuccess");

        GD::out.printMessage("Added peer 0x" + BaseLib::HelperFunctions::getHexString(peer->getID()) + ".");

        return std::make_shared<Variable>((uint32_t)peer->getID());
    }
    catch(const std::exception& ex)
    {
        GD::out.printEx(__FILE__, __LINE__, __PRETTY_FUNCTION__, ex.what());
    }

    return Variable::createError(-32500, "Unknown application error.");
}

bool ZWaveCentral::RemovePeerFromArrays(uint64_t id)
{
    std::shared_ptr<ZWavePeer> peer(getPeer(id));
    if(!peer)
        return false;

    std::lock_guard<std::mutex> lock(_peersMutex);
    _peersBySerial.erase(peer->getSerialNumber());
    _peersById.erase(id);
    _peers.erase(peer->getAddress());

    return true;
}

void ZWaveCentral::AddPeerIntoArrays(std::shared_ptr<ZWavePeer> peer)
{
    std::lock_guard<std::mutex> lock(_peersMutex);

    _peersBySerial[peer->getSerialNumber()] = peer;
    _peersById[peer->getID()] = peer;
    _peers[peer->getAddress()] = peer;
}

bool ZWaveCentral::WaitForPeer(std::shared_ptr<ZWavePeer>& peer, unsigned int use_count)
{
    int32_t i = 0;

    while(peer.use_count() > use_count && i < 600)
    {
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
        ++i;
    }

    if(i == 600)
    {
        GD::out.printError("Error: Peer refresh took too long.");

        return false;
    }

    return true;
}


PVariable ZWaveCentral::deleteDevice(BaseLib::PRpcClientInfo clientInfo, std::string serialNumber, int32_t flags)
{
    try
    {
        if(serialNumber.empty())
            return Variable::createError(-2, "Unknown device.");
        std::shared_ptr<ZWavePeer> peer(getPeer(serialNumber));
        if(!peer)
            return std::make_shared<Variable>(VariableType::tVoid);

        return deleteDevice(clientInfo, peer->getID(), flags);
    }
    catch(const std::exception& ex)
    {
        GD::out.printEx(__FILE__, __LINE__, __PRETTY_FUNCTION__, ex.what());
    }

    return Variable::createError(-32500, "Unknown application error.");
}

PVariable ZWaveCentral::deleteDevice(BaseLib::PRpcClientInfo clientInfo, uint64_t peerID, int32_t flags)
{
    try
    {
        if(peerID == 0)
            return Variable::createError(-2, "Unknown device.");
        std::shared_ptr<ZWavePeer> peer(getPeer(peerID));
        if(!peer)
            return std::make_shared<Variable>(VariableType::tVoid);
        uint64_t id = peer->getID();

        deletePeer(id);

        if(peerExists(id))
            return Variable::createError(-1, "Error deleting peer. See log for more details.");

        return std::make_shared<Variable>(VariableType::tVoid);
    }
    catch(const std::exception& ex)
    {
        GD::out.printEx(__FILE__, __LINE__, __PRETTY_FUNCTION__, ex.what());
    }

    return Variable::createError(-32500, "Unknown application error.");
}

void ZWaveCentral::pairingModeTimer(int32_t duration, bool debugOutput)
{
    try
    {
        _pairing = true;
        if(debugOutput)
            GD::out.printInfo("Info: Pairing mode enabled.");
        _timeLeftInPairingMode = duration;
        int64_t startTime = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::system_clock::now().time_since_epoch()).count();
        int64_t timePassed = 0;
        while(timePassed < ((int64_t)duration * 1000) && !_stopPairingModeThread)
        {
            std::this_thread::sleep_for(std::chrono::milliseconds(250));
            timePassed = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::system_clock::now().time_since_epoch()).count() - startTime;
            _timeLeftInPairingMode = duration - (timePassed / 1000);
        }
        _timeLeftInPairingMode = 0;

        //for (auto &physInt : GD::physicalInterfaces)
        //{
        //    physInt.second->AbortInclusion();
        //}
        GD::interfaces->AbortInclusion();

        _allowDeletePeer = false;
        _pairing = false;
        if(debugOutput)
            GD::out.printInfo("Info: Pairing mode disabled.");
    }
    catch(const std::exception& ex)
    {
        GD::out.printEx(__FILE__, __LINE__, __PRETTY_FUNCTION__, ex.what());
    }
}


#ifdef ZWAVE_LEARN


void ZWaveCentral::learnModeTimer(int32_t duration, bool debugOutput)
{
    try
    {
        _pairing = true;
        _learnMode = true;
        if(debugOutput)
            GD::out.printInfo("Info: Learn mode enabled.");
        _timeLeftInPairingMode = duration;
        int64_t startTime = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::system_clock::now().time_since_epoch()).count();
        int64_t timePassed = 0;
        while(timePassed < ((int64_t)duration * 1000) && !_stopPairingModeThread)
        {
            std::this_thread::sleep_for(std::chrono::milliseconds(250));
            timePassed = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::system_clock::now().time_since_epoch()).count() - startTime;
            _timeLeftInPairingMode = duration - (timePassed / 1000);
        }
        _timeLeftInPairingMode = 0;

        for (auto &physInt : GD::physicalInterfaces)
        {
            physInt.second->SetLearnMode(false);
        }

        _allowDeletePeer = false;
        _pairing = false;
        _learnMode = false;
        if(debugOutput)
            GD::out.printInfo("Info: Learn mode disabled.");
    }
    catch(const std::exception& ex)
    {
        GD::out.printEx(__FILE__, __LINE__, __PRETTY_FUNCTION__, ex.what());
    }
}

#endif


void ZWaveCentral::healModeTimer(int32_t duration, bool debugOutput)
{
    try
    {
        _pairing = true;
        _healOn = true;
        if(debugOutput)
            GD::out.printInfo("Info: Heal mode enabled.");
        _timeLeftInPairingMode = duration;
        int64_t startTime = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::system_clock::now().time_since_epoch()).count();
        int64_t timePassed = 0;
        while(timePassed < ((int64_t)duration * 1000) && !_stopPairingModeThread)
        {
            std::this_thread::sleep_for(std::chrono::milliseconds(250));
            timePassed = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::system_clock::now().time_since_epoch()).count() - startTime;
            _timeLeftInPairingMode = duration - (timePassed / 1000);
        }
        _timeLeftInPairingMode = 0;

        //for (auto &physInt : GD::physicalInterfaces)
        //{
        //    physInt.second->AbortHeal();
        //}
        GD::interfaces->AbortHeal();

        _allowDeletePeer = false;
        _pairing = false;
        _healOn = false;
        if(debugOutput)
            GD::out.printInfo("Info: Heal mode disabled.");
    }
    catch(const std::exception& ex)
    {
        GD::out.printEx(__FILE__, __LINE__, __PRETTY_FUNCTION__, ex.what());
    }
}

void ZWaveCentral::AddPairingMessage(const std::string& messageId, const std::string& variable)
{
    auto pairingMsg = std::make_shared<PairingMessage>(messageId);

    if (!variable.empty())
        pairingMsg->variables.emplace_back(variable);

    std::lock_guard<std::mutex> newPeersGuard(_newPeersMutex);
    _pairingMessages.emplace_back(pairingMsg);
}


void ZWaveCentral::AddPairingState(uint64_t peerId, const std::string& state, const std::string& messageId)
{
    auto pairingState = std::make_shared<PairingState>();
    pairingState->peerId = peerId;
    pairingState->state = "success";
    pairingState->messageId = messageId;

    std::lock_guard<std::mutex> newPeersGuard(_newPeersMutex);
    _newPeers[BaseLib::HelperFunctions::getTime()].emplace_back(std::move(pairingState));
}

PVariable ZWaveCentral::getPairingState(BaseLib::PRpcClientInfo clientInfo)
{
    try
    {
        auto states = std::make_shared<BaseLib::Variable>(BaseLib::VariableType::tStruct);

        states->structValue->emplace("pairingModeEnabled", std::make_shared<BaseLib::Variable>(_pairing));
        states->structValue->emplace("pairingModeEndTime", std::make_shared<BaseLib::Variable>(BaseLib::HelperFunctions::getTimeSeconds() + _timeLeftInPairingMode));

        {
            std::lock_guard<std::mutex> newPeersGuard(_newPeersMutex);

            auto pairingMessages = std::make_shared<BaseLib::Variable>(BaseLib::VariableType::tArray);
            pairingMessages->arrayValue->reserve(_pairingMessages.size());
            for(auto& message : _pairingMessages)
            {
                auto pairingMessage = std::make_shared<BaseLib::Variable>(BaseLib::VariableType::tStruct);
                pairingMessage->structValue->emplace("messageId", std::make_shared<BaseLib::Variable>(message->messageId));
                auto variables = std::make_shared<BaseLib::Variable>(BaseLib::VariableType::tArray);
                variables->arrayValue->reserve(message->variables.size());
                for(auto& variable : message->variables)
                {
                    variables->arrayValue->emplace_back(std::make_shared<BaseLib::Variable>(variable));
                }
                pairingMessage->structValue->emplace("variables", variables);
                pairingMessages->arrayValue->push_back(pairingMessage);
            }
            states->structValue->emplace("general", std::move(pairingMessages));

            for(auto& element : _newPeers)
            {
                for(auto& peer : element.second)
                {
                    auto peerState = std::make_shared<BaseLib::Variable>(BaseLib::VariableType::tStruct);
                    peerState->structValue->emplace("state", std::make_shared<BaseLib::Variable>(peer->state));
                    peerState->structValue->emplace("messageId", std::make_shared<BaseLib::Variable>(peer->messageId));
                    auto variables = std::make_shared<BaseLib::Variable>(BaseLib::VariableType::tArray);
                    variables->arrayValue->reserve(peer->variables.size());
                    for(auto& variable : peer->variables)
                    {
                        variables->arrayValue->emplace_back(std::make_shared<BaseLib::Variable>(variable));
                    }
                    peerState->structValue->emplace("variables", variables);
                    states->structValue->emplace(std::to_string(peer->peerId), std::move(peerState));
                }
            }
        }

        return states;
    }
    catch(const std::exception& ex)
    {
        _bl->out.printEx(__FILE__, __LINE__, __PRETTY_FUNCTION__, ex.what());
    }

    return Variable::createError(-32500, "Unknown application error.");
}

PVariable ZWaveCentral::setInstallMode(BaseLib::PRpcClientInfo clientInfo, bool on, uint32_t duration, BaseLib::PVariable metadata, bool debugOutput)
{
    try
    {
        /*
        double timeSinceLastStage = 120;
        for (auto &physInt : GD::physicalInterfaces)
        {
            if (physInt.second->IsInNetworkAdminMode() && on)
                return Variable::createError(-32500, "Still in network admin mode. Please wait until it's finished.");

            timeSinceLastStage = std::min(timeSinceLastStage, physInt.second->TimeSinceLastAdminStage());
        }
        */
        if (on && GD::interfaces->IsInNetworkAdminMode())
            return Variable::createError(-32500, "Still in network admin mode. Please wait until it's finished.");

        double timeSinceLastStage = GD::interfaces->TimeSinceLastAdminStage();

        if (on)
        {

            // check to see if there is some peer still needed configuration
            {
                std::lock_guard<std::mutex> lock(_peersMutex);

                bool configPending = false;
                bool initializationOn = false;

                for(std::map<uint64_t, std::shared_ptr<BaseLib::Systems::Peer>>::iterator i = _peersById.begin(); i != _peersById.end(); ++i)
                {
                    //Necessary, because peers can be assigned to multiple virtual devices
                    if(i->second->getParentID() != _deviceId)
                        continue;

                    std::shared_ptr<ZWavePeer> peer(std::dynamic_pointer_cast<ZWavePeer>(i->second));

                    if (peer->isConfigPending())
                        configPending = true;
                    else if (peer->isGetStillOn())
                        initializationOn = true;
                }

                if (timeSinceLastStage < 60)
                {
                    if (configPending)
                        return Variable::createError(-32500, "A peer has its configuration pending. Please wait until it's finished.");
                    else if (initializationOn)
                        return Variable::createError(-32500, "Information is still requested for a peer. Please wait until it's finished.");
                    else if (timeSinceLastStage < 15)
                        return Variable::createError(-32500, "Less than 15 seconds passed since last network administration stage. Please wait a little until retrying.");
                }
            }
        }
        else if (timeSinceLastStage < 30)
            return Variable::createError(-32500, "Less than 30 seconds passed since last network administration stage. Please wait a little until retrying.");

        std::lock_guard<std::mutex> pairingModeGuard(_pairingModeThreadMutex);
        if(_disposing)
            return Variable::createError(-32500, "Central is disposing.");
        _stopPairingModeThread = true;
        _bl->threadManager.join(_pairingModeThread);
        _stopPairingModeThread = false;
        _timeLeftInPairingMode = 0;

        bool secure = true;
        bool S2 = false;
        int S2level = 1;
        bool GrantOnlyMaxLevel = false;

        std::vector<uint8_t> dskTest;
        if(metadata)
        {
            auto metadataIterator = metadata->structValue->find("secure");
            if(metadataIterator != metadata->structValue->end())
                secure = metadataIterator->second->booleanValue;

            metadataIterator = metadata->structValue->find("S2");
            if(metadataIterator != metadata->structValue->end())
                S2 = metadataIterator->second->booleanValue;

            metadataIterator = metadata->structValue->find("S2level");
            if(metadataIterator != metadata->structValue->end())
                S2level = metadataIterator->second->integerValue;

            metadataIterator = metadata->structValue->find("GrantOnlyMaxLevel");
            if(metadataIterator != metadata->structValue->end())
                GrantOnlyMaxLevel = metadataIterator->second->booleanValue;

            metadataIterator = metadata->structValue->find("DSKcheck");
            if(metadataIterator != metadata->structValue->end())
                dskTest = metadataIterator->second->binaryValue;
        }

        if(on && duration >= 5)
        {
            std::lock_guard<std::mutex> newPeersGuard(_newPeersMutex);
            _newPeers.clear();
            _pairingMessages.clear();
        }

/*
        for (auto &physInt : GD::physicalInterfaces)
        {
#ifdef HAS_ZIP

            if (on && physInt.second->isIP)
            {
                std::shared_ptr<IZWaveIPInterface> ipInterf = std::dynamic_pointer_cast<IZWaveIPInterface>(physInt.second);
                ipInterf->Browse();
            }

#endif // HAS_ZIP

            if (on)
            {
                if (secure)
                    physInt.second->SecurePairOn(_highPowerAdmin, S2, S2level, GrantOnlyMaxLevel, dskTest);
                else
                    physInt.second->PairOn(_highPowerAdmin);
            }
            else
                physInt.second->AbortInclusion();
        }
*/
        if (on)
        {
            if (secure)
                GD::interfaces->SecurePairOn(_highPowerAdmin, S2, S2level, GrantOnlyMaxLevel, dskTest);
            else
                GD::interfaces->PairOn(_highPowerAdmin);
        }
        else
            GD::interfaces->AbortInclusion();

        if(on && duration >= 5)
        {
            _timeLeftInPairingMode = duration; //It's important to set it here, because the thread often doesn't completely initialize before getInstallMode requests _timeLeftInPairingMode
            _bl->threadManager.start(_pairingModeThread, true, &ZWaveCentral::pairingModeTimer, this, duration, debugOutput);
        }
        return std::make_shared<Variable>(VariableType::tVoid);
    }
    catch(const std::exception& ex)
    {
        GD::out.printEx(__FILE__, __LINE__, __PRETTY_FUNCTION__, ex.what());
    }

    return Variable::createError(-32500, "Unknown application error.");
}

std::shared_ptr<Variable> ZWaveCentral::setRemoveMode(BaseLib::PRpcClientInfo clientInfo, bool on, uint32_t duration, bool debugOutput)
{
    try
    {
        /*
        double timeSinceLastStage = 120;
        for (auto &physInt : GD::physicalInterfaces)
        {
            if (physInt.second->IsInNetworkAdminMode() && on)
                return Variable::createError(-32500, "Still in network admin mode. Please wait until it's finished.");

            timeSinceLastStage = std::min(timeSinceLastStage, physInt.second->TimeSinceLastAdminStage());
        }
        */
        if (on && GD::interfaces->IsInNetworkAdminMode())
            return Variable::createError(-32500, "Still in network admin mode. Please wait until it's finished.");

        double timeSinceLastStage = GD::interfaces->TimeSinceLastAdminStage();

        if (on)
        {

            // check to see if there is some peer still needed configuration
            {
                std::lock_guard<std::mutex> lock(_peersMutex);

                bool configPending = false;
                bool initializationOn = false;

                for(std::map<uint64_t, std::shared_ptr<BaseLib::Systems::Peer>>::iterator i = _peersById.begin(); i != _peersById.end(); ++i)
                {
                    //Necessary, because peers can be assigned to multiple virtual devices
                    if(i->second->getParentID() != _deviceId)
                        continue;

                    std::shared_ptr<ZWavePeer> peer(std::dynamic_pointer_cast<ZWavePeer>(i->second));

                    if (peer->isConfigPending())
                        configPending = true;
                    else if (peer->isGetStillOn())
                        initializationOn = true;
                }

                if (timeSinceLastStage < 60)
                {
                    if (configPending)
                        return Variable::createError(-32500, "A peer has its configuration pending. Please wait until it's finished.");
                    else if (initializationOn)
                        return Variable::createError(-32500, "Information is still requested for a peer. Please wait until it's finished.");
                    else if (timeSinceLastStage < 15)
                        return Variable::createError(-32500, "Less than 15 seconds passed since last network administration stage. Please wait a little until retrying.");
                }
            }
        }
        else if (timeSinceLastStage < 30)
            return Variable::createError(-32500, "Less than 30 seconds passed since last network administration stage. Please wait a little until retrying.");

        std::lock_guard<std::mutex> pairingModeGuard(_pairingModeThreadMutex);
        if(_disposing)
            return Variable::createError(-32500, "Central is disposing.");
        _stopPairingModeThread = true;
        _bl->threadManager.join(_pairingModeThread);
        _stopPairingModeThread = false;
        _timeLeftInPairingMode = 0;

        _allowDeletePeer = (on && duration >= 5) ? true : false;

        /*
        for (auto &physInt : GD::physicalInterfaces)
        {
#ifdef HAS_ZIP
            if (on && physInt.second->isIP)
            {
                std::shared_ptr<IZWaveIPInterface> ipInterf = std::dynamic_pointer_cast<IZWaveIPInterface>(physInt.second);
                ipInterf->Browse();
            }
#endif // HAS_ZIP

            if (on)
                physInt.second->PairOff(_highPowerAdmin);
            else
                physInt.second->AbortInclusion();
        }
        */

        if (on)
            GD::interfaces->PairOff(_highPowerAdmin);
        else
            GD::interfaces->AbortInclusion();

        if(on && duration >= 5)
        {
            _timeLeftInPairingMode = duration; //It's important to set it here, because the thread often doesn't completely initialize before getInstallMode requests _timeLeftInPairingMode
            _bl->threadManager.start(_pairingModeThread, true, &ZWaveCentral::pairingModeTimer, this, duration, debugOutput);
        }
        return std::make_shared<Variable>(VariableType::tVoid);
    }
    catch(const std::exception& ex)
    {
        GD::out.printEx(__FILE__, __LINE__, __PRETTY_FUNCTION__, ex.what());
    }

    return Variable::createError(-32500, "Unknown application error.");
}



PVariable ZWaveCentral::setRemoveFailedMode(BaseLib::PRpcClientInfo clientInfo, uint8_t nodeID, bool on, uint32_t duration, bool debugOutput)
{
    try
    {
        /*
        double timeSinceLastStage = 120;
        for (auto &physInt : GD::physicalInterfaces)
        {
            if (physInt.second->IsInNetworkAdminMode() && on)
                return Variable::createError(-32500, "Still in network admin mode. Please wait until it's finished.");

            timeSinceLastStage = std::min(timeSinceLastStage, physInt.second->TimeSinceLastAdminStage());
        }
        */
        if (on && GD::interfaces->IsInNetworkAdminMode())
            return Variable::createError(-32500, "Still in network admin mode. Please wait until it's finished.");

        double timeSinceLastStage = GD::interfaces->TimeSinceLastAdminStage();

        if (on)
        {

            // check to see if there is some peer still needed configuration
            {
                std::lock_guard<std::mutex> lock(_peersMutex);

                bool configPending = false;
                bool initializationOn = false;

                for(std::map<uint64_t, std::shared_ptr<BaseLib::Systems::Peer>>::iterator i = _peersById.begin(); i != _peersById.end(); ++i)
                {
                    //Necessary, because peers can be assigned to multiple virtual devices
                    if(i->second->getParentID() != _deviceId)
                        continue;

                    std::shared_ptr<ZWavePeer> peer(std::dynamic_pointer_cast<ZWavePeer>(i->second));

                    if (peer->isConfigPending())
                        configPending = true;
                    else if (peer->isGetStillOn())
                        initializationOn = true;
                }

                if (timeSinceLastStage < 60)
                {
                    if (configPending)
                        return Variable::createError(-32500, "A peer has its configuration pending. Please wait until it's finished.");
                    else if (initializationOn)
                        return Variable::createError(-32500, "Information is still requested for a peer. Please wait until it's finished.");
                    else if (timeSinceLastStage < 15)
                        return Variable::createError(-32500, "Less than 15 seconds passed since last network administration stage. Please wait a little until retrying.");
                }
            }
        }
        else if (timeSinceLastStage < 30)
            return Variable::createError(-32500, "Less than 30 seconds passed since last network administration stage. Please wait a little until retrying.");


        std::lock_guard<std::mutex> pairingModeGuard(_pairingModeThreadMutex);
        if(_disposing)
            return Variable::createError(-32500, "Central is disposing.");
        _stopPairingModeThread = true;
        _bl->threadManager.join(_pairingModeThread);
        _stopPairingModeThread = false;
        _timeLeftInPairingMode = 0;

        _allowDeletePeer = (on && duration >= 5) ? true : false;

        /*
        for (auto &physInt : GD::physicalInterfaces)
        {
            if (on)
            {
#ifdef HAS_ZIP

                if (physInt.second->isIP)
                {
                    std::shared_ptr<IZWaveIPInterface> ipInterf = std::dynamic_pointer_cast<IZWaveIPInterface>(physInt.second);
                    ipInterf->Browse();
                }
#endif // HAS_ZIP

                physInt.second->RemoveFailedNode(nodeID);
            }
            else
            {
                physInt.second->AbortInclusion();
            }
        }
        */

        if (on)
            GD::interfaces->RemoveFailedNode(nodeID);
        else
            GD::interfaces->AbortInclusion();

        if(on && duration >= 5)
        {
            _timeLeftInPairingMode = duration; //It's important to set it here, because the thread often doesn't completely initialize before getInstallMode requests _timeLeftInPairingMode
            _bl->threadManager.start(_pairingModeThread, true, &ZWaveCentral::pairingModeTimer, this, duration, debugOutput);
        }
        return std::make_shared<Variable>(VariableType::tVoid);
    }
    catch(const std::exception& ex)
    {
        GD::out.printEx(__FILE__, __LINE__, __PRETTY_FUNCTION__, ex.what());
    }

    return Variable::createError(-32500, "Unknown application error.");
}

PVariable ZWaveCentral::setReplaceFailedMode(BaseLib::PRpcClientInfo clientInfo, uint8_t nodeID, bool on, uint32_t duration, bool debugOutput)
{
    try
    {
        /*
        double timeSinceLastStage = 120;
        for (auto &physInt : GD::physicalInterfaces)
        {
            if (physInt.second->IsInNetworkAdminMode())
                return Variable::createError(-32500, "Still in network admin mode. Please wait until it's finished.");

            timeSinceLastStage = std::min(timeSinceLastStage, physInt.second->TimeSinceLastAdminStage());
        }
        */
        if (on && GD::interfaces->IsInNetworkAdminMode())
            return Variable::createError(-32500, "Still in network admin mode. Please wait until it's finished.");

        double timeSinceLastStage = GD::interfaces->TimeSinceLastAdminStage();

        if (on)
        {

            // check to see if there is some peer still needed configuration
            {
                std::lock_guard<std::mutex> lock(_peersMutex);

                bool configPending = false;
                bool initializationOn = false;

                for(std::map<uint64_t, std::shared_ptr<BaseLib::Systems::Peer>>::iterator i = _peersById.begin(); i != _peersById.end(); ++i)
                {
                    //Necessary, because peers can be assigned to multiple virtual devices
                    if(i->second->getParentID() != _deviceId)
                        continue;

                    std::shared_ptr<ZWavePeer> peer(std::dynamic_pointer_cast<ZWavePeer>(i->second));

                    if (peer->isConfigPending())
                        configPending = true;
                    else if (peer->isGetStillOn())
                        initializationOn = true;
                }

                if (timeSinceLastStage < 60)
                {
                    if (configPending)
                        return Variable::createError(-32500, "A peer has its configuration pending. Please wait until it's finished.");
                    else if (initializationOn)
                        return Variable::createError(-32500, "Information is still requested for a peer. Please wait until it's finished.");
                    else if (timeSinceLastStage < 15)
                        return Variable::createError(-32500, "Less than 15 seconds passed since last network administration stage. Please wait a little until retrying.");
                }
            }
        }
        else if (timeSinceLastStage < 30)
            return Variable::createError(-32500, "Less than 30 seconds passed since last network administration stage. Please wait a little until retrying.");


        std::lock_guard<std::mutex> pairingModeGuard(_pairingModeThreadMutex);
        if(_disposing)
            return Variable::createError(-32500, "Central is disposing.");
        _stopPairingModeThread = true;
        _bl->threadManager.join(_pairingModeThread);
        _stopPairingModeThread = false;
        _timeLeftInPairingMode = 0;

        if(on && duration >= 5)
        {
            std::lock_guard<std::mutex> newPeersGuard(_newPeersMutex);
            _newPeers.clear();
            _pairingMessages.clear();
        }

        /*
        for (auto &physInt : GD::physicalInterfaces)
        {
            if (on)
            {
#ifdef HAS_ZIP

                if (physInt.second->isIP)
                {
                    std::shared_ptr<IZWaveIPInterface> ipInterf = std::dynamic_pointer_cast<IZWaveIPInterface>(physInt.second);
                    ipInterf->Browse();
                }
#endif // HAS_ZIP

                physInt.second->ReplaceFailedNode(nodeID);
            }
            else
            {
                physInt.second->AbortInclusion();
            }
        }
        */

        if (on)
            GD::interfaces->ReplaceFailedNode(nodeID);
        else
            GD::interfaces->AbortInclusion();

        if(on && duration >= 5)
        {
            _timeLeftInPairingMode = duration; //It's important to set it here, because the thread often doesn't completely initialize before getInstallMode requests _timeLeftInPairingMode
            _bl->threadManager.start(_pairingModeThread, true, &ZWaveCentral::pairingModeTimer, this, duration, debugOutput);
        }
        return std::make_shared<Variable>(VariableType::tVoid);
    }
    catch(const std::exception& ex)
    {
        GD::out.printEx(__FILE__, __LINE__, __PRETTY_FUNCTION__, ex.what());
    }

    return Variable::createError(-32500, "Unknown application error.");
}

#ifdef NETWORK_UPDATE

PVariable ZWaveCentral::setNetworkUpdateMode(BaseLib::PRpcClientInfo clientInfo, bool on, uint32_t duration, bool debugOutput)
{
    try
    {
        double timeSinceLastStage = 120;
        for (auto &physInt : GD::physicalInterfaces)
        {
            if (physInt.second->IsInNetworkAdminMode() && on)
                return Variable::createError(-32500, "Still in network admin mode. Please wait until it's finished.");

            timeSinceLastStage = std::min(timeSinceLastStage, physInt.second->TimeSinceLastAdminStage());
        }

        if (on)
        {

            // check to see if there is some peer still needed configuration
            {
                std::lock_guard<std::mutex> lock(_peersMutex);

                bool configPending = false;
                bool initializationOn = false;

                for(std::map<uint64_t, std::shared_ptr<BaseLib::Systems::Peer>>::iterator i = _peersById.begin(); i != _peersById.end(); ++i)
                {
                    //Necessary, because peers can be assigned to multiple virtual devices
                    if(i->second->getParentID() != _deviceId)
                        continue;

                    std::shared_ptr<ZWavePeer> peer(std::dynamic_pointer_cast<ZWavePeer>(i->second));

                    if (peer->isConfigPending())
                        configPending = true;
                    else if (peer->isGetStillOn())
                        initializationOn = true;
                }

                if (timeSinceLastStage < 60)
                {
                    if (configPending)
                        return Variable::createError(-32500, "A peer has its configuration pending. Please wait until it's finished.");
                    else if (initializationOn)
                        return Variable::createError(-32500, "Information is still requested for a peer. Please wait until it's finished.");
                    else if (timeSinceLastStage < 15)
                        return Variable::createError(-32500, "Less than 15 seconds passed since last network administration stage. Please wait a little until retrying.");
                }
            }
        }
        else if (timeSinceLastStage < 30)
            return Variable::createError(-32500, "Less than 30 seconds passed since last network administration stage. Please wait a little until retrying.");


        std::lock_guard<std::mutex> pairingModeGuard(_pairingModeThreadMutex);
        if(_disposing)
            return Variable::createError(-32500, "Central is disposing.");
        _stopPairingModeThread = true;
        _bl->threadManager.join(_pairingModeThread);
        _stopPairingModeThread = false;
        _timeLeftInPairingMode = 0;

        if(on && duration >= 5)
        {
            std::lock_guard<std::mutex> newPeersGuard(_newPeersMutex);
            _newPeers.clear();
            _pairingMessages.clear();
        }

        for (auto &physInt : GD::physicalInterfaces)
        {
            if (on)
            {
#ifdef HAS_ZIP

                if (physInt.second->isIP)
                {
                    std::shared_ptr<IZWaveIPInterface> ipInterf = std::dynamic_pointer_cast<IZWaveIPInterface>(physInt.second);
                    ipInterf->Browse();
                }
#endif // HAS_ZIP

                physInt.second->NetworkUpdate();
            }
            else
            {
                physInt.second->AbortInclusion();
            }
        }

        if(on && duration >= 5)
        {
            _timeLeftInPairingMode = duration; //It's important to set it here, because the thread often doesn't completely initialize before getInstallMode requests _timeLeftInPairingMode
            _bl->threadManager.start(_pairingModeThread, true, &ZWaveCentral::pairingModeTimer, this, duration, debugOutput);
        }
        return std::make_shared<Variable>(VariableType::tVoid);
    }
    catch(const std::exception& ex)
    {
        GD::out.printEx(__FILE__, __LINE__, __PRETTY_FUNCTION__, ex.what());
    }

    return Variable::createError(-32500, "Unknown application error.");
}
#endif

#ifdef ZWAVE_LEARN

PVariable ZWaveCentral::setLearnMode(BaseLib::PRpcClientInfo clientInfo, bool on, uint32_t duration, bool debugOutput)
{
    try
    {
        double timeSinceLastStage = 120;
        for (auto &physInt : GD::physicalInterfaces)
        {
            if (physInt.second->IsInNetworkAdminMode() && on)
                return Variable::createError(-32500, "Still in network admin mode. Please wait until it's finished.");

            timeSinceLastStage = std::min(timeSinceLastStage, physInt.second->TimeSinceLastAdminStage());
        }

        if (on)
        {

            // check to see if there is some peer still needed configuration
            {
                std::lock_guard<std::mutex> lock(_peersMutex);

                bool configPending = false;
                bool initializationOn = false;

                for(std::map<uint64_t, std::shared_ptr<BaseLib::Systems::Peer>>::iterator i = _peersById.begin(); i != _peersById.end(); ++i)
                {
                    //Necessary, because peers can be assigned to multiple virtual devices
                    if(i->second->getParentID() != _deviceId)
                        continue;

                    std::shared_ptr<ZWavePeer> peer(std::dynamic_pointer_cast<ZWavePeer>(i->second));

                    if (peer->isConfigPending())
                        configPending = true;
                    else if (peer->isGetStillOn())
                        initializationOn = true;
                }

                if (timeSinceLastStage < 60)
                {
                    if (configPending)
                        return Variable::createError(-32500, "A peer has its configuration pending. Please wait until it's finished.");
                    else if (initializationOn)
                        return Variable::createError(-32500, "Information is still requested for a peer. Please wait until it's finished.");
                    else if (timeSinceLastStage < 15)
                        return Variable::createError(-32500, "Less than 15 seconds passed since last network administration stage. Please wait a little until retrying.");
                }
            }
        }
        else if (timeSinceLastStage < 30)
            return Variable::createError(-32500, "Less than 30 seconds passed since last network administration stage. Please wait a little until retrying.");

        std::lock_guard<std::mutex> pairingModeGuard(_pairingModeThreadMutex);
        if(_disposing)
            return Variable::createError(-32500, "Central is disposing.");
        _stopPairingModeThread = true;
        _bl->threadManager.join(_pairingModeThread);
        _stopPairingModeThread = false;
        _timeLeftInPairingMode = 0;

        if(on && duration >= 5)
        {
            std::lock_guard<std::mutex> newPeersGuard(_newPeersMutex);
            _newPeers.clear();
            _pairingMessages.clear();
        }

        for (auto &physInt : GD::physicalInterfaces)
        {
            if (on)
            {
#ifdef HAS_ZIP

                if (physInt.second->isIP)
                {
                    std::shared_ptr<IZWaveIPInterface> ipInterf = std::dynamic_pointer_cast<IZWaveIPInterface>(physInt.second);
                    ipInterf->Browse();
                }
#endif // HAS_ZIP

                physInt.second->SetLearnMode(true);
            }
            else
            {
                physInt.second->SetLearnMode(false);
            }
        }

        if(on && duration >= 5)
        {
            _timeLeftInPairingMode = duration; //It's important to set it here, because the thread often doesn't completely initialize before getInstallMode requests _timeLeftInPairingMode
            _bl->threadManager.start(_pairingModeThread, true, &ZWaveCentral::learnModeTimer, this, duration, debugOutput);
        }
        return std::make_shared<Variable>(VariableType::tVoid);
    }
    catch(const std::exception& ex)
    {
        GD::out.printEx(__FILE__, __LINE__, __PRETTY_FUNCTION__, ex.what());
    }

    return Variable::createError(-32500, "Unknown application error.");
}

#endif // ZWAVE_LEARN


PVariable ZWaveCentral::setHealMode(bool on, uint32_t duration, bool all, bool debugOutput)
{
    try
    {
        /*
        double timeSinceLastStage = 120;
        for (auto &physInt : GD::physicalInterfaces)
        {
            if (physInt.second->IsInNetworkAdminMode() && on)
                return Variable::createError(-32500, "Still in network admin mode. Please wait until it's finished.");

            timeSinceLastStage = std::min(timeSinceLastStage, physInt.second->TimeSinceLastAdminStage());
        }
        */
        if (on && GD::interfaces->IsInNetworkAdminMode())
            return Variable::createError(-32500, "Still in network admin mode. Please wait until it's finished.");

        double timeSinceLastStage = GD::interfaces->TimeSinceLastAdminStage();

        if (on)
        {

            // check to see if there is some peer still needed configuration
            {
                std::lock_guard<std::mutex> lock(_peersMutex);

                bool configPending = false;
                bool initializationOn = false;

                for(std::map<uint64_t, std::shared_ptr<BaseLib::Systems::Peer>>::iterator i = _peersById.begin(); i != _peersById.end(); ++i)
                {
                    //Necessary, because peers can be assigned to multiple virtual devices
                    if(i->second->getParentID() != _deviceId)
                        continue;

                    std::shared_ptr<ZWavePeer> peer(std::dynamic_pointer_cast<ZWavePeer>(i->second));

                    if (peer->isConfigPending())
                        configPending = true;
                    else if (peer->isGetStillOn())
                        initializationOn = true;
                }

                if (timeSinceLastStage < 60)
                {
                    if (configPending)
                        return Variable::createError(-32500, "A peer has its configuration pending. Please wait until it's finished.");
                    else if (initializationOn)
                        return Variable::createError(-32500, "Information is still requested for a peer. Please wait until it's finished.");
                    else if (timeSinceLastStage < 15)
                        return Variable::createError(-32500, "Less than 15 seconds passed since last network administration stage. Please wait a little until retrying.");
                }
            }
        }
        else if (timeSinceLastStage < 30)
            return Variable::createError(-32500, "Less than 30 seconds passed since last network administration stage. Please wait a little until retrying.");

        std::lock_guard<std::mutex> pairingModeGuard(_pairingModeThreadMutex);
        if(_disposing)
            return Variable::createError(-32500, "Central is disposing.");
        _stopPairingModeThread = true;
        _bl->threadManager.join(_pairingModeThread);
        _stopPairingModeThread = false;
        _timeLeftInPairingMode = 0;

        /*
        for (auto &physInt : GD::physicalInterfaces)
        {
            if (on)
            {
                physInt.second->Heal(all);
            }
            else
                physInt.second->AbortHeal();
        }
        */
        if (on)
            GD::interfaces->Heal(all);
        else
            GD::interfaces->AbortHeal();

        if(on && duration >= 5)
        {
            _timeLeftInPairingMode = duration; //It's important to set it here, because the thread often doesn't completely initialize before getInstallMode requests _timeLeftInPairingMode
            _bl->threadManager.start(_pairingModeThread, true, &ZWaveCentral::healModeTimer, this, duration, debugOutput);
        }
        return std::make_shared<Variable>(VariableType::tVoid);
    }
    catch(const std::exception& ex)
    {
        GD::out.printEx(__FILE__, __LINE__, __PRETTY_FUNCTION__, ex.what());
    }

    return Variable::createError(-32500, "Unknown application error.");
}

// TODO: make it similar with the other ones after tests
/*
PVariable ZWaveCentral::setBackupMode(bool debugOutput)
{
    try
    {
        double timeSinceLastStage = 120;
        for (auto &physInt : GD::physicalInterfaces)
        {
            if (physInt.second->IsInNetworkAdminMode())
                return Variable::createError(-32500, "Still in network admin mode. Please wait until it's finished.");

            timeSinceLastStage = std::min(timeSinceLastStage, physInt.second->TimeSinceLastAdminStage());
        }

        if (timeSinceLastStage < 30)
            return Variable::createError(-32500, "Less than 30 seconds passed since last network administration stage. Please wait a little until retrying.");


        // check to see if there is some peer still needed configuration
        {
            std::lock_guard<std::mutex> lock(_peersMutex);

            bool configPending = false;
            bool initializationOn = false;

            for(std::map<uint64_t, std::shared_ptr<BaseLib::Systems::Peer>>::iterator i = _peersById.begin(); i != _peersById.end(); ++i)
            {
                //Necessary, because peers can be assigned to multiple virtual devices
                if(i->second->getParentID() != _deviceId)
                    continue;

                std::shared_ptr<ZWavePeer> peer(std::dynamic_pointer_cast<ZWavePeer>(i->second));

                if (peer->isConfigPending())
                    configPending = true;
                else if (peer->isGetStillOn())
                    initializationOn = true;
            }

            if (timeSinceLastStage < 60)
            {
                if (configPending)
                    return Variable::createError(-32500, "A peer has its configuration pending. Please wait until it's finished.");
                else if (initializationOn)
                    return Variable::createError(-32500, "Information is still requested for a peer. Please wait until it's finished.");
                else if (timeSinceLastStage < 15)
                    return Variable::createError(-32500, "Less than 15 seconds passed since last network administration stage. Please wait a little until retrying.");
            }
        }

        if(_disposing)
            return Variable::createError(-32500, "Central is disposing.");
        for (auto &physInt : GD::physicalInterfaces)
        {
            physInt.second->Backup();
        }

        return std::make_shared<Variable>(VariableType::tVoid);
    }
    catch(const std::exception& ex)
    {
        GD::out.printEx(__FILE__, __LINE__, __PRETTY_FUNCTION__, ex.what());
    }

    return Variable::createError(-32500, "Unknown application error.");
}
*/


bool ZWaveCentral::onPacketReceived(std::string& senderID, std::shared_ptr<BaseLib::Systems::Packet> packet)
{
    try
    {
        if(_disposing)
            return false;
        PZWavePacket myPacket(std::static_pointer_cast<ZWavePacket>(packet));
        if(!myPacket)
            return false;

        if(_bl->debugLevel >= 4)
            _bl->out.printInfo(BaseLib::HelperFunctions::getTimeString(myPacket->getTimeReceived()) + " ZWAVE packet received by the central - Sender address: 0x" + BaseLib::HelperFunctions::getHexString(myPacket->senderAddress(), 8));

        uint32_t addr = IZWaveInterface::GetFakeAddress(myPacket->senderAddress(), myPacket->endPoint);

        std::shared_ptr<ZWavePeer> peer(getPeer(addr));

        if(!peer)
        {
            GD::out.printDebug("Central: Peer does not exist!");

            return false;
        }

        /*
        if(senderID != peer->getPhysicalInterfaceId()) {
            GD::out.printDebug("Central: Wrong interface id for peer!");
            return false;
        }
        */

        peer->packetReceived(myPacket);

        return true;
    }
    catch(const std::exception& ex)
    {
        GD::out.printEx(__FILE__, __LINE__, __PRETTY_FUNCTION__, ex.what());
    }

    return false;
}

}
