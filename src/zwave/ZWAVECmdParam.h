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

#ifndef ZWAVECMDPARAM_H
#define ZWAVECMDPARAM_H

#include <cstdint>

#include <homegear-base/Encoding/RapidXml/rapidxml.h>

#include <string>
#include <vector>
#include <memory>

class DecodedPacket;

namespace ZWAVEXml
{


class ZWAVECmdClasses;
class ZWAVECmd;


class ZWAVEEnum
{
public:
    ZWAVEEnum();

    std::string name;
    int value;
};

inline bool operator==(const ZWAVEEnum& lhs, const ZWAVEEnum& rhs)
{
    return lhs.name == rhs.name && lhs.value == rhs.value;
}

inline bool operator!=(const ZWAVEEnum& lhs, const ZWAVEEnum& rhs)
{
    return !(lhs == rhs);
}


class ZWAVEBitparam
{
public:
    ZWAVEBitparam();

    std::string name;
    int mask;

    std::vector<ZWAVEEnum> enums;
};

inline bool operator==(const ZWAVEBitparam& lhs, const ZWAVEBitparam& rhs)
{
    if ((lhs.name == "Res" || rhs.name == "Res" || lhs.name.compare(0, 8, "Reserved") == 0 || rhs.name.compare(0, 8, "Reserved") == 0)
            && lhs.mask == rhs.mask && lhs.enums == rhs.enums)
        return true;

    return lhs.name == rhs.name && lhs.mask == rhs.mask && lhs.enums == rhs.enums;
}


inline bool operator!=(const ZWAVEBitparam& lhs, const ZWAVEBitparam& rhs)
{
    return !(lhs == rhs);
}


class ZWAVECmdParam
{
public:
    ZWAVECmdParam();
    virtual ~ZWAVECmdParam();


    uint8_t key;
    uint8_t mask;
    uint8_t shifter;

    uint8_t cmdMask;

    uint8_t length;
    uint8_t lengthLocation;
    uint8_t lengthLocationMask;
    uint8_t lengthLocationOffs;

    uint8_t optionalOffs;
    uint8_t optionalOffsMask;

    int sizeChange;

    bool isLastParam;

    // the following two are only for variants that have lenghtLocation = 255
    int numFixedSizeBytesAfter;
    std::vector<uint8_t> marker;

    std::string name;
    std::string comment;

    std::string encaptype;

    enum
    {
        DISPLAY_DECIMAL,
        DISPLAY_HEX,
        DISPLAY_ASCII,
        DISPLAY_BITMASK,
        DISPLAY_ENUM,
        DISPLAY_ENUM_EXCLUSIVE,
        DISPLAY_FLAG,
        DISPLAY_STRUCT,
        DISPLAY_CMD
    } display;

    typedef enum
    {
        BYTE,
        WORD,
        DWORD,
        BIT_24,
        ARRAY,
        BITMASK,
        STRUCT_BYTE,
        ENUM,
        ENUM_ARRAY,
        MULTI_ARRAY,
        CONST,
        VARIANT,
        MARKER,
        VARIANT_GROUP,
        UNKNOWN
    } Type;

    Type type;

    mutable const ZWAVECmd* parent;
    mutable const ZWAVECmdParam* precisionSizeScaleParam; // parameters that have this non null are float/double types set in variant array
    mutable const ZWAVECmdParam* doubleParam;


    std::vector<ZWAVEEnum> enums;

    std::vector<ZWAVECmdParam> parameters;

    void Parse(rapidxml::xml_node *node);

    static Type GetType(const std::string& name);
    static int GetTypeStaticSize(ZWAVECmdParam::Type type);
    int GetTypeStaticSize() const { return GetTypeStaticSize(type); };
    std::string GetAttrValue(rapidxml::xml_node *node, const std::string& name);


    bool IsFloatDescription() const { return IsPrecisionSizeParam() || IsPrecisionScaleParam(); }
    bool IsValue() const;

    bool HasSubparams() const
    {
        if (ZWAVEXml::ZWAVECmdParam::Type::STRUCT_BYTE == type && parameters.size()) return true;

        return false;
    }

    uint8_t GetCmdKey() const;
    uint8_t GetClsKey() const;

    bool operator<(const ZWAVECmdParam &rhs) const
    {
        return name < rhs.name;
    }

    bool IsNodeEncapsulationType() const { return encaptype == "NODE_ID" || encaptype == "NODE_NUMBER"; }
    bool IsGroupID() const { return name == "Group" || name == "Grouping Identifier"; }

    bool CanHaveVariableLength() const { return Type::VARIANT == type || Type::VARIANT_GROUP == type || Type::ARRAY == type; }

    void Decode(const std::shared_ptr<ZWAVEXml::ZWAVECmdClasses>& theclasses, DecodedPacket& decoded, std::vector<uint8_t>& packet, int& pos, int startPos = 2, int counter = 0, const ZWAVECmdParam* vg = nullptr) const;

    bool HasVariantGroupElementFixedSize() const
    {
        if (type != Type::VARIANT_GROUP) return false;

        return length > 0 && length < 255;
    }

    bool HasVariantGroupElementSizeComputableFromStructData() const
    {
        if (type != Type::VARIANT_GROUP) return false;
        else if (length > 0 && length < 255) return true;

        for (const auto& p : parameters)
        {
            if (GetTypeStaticSize(p.type) > 0 || (p.length > 0 && p.length < 255)) continue;
            else
            {
                // see how one gets the length for it
                if (p.lengthLocation >= 128 && lengthLocation < 255) // meaning: look outside the variant group! Or maybe 255, which means it goes until the end or a marker or something like that
                    return false;
            }
        }

        return true;
    }

    bool HasVariantGroupElementFixedSizeComputableFromPacketData() const
    {
        if (type != Type::VARIANT_GROUP) return false;
        else if (length > 0 && length < 255) return true;

        for (const auto& p : parameters)
        {
            if (GetTypeStaticSize(p.type) > 0 || (p.length > 0 && p.length < 255)) continue;
            else
            {
                // see how one gets the length for it
                if (p.lengthLocation < 128) // the length info is in the variant group element, each element can have different size
                    return false;
            }
        }

        return true;
    }

    bool CanSizeBeComputedFromVariantElementDataOnly() const
    {
        const bool hasVariantGroupElementSizeComputableFromStructData = HasVariantGroupElementSizeComputableFromStructData();
        const bool hasVariantGroupElementFixedSizeComputableFromPacketData = HasVariantGroupElementFixedSizeComputableFromPacketData();

        if (hasVariantGroupElementSizeComputableFromStructData && !hasVariantGroupElementFixedSizeComputableFromPacketData)
            return true;

        return false;
    }

    bool IsBitmaskShiftedBit() const
    {
        if (type != Type::BITMASK) return false;
        else if (1 == length && !IsShiftInOneByte()) return false;

        return true;
    }

    bool IsShiftInOneByte() const
    {
        if (type != Type::BITMASK) return false;

        bool first = true;
        bool firstOne = false;
        for (const auto& param : parameters)
        {
            if (first)
            {
                first = false;
                if (1 == param.mask) firstOne = true;
            }

            if (param.mask == 0xFF || param.mask == 0xFE || param.mask == 0) continue;

            if (firstOne && !IsSpecialShiftCase() && param.mask > 8) return false;
            else if (param.mask > 7) return false;
        }

        return true;
    }

    bool StartsShiftWithOne() const
    {
        if (type != Type::BITMASK || parameters.empty() || IsSpecialShiftCase()) return false;
        else if (1 == parameters[0].mask) return true;

        return false;
    }

protected:
    bool IsSpecialShiftCase() const { if (GetClsKey() == 0x64 && GetCmdKey() == 0x05) return true; return false; }

    bool IsPrecisionSizeParam() const;
    bool IsPrecisionScaleParam() const;
    bool IsPrecisionParam() const;
    bool IsScaleParam() const;
    bool IsSizeParam() const;

    void ParseParam(rapidxml::xml_node *node);
    void ParseVariantGroup(rapidxml::xml_node *node);

    void ParseDisplayFlag(rapidxml::xml_node *node);
    void ParseEnums(rapidxml::xml_node *node, const char* subNodeName, const char* nameAttr, const char *valAttr);

    void AddBitParam(rapidxml::xml_node *node);

    static rapidxml::xml_node *GetFirstChild(rapidxml::xml_node *parent, const std::string& name);
    std::string FixUnmatchInXmlFile(const std::string& value);
};


bool operator==(const ZWAVECmdParam& lhs, const ZWAVECmdParam& rhs);

inline bool operator!=(const ZWAVECmdParam& lhs, const ZWAVECmdParam& rhs)
{
    return !(lhs == rhs);
}


}


#endif // ZWAVECMDPARAM_H
