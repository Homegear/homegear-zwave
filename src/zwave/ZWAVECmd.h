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

#ifndef ZWAVECMD_H
#define ZWAVECMD_H

#include <cstdint>

#include "ZWAVECmdParam.h"

#include <ctype.h>
#include <string>
#include <vector>
#include <map>



class DecodedPacket;


namespace ZWAVEXml
{

class ZWAVECmdClasses;
class ZWAVECmdClass;

class ZWAVECmd
{
public:
    ZWAVECmd();
    virtual ~ZWAVECmd();

    uint8_t key;
    uint8_t mask;

    std::string name;
    std::string help;
    std::string comment;

    std::vector<ZWAVECmdParam> parameters;

    mutable std::map<std::string, const ZWAVECmdParam*> paramsNameMap;
    mutable std::map<uint8_t, const ZWAVECmdParam*> paramsKeyMap;

    mutable const ZWAVECmdClass* parent;


    void Parse(rapidxml::xml_node *node);

    bool operator<(const ZWAVECmd &rhs) const
    {
        return name < rhs.name;
    }

    void Decode(const std::shared_ptr<ZWAVEXml::ZWAVECmdClasses>& theclasses, DecodedPacket& decoded, std::vector<uint8_t>& packet, int& pos) const;

    bool IsGet() const
    {
        return m_isGet;
    }

    bool IsSet() const
    {
        return m_isSet;
    }

    bool IsReport() const
    {
        return m_isReport;
    }

    bool IsConfigCommand() const
    {
        return m_isConfig;
    }

    bool IsGetSetReport() const
    {
        return m_isSet || m_isGet || m_isReport;
    }

    bool IsNotification() const
    {
        return !m_isGet && parameters.size() == 0;
    }

    bool IsAddRemoveReplaceChangeEnable() const
    {
        return CheckValueEndsWith(name, "_ADD") || CheckValueEndsWith(name, "_REMOVE") || CheckValueEndsWith(name, "_REPLACE") || CheckValueEndsWith(name, "_CHANGE") || CheckValueEndsWith(name, "_ENABLE") || CheckValueEndsWith(name, "_ENABLE_ALL");
    }

    bool DoesNotExpectSET() const
    {
        return CheckValueEndsWith(name, "_INFO") || CheckValueEndsWith(name, "_INFO_GET") || CheckValueEndsWith(name, "_INFO_REPORT") ||
                CheckValueEndsWith(name, "_CAPABILITY") || CheckValueEndsWith(name, "_CAPABILITY_GET") || CheckValueEndsWith(name, "_CAPABILITY_REPORT") ||
                CheckValueEndsWith(name, "_SUPPORTED") ||
                name.find("_SUPPORTED_") != std::string::npos ||
                CheckValueEndsWith(name, "_STATUS") || CheckValueEndsWith(name, "_STATUS_GET") || CheckValueEndsWith(name, "_STATUS_REPORT") ||
                CheckValueEndsWith(name, "_STATE") || CheckValueEndsWith(name, "_STATE_GET") || CheckValueEndsWith(name, "_STATE_REPORT") ||
                CheckValueEndsWith(name, "_REQUEST") ||
                CheckValueEndsWith(name, "_COMPLETE") ||
                CheckValueEndsWith(name, "_ATTRIBUTES") || CheckValueEndsWith(name, "_ATTRIBUTES_GET") || CheckValueEndsWith(name, "_ATTRIBUTES_REPORT") ||
                CheckValueEndsWith(name, "_INSTALLED") || CheckValueEndsWith(name, "_INSTALLED_GET") || CheckValueEndsWith(name, "_INSTALLED_REPORT") ||
                CheckValueEndsWith(name, "_CHANGED") || CheckValueEndsWith(name, "_CHANGED_GET") || CheckValueEndsWith(name, "_CHANGED_REPORT") ||
                CheckValueEndsWith(name, "_CAPABILITIES") || CheckValueEndsWith(name, "_CAPABILITIES_GET") || CheckValueEndsWith(name, "_CAPABILITIES_REPORT");
    }

    void ResetSet() { m_isSet = false; }

    std::string GetBaseName() const;

protected:
    static bool CheckValueEndsWith(const std::string &value, const std::string& term);

    bool m_isGet;
    bool m_isSet;
    bool m_isReport;
    bool m_isConfig;
};

}

#endif // ZWAVECMD_H
