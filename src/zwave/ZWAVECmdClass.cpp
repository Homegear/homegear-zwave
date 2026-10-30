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

#include "ZWAVECmdClass.h"
#include "ZWAVECmdClasses.h"

#include "DecodedPacket.h"

#include "../GD.h"


namespace ZWAVEXml
{

ZWAVECmdClass::ZWAVECmdClass()
: key(0), version(0), readOnly(false)
{
    //ctor
}

ZWAVECmdClass::~ZWAVECmdClass()
{
    //dtor
}


void ZWAVECmdClass::Parse(rapidxml::xml_node *node)
{
    try
    {
        for (rapidxml::xml_attribute *attr = node->first_attribute(); attr; attr = attr->next_attribute())
        {
            const std::string attrname = attr->name();
            const std::string value = attr->value();

            if (attrname == "key")
            {
                key = (uint8_t)std::stoi(value, 0, 16);

                // don't load the ones that are not exposed
                if (!ZWAVECmdClasses::ShouldBeExposed(key))
                    continue;
            }
            else if (attrname == "name")
            {
                name = value;
            }
            else if (attrname == "version")
            {
                version = (unsigned char)std::stoi(value);
            }
            else if (attrname == "help")
            {
                help = value;
            }
            else if (attrname == "read_only")
            {
                readOnly = (value == "false" ? false : true);
            }
            else if (attrname == "comment")
            {
                comment = value;
            }
        }

        for (rapidxml::xml_node *subnode = node->first_node(); subnode; subnode = subnode->next_sibling())
        {
            if (subnode->type() != rapidxml::node_element)
                continue;
            else if (std::string("cmd") != subnode->name())
                continue;

            ZWAVECmd cmd;

            cmd.parent = this;
            cmd.Parse(subnode);
            cmd.parent = nullptr;

            if (cmd.IsSet() && cmd.IsNotification())
            {
                cmd.ResetSet(); // let it be only a notification
            }

            commands.insert(cmd);
        }

    }
    catch(const std::exception& ex)
    {
        ZWave::GD::out.printEx(__FILE__, __LINE__, __PRETTY_FUNCTION__, ex.what());
    }
}

void ZWAVECmdClass::BuildMaps()
{
    // first set pointers
    for (auto& cmd : commands)
    {
        cmd.parent = this;

        const ZWAVECmdParam* precisionSizeScaleParam = nullptr;

        bool justBefore = false;

        for (auto& param : cmd.parameters)
        {
            param.parent = &cmd;

            for (auto& cparam : param.parameters)
                cparam.parent = &cmd;

            cmd.paramsNameMap.insert(std::make_pair(param.name, &param));
            cmd.paramsKeyMap.insert(std::make_pair(param.key, &param));

            // identify float/double values
            // they are variant arrays preceded by a parameter that contains a precision and a size field

            if (param.IsFloatDescription())
            {
                precisionSizeScaleParam = &param;
                justBefore = true;
            }
            else if (precisionSizeScaleParam) // the previous param was a 'precision & size & scale' one
            {
                if ((ZWAVECmdParam::Type::VARIANT == param.type || ZWAVEXml::ZWAVECmdParam::Type::ARRAY == param.type || ZWAVECmdParam::Type::DWORD == param.type) && (justBefore || param.IsValue()))
                {
                    param.precisionSizeScaleParam = precisionSizeScaleParam;
                    precisionSizeScaleParam->doubleParam = &param;
                }
                justBefore = false;
                //precisionSizeScaleParam = nullptr; //apparently there can be more than one value that has the formatting using the precision/size parameter
            }
        }
    }

    // then build the maps
    for (auto& cmd : commands)
    {
        cmdNameMap.insert(std::make_pair(cmd.name, &cmd));
        cmdKeyMap.insert(std::make_pair(cmd.key, &cmd));
    }


    for (auto& cmd : commands)
    {
        if (cmd.IsGetSetReport())
        {
            const std::string getSetReportName = cmd.GetBaseName();

            // already added
            if (getSetReportMap.find(getSetReportName) != getSetReportMap.end())
                continue;

            ZWAVECmdGetSetReportCommands getSetReport;

            getSetReport.name = getSetReportName;

            if (cmd.IsSet())
            {
                getSetReport.setCmd = &cmd;

                //if (ZWave::GD::bl->debugLevel >= 6)
                //    ZWave::GD::out.printInfo(std::string("Joining SET: ") + getSetReportName);

                // add report and get if available
                uint8_t getKey = cmd.key + 1;
                uint8_t reportKey = cmd.key + 2;

                // an exception for COMMAND_CLASS_SWITCH_COLOR, I should check all of them for exceptions, apparently they do not stick to the same order of set/get/report for keys!!!!
                //if (0x33 == key)
                //{
                //    getKey = cmd.key - 2;
                //    reportKey = cmd.key - 1;
                //}

                auto cmdit = cmdKeyMap.find(getKey);
                if (cmdit != cmdKeyMap.end() && cmdit->second->GetBaseName() == getSetReportName && cmdit->second->IsGet())
                    getSetReport.getCmd = cmdit->second;
                else
                {
                    getKey = cmd.key - 2;
                    cmdit = cmdKeyMap.find(getKey);
                    if (cmdit != cmdKeyMap.end() && cmdit->second->GetBaseName() == getSetReportName && cmdit->second->IsGet())
                        getSetReport.getCmd = cmdit->second;
                    else if (ZWave::GD::bl->debugLevel >= 7 && !cmd.IsAddRemoveReplaceChangeEnable()) ZWave::GD::out.printInfo(std::string("Issue: Couldn't find a get for joined get/set/report ") + getSetReport.name + " based on the set command");
                }

                cmdit = cmdKeyMap.find(reportKey);
                if (cmdit != cmdKeyMap.end() && cmdit->second->GetBaseName() == getSetReportName && cmdit->second->IsReport())
                    getSetReport.reportCmd = cmdit->second;
                else
                {
                    reportKey = cmd.key - 1;
                    cmdit = cmdKeyMap.find(reportKey);
                    if (cmdit != cmdKeyMap.end() && cmdit->second->GetBaseName() == getSetReportName && cmdit->second->IsReport())
                        getSetReport.reportCmd = cmdit->second;
                    else if (ZWave::GD::bl->debugLevel >= 7 && !cmd.IsAddRemoveReplaceChangeEnable()) ZWave::GD::out.printInfo(std::string("Issue: Couldn't find a report for joined get/set/report ") + getSetReport.name + " based on the set command");
                }
            }
            else if (cmd.IsGet())
            {
                getSetReport.getCmd = &cmd;

                //if (ZWave::GD::bl->debugLevel >= 6)
                //    ZWave::GD::out.printInfo(std::string("Joining GET: ") + getSetReportName);

                // add report and set if available
                uint8_t setKey = cmd.key - 1;
                uint8_t reportKey = cmd.key + 1;

                auto cmdit = cmdKeyMap.find(setKey);
                if (cmdit != cmdKeyMap.end() && cmdit->second->GetBaseName() == getSetReportName && cmdit->second->IsSet())
                    getSetReport.setCmd = cmdit->second;
                else
                {
                    setKey = cmd.key + 1;
                    cmdit = cmdKeyMap.find(setKey);
                    if (cmdit != cmdKeyMap.end() && cmdit->second->GetBaseName() == getSetReportName && cmdit->second->IsSet())
                        getSetReport.setCmd = cmdit->second;
                    else
                    {
                        setKey = cmd.key + 2;
                        cmdit = cmdKeyMap.find(setKey);
                        if (cmdit != cmdKeyMap.end() && cmdit->second->GetBaseName() == getSetReportName && cmdit->second->IsSet())
                            getSetReport.setCmd = cmdit->second;
                        else if (ZWave::GD::bl->debugLevel >= 7 && !cmd.DoesNotExpectSET()) ZWave::GD::out.printInfo(std::string("Issue: Couldn't find a set for joined get/set/report ") + getSetReport.name + " based on the get command");
                    }
                }

                cmdit = cmdKeyMap.find(reportKey);
                if (cmdit != cmdKeyMap.end() && cmdit->second->GetBaseName() == getSetReportName && cmdit->second->IsReport())
                    getSetReport.reportCmd = cmdit->second;
                else
                {
                    reportKey = cmd.key + 2;
                    cmdit = cmdKeyMap.find(reportKey);
                    if (cmdit != cmdKeyMap.end() && cmdit->second->GetBaseName() == getSetReportName && cmdit->second->IsReport())
                        getSetReport.reportCmd = cmdit->second;
                    else if (ZWave::GD::bl->debugLevel >= 7) ZWave::GD::out.printInfo(std::string("Issue: Couldn't find a report for joined get/set/report ") + getSetReport.name + " based on the get command");
                }

            }
            else if (cmd.IsReport())
            {
                getSetReport.reportCmd = &cmd;

                //if (ZWave::GD::bl->debugLevel >= 6)
                //    ZWave::GD::out.printInfo(std::string("Joining REPORT: ") + getSetReportName);

                // add set and get if available
                uint8_t setKey = cmd.key - 2;
                uint8_t getKey = cmd.key - 1;

                auto cmdit = cmdKeyMap.find(setKey);
                if (cmdit != cmdKeyMap.end() && cmdit->second->GetBaseName() == getSetReportName && cmdit->second->IsSet())
                    getSetReport.setCmd = cmdit->second;
                else
                {
                    setKey = cmd.key + 1;
                    cmdit = cmdKeyMap.find(setKey);
                    if (cmdit != cmdKeyMap.end() && cmdit->second->GetBaseName() == getSetReportName && cmdit->second->IsSet())
                        getSetReport.setCmd = cmdit->second;
                    else if (ZWave::GD::bl->debugLevel >= 6 && !cmd.DoesNotExpectSET()) ZWave::GD::out.printInfo(std::string("Issue: Couldn't find a set for joined get/set/report ") + getSetReport.name + " based on the report command");
                }

                cmdit = cmdKeyMap.find(getKey);
                if (cmdit != cmdKeyMap.end() && cmdit->second->GetBaseName() == getSetReportName && cmdit->second->IsGet())
                    getSetReport.getCmd = cmdit->second;
                else
                {
                    getKey = cmd.key - 2;
                    cmdit = cmdKeyMap.find(getKey);
                    if (cmdit != cmdKeyMap.end() && cmdit->second->GetBaseName() == getSetReportName && cmdit->second->IsGet())
                        getSetReport.getCmd = cmdit->second;
                    else if (ZWave::GD::bl->debugLevel >= 6) ZWave::GD::out.printInfo(std::string("Issue: Couldn't find a get for joined get/set/report ") + getSetReport.name + " based on the report command");
                }
            }

            getSetReportMap.insert(std::make_pair(getSetReportName, getSetReport));
        }
    }

    for (auto &getSetReport : getSetReportMap)
    {
        getSetReport.second.JoinParams();
    }
}



void ZWAVECmdClass::Decode(const std::shared_ptr<ZWAVEXml::ZWAVECmdClasses>& theclasses, DecodedPacket& decoded, std::vector<uint8_t>& packet, int& pos) const
{
    decoded.cmdClass = this;

    if (pos >= (int)packet.size())
        return;

    bool found = false;
    for(const auto& cmd : commands)
    {
        if ((cmd.mask && cmd.key == (packet[pos] & cmd.mask)) || (cmd.mask == 0 && cmd.key == packet[pos]))
        {
            if (0 == cmd.mask) // is there is a mask, there is some payload in the cmd byte, too - not many cases, the transport commands have this and also the command class ZIP 6lowpan
                ++pos;

            found = true;

            cmd.Decode(theclasses, decoded, packet, pos);

            break;
        }
    }

    if (!found)
    {
        if(ZWave::GD::bl->debugLevel >= 4)
            ZWave::GD::out.printInfo(std::string("Decode: Unknown command: 0x") + BaseLib::HelperFunctions::getHexString((int)packet[pos]) + " for command class: " + name + ", description: " + help);
    }

}

unsigned int ZWAVECmdClass::NumberOfConfigCommands() const
{
    unsigned int number = 0;

    for(const auto& cmd : commands)
        if (cmd.IsConfigCommand())
            ++number;

    return number;
}


void ZWAVECmdGetSetReportCommands::JoinParams()
{
    if (setCmd)
    {
        for (const auto &param : setCmd->parameters)
        {
            if (param.name == "Res" || param.name.compare(0, 8, "Reserved") == 0)
                continue;

            ZWAVEGetSetReportParam p;
            p.param = &param;
            p.m_hasSet = true;

            paramsNameMap.insert(std::make_pair(param.name, p));
        }
    }

    if (getCmd)
    {
        for (const auto &param : getCmd->parameters)
        {
            if (param.name == "Res" || param.name.compare(0, 8, "Reserved") == 0)
                continue;

            auto paramit = paramsNameMap.find(param.name);

            if (paramit == paramsNameMap.end())
            {
                ZWAVEGetSetReportParam p;
                p.param = &param;
                p.m_hasGet = true;

                paramsNameMap.insert(std::make_pair(param.name, p));
            }
            else
            {
                if (*paramit->second.param != param)
                    ZWave::GD::out.printDebug("Joining parameters do not match: " + param.name + " for command: " + getCmd->name);

                paramit->second.m_hasGet = true;
            }
        }
    }

    if (reportCmd)
    {
        for (const auto &param : reportCmd->parameters)
        {
            auto paramit = paramsNameMap.find(param.name);

            if (paramit == paramsNameMap.end())
            {
                ZWAVEGetSetReportParam p;
                p.param = &param;
                p.m_hasReport = true;

                if (getCmd)
                    p.m_hasGet = true;

                paramsNameMap.insert(std::make_pair(param.name, p));
            }
            else
            {
                if (*paramit->second.param != param)
                    ZWave::GD::out.printDebug("Joining parameters do not match: " + param.name + " for command: " + reportCmd->name);

                // better use the one from report, the description might be better than the one from set or get

                // anyway, first check to be sure
                int cntold = 0;
                if (paramit->second.param)
                {
                    cntold = paramit->second.param->parameters.size();
                    cntold += paramit->second.param->enums.size();
                }

                int cntnew = param.parameters.size();
                cntnew += param.enums.size();

                // even if they have the same count, the report one might be better
                if (cntnew >= cntold)
                    paramit->second.param = &param;

                paramit->second.m_hasReport = true;
                if (getCmd)
                    paramit->second.m_hasGet = true;
            }
        }
    }
}

}



