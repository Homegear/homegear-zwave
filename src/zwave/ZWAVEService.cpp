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

#include "ZWAVEService.h"

#include "ZIPConnection.h"
#include "ZWAVECmdClasses.h"

#include "../PhysicalInterfaces/ZWaveFunctionIds.h"
#include "../GD.h"

#include <homegear-base/BaseLib.h>

#include <algorithm>
#include <string>

ZWAVEService::ZWAVEService()
    : nrSecureReports(0), mode(MODE_PROBING), flags(0), manufacturerID(0), productType(0), productID(0), idsValid(false),
      securityClasses(0), supportsSecurity(false), attemptedAskingForSecurity(false),
      isSecured(false), isSecured2(false), security2Level(0), tryIncludeSecurely(false),
      routing(false), beaming(false), routingSlave(false),
      basicDeviceClass(0), nodeid(0), epid(0), isValidAddress(false),
      isAdded(false), isController(false), isSerial(false), identicalEndpoints(false), nrEndpoints(0),
      isFailed(false)
{
    memset(&addr, 0, sizeof(struct sockaddr_in));
    memset(&addr6, 0, sizeof(struct sockaddr_in6));

    lastPacketTime = std::chrono::system_clock::now();
}

ZWAVEService::~ZWAVEService()
{
    //dtor
}

uint8_t ZWAVEService::GetNodeID() const
{
    return nodeid;
}

uint16_t ZWAVEService::GetEndPointID() const
{
    return uint16_t(epid); // this does not work, seems to be a bug in mDNS
}


int ZWAVEService::NumberOfFollowingParams(uint8_t cmd)
{
    if (0x31 == cmd || 0x9f == cmd) return 2; // command class sensor multilevel, also seems to be the same for security 2, although not documented
    else if (0x32 == cmd || 0x9C == cmd || 0x71 == cmd || 0x23 == cmd) return 1; // command classes: meter, alarm sensor, notification - also command class zip

    return 0;
}

bool ZWAVEService::SupportsCommandClassNonSecure(uint8_t cls) const
{
    int len = info.size();

    for (int i = 2; i < len; ++i)
    {
        if (0xEF == info[i]) return false; // reached the command class mark
        else if (cls == info[i]) return true;

        if (!isSerial)
            i += NumberOfFollowingParams(info[i]); // skip the following params
    }

    return false;
}

bool ZWAVEService::SupportsControlClassNonSecure(uint8_t cls) const
{
    int len = info.size();

    bool control = false;

    for (int i = 2; i < len; ++i)
    {
        if (0xEF == info[i]) control = true; // reached the command class mark
        else if (control && cls == info[i]) return true;

        if (!isSerial)
            i += NumberOfFollowingParams(info[i]); // skip the following params
    }

    return false;
}

void ZWAVEService::RemoveSecurityClassFromNonSecure()
{
    int len = info.size();

    bool found = false;
    for (int i = 2; i < len; ++i)
    {
        if (found) info[i - 1] = info[i];
        else if (0x98 == info[i]) found = true;
    }

    if (found) info.resize(len-1);
}

void ZWAVEService::AddClassAsSupported(uint8_t theclass)
{
    if (SupportsCommandClass(theclass) || info.size() < 2 || (0x98 == theclass && isSecured)) return;

    std::vector<uint8_t> newinfo;
    newinfo.resize(info.size() + 1);

    newinfo[0] = info[0];
    newinfo[1] = info[1];

    ZWave::GD::out.printInfo("Adding mandatory class: " + BaseLib::HelperFunctions::getHexString(theclass));

    newinfo[2] = theclass;

    std::copy(info.begin() + 2, info.end(), newinfo.begin() + 3);

    info.swap(newinfo);
}

void ZWAVEService::AddMandatoryClasses()
{
    if (info.size() < 2) return;

    const uint8_t genDev = GetGenericDevice();

    auto genSupportIt = ZWAVEXml::ZWAVECmdClasses::supportedClasses.find(genDev);
    if (genSupportIt != ZWAVEXml::ZWAVECmdClasses::supportedClasses.end())
    {
        for (const uint8_t genSupported : genSupportIt->second.classes)
            AddClassAsSupported(genSupported);

        const uint8_t specDev = GetSpecificDevice();

        auto specSupportIt = genSupportIt->second.specificClasses.find(specDev);
        if (specSupportIt != genSupportIt->second.specificClasses.end())
        {
            for (const uint8_t specSupported : specSupportIt->second)
                AddClassAsSupported(specSupported);
        }
    }

    if (SupportsZWAVEPlusInfo())
       AddZwavePlusCommonMandatoryClasses();
}

void ZWAVEService::AddZwavePlusCommonMandatoryClasses()
{
    if (info.size() < 2) return;

    for (const uint8_t cls : ZWAVEXml::ZWAVECmdClasses::zwavePlusCommon)
        AddClassAsSupported(cls);
}

void ZWAVEService::AddZwavePlusMandatoryClasses(uint8_t role, uint16_t devType)
{
    if (info.size() < 2) return;

    auto supportedRoleIt = ZWAVEXml::ZWAVECmdClasses::zwavePlusRoleClasses.find(role);
    if (supportedRoleIt != ZWAVEXml::ZWAVECmdClasses::zwavePlusRoleClasses.end())
    {
        for (const uint8_t cls : supportedRoleIt->second)
            AddClassAsSupported(cls);
    }

    auto supportedIt = ZWAVEXml::ZWAVECmdClasses::zwavePlusClasses.find(devType);
    if (supportedIt != ZWAVEXml::ZWAVECmdClasses::zwavePlusClasses.end())
    {
        for (const uint8_t cls : supportedIt->second)
            AddClassAsSupported(cls);
    }
}



bool ZWAVEService::SupportsCommandClass(uint8_t cls) const
{
    return SupportsCommandClassNonSecure(cls) || SupportsCommandClassSecure(cls);
}

bool ZWAVEService::SupportsControlClass(uint8_t cls) const
{
    return SupportsControlClassNonSecure(cls) || SupportsControlClassSecure(cls);
}


bool ZWAVEService::SupportsCommandClassSecure(uint8_t cls) const
{
    int len = secureClasses.size();

    for (int i = 0; i < len; ++i)
    {
        if (0xEF == secureClasses[i]) return false; // reached the command class mark
        else if (cls == secureClasses[i]) return true;

        if (!isSerial)
            i += NumberOfFollowingParams(secureClasses[i]); // skip the following params
    }

    return false;
}

bool ZWAVEService::SupportsControlClassSecure(uint8_t cls) const
{
    int len = secureClasses.size();

    bool control = false;

    for (int i = 0; i < len; ++i)
    {
        if (0xEF == secureClasses[i]) control = true; // reached the command class mark
        else if (control && cls == secureClasses[i]) return true;

        if (!isSerial)
            i += NumberOfFollowingParams(secureClasses[i]); // skip the following params
    }

    return false;
}


void ZWAVEService::SetVersionForClass(uint8_t cls, uint8_t version)
{
    unsigned int len = info.size();

    for (unsigned int i = 2; i < len; ++i)
    {
        if (0xEF == info[i]) break; // reached the command class mark
        else if (cls == info[i])
        {
            if (versions.size() <= i) versions.resize(i + 1, 1);
            if (versionsRetrieved.size() <= i) versionsRetrieved.resize(i + 1, 0);

            versions[i] = version;
            versionsRetrieved[i] = 1;

            ZWave::GD::out.printInfo(std::string("Set version ") + std::to_string(version) + " for class: 0x" + BaseLib::HelperFunctions::getHexString(int(cls)) + " for node: 0x" + BaseLib::HelperFunctions::getHexString(int(GetNodeID())) + " end point: " + std::to_string(GetEndPointID()));

            break;
        }

        if (!isSerial)
            i += NumberOfFollowingParams(info[i]); // skip the following params
    }

    SetVersionForSecureClass(cls, version);
}

void ZWAVEService::SetVersionForSecureClass(uint8_t cls, uint8_t version)
{
    unsigned int len = secureClasses.size();

    for (unsigned int i = 0; i < len; ++i)
    {
        if (0xEF == secureClasses[i]) return; // reached the command class mark
        else if (cls == secureClasses[i])
        {
            if (secureVersions.size() <= i) secureVersions.resize(i + 1, 1);
            if (secureVersionsRetrieved.size() <= i) secureVersionsRetrieved.resize(i + 1, 0);

            secureVersions[i] = version;
            secureVersionsRetrieved[i] = 1;

            ZWave::GD::out.printInfo(std::string("Set version ") + std::to_string(version) + " for secure class: 0x" + BaseLib::HelperFunctions::getHexString(int(cls)) + " for node: 0x" + BaseLib::HelperFunctions::getHexString(int(GetNodeID())) + " end point: " + std::to_string(GetEndPointID()));

            return;
        }

        if (!isSerial)
            i += NumberOfFollowingParams(secureClasses[i]); // skip the following params
    }
}


bool ZWAVEService::IsLastVersionClassNonSecure(uint8_t cls) const
{
    unsigned int len = info.size();

    uint8_t lastClass = 0;

    for (unsigned int i = 2; i < len; ++i)
    {
        if (0xEF == info[i]) return lastClass == cls; // reached the command class mark
        else if (ZWAVEXml::ZWAVECmdClasses::ShouldBeExposed(info[i]))
            lastClass = info[i];

        if (!isSerial)
            i += NumberOfFollowingParams(info[i]); // skip the following params
    }

    return lastClass == cls;
}

bool ZWAVEService::AreAllNonSecureVersionsRetrieved() const
{
    unsigned int len = info.size();

    for (unsigned int i = 2; i < len; ++i)
    {
        if (0xEF == info[i]) return true;
        else if (ZWAVEXml::ZWAVECmdClasses::ShouldBeExposed(info[i]) && (versionsRetrieved.size() <= i || 0 == versionsRetrieved[i])) return false;

        if (!isSerial)
            i += NumberOfFollowingParams(info[i]); // skip the following params
    }

    return true;
}

bool ZWAVEService::AreAllSecureVersionsRetrieved() const
{
    unsigned int len = secureClasses.size();

    for (unsigned int i = 0; i < len; ++i)
    {
        if (0xEF == secureClasses[i]) return true;
        else if (ZWAVEXml::ZWAVECmdClasses::ShouldBeExposed(secureClasses[i]) && (secureVersionsRetrieved.size() <= i || 0 == secureVersionsRetrieved[i])) return false;

        if (!isSerial)
            i += NumberOfFollowingParams(secureClasses[i]); // skip the following params
    }

    return true;
}

bool ZWAVEService::IsClassVersionRetrieved(uint8_t cls) const
{
    unsigned int len = info.size();

    for (unsigned int i = 2; i < len; ++i)
    {
        if (0xEF == info[i]) return IsSecureClassVersionRetrieved(cls);
        else if (info[i] == cls)
        {
            if (versionsRetrieved.size() <= i || 0 == versionsRetrieved[i]) return IsSecureClassVersionRetrieved(cls);

            return true;
        }

        if (!isSerial)
            i += NumberOfFollowingParams(info[i]); // skip the following params
    }

    return IsSecureClassVersionRetrieved(cls);
}

bool ZWAVEService::IsSecureClassVersionRetrieved(uint8_t cls) const
{
    unsigned int len = secureClasses.size();

    for (unsigned int i = 0; i < len; ++i)
    {
        if (0xEF == secureClasses[i]) return false;
        else if (secureClasses[i] == cls)
        {
            if (secureVersionsRetrieved.size() <= i || 0 == secureVersionsRetrieved[i]) return false;

            return true;
        }

        if (!isSerial)
            i += NumberOfFollowingParams(secureClasses[i]); // skip the following params
    }

    return false;
}


bool ZWAVEService::AreAllVersionsRetrieved() const
{
    return AreAllNonSecureVersionsRetrieved() && AreAllSecureVersionsRetrieved();
}


uint8_t ZWAVEService::GetSupportedClassVersion(uint8_t cls) const
{
    unsigned int len = info.size();

    if (versions.size() < len) len = versions.size();
    if (versionsRetrieved.size() < len) len = versionsRetrieved.size();

    for (unsigned int i = 2; i < len; ++i)
    {
        if (0xEF == info[i]) return GetSupportedSecureClassVersion(cls); // reached the command class mark
        else if (cls == info[i]) return versionsRetrieved[i] ? versions[i] : GetSupportedSecureClassVersion(cls);

        if (!isSerial)
            i += NumberOfFollowingParams(info[i]); // skip the following params
    }

    return GetSupportedSecureClassVersion(cls);
}

uint8_t ZWAVEService::GetSupportedSecureClassVersion(uint8_t cls) const
{
    unsigned int len = secureClasses.size();

    if (secureVersions.size() < len) len = secureVersions.size();
    if (secureVersionsRetrieved.size() < len) len = secureVersionsRetrieved.size();

    for (unsigned int i = 0; i < len; ++i)
    {
        if (0xEF == secureClasses[i]) return 1; // reached the command class mark
        else if (cls == secureClasses[i]) return secureVersionsRetrieved[i] ? secureVersions[i] : 1;

        if (!isSerial)
            i += NumberOfFollowingParams(secureClasses[i]); // skip the following params
    }

    return 1;
}





bool ZWAVEService::ContainsEndpoint(unsigned char endp) const
{
    for (auto curendp : aggregated)
        if (curendp == endp) return true;

    return false;
}


void ZWAVEService::UpdateInfo(const char* hosttarget, std::list<std::vector<uint8_t>>& values, const struct sockaddr_storage* in)
{
    host_name = hosttarget;

    auto position = host_name.find('.');
    if (position != std::string::npos)
    {
        std::string str = host_name.substr(position - 2, 2);

        nodeid = std::stoi(str, 0, 16);

        host_name = host_name.substr(0, position); // get rid of the ugly ".local" end
    }
    else if (host_name.length() >= 2)
    {
        std::string str = host_name.substr(host_name.length() - 2);

        nodeid = std::stoi(str, 0, 16);
    }

    // an ugly fallback, hopefully it's not the case
    if (0 == nodeid && name.length() >= 5 && name.substr(name.length() - 1) == "]")
    {
        std::string str = name.substr(name.length() - 5, 2);

        nodeid = std::stoi(str, 0, 16);
    }

    if (in)
    {
        if (in->ss_family == AF_INET)
        {
            memcpy(&addr, in, sizeof(struct sockaddr_in));
            isValidAddress = true;
        }
        else if (in->ss_family == AF_INET6)
        {
            memcpy(&addr6, in, sizeof(struct sockaddr_in6));
            //isValidAddress = true;
        }
    }


    for (auto& vec : values)
    {
        if (vec.empty()) continue;

        std::string key;

        unsigned int pos = 0;
        for (; pos < vec.size(); ++pos)
        {
            if (vec[pos] == '=') break;
            key += (char)vec[pos];
        }
        ++pos;
        if (pos >= vec.size()) continue;

        if (!key.empty())
        {
            int vallen = vec.size() - pos;


            uint8_t *val = vec.data() + pos;

            if (key == "info")
            {
                if (vallen)
                {
                    info = std::vector<unsigned char>(val, val + vallen);
                    versions = std::vector<unsigned char>(vallen, 1); // initialize with version 1
                    versionsRetrieved = std::vector<unsigned char>(vallen, 0);
                }
                else
                {
                    info = std::vector<unsigned char>();
                    versions = std::vector<unsigned char>();
                    versionsRetrieved = std::vector<unsigned char>();
                }
            }
            else if (key == "nodeid")
            {
                if (vallen) nodeid = *val;
                else nodeid = 0;
            }
            else if (key == "epid")
            {
                if (vallen) epid = *val;
                else epid = 0;
            }
            else if (key == "mode")
            {
                if (vallen >= 1) mode = (ZWAVEService::node_mode_t)(*val);

                if (vallen > 1)
                {
                    if (mode != MODE_PROBING) flags = *(val + 1);
                    else flags = 0;
                }
            }
            else if (key == "productID")
            {
                if (vallen >= 2) manufacturerID = *((uint16_t*)(val));
                if (vallen >= 4) productID = *((uint16_t*)(val + 2));
                if (vallen > 5) productType = *((uint16_t*)(val + 4));

                idsValid = true;
            }
            else if (key == "aggregated")
            {
                if (vallen) aggregated = std::vector<unsigned char>(val, val + vallen);
                else aggregated = std::vector<unsigned char>();
            }
            else if (key == "securityClasses")
            {
                if (vallen) securityClasses = *val;
                else securityClasses = 0;

                supportsSecurity = (securityClasses ? true : false);
            }
        }
    }

    // here hopefully end point id is set, add it to the end of the host name, to have different host names for different channels
    host_name += BaseLib::HelperFunctions::getHexString(GetEndPointID(), 2);
}


bool ZWAVEService::ParseSerialResponse(uint32_t homeID, uint8_t nodeID, const std::vector<uint8_t>& response)
{
    if (response.size() < 10 || response[0] != 1 || response[1] != response.size() - 2 || response[2] != 1 || ZWave::ZWaveFunctionIds::ZW_GET_NODE_PROTOCOL_INFO != ZWave::ZWaveFunctionIds(response[3]) || !response[8])
    {
        ZWave::GD::out.printError("Wrong response passed to ParseSerialResponse: " + BaseLib::HelperFunctions::getHexString(response));
        return false;
    }

    nodeid = nodeID;

    addr.sin_addr.s_addr = nodeID;
    addr.sin_port = 0;

    isValidAddress = true;
    isSerial = true;

    name = host_name = std::string("SE") + BaseLib::HelperFunctions::getHexString(homeID) + BaseLib::HelperFunctions::getHexString(GetEndPointID(), 2) + BaseLib::HelperFunctions::getHexString(nodeID, 2);

    if (info.size() < 2) info.resize(2);

    if (response[4] & 0x80) mode = node_mode_t::MODE_ALWAYSLISTENING;
    else if (response[5] & 0x60) mode = node_mode_t::MODE_FREQUENTLYLISTENING; // 0x40 means 1000 ms period, 0x20 means 250 ms period
    else mode = node_mode_t::MODE_NONLISTENING;

    routing = (response[4] & 0x40) ? true : false;

    beaming = (response[5] & 0x10) ? true : false;
    routingSlave = (response[5] & 0x08) ? true : false;
    isController = (response[5] & 0x02) ? true : false;

    supportsSecurity = ((response[5] & 0x1) ? true : false);

    //beaming = (response[5] & 0x10 ? true : false); // is it useful? also 0x02 controller, 0x08 routing slave

    if (response.size() > 9)
    {
        basicDeviceClass = response[7];
        info[0] = response[8]; // generic, must be different than 0
        info[1] = response[9]; // specific
    }

    // byte 4 also contains version and 'routing' and max baud rate
    // byte 5 also contains 'beaming' and Controller, SpecificDev, RoutingSlave
    // byte 6 contains speed ext and role type

    return true;
}


bool ZWAVEService::SetEndPointInfo(uint32_t homeID, uint8_t nodeID, uint8_t endPointID, uint8_t genDevClass, uint8_t specDevClass, const std::vector<uint8_t>& classes)
{
    if (nodeID <= 1) return false;

    assert(nodeid == nodeID);
    assert(isSerial);

    epid = endPointID;
    addr.sin_addr.s_addr = nodeID;

    name = host_name = std::string("SE") + BaseLib::HelperFunctions::getHexString(homeID) + BaseLib::HelperFunctions::getHexString(GetEndPointID(), 2) + BaseLib::HelperFunctions::getHexString(nodeID, 2);

    info.resize(2 + classes.size());
    info[0] = genDevClass;
    info[1] = specDevClass;
    std::copy(classes.begin(), classes.end(), info.begin() + 2);

    versions.clear();
    versionsRetrieved.clear();

    secureClasses.clear();
    secureVersions.clear();
    secureVersionsRetrieved.clear();

    nrSecureReports = 0;

    isController = false;

    return true;
}

void ZWAVEService::SetVersionsFromParent(const ZWAVEService& parent)
{
    for (unsigned int i = 2; i < info.size(); ++i)
    {
        if (0xEF == info[i]) break;

        if (parent.IsClassVersionRetrieved(info[i]) && !IsClassVersionRetrieved(info[i])) SetVersionForClass(info[i], parent.GetSupportedClassVersion(info[i]));
    }

    for (unsigned int i = 0; i < secureClasses.size(); ++i)
    {
        if (0xEF == secureClasses[i]) break;

        if (parent.IsSecureClassVersionRetrieved(secureClasses[i]) && !IsClassVersionRetrieved(secureClasses[i])) SetVersionForClass(secureClasses[i], parent.GetSupportedClassVersion(secureClasses[i]));
    }
}



