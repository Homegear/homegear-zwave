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

#ifndef ZWAVECMDCLASS_H
#define ZWAVECMDCLASS_H

#include <cstdint>

#include "ZWAVECmd.h"

#include <string>
#include <set>
#include <map>

class DecodedPacket;

namespace ZWAVEXml
{

class ZWAVECmdClasses;


class ZWAVEGetSetReportParam
{
public:
    ZWAVEGetSetReportParam() : param(nullptr), m_hasSet(false), m_hasGet(false), m_hasReport(false) {}

    const ZWAVECmdParam* param;

    bool m_hasSet;
    bool m_hasGet;
    bool m_hasReport;
};

class ZWAVECmdGetSetReportCommands
{
public:
    ZWAVECmdGetSetReportCommands() : getCmd(nullptr), setCmd(nullptr), reportCmd(nullptr) {}

    std::string name;

    const ZWAVECmd* getCmd;
    const ZWAVECmd* setCmd;
    const ZWAVECmd* reportCmd;

    std::map<std::string, ZWAVEGetSetReportParam> paramsNameMap;

    void JoinParams();
};

class ZWAVECmdClass
{
public:
    ZWAVECmdClass();
    virtual ~ZWAVECmdClass();

    uint8_t key;
    uint8_t version;

    std::string name;
    std::string help;
    std::string comment;

    bool readOnly;

    std::set<ZWAVECmd> commands;

    std::map<std::string, const ZWAVECmd*> cmdNameMap;
    std::map<uint8_t, const ZWAVECmd*> cmdKeyMap;

    std::map<std::string, ZWAVECmdGetSetReportCommands> getSetReportMap;

    void Parse(rapidxml::xml_node *node);
    void BuildMaps();

    bool operator<(const ZWAVECmdClass &rhs) const
    {
        return key < rhs.key || (key == rhs.key && version < rhs.version);
    }

    unsigned int NumberOfConfigCommands() const;

    void Decode(const std::shared_ptr<ZWAVEXml::ZWAVECmdClasses>& theclasses, DecodedPacket& decoded, std::vector<uint8_t>& packet, int& pos) const;
};

}

#endif // ZWAVECMDCLASS_H
