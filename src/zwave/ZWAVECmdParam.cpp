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

#include "ZWAVECmdParam.h"

#include "ZWAVECmdParamValue.h"
#include "DecodedPacket.h"
#include "ZWAVECmdClasses.h"

#include "../GD.h"

#include <sstream>
#include <iomanip>

namespace ZWAVEXml
{

ZWAVEEnum::ZWAVEEnum()
    : value(0)
{
}

ZWAVEBitparam::ZWAVEBitparam()
    : mask(0)
{
}


ZWAVECmdParam::ZWAVECmdParam()
    : key(0), mask(0xff), shifter(0), cmdMask(0), length(0), lengthLocation(0), lengthLocationMask(0), lengthLocationOffs(0), optionalOffs(0), optionalOffsMask(0),
      sizeChange(0), isLastParam(false), numFixedSizeBytesAfter(0), display(DISPLAY_DECIMAL), type(Type::BYTE), parent(nullptr), precisionSizeScaleParam(nullptr), doubleParam(nullptr)
{
    //ctor
}

ZWAVECmdParam::~ZWAVECmdParam()
{
    //dtor
}


uint8_t ZWAVECmdParam::GetCmdKey() const
{
    if (parent) return parent->key;
    return 0;
}

uint8_t ZWAVECmdParam::GetClsKey() const
{
    if (parent && parent->parent) return parent->parent->key;
    return 0;
}


void ZWAVECmdParam::Parse(rapidxml::xml_node *node)
{
    const std::string nodename = node->name();

    if (nodename == "param") ParseParam(node);
    else ParseVariantGroup(node);
}


bool ZWAVECmdParam::IsPrecisionParam() const
{
    if (0 == name.compare(0, 9, "Precision") || (name.length() > 9 && 0 == name.compare(name.length() - 9, 9, "Precision")))
        return true;

    return false;
}

bool ZWAVECmdParam::IsScaleParam() const
{
    if (0 == name.compare(0, 5, "Scale") || (name.length() > 5 && 0 == name.compare(name.length() - 5, 5, "Scale")))
        return true;

    return false;
}

bool ZWAVECmdParam::IsSizeParam() const
{
    if (0 == name.compare(0, 4, "Size") || (name.length() > 4 && 0 == name.compare(name.length() - 4, 4, "Size")))
        return true;

    return false;
}


bool ZWAVECmdParam::IsPrecisionSizeParam() const
{
    bool hasSize = false;
    bool hasPrecision = false;

    // might be Size, Size1, or Size 1 and so on...
    for (const auto& param : parameters)
    {
        if (param.IsSizeParam()) hasSize = true;
        else if (param.IsPrecisionParam()) hasPrecision = true;
    }

    return hasSize && hasPrecision;
}

bool ZWAVECmdParam::IsPrecisionScaleParam() const
{
    bool hasScale = false;
    bool hasPrecision = false;

    // might be Size, Size1, or Size 1 and so on...
    for (const auto& param : parameters)
    {
        if (param.IsScaleParam()) hasScale = true;
        else if (param.IsPrecisionParam()) hasPrecision = true;
    }

    return hasScale && hasPrecision;
}


bool ZWAVECmdParam::IsValue() const
{
    if (name.length() < 5) return false;

    return 0 == name.compare(name.length() - 5, 5, "Value");
}

ZWAVECmdParam::Type ZWAVECmdParam::GetType(const std::string& name)
{
    if (name == "BYTE") return Type::BYTE;
    else if (name == "WORD") return Type::WORD;
    else if (name == "DWORD") return Type::DWORD;
    else if (name == "BIT_24") return Type::BIT_24;
    else if (name == "CONST") return Type::CONST;
    else if (name == "ENUM") return Type::ENUM;
    else if (name == "MULTI_ARRAY") return Type::MULTI_ARRAY;
    else if (name == "STRUCT_BYTE") return Type::STRUCT_BYTE;
    else if (name == "BITMASK") return Type::BITMASK;
    else if (name == "ARRAY") return Type::ARRAY;
    else if (name == "ENUM_ARRAY") return Type::ENUM_ARRAY;
    else if (name == "VARIANT") return Type::VARIANT;
    else if (name == "MARKER") return Type::MARKER;

    return UNKNOWN;
}

int ZWAVECmdParam::GetTypeStaticSize(ZWAVECmdParam::Type type)
{
    switch (type)
    {
    case Type::WORD:
        return 2;
    case Type::BIT_24:
        return 3;
    case Type::DWORD:
        return 4;

    case Type::ENUM:
    case Type::CONST:
    case Type::MULTI_ARRAY:
    case Type::STRUCT_BYTE:

    case Type::MARKER: // WARNING: MARKER can be bigger, I think, sometimes 2 bytes?
    case Type::BYTE:
        return 1;
    default:
        break;
    }

    return 0;
}

std::string ZWAVECmdParam::GetAttrValue(rapidxml::xml_node *node, const std::string& Name)
{
    for (rapidxml::xml_attribute *attr = node->first_attribute(); attr; attr = attr->next_attribute())
    {
        std::string attrname = attr->name();

        if (attrname == Name) return (Name == "name" || Name == "fieldname" || Name == "flagname") ? FixUnmatchInXmlFile(attr->value()) : attr->value();
    }

    return "";
}


rapidxml::xml_node *ZWAVECmdParam::GetFirstChild(rapidxml::xml_node *parent, const std::string& name)
{
    for (rapidxml::xml_node *subnode = parent->first_node(); subnode; subnode = subnode->next_sibling())
    {
        if (subnode->type() != rapidxml::node_element) continue;

        if (name == subnode->name())
            return subnode;
    }

    return nullptr;
}

void ZWAVECmdParam::ParseDisplayFlag(rapidxml::xml_node *node)
{
    rapidxml::xml_node *valueattr = GetFirstChild(node, "valueattrib");
    if (valueattr)
    {
        if (GetAttrValue(valueattr, "showhex") == "true") display =  DISPLAY_HEX;
        if (GetAttrValue(valueattr, "hasdefines") == "true") display =  DISPLAY_ENUM;
    }
}


void ZWAVECmdParam::ParseEnums(rapidxml::xml_node *node, const char* subNodeName, const char* nameAttr, const char *valAttr)
{
    for (rapidxml::xml_node *subnode = node->first_node(); subnode; subnode = subnode->next_sibling())
    {
        if (subnode->type() != rapidxml::node_element) continue;

        std::string Name = subnode->name();

        if (Name != subNodeName) continue;

        ZWAVEEnum enumPar;

        enumPar.name = GetAttrValue(subnode, nameAttr);
        enumPar.value = std::stoi(GetAttrValue(subnode, valAttr), 0, 16);

        enums.push_back(enumPar);
    }
}

std::string ZWAVECmdParam::FixUnmatchInXmlFile(const std::string& value)
{
    if (value == "Switch Value") return "Value";
    else if (value == "Scale bits 10") return "Scale";
    else if (value == "zero") return "Last";
    else if (value == "Max Age") return "Age";
    else if (value == "AID_RO_CTL") return "AID_RO";
    else if (value == "Master") return "Master Valve";
    else if (value == "More Status Updates") return "Status Updates";
    else if (value == "NodeID") return "Node ID";


    if (parent && parent->parent)
    {
        if (parent->name == "METER_REPORT" && parent->parent->version > 1)
        {
            if (value == "Properties1") return "Properties1REPORT";
            else if (value == "Properties2") return "Properties2REPORT";
        }
        else if (parent->name == "METER_GET" && parent->parent->version > 1)
        {
            if (value == "Properties1") return "Properties1GET";
        }
        else if (parent->name == "ASSOCIATION_GROUP_INFO_REPORT" && value == "Properties1") return "Properties1REPORT";
        else if (parent->name == "ASSOCIATION_GROUP_INFO_GET" && value == "Properties1") return "Properties1GET";
        else if (parent->name == "HUMIDITY_CONTROL_SETPOINT_SCALE_SUPPORTED_REPORT" && value == "Properties1") return "Properties1REPORT";
        else if (parent->name == "HUMIDITY_CONTROL_SETPOINT_SCALE_SUPPORTED_GET" && value == "Properties1") return "Properties1GET";
        else if (parent->name == "SENSOR_TRIGGER_LEVEL_REPORT" && value == "Properties1") return "Properties1REPORT";
        else if (parent->name == "SENSOR_TRIGGER_LEVEL_SET" && value == "Properties1") return "Properties1SET";
    }

    return value;
}


bool operator==(const ZWAVECmdParam& lhs, const ZWAVECmdParam& rhs)
{
    // special cases
    if (lhs.name == "Balance Type" && rhs.name == "Balance Type") return true;
    else if (lhs.name == "Properties1" && rhs.name == "Properties1" && lhs.parent && rhs.parent)
    {
        if ((lhs.parent->name == "IRRIGATION_VALVE_INFO_REPORT" || lhs.parent->name == "IRRIGATION_VALVE_INFO_SET" || lhs.parent->name == "IRRIGATION_VALVE_INFO_GET") && (rhs.parent->name == "IRRIGATION_VALVE_INFO_REPORT" || rhs.parent->name == "IRRIGATION_VALVE_INFO_SET" || rhs.parent->name == "IRRIGATION_VALVE_INFO_GET")) return true;
        else if ((lhs.parent->name == "COMMAND_SCHEDULE_REPORT" || lhs.parent->name == "COMMAND_SCHEDULE_SET" || lhs.parent->name == "COMMAND_SCHEDULE_GET") && (rhs.parent->name == "COMMAND_SCHEDULE_REPORT" || rhs.parent->name == "COMMAND_SCHEDULE_SET" || rhs.parent->name == "COMMAND_SCHEDULE_GET")) return true;
    }
    else if (lhs.name == "Duration" && rhs.name == "Duration" && lhs.parent && rhs.parent)
    {
        if ((lhs.parent->name == "SWITCH_BINARY_REPORT" && rhs.parent->name == "SWITCH_BINARY_SET") || (rhs.parent->name == "SWITCH_BINARY_REPORT" && lhs.parent->name == "SWITCH_BINARY_SET")) return true;
    }
    // ********************************************************************************

    if ((lhs.name == "Res" || rhs.name == "Res" || lhs.name.compare(0, 8, "Reserved") == 0 || rhs.name.compare(0, 8, "Reserved") == 0 || lhs.name.compare(0, 7, "Default") == 0 || rhs.name.compare(0, 7, "Default") == 0)
            && (lhs.mask >> lhs.shifter) == (rhs.mask >> rhs.shifter) /*&& lhs.shifter == rhs.shifter && lhs.type == rhs.type && lhs.enums == rhs.enums && lhs.parameters == rhs.parameters*/)
        return true; // match "Res" name with any name

    bool hasDefault = false;
    bool match = false;
    if (lhs.parameters.size() == rhs.parameters.size() + 1 || rhs.parameters.size() == lhs.parameters.size() + 1) // difference in one parameter more?
    {
        if (lhs.parameters.size() == rhs.parameters.size() + 1)
        {
            if (lhs.parameters.back().name == "Default" || lhs.parameters.back().name == "Reserved") hasDefault = true;


            if (hasDefault)
            {
                match = true;
                int i = 0;
                for (const auto& param : rhs.parameters)
                {
                    if (param.name != lhs.parameters[i].name || param.type != lhs.parameters[i].type || param.parameters != lhs.parameters[i].parameters || param.enums != lhs.parameters[i].enums || param.shifter != lhs.parameters[i].shifter)  // relaxed comparison
                    {
                        match = false;
                        break;
                    }
                    ++i;
                }
            }
        }
        else
        {
            if (rhs.parameters.back().name == "Default" || rhs.parameters.back().name == "Reserved") hasDefault = true;


            if (hasDefault)
            {
                match = true;
                int i = 0;
                for (const auto& param : lhs.parameters)
                {
                    if (param.name != rhs.parameters[i].name || param.type != rhs.parameters[i].type || param.parameters != rhs.parameters[i].parameters || param.enums != rhs.parameters[i].enums || param.shifter != rhs.parameters[i].shifter) // relaxed comparison
                    {
                        match = false;
                        break;
                    }
                    ++i;
                }
            }
        }
    }

    return lhs.name == rhs.name && lhs.mask == rhs.mask && lhs.shifter == rhs.shifter && lhs.type == rhs.type && lhs.enums == rhs.enums &&
           (lhs.parameters == rhs.parameters || (hasDefault && match));
}


void ZWAVECmdParam::ParseParam(rapidxml::xml_node *node)
{
    mask = 0xFF;
    lengthLocation = 255;
    lengthLocationMask = 0;
    length = 0;

    bool showHex = false;
    bool hasDefines = false;

    for (rapidxml::xml_attribute *attr = node->first_attribute(); attr; attr = attr->next_attribute())
    {
        const std::string attrname = attr->name();
        const std::string value = attr->value();

        if (attrname == "name")
        {
            name = FixUnmatchInXmlFile(value);
        }
        else if (attrname == "type")
        {
            type = GetType(value);
        }
        else if (attrname == "key")
        {
            key = (uint8_t)std::stoi(value, 0, 16);
        }
        else if (attrname == "cmd_mask")
        {
            cmdMask = (uint8_t)std::stoi(value, 0, 16);
        }
        else if (attrname == "optionaloffs")
        {
            optionalOffs = (uint8_t)std::stoi(value, 0, 16);
        }
        else if (attrname == "optionalmask")
        {
            optionalOffsMask = (uint8_t)std::stoi(value, 0, 16);
        }
        else if ((attrname == "showhex" && value == "true") || attrname == "encaptype")
        {
            showHex = true;
            if (attrname == "encaptype") encaptype = value;
        }
        else if (attrname == "hasdefines" && value == "true")
        {
            hasDefines = true;
        }
    }

    if (showHex || hasDefines) display =  DISPLAY_HEX;
    else display = DISPLAY_DECIMAL;

    switch (type)
    {
    case Type::MARKER:
        ParseEnums(node, "const", "flagname", "flagmask");
        length = enums.size();
        break;

    case Type::WORD:
        length = 2;
        ParseDisplayFlag(node);
        break;

    case Type::BIT_24:
        length = 3;
        ParseDisplayFlag(node);
        break;

    case Type::DWORD:
        length = 4;
        ParseDisplayFlag(node);
        break;

    case Type::BYTE:
        length = 1;
        ParseDisplayFlag(node);
        ParseEnums(node, "bitflag", "flagname", "flagmask");
        break;

    case Type::CONST:
        length = 1;
        display = DISPLAY_ENUM_EXCLUSIVE;
        ParseEnums(node, "const", "flagname", "flagmask");
        break;

    case Type::ENUM:
        length = 1;
        display = DISPLAY_ENUM;
        ParseEnums(node, "enum", "name", "key");
        break;

    case Type::ARRAY:
    {
        rapidxml::xml_node *attr = GetFirstChild(node, "arrayattrib");
        if (attr)
        {
            if (GetAttrValue(attr, "is_ascii") == "true") display =  DISPLAY_ASCII;
            else if (GetAttrValue(attr, "showhex") == "true") display =  DISPLAY_HEX;
            else display = DISPLAY_DECIMAL;

            const std::string lenval = GetAttrValue(attr, "len"); // the length seems specified each time for arrays
            if (!lenval.empty()) length = std::stoi(lenval);
        }

        attr = GetFirstChild(node, "arraylen");
        if (attr)
        {
            lengthLocation = std::stoi(GetAttrValue(attr, "paramoffs"));
            lengthLocationMask = std::stoi(GetAttrValue(attr, "lenmask"), 0, 16);
        }
    }
    break;

    case Type::BITMASK:
        display = DISPLAY_STRUCT;
        {
            rapidxml::xml_node *attr = GetFirstChild(node, "bitmask");
            if (attr)
            {
                std::string lenval = GetAttrValue(attr, "len");
                if (!lenval.empty()) length = std::stoi(lenval);

                lengthLocation = std::stoi(GetAttrValue(attr, "paramoffs"));
                lengthLocationMask = std::stoi(GetAttrValue(attr, "lenmask"), 0, 16);

                lenval = GetAttrValue(attr, "lenoffs");
                if (!lenval.empty()) lengthLocationOffs = std::stoi(lenval);

                if (255 == lengthLocation && 0 == length)
                {
                    length = std::stoi(GetAttrValue(attr, "key"));
                }
            }

            for (rapidxml::xml_node *subnode = node->first_node(); subnode; subnode = subnode->next_sibling())
            {
                if (subnode->type() != rapidxml::node_element) continue;

                const std::string Name = subnode->name();

                if (std::string("bitflag") != Name) continue;

                AddBitParam(subnode);
            }
        }
        break;

    case Type::STRUCT_BYTE:
        length = 1;
        display = DISPLAY_STRUCT;

        for (rapidxml::xml_node *subnode = node->first_node(); subnode; subnode = subnode->next_sibling())
        {
            if (subnode->type() != rapidxml::node_element) continue;

            const std::string Name = subnode->name();

            if (std::string("bitfield") != Name && std::string("bitflag") != Name && std::string("fieldenum") != Name) continue;

            AddBitParam(subnode);
        }
        break;



    case Type::ENUM_ARRAY:
        length = 255;
        display = DISPLAY_ENUM;
        ParseEnums(node, "enum", "name", "key");
        break;

    case Type::MULTI_ARRAY:
        length = 1;
        for (rapidxml::xml_node *subnode = node->first_node(); subnode; subnode = subnode->next_sibling())
        {
            if (subnode->type() != rapidxml::node_element) continue;

            const std::string Name = subnode->name();

            if (std::string("multi_array") != Name) continue;

            rapidxml::xml_node *paramdesc = GetFirstChild(subnode, "paramdescloc");
            if (paramdesc)
            {
                lengthLocation =  0;
                std::string value = GetAttrValue(paramdesc, "param");
                if (!value.empty()) lengthLocation = std::stoi(value);
            }
            else AddBitParam(subnode);
        }
        break;

    case Type::VARIANT:
        length = 255;
        lengthLocation = 255;
        {
            if (encaptype == "CMD_CLASS_REF" || name == "Z-Wave command" || name.find("Command Class") != std::string::npos)
                display = DISPLAY_CMD;

            rapidxml::xml_node *variant = GetFirstChild(node, "variant");
            if (variant)
            {
                std::string value = GetAttrValue(variant, "paramoffs");
                if (!value.empty()) lengthLocation = std::stoi(value);

                lengthLocationMask = std::stoi(GetAttrValue(variant, "sizemask"), 0, 16);

                value = GetAttrValue(variant, "sizeoffs");
                if (!value.empty()) lengthLocationOffs = std::stoi(value);

                const std::string sc = GetAttrValue(variant, "sizechange");
                if (sc.empty()) sizeChange = 0;
                else sizeChange = std::stoi(sc);


                if (DISPLAY_CMD != display)
                {
                    if (GetAttrValue(variant, "is_ascii") == "true")
                        display = DISPLAY_ASCII;
                    else if (GetAttrValue(variant, "showhex") == "true")
                        display = DISPLAY_HEX;
                }
            }
        }
        break;

    case Type::UNKNOWN:
    default:
        ZWave::GD::out.printDebug("Param parse: Unknown Type");
        break;
    }


}


void ZWAVECmdParam::AddBitParam(rapidxml::xml_node *node)
{
    ZWAVECmdParam bitParam;

    bitParam.display = DISPLAY_HEX;

    const std::string nodename = node->name();

    std::string v = GetAttrValue(node, "key");
    if (!v.empty()) bitParam.key = std::stoi(v, 0, 16);

    if (nodename == "bitfield")
    {
        bitParam.name = GetAttrValue(node, "fieldname");
        bitParam.mask = std::stoi(GetAttrValue(node, "fieldmask"), 0, 16);
        v = GetAttrValue(node, "shifter");
        if (!v.empty()) bitParam.shifter = std::stoi(v, 0, 10);
    }
    else if (nodename == "bitflag")
    {
        bitParam.name = GetAttrValue(node, "flagname");
        bitParam.mask = std::stoi(GetAttrValue(node, "flagmask"), 0, 16);
        bitParam.display = DISPLAY_FLAG;
    }
    else if (nodename == "fieldenum")
    {
        bitParam.name = GetAttrValue(node, "fieldname");
        const std::string strmask = GetAttrValue(node, "fieldmask");
        if (strmask.empty()) return;

        bitParam.mask = std::stoi(strmask, 0, 16);

        const std::string strshifter = GetAttrValue(node, "shifter");
        if (!strshifter.empty()) bitParam.shifter = std::stoi(strshifter, 0, 10);
        bitParam.display = DISPLAY_ENUM;

        int i = 0;
        for (rapidxml::xml_node *subnode = node->first_node(); subnode; subnode = subnode->next_sibling())
        {
            if (subnode->type() != rapidxml::node_element) continue;

            const std::string subnodename = subnode->name();

            if (subnodename != "fieldenum") continue;

            ZWAVEEnum enumPar;

            enumPar.name = GetAttrValue(subnode, "value");
            enumPar.value = i;

            bitParam.enums.push_back(enumPar);
            ++i;
        }
    }
    else return;

    parameters.push_back(bitParam);
}


void ZWAVECmdParam::ParseVariantGroup(rapidxml::xml_node *node)
{
    display = DISPLAY_STRUCT;
    lengthLocation = 255; // if length_location is set, it identifies a parameter from parent!!!!
    lengthLocationOffs = 0;
    length = 0;

    type = Type::VARIANT_GROUP;

    for (rapidxml::xml_attribute *attr = node->first_attribute(); attr; attr = attr->next_attribute())
    {
        std::string attrname = attr->name();
        std::string value = attr->value();

        if (attrname == "name")
        {
            name = value;
        }
        else if (attrname == "paramOffs")
        {
            lengthLocation = (uint8_t)std::stoi(value, 0, 16);
        }
        else if (attrname == "sizemask")
        {
            lengthLocationMask = (uint8_t)std::stoi(value, 0, 16);
        }
        else if (attrname == "sizeoffs")
        {
            lengthLocationOffs = (uint8_t)std::stoi(value, 0, 16);
        }
        else if (attrname == "key")
        {
            key = (uint8_t)std::stoi(value, 0, 16);
        }
    }

    bool variableLength = false;
    for (rapidxml::xml_node *subnode = node->first_node(); subnode; subnode = subnode->next_sibling())
    {
        if (subnode->type() != rapidxml::node_element) continue;

        std::string Name = subnode->name();

        if (Name != "param" && Name != "variant_group") continue;

        ZWAVECmdParam param;
        param.parent = parent;
        param.Parse(subnode);
        param.parent = nullptr;

        if (param.length && param.length < 255 && !variableLength) length += param.length;
        else
        {
            length = 0;
            variableLength = true;
        }

        parameters.emplace_back(param);
    }

    // now display some info, to check things out
/*
    if (0 == length)
    {
        const bool hasVariantGroupElementSizeComputableFromStructData = HasVariantGroupElementSizeComputableFromStructData();
        const bool hasVariantGroupElementFixedSizeComputableFromPacketData = HasVariantGroupElementFixedSizeComputableFromPacketData();

        if (hasVariantGroupElementSizeComputableFromStructData && !hasVariantGroupElementFixedSizeComputableFromPacketData)
        {
            ZWave::GD::out.printDebug("Parse variant group: " + parent->name + "." + name + ": case 1, possible variable length, element data is enough to compute size");
        }
        else if (!hasVariantGroupElementSizeComputableFromStructData && hasVariantGroupElementFixedSizeComputableFromPacketData)
        {
            ZWave::GD::out.printDebug("Parse variant group: " + parent->name + "." + name + ": case 2, fixed length, needs packet to compute size");
        }
        else
        {
            ZWave::GD::out.printDebug("Parse variant group: " + parent->name + "." + name + ": case 3, possible variable length");

        }
    }
*/
}

void ZWAVECmdParam::Decode(const std::shared_ptr<ZWAVEXml::ZWAVECmdClasses>& theclasses, DecodedPacket& decoded, std::vector<uint8_t>& packet, int& pos, int startPos, int counter, const ZWAVECmdParam* vg) const
{
    int len = (int)packet.size();

    if (pos >= len) return;

    if (cmdMask) packet[pos] &= cmdMask; // at this point the command was identified, hopefully, so clear its bits to remain with the payload

    int goBack = 0;

    //ZWave::GD::out.printDebug("Param decode, decoding: " + name);

    // check if it's an optional parameter and marked as missing
    if (optionalOffs && optionalOffsMask)
    {
        int optindex = pos - 2 - optionalOffs;
        if (optindex < 2) return;

        if (packet[optindex] & optionalOffsMask)
            return;
    }

    ZWAVECmdParamValue param;
    param.info = this;

    param.pos = pos;
    param.counter = counter;
    param.vg = vg;

    switch(type)
    {
    // ***************************************************************************************************
    // FIXED LENGTH, they pose no problems
    // ***************************************************************************************************

    case Type::BYTE:
    case Type::CONST:
    case Type::ENUM:
    {
        if (pos + length > len) return;

        param.Value.byteVal = packet[pos++];
        param.endpos = pos;
        decoded.parameters.push_back(param);
    }
    break;

    case Type::WORD:
    {
        if (pos + length > len) return;

        param.Value.intVal = packet[pos++] << 8;
        param.Value.intVal += packet[pos++];
        param.endpos = pos;
        decoded.parameters.push_back(param);
    }
    break;

    case Type::DWORD:
    {
        if (pos + length > len) return;

        param.Value.uIntVal = packet[pos++] << 24;
        param.Value.uIntVal += packet[pos++] << 16;
        param.Value.uIntVal += packet[pos++] << 8;
        param.Value.uIntVal += packet[pos++];
        param.endpos = pos;
        decoded.parameters.push_back(param);
    }
    break;

    case Type::BIT_24:
    {
        if (pos + length > len) return;

        param.Value.intVal = packet[pos++] << 16;
        param.Value.intVal += packet[pos++] << 8;
        param.Value.intVal += packet[pos++];
        param.endpos = pos;
        decoded.parameters.push_back(param);
    }
    break;

    case Type::STRUCT_BYTE: // just a byte but has meanings: contains bit fields, and/or bit flags, and or field 'enums'
    {
        param.Value.byteVal = (packet[pos++] & mask) >> shifter;
        param.endpos = pos;
        decoded.parameters.push_back(param);
    }
    break;

    // this is not so ugly, it's just one byte
    // looking back is done to decide which ones of the bitparams is actually used to decode it

    case Type::MULTI_ARRAY:
    {
        goBack = decoded.GetOffset(this, vg, pos);
        if (goBack < int(startPos) || goBack >= int(packet.size())) goBack = pos - 1;
        if (goBack < int(startPos)) goBack = pos;

        param.Value.byteVal = packet[goBack];
        param.maskVal = packet[pos++];

        param.endpos = pos;
        decoded.parameters.push_back(param);
    }
    break;

    // ***************************************************************************************************
    // different lengths, but fixed in the xml config file, again, no problems
    // ***************************************************************************************************

    case Type::MARKER:
        // check if the actual marker matches and display a warning if not
        pos += length;
        break;

    case Type::ARRAY:
    {
        param.vec.reserve(length);

        for (int i = 0; i < length; ++i)
        {
            if (pos >= len) break;

            param.vec.push_back(packet[pos++]);
        }

        param.endpos = pos;
        decoded.parameters.push_back(param);
    }
    break;

    // ***************************************************************************************************
    // goes until the end of the packet, one single case in the xml file, it's just like ENUM but with several bytes
    // ***************************************************************************************************

    case Type::ENUM_ARRAY:
    {
        int arraylen = len - pos;

        param.vec.reserve(arraylen);
        for (int i = 0; i < arraylen; ++i)
        {
            if (pos >= len) break;

            param.vec.push_back(packet[pos++]);
        }
        param.endpos = pos;
        decoded.parameters.push_back(param);
    }
    break;

    //***************************************************************************************************

    case Type::BITMASK: // looks like an array of bytes - each bit means something - or STRUCT_BYTEs - just it has only 'bit flags' inside
    {
        int lngth = 0;
        // when length location is 255, then either is up until the end of the packet, or it has specified a fixed length (typically is 1)
        if (255 == lengthLocation)
        {
            if (0 == length)
                lngth = len - pos; // all data until the end of the packet
            else
                lngth = length; // specified fixed length
        }
        else
        {
            goBack = decoded.GetOffset(this, vg, pos);

            if (goBack < int(startPos) || goBack >= int(packet.size())) goBack = pos - 1;
            if (goBack < int(startPos)) goBack = pos;

            lngth = (packet[goBack] & lengthLocationMask) >> lengthLocationOffs;
        }

        if (lngth > 32) lngth = 32; // this is the max size allowed

        param.vec.reserve(lngth);

        for (int i = 0; i < lngth; ++i)
        {
            if (pos >= len) break;

            param.vec.push_back(packet[pos++]);
        }

        param.endpos = pos;
        decoded.parameters.push_back(param);
    }
    break;

    //***************************************************************************************************
    // Now the ugly cases
    //***************************************************************************************************

    // this is the nastiest one
    // it's an array of structures
    // that is not very bad by itself, but they might have different lengths!
    // for example, they might have variants inside or other values that do not have a fixed length!

    // the easiest case is when the structure size is fixed - can be calculated when the command definition is parsed
    // if not, there are variable length parameters inside

    // there are three cases:

    // 1. the variable length parameter(s) have the length specified in the structure itself - this is a case where each element of the structures array can have a different length
    // it's complicated but the good thing is that the structure size can be computed from 'local' data by parsing it, if there are no parameters of the next type

    // 2. the variable length parameter(s) have the length specified in some parameter outside the variant group - the elements of the structures array are of a fixed length
    // if no parameters of the first type exists

    // 3. since there can be several members in a structure, a combination of 1 and 2 is possible
    // that's the most complex type, structure elements have variable lengths and one must look both inside the structure and outside to find its length

    // probably should handle things in general to be sure

    // for now I checked and the case 3 is not met anywhere
    // case 1 is met in COMMAND_SCHEDULE.vg1 (the one that actually created troubles which made me look into how params are referenced)
    // case 2 is met in CENTRAL_SCENE_SUPPORTED_REPORT.vg1
    // there are only a few more classes in cases 1 and 2

    case Type::VARIANT_GROUP:
    {
        uint8_t vgCount = 0;

        if (lengthLocation < 255 /*&& lengthLocationMask*/)
        {
            goBack = decoded.GetOffset(this, vg, pos);
            if (goBack < int(startPos) || goBack >= int(packet.size())) goBack = pos - 1;
            if (goBack < int(startPos)) goBack = pos;

            vgCount = (packet[goBack] & lengthLocationMask) >> lengthLocationOffs;
        }
        else
        {
            vgCount = len - pos; // WRONG but a maximum possible length, so it works
            if (length && length < 255) vgCount /= length; // might have the length specified - in case it's a fixed length - in which case vgLen should be correct
        }

        for (int i = 0; i < vgCount; ++i)
        {
            for (auto &prm : parameters)
                prm.Decode(theclasses, decoded, packet, pos, startPos, counter, this);

            if (pos >= len) break;

            ++counter;
        }
    }
    break;

    // the variant is an array of variable length (as opposed to ARRAY, which has a fixed length specified in the command definition)
    // it might have the length specified in a field that occurs before it - the key for that field is specified, otherwise it's 255
    // might go on until the end of the packet
    // or might be ended by a marker

    case Type::VARIANT:
    {
        if (name == "Z-Wave command")
        {
            // special handling, it's a command!!!!
            // As far as I know, this is the case only for COMMAND_CLASS_ZIP : COMMAND_ZIP_PACKET

            // might be also the case for command packing commands like multicmd

            param.decodedPacket = new DecodedPacket(ZWAVEXml::ZWAVECmdClasses::Decode(theclasses, packet, pos));
        }
        else if (lengthLocation < 255)
        {
            goBack = decoded.GetOffset(this, vg, pos);

            if (goBack < int(startPos) || goBack >= int(packet.size())) goBack = pos - 1;

            if (goBack < int(startPos)) goBack = pos;

            int lngth = (packet[goBack] & lengthLocationMask) >> lengthLocationOffs;

            lngth += sizeChange;

            for (int i = 0; i < lngth && pos < len; ++i)
                param.vec.push_back(packet[pos++]);
        }
        else
        {
            // a 255 length variant can go up to the end of the packet,
            // the whole portion of the packet before a fixed length given by the following params,
            // or a marker, if it's followed by a marker in command definition

            const int lngth = len - pos - (marker.size() == 0 ? numFixedSizeBytesAfter : 0);

            for (int i = 0; i < lngth; ++i)
            {
                int markerPos = 0;
                bool markerMatched = (marker.size() ? true : false);
                for (auto markerVal : marker)
                {
                    if (pos + markerPos >= len) break;

                    if (packet[pos + markerPos] != markerVal)
                    {
                        markerMatched = false;
                        break;
                    }
                    ++markerPos;
                }

                if (markerMatched || pos >= len) break;

                param.vec.push_back(packet[pos++]);
            }
        }

        param.endpos = pos;
        decoded.parameters.push_back(param);
    }
    break;

    case Type::UNKNOWN:
    default:
        ZWave::GD::out.printDebug("Param decode: Unknown Type");
        break;
    }
}


}


