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

#ifndef ZWAVECMDCLASSES_H
#define ZWAVECMDCLASSES_H

#include <cstdint>

#include "ZWAVECmdClass.h"
#include "DecodedPacket.h"

#include "ZWAVEDevice.h"
#include "ZWAVEGenericDevice.h"

#include <string>
#include <set>
#include <map>
#include <vector>

namespace ZWAVEXml
{

struct SupportedClasses
{
    std::vector<uint8_t> classes; // classes supported by the generic device
    // a map containing the additional classes supported by specific devices
    std::map<uint8_t, std::vector<uint8_t>> specificClasses;
};

class ZWAVECmdClasses
{
public:
    ZWAVECmdClasses();
    virtual ~ZWAVECmdClasses();

    void Parse(char *str);

    static DecodedPacket Decode(std::shared_ptr<ZWAVECmdClasses> thisdecoder, std::vector<uint8_t>& packet, int& pos, uint8_t ver = 0xff);

    static bool IsConfigClass(uint8_t code);
    static bool IsAssociationClass(uint8_t code);
    static bool ShouldBeExposed(uint8_t code);
    static bool IsZWAVEPlusInfo(uint8_t code) { return 0x5E == code; }
    static bool IsZWAVEPlusInfoReportPacket(uint8_t code, uint8_t cmd) { return IsZWAVEPlusInfo(code) && 0x2 == cmd; }
    static bool IsZWAVEPlusInfoGetPacket(uint8_t code, uint8_t cmd) { return IsZWAVEPlusInfo(code) && 0x1 == cmd; }
    static bool IsWakeupPacket(uint8_t codecls, uint8_t codecmd);
    static bool IsVersionCommandReportPacket(uint8_t codecls, uint8_t codecmd);
    static bool IsVersionCommandGetPacket(uint8_t codecls, uint8_t codecmd);
    static bool IsVersionReportPacket(uint8_t codecls, uint8_t codecmd);

    static bool IsSecurityClass(uint8_t codecls);
    static bool IsSecurity2Class(uint8_t codecls);
    static bool IsSecurityClassesGet(uint8_t codecls, uint8_t cmd);
    static bool IsSecurity2ClassesGet(uint8_t codecls, uint8_t cmd);
    static bool IsSecurityClassesReport(uint8_t codecls, uint8_t cmd);
    static bool IsSecurity2ClassesReport(uint8_t codecls, uint8_t cmd);

    static bool IsNonceGet(uint8_t codecls, uint8_t codecmd);
    static bool IsNonceReport(uint8_t codecls, uint8_t codecmd);
    static bool IsNonceGet2(uint8_t codecls, uint8_t codecmd);
    static bool IsNonceReport2(uint8_t codecls, uint8_t codecmd);

    static bool IsSecurityEncapsulation(uint8_t codecls, uint8_t codecmd);
    static bool IsSecurity2Encapsulation(uint8_t codecls, uint8_t codecmd);

    static bool IsSchemeInherit(uint8_t codecls, uint8_t codecmd);

    static bool IsTransportClass(uint8_t codecls) { return 0x55 == codecls; }

    static uint8_t ExpectedCmdResponse(uint8_t codecls, uint8_t codecmd);

    static bool ShouldBeSentOnlyEncrypted(uint8_t codecls, uint8_t codecmd);
    static bool ShouldNotBeSentEncrypted(uint8_t codecls, uint8_t codecmd);

    static bool ShouldNotSendGet(uint8_t code);
    static int NumberOfFollowingParams(uint8_t);
    static std::string TransformNameToHomegear(const std::string& name);

    const ZWAVECmdClass* GetClass(uint8_t key, uint8_t ver = 0xff) const
    {
        ZWAVECmdClass theclass;
        theclass.key = key;
        theclass.version = ver;

        if (ver < 0xff)
        {
            auto cmdclsit = classes.find(theclass);

            if (cmdclsit != classes.end())
            {
                return &*cmdclsit;
            }
            else if (1 == ver) // don't give up yet, maybe there is another bigger version in the xml, use that
            {
                auto lowit = classes.lower_bound(theclass);
                if (lowit != classes.end() && lowit->key == key)
                    return &*lowit;
            }
        }

        auto upclsit = classes.upper_bound(theclass);
        if (upclsit != classes.begin()) --upclsit;
        if (upclsit->key == key) return &*upclsit;

        return nullptr;
    }

    bool HasMoreVersions(uint8_t key) const
    {
        ZWAVECmdClass theclass;
        theclass.key = key;
        theclass.version = 0x1;

        auto lowit = classes.lower_bound(theclass);
        if (lowit != classes.end() && lowit->key == key)
        {
            ++lowit;
            if (lowit != classes.end() && lowit->key == key) return true;
        }

        return false;
    }

    std::set<ZWAVECmdClass> classes;

    std::set<ZWAVEDevice> baseDevices;
    std::set<ZWAVEGenericDevice> genericDevices;

    static std::map<uint8_t, SupportedClasses> supportedClasses;
    static std::vector<uint8_t> zwavePlusCommon;
    static std::map<uint8_t, std::vector<uint8_t>> zwavePlusRoleClasses;
    static std::map<uint16_t, std::vector<uint8_t>> zwavePlusClasses;
};

}

#endif // ZWAVECMDCLASSES_H
