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

#ifndef ZWAVESERVICE_H
#define ZWAVESERVICE_H

#include <stdint.h>
#include <netinet/in.h>
#include <netinet/ip6.h>

#include <string>
#include <vector>
#include <list>

#include "Cmd.h"

#define MODE_FLAGS_DELETED 1
#define MODE_FLAGS_FAILED  2

class ZWAVEService
{
public:
    ZWAVEService();
    virtual ~ZWAVEService();

    void UpdateInfo(const char* hosttarget, std::list<std::vector<uint8_t>>& values, const struct sockaddr_storage* in);

    /**
    * Describing the node type
    */
    typedef enum
    {
        MODE_PROBING,              //!< Node has not yet been fully probed
        MODE_NONLISTENING,         //!< Node is a non-listening node
        MODE_ALWAYSLISTENING,      //!< Node is an always listening node
        MODE_FREQUENTLYLISTENING,  //!< Node is a Flirs node
        MODE_MAILBOX,  //!< Node is a non-listening node which supports the wakeup command class
    } node_mode_t;

    std::string name; //!< Name of the zip service
    std::string host_name;    //!< Hostname of the resource containing this service
    std::vector<uint8_t> info;      //!< list of supported command classes.
    std::vector<uint8_t> versions;   //!< list of versions for the above
    std::vector<uint8_t> versionsRetrieved;

    std::vector<uint8_t> secureClasses; //!<list of classes supported in secure mode
    std::vector<uint8_t> secureVersions;   //!< list of versions for the above
    std::vector<uint8_t> secureVersionsRetrieved;

    unsigned char nrSecureReports;

    std::vector<uint8_t> aggregated;//!< If this is an aggregated endpoint, which enpoints is this service an aggregation of.

    node_mode_t mode;   //!< Which type of node is this
    int flags;          //!< the flag is one of the following \ref MODE_FLAGS_DELETED or \ref MODE_FLAGS_FAILED

    uint16_t manufacturerID; //!< The manufacturer id
    uint16_t productType;    //!< The product type
    uint16_t productID;      //!< The product ID

    bool idsValid;

    int securityClasses;        //!< Bitmask of the active security classes
    bool supportsSecurity;
    bool attemptedAskingForSecurity;
    bool isSecured;
    bool isSecured2;
    uint8_t security2Level;

    bool tryIncludeSecurely;

    bool routing;
    bool beaming;
    bool routingSlave;

    struct sockaddr_in6 addr6;  //!< IPv6 address of the resource
    struct sockaddr_in addr;    //!< IPv4 address of the resource

    uint8_t basicDeviceClass;
    bool firstWakeup = true;

    uint8_t GetGenericDevice() const
    {
        if (info.size() >= 1) return info[0];
        return -1;
    }

    uint8_t GetSpecificDevice() const
    {
        if (info.size() >= 2) return info[1];
        return -1;
    }

    uint64_t GetDeviceType() const
    {
        uint64_t type = 0;

        if (manufacturerID || productType || productID)
        {
            type = manufacturerID;
            type <<= 16;
            type |= productType;
            type <<= 16;
            type |= productID;
        }
        else // use something different
        {
            type = basicDeviceClass;
            type <<= 16;
            type |= GetGenericDevice();
            type <<= 16;
            type |= GetSpecificDevice();
        }

        // this will make a device for each node
        // one cannot rely on the info above to be sure
        // that all nodes with the above code support
        // exactly the same command classes and versions
        // the nodes might have different firmware versions
        // even if they are the same hardware

        // also need a different one for each end point, they might support different classes than the root device and different from each other in some cases
        type <<= 8;
        type |= GetEndPointID();

        type <<= 8;
        type |= GetNodeID();

        return type;
    }

    uint8_t GetNodeID() const;
    uint16_t GetEndPointID() const;


    uint32_t GetFakeAddress() const
    {
        return GetNodeID() | (GetEndPointID() << 8);
    }

    uint32_t GetIpAddress() const
    {
        return addr.sin_addr.s_addr;
    }

    static int NumberOfFollowingParams(uint8_t cls);

    // non secure classes
    bool SupportsCommandClassNonSecure(uint8_t cls) const;
    bool SupportsControlClassNonSecure(uint8_t cls) const;
    bool IsLastVersionClassNonSecure(uint8_t cls) const;
    bool AreAllNonSecureVersionsRetrieved() const;

    // all classes, both non secure and secure
    bool SupportsCommandClass(uint8_t cls) const;
    bool SupportsControlClass(uint8_t cls) const;

    void SetVersionForClass(uint8_t cls, uint8_t version);


    bool AreAllVersionsRetrieved() const;
    uint8_t GetSupportedClassVersion(uint8_t cls) const;


    // secure classes
    bool SupportsCommandClassSecure(uint8_t cls) const;
    bool SupportsControlClassSecure(uint8_t cls) const;
    void SetVersionForSecureClass(uint8_t cls, uint8_t version);
    uint8_t GetSupportedSecureClassVersion(uint8_t cls) const;
    bool AreAllSecureVersionsRetrieved() const;
    bool IsClassVersionRetrieved(uint8_t cls) const;
    bool IsSecureClassVersionRetrieved(uint8_t cls) const;


    bool ContainsEndpoint(unsigned char endp) const;

    bool IsAggegated() const
    {
        return aggregated.size() > 0;
    }

    bool IsGateway() const
    {
        return SupportsCommandClass(0x34); // COMMAND_CLASS_NETWORK_MANAGEMENT_INCLUSION
    }

    bool SupportsSecurity() const
    {
        return SupportsCommandClass(0x98) || supportsSecurity || isSecured || securityClasses || (!secureClasses.empty() && !isSecured2);
    }

    void ClearSecurityInfo()
    {
        supportsSecurity = isSecured = false;
        securityClasses = 0;
        secureClasses.clear();
        RemoveSecurityClassFromNonSecure();
    }

    bool SupportsTransport() const
    {
        return SupportsCommandClassNonSecure(0x55); // must be advertised in NIF, not in secure commands supported report
    }

    bool SupportsSecurity2() const
    {
        return SupportsCommandClassNonSecure(0x9F); // must be advertised in NIF, not in secure commands supported report
    }

    bool SupportsVersion() const
    {
        return SupportsCommandClass(0x86);
    }

    void RemoveSecurityClassFromNonSecure();

    void AddMandatoryClasses();

    void AddZwavePlusMandatoryClasses(uint8_t role, uint16_t devType);

    bool IsMainGateway() const
    {
        return 1 == GetNodeID();
    }

    bool IsController() const
    {
        return isController || ((0x01 == basicDeviceClass || 0x02 == basicDeviceClass) && (0x01 == GetGenericDevice() || 0x02 == GetGenericDevice())) ||
               SupportsCommandClass(0x2D) || SupportsCommandClass(0x74);
    }

    bool IsRoutingSlave() const
    {
        return routingSlave || 0x04 == basicDeviceClass;
    }

    bool IsStaticController() const
    {
        return 0x02 == basicDeviceClass;
    }

    bool IsValid() const
    {
        return isValidAddress && GetNodeID() > 0 && idsValid && info.size() > 2;
    }


    // this does not work, it's a bug in the gateway, it does not set the 'mode' and the 'flags'
    bool IsFailed() const
    {
        return MODE_PROBING == mode || flags;
    }

    bool SupportsWakeupClass() const
    {
        return SupportsCommandClass(0x84);
    }

    bool IsWakeupDevice() const
    {
        if (IsMainGateway() || node_mode_t::MODE_ALWAYSLISTENING == mode || node_mode_t::MODE_FREQUENTLYLISTENING == mode)
            return false;

        return SupportsWakeupClass() || node_mode_t::MODE_NONLISTENING == mode || node_mode_t::MODE_MAILBOX == mode; // COMMAND_CLASS_WAKE_UP supported, or set as non listening device
    }

    // just because is non listening/mailbox does not mean it has a battery
    // or if it's listening, it could still have a battery
    bool HasBattery() const
    {
        if (IsMainGateway()) return false;

        return SupportsCommandClass(0x80);
    }

    bool SupportsAssociation() const
    {
        return SupportsCommandClass(0x85);
    }

    bool SupportsMulti() const
    {
        return SupportsCommandClass(0x60);
    }

    bool SupportsMultiAssociation() const
    {
        return SupportsCommandClass(0x8E);
    }

    bool SupportsNopClass() const
    {
        return SupportsCommandClass(0x0);
    }

    bool SupportsZWAVEPlusInfo() const
    {
        return SupportsCommandClassNonSecure(0x5E); // must be advertised in NIF, not in secure commands supported report
    }

    bool SupportsConfig() const
    {
        return SupportsCommandClass(0x70);
    }

    bool SupportsRouting() const
    {
        return IsMainGateway() || IsGateway() || IsRoutingSlave() || routing;
    }


    bool ParseSerialResponse(uint32_t homeID, uint8_t nodeID, const std::vector<uint8_t>& response);

    // assumes almost all things set elsewhere
    bool SetEndPointInfo(uint32_t homeID, uint8_t nodeID, uint8_t endPointID, uint8_t genDevClass, uint8_t specDevClass, const std::vector<uint8_t>& classes);
    void SetVersionsFromParent(const ZWAVEService& parent);

    bool HasNeighbor(uint8_t nodeID) const
    {
        for (uint8_t n : neighbors)
            if (n == nodeID) return true;

        return false;
    }

    uint8_t nodeid;         //!< Node id
    uint8_t epid;           //!< Endpoint id of service

    bool isValidAddress;
    bool isAdded;
    bool isController;
    bool isSerial; // as opposed to ZIP

    bool identicalEndpoints;
    uint8_t nrEndpoints;
    std::vector<uint8_t> endPoints; // if it's empty, they are 1, ... up to nrEndpoints

    bool isFailed; // needs an explicit request to be set
    std::vector<uint8_t> neighbors;
    std::vector<uint8_t> routeNodes;

    ZWAVECommands::VersionReport versionReport;

    std::vector<uint8_t> lastPacket; // to compare with, the node might send the same packet several times
    std::chrono::time_point<std::chrono::system_clock> lastPacketTime;

    std::vector<uint8_t> lastEncryptedPacket; // to compare with, the node might send the same packet several times
    std::chrono::time_point<std::chrono::system_clock> lastEncryptedPacketTime;

protected:
    void AddClassAsSupported(uint8_t theclass);
    void AddZwavePlusCommonMandatoryClasses();
};

#endif // ZWAVESERVICE_H
