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

#include "ZWAVECmd.h"

#include "DecodedPacket.h"


namespace ZWAVEXml
{

ZWAVECmd::ZWAVECmd()
    : key(0), mask(0), parent(nullptr), m_isGet(false), m_isSet(false), m_isReport(false), m_isConfig(false)
{
    //ctor
}

ZWAVECmd::~ZWAVECmd()
{
    //dtor
}


bool ZWAVECmd::CheckValueEndsWith(const std::string& value, const std::string& term)
{
    const std::string::size_type pos = value.rfind(term);

    if (std::string::npos != pos && value.length() - term.length() == pos)
        return true;

    return false;
}


void ZWAVECmd::Parse(rapidxml::xml_node *node)
{
    for (rapidxml::xml_attribute *attr = node->first_attribute(); attr; attr = attr->next_attribute())
    {
        std::string attrname = attr->name();
        std::string value = attr->value();

        if (attrname == "key")
        {
            key = (uint8_t)std::stoi(value, 0, 16);
        }
        else if (attrname == "name")
        {
            name = value;

            // fix bad naming for commands
            if (name == "SENSOR_MULTILEVEL_SUPPORTED_GET_SCALE")
                name = "SENSOR_MULTILEVEL_SUPPORTED_SCALE_GET";

            m_isGet = false;
            m_isSet = false;
            m_isReport = false;


            if (CheckValueEndsWith(value, "_GET") || name.find("_GET_") != std::string::npos || value == "MULTI_CHANNEL_END_POINT_FIND") // there is an exception!
            {
                m_isGet = true;
            }
            else
            {
                if ((CheckValueEndsWith(value, "_SET") && value != "DEFAULT_SET" && value != "CHIMNEY_FAN_DEFAULT_SET")) // two exceptions, those are resets
                    m_isSet = true;

                if (!m_isSet)
                {
                    if (IsAddRemoveReplaceChangeEnable())
                        m_isSet = true;
                }

                if (!m_isSet)
                {
                    if (CheckValueEndsWith(value, "_REPORT"))
                        m_isReport = true;

                    if (!m_isReport)
                    {
                        if (CheckValueEndsWith(value, "_STATUS"))
                            m_isReport = true;

                        if (!m_isReport)
                        {
                            if (CheckValueEndsWith(value, "_COMPLETE"))
                                m_isReport = true;
                        }
                    }
                }
            }

            const std::string baseName = GetBaseName();
            m_isConfig = (value.find("CONFIG") != std::string::npos || value.find("CAPABILITIES") != std::string::npos || baseName == "WAKE_UP_INTERVAL" || baseName == "CENTRAL_SCENE_SUPPORTED" || CheckValueEndsWith(baseName, "CONF"));
            //m_isConfig = false;
        }
        else if (attrname == "help")
        {
            help = value;
        }
        else if (attrname == "comment")
        {
            comment = value;
        }
        else if (attrname == "cmd_mask")
        {
            mask = (uint8_t)std::stoi(value, 0, 16);
        }
    }

    for (rapidxml::xml_node *subnode = node->first_node(); subnode; subnode = subnode->next_sibling())
    {
        if (subnode->type() != rapidxml::node_element) continue;

        std::string nameSub = subnode->name();

        if (nameSub != "param" && nameSub != "variant_group") continue;

        ZWAVECmdParam param;
        param.parent = this;
        param.Parse(subnode);
        param.parent = nullptr;

        if (ZWAVECmdParam::Type::VARIANT == param.type && 255 == param.lengthLocation)
        {
            bool markerFound = false;
            for (rapidxml::xml_node *s = subnode->next_sibling(); s; s = s->next_sibling())
            {
                if (s->type() != rapidxml::node_element) continue;

                std::string strType = param.GetAttrValue(s, "type");

                ZWAVECmdParam::Type type = ZWAVECmdParam::GetType(strType);
                param.numFixedSizeBytesAfter += ZWAVECmdParam::GetTypeStaticSize(type);

                if (!markerFound && ZWAVECmdParam::Type::MARKER == type)
                {
                    for (rapidxml::xml_node *m = s->first_node(); m; m = m->next_sibling())
                    {
                        if (m->type() != rapidxml::node_element) continue;

                        std::string val = param.GetAttrValue(m, "flagmask");

                        if (!val.empty())
                            param.marker.push_back(std::stoi(val, 0, 16));
                    }
                    markerFound = true;
                }
            }
        }

        parameters.emplace_back(param);
    }

    if (!parameters.empty()) parameters.back().isLastParam = true;
}


void ZWAVECmd::Decode(const std::shared_ptr<ZWAVEXml::ZWAVECmdClasses>& theclasses, DecodedPacket& decoded, std::vector<uint8_t>& packet, int& pos) const
{
    decoded.cmd = this;

    if (pos >= (int)packet.size()) return;

    const int startPos = pos;

    for (auto& param : parameters)
        param.Decode(theclasses, decoded, packet, pos, startPos);
}

std::string ZWAVECmd::GetBaseName() const
{
    std::string::size_type pos;

    if (m_isGet)
    {
        pos = name.rfind("_GET");
        if (std::string::npos != pos && name.length() - 4 == pos)
            return name.substr(0, pos);

        pos = name.find("_GET_");
        if (std::string::npos != pos)
        {
            std::string res = name.substr(0, pos);

            res += name.substr(pos + 4);

            return res;
        }
    }
    else if (m_isSet)
    {
        pos = name.rfind("_SET");
        if (std::string::npos != pos && name.length() - 4 == pos)
            return name.substr(0, pos);
    }
    else if (m_isReport)
    {
        pos = name.rfind("_REPORT");
        if (std::string::npos != pos && name.length() - 7 == pos)
            return name.substr(0, pos);
    }

    return name;
}



}
