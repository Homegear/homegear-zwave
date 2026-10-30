/* Copyright 2013-2019 Homegear GmbH */

#include "SerialHL.h"

#include "../GD.h"
#include "../zwave/Cmd.h"
#include "../zwave/CmdAdmin.h"

#include "Serial.h"
#include "../zwave/TransportSession.h"

#include <ctime>
#include <chrono>

#define SERIAL_HL_IMPL

namespace ZWave
{

template<class Serial> SerialHL<Serial>::SerialHL(Serial *container)
    : m_container(container)
{
    transportSessionsTX = new TransportSessionsTX(container);
}

template<class Serial> SerialHL<Serial>::~SerialHL()
{
    delete transportSessionsTX;
}

template<class Serial> bool SerialHL<Serial>::processPacketHighLevel(uint32_t addr, uint8_t epid, std::vector<uint8_t>& data, int offset, uint8_t callbackReply)
{
    if (data.size() < size_t(offset + 2))
        return false;

    const uint8_t cls = data[offset];
    const uint8_t cmd = data[offset + 1];

    ZWAVECommands::ManufacturerSpecificReport manufacturerReport;

    if (cls == manufacturerReport.GetClass() && cmd == manufacturerReport.GetCmd())
    {
        if (manufacturerReport.Decode(data, offset))
        {
            _out.printDebug("Handling manufacturer report...");

            // get info and put it into the service
            std::unique_lock<std::mutex> lock(m_container->_servicesMutex);

            //if (services.find(addr) != services.end()) {
            ZWAVEService& service = m_container->services[addr];

            if (service.addr.sin_addr.s_addr != addr || service.manufacturerID != manufacturerReport.manufacturerID || service.productType != manufacturerReport.productType || service.productID != manufacturerReport.productID
                    || !service.IsValid() || !service.isAdded)
            {
                service.manufacturerID = manufacturerReport.manufacturerID;
                service.productType = manufacturerReport.productType;
                service.productID = manufacturerReport.productID;
                service.addr.sin_addr.s_addr = addr;

                if (service.info.size() <= 2)
                {
                    lock.unlock();

                    std::vector<uint8_t> req = std::vector<uint8_t> { 1, 4, 0, (uint8_t)ZWaveFunctionIds::ZW_GET_NODE_PROTOCOL_INFO, (uint8_t)addr, 0 };
                    std::vector<uint8_t> response;

                    m_container->addCrc8(req);
                    m_container->getResponse(0x0141, req, response, addr);
                    // now parse it!!!!
                    _out.printInfo("Node ID protocol data: " + BaseLib::HelperFunctions::getHexString(response));

                    lock.lock();
                    ZWAVEService& sservice = m_container->services[addr];
                    if (sservice.ParseSerialResponse(m_container->_homeId, addr, response))
                    {
                        ZWAVEXml::ZWAVEGenericDevice device;
                        ZWAVEXml::ZWAVEDevice specdev;

                        switch(sservice.mode)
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

                        device.key = sservice.info[0];
                        specdev.key = sservice.info[1];

                        auto gendevit = GD::family->_commandClasses->genericDevices.find(device);
                        if(gendevit != GD::family->_commandClasses->genericDevices.end())
                        {
                            auto specdevit = gendevit->specificDevices.find(specdev);
                            if(specdevit != gendevit->specificDevices.end())
                                _out.printInfo("Generic dev: " + gendevit->name + " Specific: " + specdevit->name);
                        }
                    }
                }

                ZWAVEService& sservice = m_container->services[addr];
                sservice.isValidAddress = sservice.idsValid = true; // mark it valid
                sservice.isAdded = true;

                sservice.isSerial = true; // ensure it's marked as serial no matter what
                // then update the peer

                const bool secure = sservice.SupportsSecurity() && (!sservice.attemptedAskingForSecurity || sservice.tryIncludeSecurely)/*&& sservice.isSecured*/;
                const bool secure2 = sservice.SupportsSecurity2() && (!sservice.attemptedAskingForSecurity || sservice.tryIncludeSecurely)/*&& sservice.isSecured*/;
                if (secure || secure2)
                {
                    // at this point it's definitively an attempt to recover security by re-querying the node, otherwise the info would already be available
                    if (!service.attemptedAskingForSecurity && !service.tryIncludeSecurely && secure2 && 0 == service.security2Level)
                        service.security2Level = 3; // start with level 3 and go down from there

                    sservice.attemptedAskingForSecurity = true;
                    sservice.tryIncludeSecurely = false;
                    sservice.RemoveSecurityClassFromNonSecure();
                }

                const bool emptySecureClasses = sservice.secureClasses.empty();
                const bool isWakeup = sservice.IsWakeupDevice();
                const bool supportsWakeup = sservice.SupportsWakeupClass();
                const bool supportsAssociation = sservice.SupportsAssociation();
                const bool supportsMulti = sservice.SupportsMulti();
                const bool supportsMultiAssociation = sservice.SupportsMultiAssociation();

                if (emptySecureClasses && secure && !m_container->psk.empty())
                    sservice.nrSecureReports = 0;

                lock.unlock();

                // epid should be zero, no manufacturer info is retrieved for end points
                if (0 != epid)
                    _out.printDebug("Received manufacturer info for an end point. Should not happen.");

                // if secure device, wait until having the secure classes available before checking for what the device supports and fully configuring
                if (secure2 && emptySecureClasses)
                    SendConfigPackets(false, true, 0, addr, isWakeup, epid ? false : supportsWakeup, false, false, false, false, epid);
                else if (secure && !secure2 && emptySecureClasses)
                    SendConfigPackets(true, false, 0, addr, isWakeup, epid ? false : supportsWakeup, false, false, false, false, epid);
                else
                    SendConfigPackets(false, false, 0, addr, isWakeup, epid ? false : supportsWakeup, supportsAssociation, epid ? false : supportsMulti, supportsMultiAssociation, false, epid);

                if ((!secure && !secure2) || !emptySecureClasses) // if secure classes are asked for, do this after receiving the info
                {
                    if (GD::family)
                    {
                        lock.lock();
                        if (m_container->services.find(addr) != m_container->services.end())
                        {
                            _out.printDebug("Updating peer from manufacturer report...");
                            GD::family->updatePeer(&m_container->services[addr], m_container->getID());
                        }
                    }
                }

                return true;
            }
            //} else _out.printDebug("Received a packet for a deleted service");
        }
        else
            _out.printDebug("Couldn't decode manufacturer report...");
    }
    else if (ZWAVEXml::ZWAVECmdClasses::IsVersionReportPacket(cls, cmd)) // a version report packet
    {
        // this is also handled in the peer, but handle it here as well to save the info in the services
        ZWAVECommands::VersionReport report;
        if (report.Decode(data, offset))
        {
            // get info and put it into the service
            std::unique_lock<std::mutex> lock(m_container->_servicesMutex);

            ZWAVEService& service = m_container->services[addr];

            service.versionReport = report;

            //_out.printDebug("Updating peer from version report...");
            //GD::family->updatePeer(&service, m_container->getID());

            return true;
        }
    }
    else if (0x60 == cls)
        return HandleMultiChannel(addr, epid, data, offset);
    else
        // this might be a command packet sent for node 1 = the controller
        // might need to handle it here!
        return HandleCommandToNodeOne(addr, epid, data, offset, callbackReply);

    return false;
}


template<class Serial> bool SerialHL<Serial>::HandleMultiChannel(uint32_t addr, uint8_t epid, std::vector<uint8_t>& data, int offset)
{
    if (data.size() < size_t(offset + 2))
        return false;

    const uint8_t cls = data[offset];
    const uint8_t cmd = data[offset + 1];

    ZWAVECommands::MultiChannelEndpointReport multiChannelReport;
    ZWAVECommands::MultiChannelEndpointFindReport multiChannelReportFind;
    ZWAVECommands::MultiChannelCapabilityReport multiChannelCapabilityReport;

    if (cls == multiChannelReport.GetClass() && cmd == multiChannelReport.GetCmd())
    {
        if (multiChannelReport.Decode(data, offset))
        {
            _out.printInfo("Received multi channel report response");

            if (multiChannelReport.endPointsNo)
            {
                _out.printInfo("Node ID 0x" + BaseLib::HelperFunctions::getHexString(addr) + " has " + BaseLib::HelperFunctions::getHexString(multiChannelReport.endPointsNo) + " end points, querying...");

                ZWAVECommands::MultiChannelEndpointFind cmdEndpointFind;
                cmdEndpointFind.SetAllReported();

                bool isWakeup = false;
                bool supportsSecurity = false;
                bool supportsSecurity2 = false;
                {
                    std::lock_guard<std::mutex> lock(m_container->_servicesMutex);

                    if (m_container->services.find(addr) != m_container->services.end())
                    {
                        ZWAVEService& service = m_container->services[addr];
                        isWakeup = service.IsWakeupDevice();

                        supportsSecurity = service.SupportsSecurity() && service.isSecured && service.SupportsCommandClassSecure(cmdEndpointFind.GetClass());
                        supportsSecurity2 = service.SupportsSecurity2() && service.isSecured2;

                        service.identicalEndpoints = multiChannelReport.IsIdentical();
                        service.nrEndpoints = multiChannelReport.endPointsNo;

                        if (GD::family)
                            GD::family->updatePeer(&service, m_container->getID());
                    }
                    else
                        _out.printDebug("Received a packet for a deleted service");
                }

                std::vector<uint8_t> packetdata = cmdEndpointFind.GetEncoded();

                PZWavePacket packet = std::make_shared<ZWavePacket>(packetdata);
                packet->setDestinationAddress(addr);
                packet->expectsResponse = true;

                m_container->sendPacket(packet, isWakeup, supportsSecurity || supportsSecurity2);
            }

            return true;
        }
        else
            _out.printDebug("Couldn't decode multi channel report response...");
    }
    else if (cls == multiChannelReportFind.GetClass() && cmd == multiChannelReportFind.GetCmd())
    {
        if (multiChannelReportFind.Decode(data, offset))
        {
            _out.printInfo("Received multi channel report find response");

            ZWAVECommands::MultiChannelCapabilityGet capabilityGet;

            bool isWakeup = false;
            bool supportsSecurity = false;
            bool supportsSecurity2 = false;
            uint8_t nrEndpoints = 0;
            bool isIdentical = true;
            {
                std::lock_guard<std::mutex> lock(m_container->_servicesMutex);

                if (m_container->services.find(addr) != m_container->services.end())
                {
                    ZWAVEService& service = m_container->services[addr];
                    isWakeup = service.IsWakeupDevice();

                    supportsSecurity = service.SupportsSecurity() && service.isSecured && service.SupportsCommandClassSecure(capabilityGet.GetClass());
                    supportsSecurity2 = service.SupportsSecurity2() && service.isSecured2;

                    nrEndpoints = service.nrEndpoints;
                    isIdentical = service.identicalEndpoints;
                    service.endPoints.clear();
                }
                else
                    _out.printDebug("Received a packet for a deleted service");
            }

            bool hasEndPointsSet = false;

            for (uint8_t endPoint : multiChannelReportFind.endPoints)
            {
                if (!endPoint || (endPoint & 0x80))
                    continue; // ignore dynamic end points

                {
                    std::lock_guard<std::mutex> lock(m_container->_servicesMutex);

                    if (m_container->services.find(addr) != m_container->services.end())
                    {
                        ZWAVEService& service = m_container->services[addr];
                        service.endPoints.push_back(endPoint);
                    }
                    else
                        _out.printDebug("Received a packet for a deleted service");
                }

                if (hasEndPointsSet && isIdentical)
                    continue; // don't ask for info from more than one, they are identical

                hasEndPointsSet = true;

                capabilityGet.endPoint = endPoint;

                std::vector<uint8_t> packetdata = capabilityGet.GetEncoded();

                PZWavePacket packet = std::make_shared<ZWavePacket>(packetdata);
                packet->setDestinationAddress(addr);
                packet->expectsResponse = true;

                m_container->enqueuePacket(packet, isWakeup, supportsSecurity || supportsSecurity2);
            }

            if (!hasEndPointsSet)
            {
                for (uint8_t endPoint = 1; endPoint <= nrEndpoints; ++endPoint)
                {
                    capabilityGet.endPoint = endPoint;

                    std::vector<uint8_t> packetdata = capabilityGet.GetEncoded();

                    PZWavePacket packet = std::make_shared<ZWavePacket>(packetdata);
                    packet->setDestinationAddress(addr);
                    packet->expectsResponse = true;

                    m_container->enqueuePacket(packet, isWakeup, supportsSecurity || supportsSecurity2);

                    if (isIdentical)
                        break;
                }
            }

            m_container->tryToSend(addr, isWakeup);

            return true;
        }
        else
            _out.printDebug("Couldn't decode multi channel report find response...");
    }
    else if (cls == multiChannelCapabilityReport.GetClass() && cmd == multiChannelCapabilityReport.GetCmd())
    {
        if (multiChannelCapabilityReport.Decode(data, offset))
        {
            _out.printInfo("Received multi channel capability report response, node: 0x" + BaseLib::HelperFunctions::getHexString(addr) + " end point: 0x" + BaseLib::HelperFunctions::getHexString(multiChannelCapabilityReport.GetEndPointID()));

            if (!multiChannelCapabilityReport.IsDynamic() && !multiChannelCapabilityReport.IsRemoval())
            {
                ZWAVEService parent;
                ZWAVEService service; // use it to create the end point services

                {
                    std::lock_guard<std::mutex> lock(m_container->_servicesMutex);

                    if (m_container->services.find(addr) != m_container->services.end())
                    {
                        parent = service = m_container->services[addr]; // copy it
                    }
                    else
                        _out.printDebug("Received a packet for a deleted service");
                }

                if (addr != service.GetNodeID())
                    return false;

                service.SetEndPointInfo(m_container->_homeId, addr, multiChannelCapabilityReport.GetEndPointID(), multiChannelCapabilityReport.genDevClass, multiChannelCapabilityReport.specDevClass, multiChannelCapabilityReport.classes);

                if (!service.SupportsVersion())
                {
                    _out.printInfo("Channel does not report supporting version class, trying to set from root node, node: 0x" + BaseLib::HelperFunctions::getHexString(addr) + " end point: 0x" + BaseLib::HelperFunctions::getHexString(multiChannelCapabilityReport.GetEndPointID()));
                    service.SetVersionsFromParent(parent);
                }

                uint16_t endpaddr = m_container->GetFakeAddress(addr, multiChannelCapabilityReport.GetEndPointID());

                bool supportsSecurity = multiChannelCapabilityReport.SupportsSecurity();
                bool supportsSecurity2 = parent.isSecured2 && multiChannelCapabilityReport.SupportsSecurity2();

                if (supportsSecurity)
                    _out.printInfo("Channel supports security class, supported security classes for channel will be retrieved");
                else
                    _out.printInfo("Channel does not support security class");

                if (supportsSecurity2)
                    _out.printInfo("Channel supports security S2 class, supported security classes for channel will be retrieved");
                else
                    _out.printInfo("Channel does not support security S2 class");

                {
                    std::unique_lock<std::mutex> lock(m_container->_servicesMutex);
                    m_container->services[endpaddr] = service;
                    lock.unlock();

                    const bool isWakeup = service.IsWakeupDevice();
                    const bool supportsAssociation = service.SupportsAssociation();
                    const bool supportsMultiAssociation = service.SupportsMultiAssociation();
                    //const bool supportsSecurity = service.SupportsSecurity();

                    // don't touch this for 're-learning' the device, at this point the info should be available from re-querying the parent
                    if (supportsSecurity2)
                        SendConfigPackets(false, true, parent.security2Level, addr, isWakeup, false, parent.SupportsSecurity2() ? false : supportsAssociation, false, parent.SupportsSecurity2() ? false : supportsMultiAssociation, false, multiChannelCapabilityReport.GetEndPointID());
                    else if (supportsSecurity)
                        SendConfigPackets(true, false, 0, addr, isWakeup, false, parent.SupportsSecurity() ? false : supportsAssociation, false, parent.SupportsSecurity() ? false : supportsMultiAssociation, false, multiChannelCapabilityReport.GetEndPointID());
                    else
                        SendConfigPackets(false, false, 0, addr, isWakeup, false, supportsAssociation, false, supportsMultiAssociation, false, multiChannelCapabilityReport.GetEndPointID());

                    if (GD::family)
                    {
                        lock.lock();
                        if (m_container->services.find(endpaddr) != m_container->services.end())
                        {
                            _out.printDebug("Updating end point peer with id: 0x" + BaseLib::HelperFunctions::getHexString(int(endpaddr)));
                            GD::family->updatePeer(&m_container->services[endpaddr], m_container->getID());
                        }
                    }
                }

                if (parent.identicalEndpoints)
                {
                    _out.printDebug("Identical endpoins, setting them up...");
                    if (parent.endPoints.empty())
                    {
                        for (uint8_t endPoint = 1; endPoint <= parent.nrEndpoints; ++endPoint)
                        {
                            if (endPoint == multiChannelCapabilityReport.GetEndPointID())
                                continue; //already added

                            service.SetEndPointInfo(m_container->_homeId, addr, endPoint, multiChannelCapabilityReport.genDevClass, multiChannelCapabilityReport.specDevClass, multiChannelCapabilityReport.classes);

                            if (!service.SupportsVersion())
                            {
                                _out.printInfo("Channel does not report supporting the version class, trying to set from root node, node: 0x" + BaseLib::HelperFunctions::getHexString(addr) + " end point: 0x" + BaseLib::HelperFunctions::getHexString(endPoint));
                                service.SetVersionsFromParent(parent);
                            }

                            endpaddr = m_container->GetFakeAddress(addr, endPoint);

                            {
                                std::unique_lock<std::mutex> lock(m_container->_servicesMutex);

                                m_container->services[endpaddr] = service;

                                const bool isWakeup = service.IsWakeupDevice();
                                const bool supportsAssociation = service.SupportsAssociation();
                                const bool supportsMultiAssociation = service.SupportsMultiAssociation();
                                //const bool supportsSecurity = service.SupportsSecurity();

                                lock.unlock();

                                // don't touch this for 're-learning' the device, at this point the info should be available from re-querying the parent
                                if (supportsSecurity2)
                                    SendConfigPackets(false, true, parent.security2Level, addr, isWakeup, false, parent.SupportsSecurity2() ? false : supportsAssociation, false, parent.SupportsSecurity2() ? false : supportsMultiAssociation, false, endPoint);
                                else if (supportsSecurity)
                                    SendConfigPackets(true, false, 0, addr, isWakeup, false, parent.SupportsSecurity() ? false : supportsAssociation, false, parent.SupportsSecurity() ? false : supportsMultiAssociation, false, endPoint);
                                else
                                    SendConfigPackets(false, false, 0, addr, isWakeup, false, supportsAssociation, false, supportsMultiAssociation, false, endPoint);

                                if (GD::family)
                                {
                                    lock.lock();
                                    if (m_container->services.find(endpaddr) != m_container->services.end())
                                    {
                                        _out.printDebug("Updating end point peer with id: 0x" + BaseLib::HelperFunctions::getHexString(int(endpaddr)));
                                        GD::family->updatePeer(&m_container->services[endpaddr], m_container->getID());
                                    }
                                }
                            }
                        }
                    }
                    else
                    {
                        for (uint8_t endPoint : parent.endPoints)
                        {
                            if (endPoint == multiChannelCapabilityReport.GetEndPointID())
                                continue; //already added

                            service.SetEndPointInfo(m_container->_homeId, parent.GetNodeID(), endPoint, multiChannelCapabilityReport.genDevClass, multiChannelCapabilityReport.specDevClass, multiChannelCapabilityReport.classes);

                            if (!service.SupportsVersion())
                            {
                                _out.printInfo("Channel does not report supporting the version class, trying to set from root node, node: 0x" + BaseLib::HelperFunctions::getHexString(addr) + " end point: 0x" + BaseLib::HelperFunctions::getHexString(endPoint));

                                service.SetVersionsFromParent(parent);
                            }

                            endpaddr = m_container->GetFakeAddress(addr, endPoint);
                            {
                                std::unique_lock<std::mutex> lock(m_container->_servicesMutex);

                                m_container->services[endpaddr] = service;

                                const bool isWakeup = service.IsWakeupDevice();
                                const bool supportsAssociation = service.SupportsAssociation();
                                const bool supportsMultiAssociation = service.SupportsMultiAssociation();
                                //const bool supportsSecurity = service.SupportsSecurity();

                                lock.unlock();

                                // don't touch this for 're-learning' the device, at this point the info should be available from re-querying the parent
                                if (supportsSecurity2)
                                    SendConfigPackets(false, true, parent.security2Level, addr, isWakeup, false, parent.SupportsSecurity2() ? false : supportsAssociation, false, parent.SupportsSecurity2() ? false : supportsMultiAssociation, false, endPoint);
                                else if (supportsSecurity)
                                    SendConfigPackets(true, false, 0, addr, isWakeup, false, parent.SupportsSecurity() ? false : supportsAssociation, false, parent.SupportsSecurity() ? false : supportsMultiAssociation, false, endPoint);
                                else
                                    SendConfigPackets(false, false, 0, addr, isWakeup, false, supportsAssociation, false, supportsMultiAssociation, false, endPoint);

                                if (GD::family)
                                {
                                    lock.lock();
                                    if (m_container->services.find(endpaddr) != m_container->services.end())
                                    {
                                        _out.printDebug("Updating end point peer...");
                                        GD::family->updatePeer(&m_container->services[endpaddr], m_container->getID());
                                    }
                                }
                            }
                        }
                    }
                }

                return true;
            }
            else if (multiChannelCapabilityReport.IsDynamic())
                _out.printDebug("Ignoring dynamic end point report");
            else if (multiChannelCapabilityReport.IsRemoval())
                _out.printDebug("Ignoring end point report for removal");
        }
        else
            _out.printDebug("Couldn't decode multi channel capability report response...");
    }

    return false;
}


template<class Serial> bool SerialHL<Serial>::HandleCommandToNodeOne(uint32_t addr, uint8_t epid, const std::vector<uint8_t>& data, int offset, uint8_t callbackReply)
{
    if (data.size() < size_t(offset + 2))
        return false;

    const uint8_t cls = data[offset];
    const uint8_t cmd = data[offset + 1];

    // deal with packet sent to this controller
    // for example network management classes?

    //from 'ZWave Plus Role Type Specification', if a node is SIS must support for example the SIS side of the Inclusion Controller Command Class

    // mandatory classes for a controller:

    // ***************************************************************************************************
    // SUPPORT:

    // TODO: support a single group, the only one required, 'Lifeline'?
    // the problem is, what notifications should be send?
    // Maybe just pretend and do nothing?

    // Association, at least version 2
    // Association Group info

    // TODO: Apparently supporting this class allows secondary inclusion controllers to also include nodes, reporting them to the SUC/SIS with the help of this command class

    // Inclusion controller

    // security 2
    // power level


    // TODO: for this one we need a 'manufacturer id' from zwave - I think some dummy value can be returned for manufacturer, something that means 'unknown' or something like that - 0xFFFF appears in their headers as 'id not defined'
    // or maybe it's possible to just copy the values from the stick???? For now I just give the values from the stick, 'manufacturer' I guess means hardware manufacturer, not software

    // manufacturer specific (it's supported, see below, but with issues of what it should mean)

    // crc-16 (this is automatically supported, at least for incoming packets, but there is a problem for 'get' packets for the controller, because we must reply with the same encapsulation and currently we do not)
    // device reset locally, if it can be reset - it cannot, sorry
    // security 0 (already supported)
    // supervision (already supported but not tested)
    // transport - ver 2 or newer (already supported but not tested)
    // version, version 2 or newer (already supported, see below)
    // zwave plus info, version 2 or newer (already supported, see below)

    // ***************************************************************************************************
    // CONTROL: (with the exception of S2, they are all supported)

    // Association, at least version 2
    // basic
    // multi channel, ver 4 or newer
    // multi channel association, ver 3 or newer
    // crc16 encap
    // security S0
    // security S2
    // wakeup, ver 2 or newer
    // ***************************************************************************************************


    if (ZWAVEXml::ZWAVECmdClasses::IsVersionCommandGetPacket(cls, cmd)) // a version get packet
    {
        // sometimes when sending a 'get ver' command the device replies back with 'get ver' instead of sending the report
        // I noticed that for the gateway
        // so just reply with whatever class is, the biggest version from the config file
        // after that the device will send its own supported version
        ZWAVECommands::VersionCommandClassGet verget;

        if (verget.Decode(data, offset))
        {
            ZWAVECommands::VersionCommandClassReport report;

            int key = verget.GetValue();
            report.SetValue(key);

            if (0x7A == key) // special handling for firmware class, for now support the first version which is not deprecated
            {
                report.SetVersion(2);
            }
            else if (ZWAVEXml::ZWAVECmdClasses::IsTransportClass(key)) // support ver 2 of transport class
            {
                report.SetVersion(2);
            }
            else if (0x8A == key) // time class, report only version 1 for now
            {
                report.SetVersion(1);
            }
            else if (ZWAVEXml::ZWAVECmdClasses::IsZWAVEPlusInfo(key))
            {
                report.SetVersion(2);
            }
            else
            {
                std::shared_ptr<ZWAVEXml::ZWAVECmdClasses> decoder = GD::family->_commandClasses;

                const ZWAVEXml::ZWAVECmdClass* theclass = decoder->GetClass(key);

                report.SetVersion(theclass ? theclass->version : 1);
            }

            PZWavePacket sendpacket = std::make_shared<ZWavePacket>(report.GetEncoded());

            sendpacket->setSenderAddress(m_container->getAddress());
            sendpacket->setDestinationAddress(addr);
            sendpacket->endPoint = epid;
            sendpacket->expectsResponse = false;
            sendpacket->callbackReply = callbackReply;

            m_container->sendPacket(sendpacket);

            return true;
        }
    }
    else if (ZWAVEXml::ZWAVECmdClasses::IsZWAVEPlusInfoGetPacket(cls, cmd))
    {
        ZWAVECommands::ZWAVEPlusInfoGet infoget;

        if (infoget.Decode(data, offset))
        {
            ZWAVECommands::ZWAVEPlusInfoReport report;

            report.version = 2; // 1 is obsoleted!

            report.roleType = 0; //role type controller central static
            report.nodeType = 0; //node, 2 is for gateway

            report.installerIconType = 0x0100; // central controller device type
            report.userIconType = 0x0100; // for now, I don't know what to set here

            PZWavePacket sendpacket = std::make_shared<ZWavePacket>(report.GetEncoded());

            sendpacket->setSenderAddress(m_container->getAddress());
            sendpacket->setDestinationAddress(addr);
            sendpacket->endPoint = epid;
            sendpacket->expectsResponse = false;
            sendpacket->callbackReply = callbackReply;

            m_container->sendPacket(sendpacket);

            return true;
        }
    }
    else
    {
        ZWAVECommands::ManufacturerSpecificGet manufactGet;
        ZWAVECommands::TimeDateGet dateGet;
        ZWAVECommands::TimeTimeGet timeGet;
        ZWAVECommands::TimeOffsetGet timeOffsetGet;
        ZWAVECommands::InclusionControllerInitiate inclusionInitiate;
        ZWAVECommands::SecurityCommandsSupportedGet securitySupportedGet;
        ZWAVECommands::Security2CommandsSupportedGet security2SupportedGet;

        if (manufactGet.GetClass() == cls && manufactGet.GetCmd() == cmd)
        {
            if (manufactGet.Decode(data, offset))
            {
                ZWAVECommands::ManufacturerSpecificReport report;

                // TODO: should we copy the values from the stick and report them????

                report.manufacturerID = m_container->_manufacturerId;// 0xFFFF = id not defined
                report.productType = m_container->_productType;
                report.productID = m_container->_productId;

                PZWavePacket sendpacket = std::make_shared<ZWavePacket>(report.GetEncoded());

                sendpacket->setSenderAddress(m_container->getAddress());
                sendpacket->setDestinationAddress(addr);
                sendpacket->endPoint = epid;
                sendpacket->expectsResponse = false;
                sendpacket->callbackReply = callbackReply;

                m_container->sendPacket(sendpacket);

                return true;
            }
        }
        else if (dateGet.Decode(data, offset))
        {
            ZWAVECommands::TimeDateReport report;

            std::chrono::system_clock::time_point curtime = std::chrono::system_clock::now();
            std::time_t nowc = std::chrono::system_clock::to_time_t(curtime);
            std::tm* ptm = std::localtime(&nowc);

            if (ptm)
            {
                report.year = ptm->tm_year;
                report.month = ptm->tm_mon;
                report.day = ptm->tm_mday;

                PZWavePacket sendpacket = std::make_shared<ZWavePacket>(report.GetEncoded());

                sendpacket->setSenderAddress(m_container->getAddress());
                sendpacket->setDestinationAddress(addr);
                sendpacket->endPoint = epid;
                sendpacket->expectsResponse = false;
                sendpacket->callbackReply = callbackReply;

                m_container->sendPacket(sendpacket);

                return true;
            }
        }
        else if (timeGet.Decode(data, offset))
        {
            ZWAVECommands::TimeTimeReport report;

            std::chrono::system_clock::time_point curtime = std::chrono::system_clock::now();
            std::time_t nowc = std::chrono::system_clock::to_time_t(curtime);
            std::tm* ptm = std::localtime(&nowc);

            if (ptm)
            {
                report.hour = ptm->tm_hour;
                report.minute = ptm->tm_min;
                report.second = ptm->tm_sec;

                PZWavePacket sendpacket = std::make_shared<ZWavePacket>(report.GetEncoded());

                sendpacket->setSenderAddress(m_container->getAddress());
                sendpacket->setDestinationAddress(addr);
                sendpacket->endPoint = epid;
                sendpacket->expectsResponse = false;
                sendpacket->callbackReply = callbackReply;

                m_container->sendPacket(sendpacket);

                return true;
            }
        }
        else if (timeOffsetGet.Decode(data, offset))
        {
            ZWAVECommands::TimeOffsetReport report;

            // TODO: implement it, then set supported version to 2
        }
        else if (inclusionInitiate.Decode(data, offset))
        {
            ZWAVECommands::InclusionControllerComplete inclusionComplete;
            inclusionComplete.stepId = inclusionInitiate.stepId;
            inclusionComplete.status = 0x2; // user rejected for now

            // TODO: test what happens when a secondary controller that can do inclusion/exclusion is available
            // from the documentation it seems that this would cancel the step, not the whole inclusion process
            // there are even old controllers that would do an inclusion/exclusion even without supporting the inclusion class, so they don't even report like that
            // only experimenting would show how the process works

            PZWavePacket sendpacket = std::make_shared<ZWavePacket>(inclusionComplete.GetEncoded());

            sendpacket->setSenderAddress(m_container->getAddress());
            sendpacket->setDestinationAddress(addr);
            sendpacket->endPoint = epid;
            sendpacket->expectsResponse = false;
            sendpacket->callbackReply = callbackReply;

            m_container->sendPacket(sendpacket, false); // reply immediately through the online queue (the request might come from a wakeup device)

            return true;
        }
        else if (securitySupportedGet.Decode(data, offset))
        {
            ZWAVECommands::SecurityCommandsSupportedReport report;

            report.classes =
            {
                0x86, // command class version
                0x8f, //multi cmd
                0x8A, // time
                0x6C, // supervision
                0xEF, // marker, after this controlled classes follow
                0x34, // network management inclusion
                0x84, // wakeup
                0x70, // configuration
                0x60, // multi channel
                0x72, // manufacturer
                0x85, // association
                0x8E, // multi channel association
                0x80 // battery
            };

            PZWavePacket sendpacket = std::make_shared<ZWavePacket>(report.GetEncoded());

            sendpacket->setSenderAddress(m_container->getAddress());
            sendpacket->setDestinationAddress(addr);
            sendpacket->endPoint = epid;
            sendpacket->expectsResponse = false;
            sendpacket->callbackReply = callbackReply;

            m_container->sendPacket(sendpacket);

            return true;
        }
        else if (security2SupportedGet.Decode(data, offset))
        {
            ZWAVECommands::Security2CommandsSupportedReport report;

            report.commands =
            {
                0x86, // command class version
                0x8f, //multi cmd
                0x8A, // time
                0x6C, // supervision
                0xEF, // marker, after this controlled classes follow
                0x34, // network management inclusion
                0x84, // wakeup
                0x70, // configuration
                0x60, // multi channel
                0x72, // manufacturer
                0x85, // association
                0x8E, // multi channel association
                0x80 // battery
            };

            PZWavePacket sendpacket = std::make_shared<ZWavePacket>(report.GetEncoded());

            sendpacket->setSenderAddress(m_container->getAddress());
            sendpacket->setDestinationAddress(addr);
            sendpacket->endPoint = epid;
            sendpacket->expectsResponse = false;
            sendpacket->callbackReply = callbackReply;

            m_container->sendPacket(sendpacket);

            return true;
        }
    }

    return false;
}

template<class Serial> void SerialHL<Serial>::SendConfigPackets(bool askForSecurity, bool askForSecurity2, uint8_t security2Level, uint8_t nodeId, bool isWakeup, bool supportsWakeup, bool hasAssociations, bool supportsMulti, bool supportsMultiAssoc, bool askManufacturerInfo, uint8_t epid)
{
    if (nodeId <= 1)
        return;

    _out.printDebug("Sending config packets for node: " + std::to_string(int(nodeId)) + " which is " + (isWakeup ? "a wakeup device" : "an online device"));

    if (0 != epid)
        _out.printDebug("Sending configuration commands to an end point...");

    std::vector<uint8_t> packetdata;

    // this is set soon, just in case, we need it to wake up eventually and very important, to send the wakeup notification to node 1!!!
    if (askForSecurity2)
    {
        _out.printDebug("Sending security S2 commands supported get...");

        ZWAVECommands::Security2CommandsSupportedGet securityGetCmd;
        std::vector<uint8_t> data = securityGetCmd.GetEncoded();
        PZWavePacket packet = std::make_shared<ZWavePacket>(data);
        packet->setDestinationAddress(nodeId);
        packet->expectsResponse = true;
        packet->endPoint = epid;
        m_container->enqueuePacket(packet, isWakeup, true);
    }
    else if (askForSecurity && !m_container->psk.empty()) // those are mutually exclusive
    {
        //if (epid != 0)
        //    _out.printDebug("Endpoint asked about security. This should not happen."); // apparently this could happen, if the channel reports it supports the security class!

        _out.printDebug("Sending security commands supported get...");

        // send a cmd to retrieve the security classes, too
        ZWAVECommands::SecurityCommandsSupportedGet securityGetCmd;
        std::vector<uint8_t> data = securityGetCmd.GetEncoded();
        PZWavePacket packet = std::make_shared<ZWavePacket>(data);
        packet->setDestinationAddress(nodeId);
        packet->expectsResponse = true;
        packet->endPoint = epid;
        m_container->enqueuePacket(packet, isWakeup, true);
    }

    // do not expect response for those, just configure the node

    // set to receive wakeup notifications
    if (supportsWakeup && 0 == epid)
    {
        // TODO: Z-Wave Plus Role Type Specification = If the included node is of Role Type PS (portable slave - the zwave plus role type): The Wake Up Interval Set Command Seconds field MUST be equal to 0
        // so maybe do not set here, but after getting the zwave plus info if it supports zwave plus?
        _out.printDebug("Setting wakeup interval and notification to node 1...");
        ZWAVECommands::WakeUpIntervalSet wakeNotifyCmd;
        wakeNotifyCmd.SetNodeId(1);
        wakeNotifyCmd.SetSeconds(/*86400*/43200); // there are devices that have max interval lower than 24 hours, so set it to 12
        packetdata = wakeNotifyCmd.GetEncoded();

        PZWavePacket packet = std::make_shared<ZWavePacket>(packetdata);
        packet->setDestinationAddress(nodeId);
        packet->endPoint = epid;
        packet->expectsResponse = false;

        m_container->enqueuePacket(packet, isWakeup, false);
    }

    // at first just set it for the first groupings - 1, maybe later for all of them
    if (hasAssociations)
    {
        _out.printDebug("Setting association with node 1...");
        ZWAVECommands::AssociationSet assoccmd;

        packetdata = assoccmd.GetEncoded();

        PZWavePacket packet = std::make_shared<ZWavePacket>(packetdata);
        packet->setDestinationAddress(nodeId);
        packet->endPoint = epid;
        packet->expectsResponse = false;

        m_container->enqueuePacket(packet, isWakeup, false);
    }

    // receiving back from this will create the peer, then it will send 'get ver' packets, then 'get' and so on...

    if (askManufacturerInfo)
    {
        if (epid != 0)
            _out.printDebug("Endpoint asked about manufacturer info. This should not happen.");

        _out.printDebug("Asking for manufacturer info...");

        ZWAVECommands::ManufacturerSpecificGet cmd;
        packetdata = cmd.GetEncoded();

        PZWavePacket packet = std::make_shared<ZWavePacket>(packetdata);
        packet->setDestinationAddress(nodeId);
        packet->expectsResponse = true;
        packet->endPoint = epid;

        m_container->enqueuePacket(packet, isWakeup, false);
    }

    if (supportsMulti)
    {
        if (epid != 0)
            _out.printDebug("Endpoints should not support endpoints. This should not happen.");

        _out.printDebug("Asking for multichannel endpoint...");

        ZWAVECommands::MultiChannelEndpointGet multiCmd;
        packetdata = multiCmd.GetEncoded();

        PZWavePacket packet = std::make_shared<ZWavePacket>(packetdata);
        packet->setDestinationAddress(nodeId);
        packet->expectsResponse = true;
        packet->endPoint = epid;

        m_container->enqueuePacket(packet, isWakeup, false);
    }

    if (supportsMultiAssoc) // only if it does not support the regular association class
    {
        _out.printDebug("Setting multichannel association with node 1...");

        packetdata.resize(4);
        packetdata[0] = 0x8E; // class = multi channel association
        packetdata[1] = 0x01; // association set cmd
        packetdata[2] = 1; // group id = lifeline group
        packetdata[3] = 1; // node id

        PZWavePacket packet = std::make_shared<ZWavePacket>(packetdata);
        packet->setDestinationAddress(nodeId);
        packet->endPoint = epid;
        packet->expectsResponse = false;

        m_container->enqueuePacket(packet, isWakeup, false);
    }


    if (supportsWakeup && 0 == epid)
    {
        // TODO: Z-Wave Plus Role Type Specification = If the included node is of Role Type PS (portable slave - the zwave plus role type): The Wake Up Interval Set Command Seconds field MUST be equal to 0
        // so maybe do not set here, but after getting the zwave plus info if it supports zwave plus?
        _out.printDebug("Setting final wakeup interval and notification to node 1...");
        ZWAVECommands::WakeUpIntervalSet wakeNotifyCmd;
        wakeNotifyCmd.SetNodeId(1);
        wakeNotifyCmd.SetSeconds(300);
        packetdata = wakeNotifyCmd.GetEncoded();

        PZWavePacket packet = std::make_shared<ZWavePacket>(packetdata);
        packet->setDestinationAddress(nodeId);
        packet->endPoint = epid;
        packet->expectsResponse = false;

        m_container->enqueuePacket(packet, isWakeup, false);
    }

    m_container->tryToSend(nodeId, isWakeup, true);
}

template<class Serial> PZWavePacket SerialHL<Serial>::MultiEncapsulate(PZWavePacket packToEncapsulate, uint8_t endpId)
{
    if (0 == endpId)
        return packToEncapsulate;

    ZWAVECommands::MultiChannelCmdEncap multiencap;
    multiencap.DestinationEndPoint = endpId;
    multiencap.Payload.resize(packToEncapsulate->payload().size());
    std::copy(packToEncapsulate->payload().begin(), packToEncapsulate->payload().end(), multiencap.Payload.begin());

    PZWavePacket myPacket = std::make_shared<ZWavePacket>(multiencap.GetEncoded());

    myPacket->setSenderAddress(packToEncapsulate->senderAddress());
    myPacket->setDestinationAddress(packToEncapsulate->destinationAddress());
    myPacket->endPoint = endpId;
    const bool expectsResponse = packToEncapsulate->expectsResponse;
    myPacket->expectsResponse = expectsResponse;
    const uint8_t callbackReply = packToEncapsulate->callbackReply;
    myPacket->callbackReply = callbackReply;

    return myPacket;
}


template<class Serial> bool SerialHL<Serial>::ReceiveAndHandleTransportSessionPacket(uint8_t nodeID, std::vector<uint8_t>& data, unsigned int pos)
{
    // this part only deals with sending transport sessions
    // handling for the receiving ones is in the base class
    _out.printInfo("Received session transport packet");

    if (transportSessionsTX->ReceivePacket(nodeID, data, pos))
    {
        m_container->setLastPacketReceived(nodeID, data);

        ZWAVECommands::TransportSegmentComplete transportSegmentComplete;
        if (transportSegmentComplete.Decode(data, pos))
        {
            _out.printInfo("The other node reports a transport segment complete");

            // it was a 'segment complete' packet, the transmit for transport session has ended,
            // this is some sort of an ACK for the session, handle it here instead of above if session is active (the above code needs some changing?)
            // call ReceiveResponse with the apropriate parameter depending if it's expecting response or not

            // also other things might be needed (again, depending if it expects response or not), see processPacket for details

            m_container->ReceivedResponse(true, false);
        }
        else
            m_container->tryToSend(nodeID, false); // for transport, wakeup does not matter

        return true;
    }

    return false;
}


}
