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

#include "ZWAVECmdParamValue.h"

#include "DecodedPacket.h"

#include "ZWAVECmdClasses.h"
#include "ZWAVECmdClass.h"
#include "ZWAVECmd.h"

#include "../GD.h"

#include "../ZWave.h"

#include <sstream>
#include <iomanip>
#include <algorithm>

ZWAVECmdParamValue::ZWAVECmdParamValue()
    : info(nullptr), decodedPacket(nullptr), maskVal(0), pos(0), endpos(0), counter(0), vg(nullptr)
{
    //ctor
}

ZWAVECmdParamValue::~ZWAVECmdParamValue()
{
    //dtor
    delete decodedPacket;
}

ZWAVECmdParamValue::ZWAVECmdParamValue(const ZWAVECmdParamValue& other)
    : info(other.info), decodedPacket(nullptr), vec(other.vec), Value(other.Value), maskVal(other.maskVal), pos(other.pos), endpos(other.endpos), counter(other.counter), vg(other.vg)
{
    //copy ctor
    if (other.decodedPacket)
        decodedPacket = new DecodedPacket(*other.decodedPacket);
}

ZWAVECmdParamValue& ZWAVECmdParamValue::operator=(const ZWAVECmdParamValue& rhs)
{
    if (this == &rhs) return *this; // handle self assignment
    //assignment operator
    return *this;
}


std::string ZWAVECmdParamValue::VariantToString(const ZWAVEXml::ZWAVECmdParam* info, const std::vector<uint8_t>& data, const std::shared_ptr<ZWAVEXml::ZWAVECmdClasses>& decoder)
{
    if (!info || data.empty()) return "";

    assert(ZWAVEXml::ZWAVECmdParam::Type::VARIANT == info->type);

    if (info->name == "Z-Wave command") return "";

    std::ostringstream ss;

    bool first = true;

    for (unsigned int i = 0; i < data.size(); ++i)
    {
        uint8_t val = data[i];
        if (first) first = false;
        else if (ZWAVEXml::ZWAVECmdParam::DISPLAY_ASCII != info->display) ss << " ";

        if (ZWAVEXml::ZWAVECmdParam::DISPLAY_CMD == info->display)
        {
            auto pcls = decoder->GetClass(val, 0xff);
            if (pcls) ss << pcls->name;
            else ss << "UNKNOWN";

            //i += ZWAVEXml::ZWAVECmdClasses::NumberOfFollowingParams(val); // needed?
        }
        else if (ZWAVEXml::ZWAVECmdParam::DISPLAY_DECIMAL == info->display)
        {
            ss << std::dec << int(val);
        }
        else if (ZWAVEXml::ZWAVECmdParam::DISPLAY_ASCII == info->display)
        {
            ss << std::setw(1) << (char)(val);
        }
        else
        {
            ss << "0x" << std::setw(2) << std::setfill('0') << std::hex << std::uppercase << int(val);
        }
    }

    return ss.str();
}

std::string ZWAVECmdParamValue::ArrayToString(const ZWAVEXml::ZWAVECmdParam* info, const std::vector<uint8_t>& data)
{
    if (!info || data.empty()) return "";

    bool isFirst = true;
    std::ostringstream ss;

    for (auto val : data)
    {
        if (isFirst) isFirst = false;
        else if (ZWAVEXml::ZWAVECmdParam::DISPLAY_ASCII != info->display) ss << " ";

        if (ZWAVEXml::ZWAVECmdParam::DISPLAY_ASCII == info->display) ss << std::setw(1) << (char)(val);
        else if (ZWAVEXml::ZWAVECmdParam::DISPLAY_HEX == info->display) ss << "0x" << std::setw(2) << std::setfill('0') << std::hex << std::uppercase << int(val);
        else ss << std::dec << int(val);
    }

    return ss.str();
}


std::string ZWAVECmdParamValue::GetValueAsString(const std::shared_ptr<ZWAVEXml::ZWAVECmdClasses>& theclasses) const
{
    if (!info) return "";

    std::string stringVal;

    switch(info->type)
    {
    case ZWAVEXml::ZWAVECmdParam::Type::BYTE:
    case ZWAVEXml::ZWAVECmdParam::Type::CONST:
    case ZWAVEXml::ZWAVECmdParam::Type::ENUM:
    {
        bool enumFound = false;

        if (info->enums.size())
        {
            for (const auto& en : info->enums)
            {
                if (en.value == Value.byteVal)
                {
                    stringVal += en.name;
                    enumFound = true;
                    break;
                }
            }
        }

        if (!enumFound)
        {
            std::ostringstream ss;

            if (ZWAVEXml::ZWAVECmdParam::DISPLAY_HEX == info->display) ss << "0x" << std::setfill('0') << std::uppercase << std::hex << std::setw(2) << int(Value.byteVal);
            else ss << std::dec << int(Value.byteVal);

            stringVal += ss.str();
        }
    }
    break;
    case ZWAVEXml::ZWAVECmdParam::Type::ENUM_ARRAY:
    {
        for (auto byte : vec)
        {
            bool enumFound = false;

            if (info->enums.size())
            {
                for (auto& en : info->enums)
                {
                    if (en.value == byte)
                    {
                        if (!stringVal.empty()) stringVal += " ";
                        stringVal += en.name;
                        enumFound = true;
                        break;
                    }
                }
            }

            if (!enumFound)
            {
                std::ostringstream ss;

                if (ZWAVEXml::ZWAVECmdParam::DISPLAY_HEX == info->display) ss << "0x" << std::setfill('0') << std::uppercase << std::hex << std::setw(2) << int(byte);
                else ss << std::dec << int(byte);

                if (!stringVal.empty()) stringVal += " ";
                stringVal += ss.str();
            }
        }
    }
    break;
    case ZWAVEXml::ZWAVECmdParam::Type::WORD:
    {
        std::ostringstream ss;
        if (ZWAVEXml::ZWAVECmdParam::DISPLAY_HEX == info->display) ss << "0x" << std::setw(4) << std::setfill('0') << std::hex << std::uppercase << Value.intVal;
        else ss << std::dec << Value.intVal;

        stringVal += ss.str();
    }
    break;

    case ZWAVEXml::ZWAVECmdParam::Type::DWORD:
    {
        std::ostringstream ss;
        if (ZWAVEXml::ZWAVECmdParam::DISPLAY_HEX == info->display) ss << "0x" << std::setw(8) << std::setfill('0') << std::hex << std::uppercase << Value.uIntVal;
        else ss << std::dec << Value.uIntVal;

        stringVal += ss.str();
    }
    break;

    case ZWAVEXml::ZWAVECmdParam::Type::BIT_24:
    {
        std::ostringstream ss;
        if (ZWAVEXml::ZWAVECmdParam::DISPLAY_HEX == info->display) ss << "0x" << std::setw(6) << std::setfill('0') << std::hex << std::uppercase << Value.intVal;
        else ss << std::dec << Value.intVal;

        stringVal += ss.str();
    }
    break;

    case ZWAVEXml::ZWAVECmdParam::Type::ARRAY:
        stringVal += ArrayToString(info, vec);
        break;

    case ZWAVEXml::ZWAVECmdParam::Type::BITMASK:
    {
        std::ostringstream ss;
        bool first = true;

        // BITMASK does not seem to be consistent in the command class xml definitions file
        const bool isShifted = info->IsBitmaskShiftedBit();
        const bool eachByteAlone = info->IsShiftInOneByte();

        bool alternateInterpretation = false;

        for (unsigned int byte = 0; byte < vec.size(); ++byte)
        {
            if (info->parameters.size())
            {
                if (0 == byte && info->GetClsKey() == 0x43 && info->GetCmdKey() == 0x05 && (vec[byte] & 0x78))
                    alternateInterpretation = true;

                for (const auto &prm : info->parameters)
                {
                    uint8_t msk = prm.mask;
                    bool val = false;

                    if (0xff == msk && 0xff == vec[byte])
                        val = true;
                    else
                    {
                        if (isShifted)
                        {
                            if (msk && info->StartsShiftWithOne()) --msk;

                            if (alternateInterpretation && msk > 2) msk -= 4;

                            if (!eachByteAlone && (msk < 8*byte || msk >= 8 * (byte + 1))) msk = 0;
                            else
                            {
                                if (!eachByteAlone) msk -= 8*byte;
                                msk = 1 << msk;

                                if (msk & vec[byte]) val = true;
                            }
                        }
                        else
                        {
                            if ((msk & vec[byte]) == msk) val = true;
                        }
                    }

                    if (val)
                    {
                        if (first) first = false;
                        else ss << "; ";
                        ss << prm.name;
                    }
                }
            }
            else
            {
                for (int i = 0; i < 8; ++i)
                {
                    uint8_t msk = (0x1 << i);

                    if (first) first = false;
                    else ss << " ";

                    if (msk & vec[byte])
                        ss << "1";
                    else ss << "0";
                }
                ss << " ";
            }

            //ss << "0x" << std::setfill('0') << std::uppercase << std::hex << std::setw(2) << int(vec[byte]) << " ";
        }


        stringVal += ss.str();
    }
    break;

    case ZWAVEXml::ZWAVECmdParam::Type::STRUCT_BYTE:
    {
        std::ostringstream ss;
        uint8_t val = Value.byteVal;

        ss << std::endl;
        for (auto &prm : info->parameters)
        {
            uint8_t v = ((val & prm.mask) >> prm.shifter);
            if (ZWAVEXml::ZWAVECmdParam::DISPLAY_FLAG == prm.display)
            {
                ss << prm.name << ": " << (v ? true : false) << std::endl;
            }
            else if (ZWAVEXml::ZWAVECmdParam::DISPLAY_ENUM == prm.display)
            {
                ss << prm.name << ": ";
                for (auto &en : prm.enums)
                {
                    if (en.value == v)
                    {
                        ss << en.name << std::endl;
                        break;
                    }
                }
            }
            else
            {
                ss << prm.name << ": " << "0x" << std::setw(2) << std::setfill('0') << std::hex << std::uppercase << int(v) << std::endl;
            }
        }

        stringVal += ss.str();
    }
    break;

    case ZWAVEXml::ZWAVECmdParam::Type::MULTI_ARRAY:
    {
        uint8_t val = Value.byteVal;

        std::ostringstream ss;
        bool first = true;
        for (auto &prm : info->parameters)
            if (prm.key == val + 1 && prm.mask == maskVal)
            {
                if (first) first = false;
                else ss << " ";
                ss << prm.name;
            }

        stringVal += ss.str();
    }
    break;

    case ZWAVEXml::ZWAVECmdParam::Type::VARIANT:
        stringVal += VariantToString(info, vec, theclasses);
        break;

    case ZWAVEXml::ZWAVECmdParam::Type::VARIANT_GROUP:
        ZWave::GD::out.printDebug("Debug: GetValueAsString called for a variant group, it should not happen!");
        break;
    default:
        break;
    }

    return stringVal;
}


BaseLib::PVariable ZWAVECmdParamValue::GetVariantGroupVariableFromData(const ZWAVEXml::ZWAVECmdParam* info, std::vector<uint8_t>& data)
{
    BaseLib::PVariable pvalue;

    if (!info) return pvalue;

    assert(ZWAVEXml::ZWAVECmdParam::Type::VARIANT_GROUP == info->type);

    // this looks like an array of structures

    //TODO: there are structures of variable length! For example, they might contain variants

    if (info->length)
    {
        BaseLib::PArray parray = std::make_shared<BaseLib::Array>();

        int arraysize = data.size() / info->length;
        parray->reserve(arraysize);

        for (int i = 0; i < arraysize; ++i)
        {
            auto position = data.begin() + info->length * i;

            if (1 == info->parameters.size())
            {
                std::vector<uint8_t> val(info->length);
                std::copy(position, position + info->length, val.begin());

                BaseLib::PVariable pval = ZWAVECmdParamValue::GetVariableFromBinary(&info->parameters.back(), val);

                parray->push_back(pval);
            }
            else
            {
                BaseLib::PStruct pstructure = std::make_shared<BaseLib::Struct>();

                for (auto const param : info->parameters)
                {
                    std::vector<uint8_t> val(param.length);
                    std::copy(position, position + param.length, val.begin());

                    BaseLib::PVariable pval = ZWAVECmdParamValue::GetVariableFromBinary(&param, val);

                    pstructure->insert(std::make_pair(ZWAVEXml::ZWAVECmdClasses::TransformNameToHomegear(param.name), pval));

                    position += param.length;

                    if (0 == param.length || 255 == param.length)
                        break;
                }

                parray->push_back(std::make_shared<BaseLib::Variable>(pstructure));
            }
        }

        pvalue = std::make_shared<BaseLib::Variable>(parray);
    }
    else
    {
        pvalue = std::make_shared<BaseLib::Variable>(data);

        ZWave::GD::out.printDebug("Debug: This is an array of structures where the structure has unspecified length - not handled properly, returning binary!");
    }

    return pvalue;
}


BaseLib::PVariable ZWAVECmdParamValue::GetDoubleVariableFromData(const ZWAVEXml::ZWAVECmdParam* info, const std::vector<uint8_t>& data)
{
    BaseLib::PVariable pvalue;

    if (!info || !info->precisionSizeScaleParam || data.empty()) return pvalue;

    double res = 0;

    bool isNegative = false;

    uint64_t value = 0;

    for (unsigned int i = 0; i < data.size(); ++i)
    {
        uint8_t theByte = data[i];

        if (0 == i && (0x80 & theByte)) isNegative = true;

        if (isNegative) theByte = ~theByte;

        value <<= 8;
        value |= theByte;
    }

    res = value;

    if (isNegative)
    {
        res += 1; // complement of two?
        res *= -1;
    }

    // scaling to precision should be done by the caller

    return std::make_shared<BaseLib::Variable>(res);
}


BaseLib::PVariable ZWAVECmdParamValue::GetDoubleVariableFromData(const ZWAVEXml::ZWAVECmdParam* info, const uint32_t uIntVal)
{
    BaseLib::PVariable pvalue;

    if (!info || !info->precisionSizeScaleParam) return pvalue;

    double res = 0;

    bool isNegative = false;

    uint8_t theByte = uint8_t((uIntVal & 0xff000000) >> 24);
    if (0x80 & theByte) isNegative = true;
    if (isNegative) theByte = ~theByte;
    uint64_t value = theByte;
    value <<= 8;

    theByte = uint8_t((uIntVal & 0xff0000) >> 16);
    if (isNegative) theByte = ~theByte;
    value |= theByte;
    value <<= 8;

    theByte = uint8_t((uIntVal & 0xff00) >> 8);
    if (isNegative) theByte = ~theByte;
    value |= theByte;
    value <<= 8;

    theByte = uint8_t(uIntVal & 0xff);
    if (isNegative) theByte = ~theByte;
    value |= theByte;

    res = value;

    if (isNegative)
    {
        res += 1; // complement of two?
        res *= -1;
    }

    // scaling to precision should be done by the caller

    return std::make_shared<BaseLib::Variable>(res);
}

BaseLib::PVariable ZWAVECmdParamValue::GetStructByteVariableFromData(const ZWAVEXml::ZWAVECmdParam* info, uint8_t data)
{
    BaseLib::PVariable pvalue;

    if (!info) return pvalue;

    assert(ZWAVEXml::ZWAVECmdParam::Type::STRUCT_BYTE == info->type);

    // it's a single byte but it has a complex meaning
    // I don't know what to do about it yet

    // it can be for example a set of flags turned on or off (logical should be used?)
    // or a set of enums

    // both cases above need an extension of the description

    // for now just set the byte
    //pvalue = std::make_shared<BaseLib::Variable>(Value.byteVal);


    BaseLib::PStruct pstructure = std::make_shared<BaseLib::Struct>();
    uint8_t val = data;

    for (auto &prm : info->parameters) // parameters are 'bit params': either bit 'fields', bit flags, or field 'enums'
    {
        if (prm.name == "Res" || prm.name == "Res1" || prm.name == "Res2" || prm.name == "Res3" || prm.name.substr(0, 8) == "Reserved") continue;

        uint8_t v = ((val & prm.mask) >> prm.shifter);

        if (ZWAVEXml::ZWAVECmdParam::DISPLAY_FLAG == prm.display) // for 'bit flags' - very similar with 'bit fields', but usually a single bit, means something like supported/unsupported - does not usually has a shifter
        {
            BaseLib::PVariable variable = std::make_shared<BaseLib::Variable>(v ? true : false);
            pstructure->insert(std::make_pair(ZWAVEXml::ZWAVECmdClasses::TransformNameToHomegear(prm.name), variable));
        }
        else if (ZWAVEXml::ZWAVECmdParam::DISPLAY_ENUM == prm.display) // for 'enums' - it usually has a mask and a shifter - its meaning is in 'enums'
        {
            BaseLib::PVariable variable = std::make_shared<BaseLib::Variable>(v);
            pstructure->insert(std::make_pair(ZWAVEXml::ZWAVECmdClasses::TransformNameToHomegear(prm.name), variable));

            // a little bit of a problem, it's an enumeration, how should this be treated?
            /*
            for (auto &en : prm.enums)
            {
                if (en.value == v)
                {
                    //ss << en.name << std::endl;
                    break;
                }
            }
            */
        }
        else // 'bit fields' - those are simple ones, just some values with names, they usually have not only a mask, but also a shifter (unlike bit flags)
        {
            BaseLib::PVariable variable = std::make_shared<BaseLib::Variable>(v);
            pstructure->insert(std::make_pair(ZWAVEXml::ZWAVECmdClasses::TransformNameToHomegear(prm.name), variable));
        }
    }

    pvalue = std::make_shared<BaseLib::Variable>(pstructure);

    return pvalue;
}


BaseLib::PVariable ZWAVECmdParamValue::GetBitmaskVariableFromData(const ZWAVEXml::ZWAVECmdParam* info, std::vector<uint8_t>& vec)
{
    // it can be a single byte or several (up to 32), each bit from a byte - if set - means something

    //return std::make_shared<BaseLib::Variable>(vec);

    BaseLib::PArray parray = std::make_shared<BaseLib::Array>();
    parray->reserve(vec.size());

    if (!info)
    {
        for (unsigned int byte = 0; byte < vec.size(); ++byte)
            parray->push_back(std::make_shared<BaseLib::Variable>(vec[byte]));

        return std::make_shared<BaseLib::Variable>(parray);
    }

    const bool isShifted = info->IsBitmaskShiftedBit();
    const bool eachByteAlone = info->IsShiftInOneByte();

    bool alternateInterpretation = false;

    BaseLib::PStruct pstructure;

    if (!eachByteAlone && info->parameters.size()) pstructure = std::make_shared<BaseLib::Struct>();

    for (unsigned int byte = 0; byte < vec.size(); ++byte)
    {
        // BITMASK does not seem to be consistent in the command class xml definitions file

        if (info->parameters.size())
        {
            if (eachByteAlone) pstructure = std::make_shared<BaseLib::Struct>();

            if (0 == byte && info->GetClsKey() == 0x43 && info->GetCmdKey() == 0x05 && (vec[byte] & 0x78))
                    alternateInterpretation = true;

            // structure members
            for (auto &prm : info->parameters)
            {
                if (prm.name == "Res" || prm.name.substr(0, 8) == "Reserved") continue;

                bool val = false;

                uint8_t msk = prm.mask;

                if (0xff == msk && 0xff == vec[byte])
                    val = true;
                else
                {
                    if (isShifted)
                    {
                        if (msk && info->StartsShiftWithOne()) --msk;

                        if (alternateInterpretation && msk > 2) msk -= 4;

                        if (!eachByteAlone && (msk < 8*byte || msk >= 8 * (byte + 1))) msk = 0;
                        else
                        {
                            if (!eachByteAlone) msk -= 8*byte;
                            msk = 1 << msk;
                            if (msk & vec[byte]) val = true;
                        }
                    }
                    else
                    {
                        if ((msk & vec[byte]) == msk) val = true;
                    }
                }

                BaseLib::PVariable variable = std::make_shared<BaseLib::Variable>(val);
                pstructure->insert(std::make_pair(ZWAVEXml::ZWAVECmdClasses::TransformNameToHomegear(prm.name), variable));
            }

            if (eachByteAlone) parray->push_back(std::make_shared<BaseLib::Variable>(pstructure));
        }
        else
        {
            parray->push_back(std::make_shared<BaseLib::Variable>(vec[byte]));
        }
    }

    if (!eachByteAlone && info->parameters.size()) parray->push_back(std::make_shared<BaseLib::Variable>(pstructure));

    return std::make_shared<BaseLib::Variable>(parray);
}


// should not be called for a variant group (although it should be able to handle a simple case that has a size that can be computed at xml definition parse time)

// it's called in two places when decoding variant groups (for elements inside a variant group, so they should not be variant groups)
// once also for regular, not variant group elements, all three in packetReceived

// it's also called in DecodedPacket::GetScale (so in packet decoding) to obtain the scale, also the element should not be a variant group
// the later case calls back the GetValueAsVariable to get a structure that contains the Precision value - as far as I know, that element is STRUCT_BYTE always

BaseLib::PVariable ZWAVECmdParamValue::GetValueAsVariable(const std::shared_ptr<ZWAVEXml::ZWAVECmdClasses>& decoder)
{
    BaseLib::PVariable pvalue;

    if (!info) return pvalue;

    switch(info->type)
    {
    case ZWAVEXml::ZWAVECmdParam::Type::BYTE:
    case ZWAVEXml::ZWAVECmdParam::Type::ENUM:
    case ZWAVEXml::ZWAVECmdParam::Type::CONST:
        pvalue = std::make_shared<BaseLib::Variable>(Value.byteVal);
        break;
    case ZWAVEXml::ZWAVECmdParam::Type::WORD:
        pvalue = std::make_shared<BaseLib::Variable>(Value.intVal);
        break;
    case ZWAVEXml::ZWAVECmdParam::Type::DWORD:
        if(info->precisionSizeScaleParam)
            pvalue = GetDoubleVariableFromData(info, Value.uIntVal);
        else
            pvalue = std::make_shared<BaseLib::Variable>(Value.uIntVal);
        break;
    case ZWAVEXml::ZWAVECmdParam::Type::BIT_24:
        pvalue = std::make_shared<BaseLib::Variable>(Value.intVal);
        break;

    case ZWAVEXml::ZWAVECmdParam::Type::MULTI_ARRAY: // it's just one byte,one must look back is done to decide which ones of the bitparams is actually used to decode it
        // this is an odd value
        // basically there is another, previous parameter (some enum/const - its flagmask corresponds to the bitflag key from the multi array)
        // which selects which enum from the multi array is to be used
        // the value is only one byte corresponding to an enum
        // but the enum is different depending on the previous param value
        // the previous parameter value is in the byteVal after decoding - this selects the 'parameter' from parameters
        // the value of the multi array is in maskVal after decoding - this selects the enum from the above selected parameter

        // for now simply implemented like this
        pvalue = std::make_shared<BaseLib::Variable>(maskVal);
        break;

    case ZWAVEXml::ZWAVECmdParam::Type::STRUCT_BYTE: // just a byte, the structure is complex, can have several fieldmasks/flagmasks, which can be shifted
        pvalue = GetStructByteVariableFromData(info, Value.byteVal);
        break;

    case ZWAVEXml::ZWAVECmdParam::Type::BITMASK: // maximum size 32, either until the end of the packet or a specified size in the packet, or a specified fixed length in xml definition
        pvalue = GetBitmaskVariableFromData(info, vec);
        break;


    case ZWAVEXml::ZWAVECmdParam::Type::ENUM_ARRAY: // just like ENUM, but has several bytes, there is a single case in the xml file
    case ZWAVEXml::ZWAVECmdParam::Type::ARRAY: // different lengths, but fixed in the xml config file
    case ZWAVEXml::ZWAVECmdParam::Type::VARIANT: // an array, the length is decided in various ways: might have a length specified in the packet data, might go until the end of the packet, or might be terminated with a marker
        if (ZWAVEXml::ZWAVECmdParam::DISPLAY_ASCII == info->display)
            pvalue = std::make_shared<BaseLib::Variable>(GetValueAsString(decoder));
        else if(info->precisionSizeScaleParam)
            pvalue = GetDoubleVariableFromData(info, vec);
        else
            pvalue = std::make_shared<BaseLib::Variable>(vec);
        break;

    case ZWAVEXml::ZWAVECmdParam::Type::VARIANT_GROUP:
        ZWave::GD::out.printDebug("GetValueAsVariable called for a variant group, it should not happen, trying to recover!");
        pvalue = GetVariantGroupVariableFromData(info, vec);
        break;

    case ZWAVEXml::ZWAVECmdParam::Type::MARKER:
        ZWave::GD::out.printDebug("GetValueAsVariable: Trying to decode a marker, this should not happen");
        break;
    default:
        break;
    }

    return pvalue;
}

// called in two places internally in ZWAVECmdParamValue::GetVariantGroupVariableFromData, so only on variant group elements
// it should not be for a variant group in those two cases
// it's also called from ZWavePeer::convertFromPacketHook almost as the last resort (for example when logical data is not available) in which case the binary data is used
// convertFromPacketHook is called from getParamset, getConfigParameter and getValue as the last chance to get the data if logical data is not available

BaseLib::PVariable ZWAVECmdParamValue::GetVariableFromBinary(const ZWAVEXml::ZWAVECmdParam* info, std::vector<uint8_t>& data)
{
    BaseLib::PVariable pvalue;

    if (!info || data.empty()) return pvalue;

    const int staticSize = ZWAVEXml::ZWAVECmdParam::GetTypeStaticSize(info->type);
    if (staticSize > 0 && data.size() < (unsigned int)staticSize) return pvalue;

    switch(info->type)
    {
    case ZWAVEXml::ZWAVECmdParam::Type::BYTE:
    case ZWAVEXml::ZWAVECmdParam::Type::ENUM:
    case ZWAVEXml::ZWAVECmdParam::Type::CONST:
    case ZWAVEXml::ZWAVECmdParam::Type::MULTI_ARRAY: // it's just one byte - looking back is done to decide which ones of the bitparams is actually used to decode it
    {
        int byteVal = data[0];
        pvalue = std::make_shared<BaseLib::Variable>(byteVal);
    }
    break;

    case ZWAVEXml::ZWAVECmdParam::Type::WORD:
    {
        int Val = data[0] << 8;
        Val += data[1];
        pvalue = std::make_shared<BaseLib::Variable>(Val);
    }
    break;

    case ZWAVEXml::ZWAVECmdParam::Type::DWORD:
        if (info->precisionSizeScaleParam)
            pvalue = GetDoubleVariableFromData(info, data);
        else
        {
            uint32_t Val = data[0] << 24;
            Val += data[1] << 16;
            Val += data[2] << 8;
            Val += data[3];
            pvalue = std::make_shared<BaseLib::Variable>(Val);
        }
    break;

    case ZWAVEXml::ZWAVECmdParam::Type::BIT_24:
    {
        uint32_t Val = data[0] << 16;
        Val += data[1] << 8;
        Val += data[2];
        pvalue = std::make_shared<BaseLib::Variable>(Val);
    }
    break;

    case ZWAVEXml::ZWAVECmdParam::Type::STRUCT_BYTE:
        pvalue = GetStructByteVariableFromData(info, data[0]);
        break;

    case ZWAVEXml::ZWAVECmdParam::Type::BITMASK:
        pvalue = GetBitmaskVariableFromData(info, data);
        break;

    case ZWAVEXml::ZWAVECmdParam::Type::ENUM_ARRAY: // this should be checked, might be more complex than this
        pvalue = std::make_shared<BaseLib::Variable>(data);
        break;
    case ZWAVEXml::ZWAVECmdParam::Type::ARRAY:
        if (info->precisionSizeScaleParam)
            pvalue = GetDoubleVariableFromData(info, data);
        else if (ZWAVEXml::ZWAVECmdParam::DISPLAY_ASCII == info->display)
            pvalue = std::make_shared<BaseLib::Variable>(ArrayToString(info, data));
        else
            pvalue = std::make_shared<BaseLib::Variable>(data);
        break;

    case ZWAVEXml::ZWAVECmdParam::Type::VARIANT:
    {
        // just an array - might be a double, check it out
        if (info->precisionSizeScaleParam)
            pvalue = GetDoubleVariableFromData(info, data);
        else if (ZWAVEXml::ZWAVECmdParam::DISPLAY_ASCII == info->display)
            pvalue = std::make_shared<BaseLib::Variable>(VariantToString(info, data, ZWave::GD::family->_commandClasses));
        else
            pvalue = std::make_shared<BaseLib::Variable>(data);
    }
    break;

    case ZWAVEXml::ZWAVECmdParam::Type::VARIANT_GROUP:
        pvalue = GetVariantGroupVariableFromData(info, data);
        break;

    case ZWAVEXml::ZWAVECmdParam::Type::MARKER:
        ZWave::GD::out.printDebug("Variable decode from binary: Trying to decode a marker, this should not happen");
        break;

    case ZWAVEXml::ZWAVECmdParam::Type::UNKNOWN:
    default:
        ZWave::GD::out.printDebug("Variable decode from binary: Unknown Type");
        break;
    }

    return pvalue;
}


// BITMASK does not seem to be consistent in the command class xml definitions file
// only if it corresponds to this interpretation it works!
// if not, better pass it as a byte or array of bytes depending on the size!
void ZWAVECmdParamValue::DecodeBitmaskStructFromVariable(const ZWAVEXml::ZWAVECmdParam* param, BaseLib::PVariable pvariable, std::vector<uint8_t>& data, unsigned int byteNum)
{
    assert(pvariable && param && BaseLib::VariableType::tStruct == pvariable->type && pvariable->structValue);

    uint8_t val = 0;

    const bool isShifted = param->IsBitmaskShiftedBit();
    const bool eachByteAlone = param->IsShiftInOneByte();

    for (auto &prm : param->parameters)
    {
        if (prm.name == "Res" || prm.name.substr(0, 8) == "Reserved") continue;

        auto prmit = pvariable->structValue->find(ZWAVEXml::ZWAVECmdClasses::TransformNameToHomegear(prm.name));
        if (prmit != pvariable->structValue->end())
        {
            uint8_t msk = prm.mask;

            if (0xff == msk) val = 0xff;
            else
            {
                if (isShifted)
                {
                    if (msk && param->StartsShiftWithOne()) --msk;
                    if (!eachByteAlone)
                    {
                        if (msk < 8 * byteNum || msk >= 8*(byteNum + 1)) continue;

                        msk -= 8*byteNum;
                    }

                    msk = 1 << msk;

                    if ((BaseLib::VariableType::tBoolean == prmit->second->type && prmit->second->booleanValue) ||
                        (BaseLib::VariableType::tInteger == prmit->second->type && prmit->second->integerValue))
                            val |= msk;
                }
                else
                {
                    val |= msk;
                }
            }
        }
    }

    data.push_back(val);
}

int ZWAVECmdParamValue::GetNeededSize(double val, int precision)
{
    if (precision < 0) precision = 0;
    if (precision > 12) precision = 12;

    if (val < 0) val *= -1;

    for(; precision; --precision) val *= 10;

    if (val <= 0x8F) return 1;
    else if (val <= 0x8fff) return 2;

    return 4;
}


// called from setValue after setting the logical value, to also set the binary data
// it's also called recursively in the implementation of this, to set pieces of complex values (like variant group elements)

bool ZWAVECmdParamValue::SetDataFromVariable(const ZWAVEXml::ZWAVECmdParam* param, BaseLib::PVariable pvariable, std::vector<uint8_t>& data, int Precision, int Size)
{
    if (!pvariable || !param) return false;

    bool decoded = false;

    if (ZWave::GD::bl->debugLevel >= 6) {
            if (BaseLib::VariableType::tInteger == pvariable->type)
                ZWave::GD::out.printDebug("Variable encode in binary: It's an integer: " + std::to_string(pvariable->integerValue));
            else if (BaseLib::VariableType::tInteger64 == pvariable->type)
                ZWave::GD::out.printDebug("Variable encode in binary: It's an integer 64: " + std::to_string((int)pvariable->integerValue64));
            else if (BaseLib::VariableType::tFloat == pvariable->type)
                ZWave::GD::out.printDebug("Variable encode in binary: It's a float: " + std::to_string(pvariable->floatValue));
            else if (BaseLib::VariableType::tString == pvariable->type)
                ZWave::GD::out.printDebug("Variable encode in binary: It's a string: " + pvariable->stringValue);
            else if (BaseLib::VariableType::tBoolean == pvariable->type)
                ZWave::GD::out.printDebug("Variable encode in binary: It's a bool, probably not handled correctly");
            else if (BaseLib::VariableType::tArray == pvariable->type)
                ZWave::GD::out.printDebug("Variable encode in binary: It's an array");
            else if (BaseLib::VariableType::tStruct == pvariable->type)
                ZWave::GD::out.printDebug("Variable encode in binary: It's a struct");
            else if (BaseLib::VariableType::tBase64 == pvariable->type)
                ZWave::GD::out.printDebug("Variable encode in binary: It's a base64, probably not handled correctly");
            else if (BaseLib::VariableType::tBinary == pvariable->type)
                ZWave::GD::out.printDebug("Variable encode in binary: It's a binary");
            else if (BaseLib::VariableType::tVariant == pvariable->type)
                ZWave::GD::out.printDebug("Variable encode in binary: It's a variant, probably not handled correctly");
    }

    if (BaseLib::VariableType::tInteger64 == pvariable->type)
        pvariable->integerValue = (int)pvariable->integerValue64;

    switch(param->type)
    {
    case ZWAVEXml::ZWAVECmdParam::Type::BYTE:
    case ZWAVEXml::ZWAVECmdParam::Type::ENUM:
    case ZWAVEXml::ZWAVECmdParam::Type::CONST:
    case ZWAVEXml::ZWAVECmdParam::Type::MULTI_ARRAY: // see above for an explanation what this is, might need some changes
    {
        uint8_t val = (uint8_t)pvariable->integerValue;

        data.push_back(val);
        decoded = true;
    }
    break;

    case ZWAVEXml::ZWAVECmdParam::Type::WORD:
    {
        uint8_t val = (uint8_t)((pvariable->integerValue & 0xff00) >> 8);
        data.push_back(val);
        val = (uint8_t)(pvariable->integerValue & 0xff);
        data.push_back(val);
        decoded = true;
    }
    break;

    case ZWAVEXml::ZWAVECmdParam::Type::DWORD:
        if (pvariable->type == BaseLib::VariableType::tFloat)
        {
            double val = pvariable->floatValue;
            bool isNegative = (val < 0);

            if (isNegative) val *= -1;
            for(; Precision; --Precision) val *= 10;

            std::vector<uint8_t> tmpdata;

            if (isNegative) val -= 1; // complement of two?
            uint64_t uival = (uint64_t)val;
            for(int Sz = 4; Sz; --Sz)
            {
                uint8_t v = uival & 0xff;
                if (isNegative) v = ~v;
                tmpdata.push_back(v);
                uival >>= 8;
            }

            for (int i = 3; i >=0; --i)
                data.push_back(tmpdata[i]);

            decoded = true;
        }
        else
        {
            uint8_t val = uint8_t((pvariable->integerValue & 0xff000000) >> 24);
            data.push_back(val);
            val = uint8_t((pvariable->integerValue & 0xff0000) >> 16);
            data.push_back(val);
            val = uint8_t((pvariable->integerValue & 0xff00) >> 8);
            data.push_back(val);
            val = uint8_t(pvariable->integerValue & 0xff);
            data.push_back(val);
            decoded = true;
        }
    break;

    case ZWAVEXml::ZWAVECmdParam::Type::BIT_24:
    {
        uint8_t val = (uint8_t)((pvariable->integerValue & 0xff0000) >> 16);
        data.push_back(val);
        val = (uint8_t)((pvariable->integerValue & 0xff00) >> 8);
        data.push_back(val);
        val = (uint8_t)(pvariable->integerValue & 0xff);
        data.push_back(val);
        decoded = true;
    }
    break;

    case ZWAVEXml::ZWAVECmdParam::Type::ARRAY:
    case ZWAVEXml::ZWAVECmdParam::Type::ENUM_ARRAY: // just like ENUM, but has several bytes, there is a single case in the xml file
    case ZWAVEXml::ZWAVECmdParam::Type::VARIANT: // WARNING!!!!! VARIANT might need setting the count somewhere else in the packet
    {
        switch(pvariable->type)
        {
        case BaseLib::VariableType::tInteger:
        case BaseLib::VariableType::tInteger64:
        {
            uint8_t val = (uint8_t)pvariable->integerValue;

            data.push_back(val);
            decoded = true;
        }
        break;
        case BaseLib::VariableType::tString:
        {
            for (const char c : pvariable->stringValue)
                data.push_back((uint8_t)c);
            decoded = true;
        }
        break;
        case BaseLib::VariableType::tArray:
        {
            for (const auto val : *(pvariable->arrayValue))
            {
                if (BaseLib::VariableType::tString == val->type)
                    data.insert(data.end(), val->stringValue.begin(), val->stringValue.end());
                else if (BaseLib::VariableType::tInteger == val->type || BaseLib::VariableType::tInteger64 == val->type)
                    data.push_back(uint8_t(val->integerValue));
                else if (BaseLib::VariableType::tBoolean == val->type)
                    data.push_back(val->booleanValue ? 0xff : 0);
                else if (BaseLib::VariableType::tBinary == val->type)
                    data.insert(data.end(), val->binaryValue.begin(), val->binaryValue.end());
            }

            decoded = true;
        }
        break;
        case BaseLib::VariableType::tBinary:
        {
            data.insert(data.end(), pvariable->binaryValue.begin(), pvariable->binaryValue.end());

            decoded = true;
        }
        break;
        case BaseLib::VariableType::tFloat:
        {
            double val = pvariable->floatValue;

            if (Size < GetNeededSize(val, Precision))
                ZWave::GD::out.printDebug("Debug: The Size argument is too small for the double conversion!");

            bool isNegative = (val < 0);
            if (isNegative) val *= -1;

            // need precision and size to convert!!!!!!!!
            // assume them passed correctly by the caller

            if (Precision < 0) Precision = 0;
            if (Precision > 12) Precision = 12;

            for(; Precision; --Precision) val *= 10;

            std::vector<uint8_t> tmpdata;

            if (isNegative) val -= 1; // complement of two?
            uint64_t uival = (uint64_t)val;
            for(int i = Size; i; --i)
            {
                uint8_t v = uival & 0xff;
                if (isNegative) v = ~v;
                tmpdata.push_back(v);
                uival >>= 8;
            }

            for (int i = Size; i; --i)
                data.push_back(tmpdata[i - 1]);

            decoded = true;
        }
        break;
        default:
            break;
        }
    }
    break;

    case ZWAVEXml::ZWAVECmdParam::Type::STRUCT_BYTE:
    {
        uint8_t val = 0;
        if (BaseLib::VariableType::tInteger == pvariable->type || BaseLib::VariableType::tInteger64 == pvariable->type)
        {
            val = (uint8_t)pvariable->integerValue;

            data.push_back(val);
            decoded = true;
        }
        else if (BaseLib::VariableType::tStruct == pvariable->type && pvariable->structValue)
        {
            for (auto &prm : param->parameters)
            {
                if (prm.name == "Res" || prm.name.substr(0, 8) == "Reserved") continue;

                auto prmit = pvariable->structValue->find(ZWAVEXml::ZWAVECmdClasses::TransformNameToHomegear(prm.name));

                if (prmit != pvariable->structValue->end())
                {
                    uint8_t v = 0;

                    if (BaseLib::VariableType::tBoolean == prmit->second->type)
                    {
                        v = prmit->second->booleanValue ? 0x1 : 0x0;
                    }
                    else if (BaseLib::VariableType::tInteger == prmit->second->type)
                    {
                        v = (uint8_t)prmit->second->integerValue;
                    }

                    v <<= prm.shifter;
                    v &= prm.mask;

                    val |= v;
                }
            }

            data.push_back(val);
            decoded = true;
        }
        else if (BaseLib::VariableType::tString == pvariable->type)
        {
            try
            {
                val = (uint8_t)std::stoi(pvariable->stringValue);

                data.push_back(val);
                decoded = true;
            }
            catch(...)
            {

            }
        }

    }
    break;

    case ZWAVEXml::ZWAVECmdParam::Type::BITMASK:
    {
        if (BaseLib::VariableType::tInteger == pvariable->type || BaseLib::VariableType::tInteger64 == pvariable->type)
        {
            uint8_t val = (uint8_t)pvariable->integerValue;

            data.push_back(val);
            decoded = true;
        }
        else if (BaseLib::VariableType::tStruct == pvariable->type && pvariable->structValue)
        {
            // BITMASK does not seem to be consistent in the command class xml definitions file
            DecodeBitmaskStructFromVariable(param, pvariable, data);

            decoded = true;
        }
        else if (BaseLib::VariableType::tArray == pvariable->type && pvariable->arrayValue)
        {
            unsigned int byteNum = 0;
            for (auto valit = pvariable->arrayValue->begin(); valit != pvariable->arrayValue->end(); ++valit)
            {
                BaseLib::PVariable pvar = *valit;
                if (BaseLib::VariableType::tInteger == pvar->type)
                {
                    uint8_t val = (uint8_t)pvar->integerValue;

                    data.push_back(val);
                }
                else if (BaseLib::VariableType::tStruct == pvar->type && pvar->structValue)
                {
                    // BITMASK does not seem to be consistent in the command class xml definitions file
                    DecodeBitmaskStructFromVariable(param, pvar, data, byteNum);
                }
                ++byteNum;
            }

            decoded = true;
        }
        else if (BaseLib::VariableType::tBinary == pvariable->type && !pvariable->binaryValue.empty())
        {
            data.insert(data.end(), pvariable->binaryValue.begin(), pvariable->binaryValue.end());
            decoded = true;
        }
        else if (BaseLib::VariableType::tString == pvariable->type)
        {
            uint8_t val = (uint8_t)std::stoi(pvariable->stringValue);

            data.push_back(val);
            decoded = true;
        }
    }
    break;


    case ZWAVEXml::ZWAVECmdParam::Type::VARIANT_GROUP:
        if (BaseLib::VariableType::tArray == pvariable->type && pvariable->arrayValue)
        {
            for (auto valit = pvariable->arrayValue->begin(); valit != pvariable->arrayValue->end(); ++valit)
            {
                BaseLib::PVariable pvar = *valit;

                if (1 == param->parameters.size())
                {
                    SetDataFromVariable(&param->parameters.back(), pvar, data);
                }
                else if (BaseLib::VariableType::tStruct == pvar->type && pvar->structValue)
                {
                    for (auto &prm : param->parameters)
                    {
                        auto prmit = pvar->structValue->find(ZWAVEXml::ZWAVECmdClasses::TransformNameToHomegear(prm.name));

                        if (prmit != pvar->structValue->end())
                        {
                            SetDataFromVariable(&prm, prmit->second, data);
                        }
                        else
                        {
                            // set some value, hopefully integer should do for most cases
                            // but here prm type should be checked and pvalue should be set to a default value
                            // accordingly

                            BaseLib::PVariable pvalue = std::make_shared<BaseLib::Variable>(0);
                            SetDataFromVariable(&prm, pvalue, data);
                        }
                    }
                }
                else
                {
                    if (BaseLib::VariableType::tString == (*valit)->type)
                        data.insert(data.end(), (*valit)->stringValue.begin(), (*valit)->stringValue.end());
                    else if (BaseLib::VariableType::tInteger == (*valit)->type)
                        data.push_back(uint8_t((*valit)->integerValue));
                    else if (BaseLib::VariableType::tInteger64 == (*valit)->type)
                        data.push_back(uint8_t((*valit)->integerValue64));
                    else if (BaseLib::VariableType::tBoolean == (*valit)->type)
                        data.push_back((*valit)->booleanValue ? 0xff : 0);
                    else if (BaseLib::VariableType::tBinary == (*valit)->type)
                        data.insert(data.end(), (*valit)->binaryValue.begin(), (*valit)->binaryValue.end());
                }
            }

            decoded = true;
        }
        else if (BaseLib::VariableType::tStruct == pvariable->type && pvariable->structValue)
        {
            for (auto &prm : param->parameters)
            {
                auto prmit = pvariable->structValue->find(ZWAVEXml::ZWAVECmdClasses::TransformNameToHomegear(prm.name));

                if (prmit != pvariable->structValue->end())
                {
                    SetDataFromVariable(&prm, prmit->second, data);
                }
                else
                {
                    // set some value, hopefully integer should do for most cases
                    // but here prm type should be checked and pvalue should be set to a default value
                    // accordingly

                    BaseLib::PVariable pvalue = std::make_shared<BaseLib::Variable>(0);
                    SetDataFromVariable(&prm, pvalue, data);
                }
            }
        }
        else
        {
            if (BaseLib::VariableType::tString == pvariable->type)
                data.insert(data.end(), pvariable->stringValue.begin(), pvariable->stringValue.end());
            else if (BaseLib::VariableType::tInteger == pvariable->type)
                data.push_back(uint8_t(pvariable->integerValue));
            else if (BaseLib::VariableType::tInteger64 == pvariable->type)
                data.push_back(uint8_t(pvariable->integerValue64));
            else if (BaseLib::VariableType::tBoolean == pvariable->type)
                data.push_back(pvariable->booleanValue ? 0xff : 0);
            else if (BaseLib::VariableType::tBinary == pvariable->type)
                data.insert(data.end(), pvariable->binaryValue.begin(), pvariable->binaryValue.end());
        }

        break;

    default:
        break;
    }

    return decoded;
}



// this is called in ZWavePeer::AddParamToPacket used to construct a get or set packet
// the data originates from the binary data or 'hardwired' marker values

bool ZWAVECmdParamValue::SetValueFromParamData(const std::vector<uint8_t>& data)
{
    if (!info || data.empty()) return false;

    const int staticSize = ZWAVEXml::ZWAVECmdParam::GetTypeStaticSize(info->type);
    if (staticSize > 0 && data.size() < (unsigned int)staticSize) return false;
    if (data.size() < info->length) return false;

    switch(info->type)
    {
    case ZWAVEXml::ZWAVECmdParam::Type::BYTE:
    case ZWAVEXml::ZWAVECmdParam::Type::ENUM:
    case ZWAVEXml::ZWAVECmdParam::Type::CONST:
    case ZWAVEXml::ZWAVECmdParam::Type::MULTI_ARRAY:
    {
        Value.byteVal = data[0];
    }
    break;

    case ZWAVEXml::ZWAVECmdParam::Type::WORD:
    {
        int Val = data[0] << 8;
        Val += data[1];
        Value.intVal = Val;
    }
    break;

    case ZWAVEXml::ZWAVECmdParam::Type::DWORD:
    {
        uint32_t Val = data[0] << 24;
        Val += data[1] << 16;
        Val += data[2] << 8;
        Val += data[3];
        Value.uIntVal = Val;
    }
    break;

    case ZWAVEXml::ZWAVECmdParam::Type::BIT_24:
    {
        uint32_t Val = data[0] << 16;
        Val += data[1] << 8;
        Val += data[2];
        Value.intVal = Val;
    }
    break;

    case ZWAVEXml::ZWAVECmdParam::Type::STRUCT_BYTE:
        Value.byteVal = (data[0] & info->mask) >> info->shifter;
        break;

    case ZWAVEXml::ZWAVECmdParam::Type::BITMASK:
        vec = data;
        break;

    case ZWAVEXml::ZWAVECmdParam::Type::ENUM_ARRAY: // this should be checked, might be more complex than this
        vec = data;
        break;

    case ZWAVEXml::ZWAVECmdParam::Type::ARRAY:
        vec = data;
        break;

    case ZWAVEXml::ZWAVECmdParam::Type::VARIANT:
        vec = data;
        break;

    case ZWAVEXml::ZWAVECmdParam::Type::VARIANT_GROUP:
        vec = data;
        break;

    case ZWAVEXml::ZWAVECmdParam::Type::MARKER:
        vec = data;
        break;

    case ZWAVEXml::ZWAVECmdParam::Type::UNKNOWN:
    default:
        ZWave::GD::out.printDebug("Variable set value from data: Unknown Type");
        break;
    }

    return true;
}

unsigned int ZWAVECmdParamValue::ComputeSizeFromData(const std::vector<uint8_t>& data, const DecodedPacket& DecodedPacket, unsigned int position)
{
    if (!info) return 0;

    if (info->length > 0 && info->length < 255) return info->length;

    unsigned int len = 0;
    for (const auto& p : info->parameters)
    {
        if (p.length > 0 && p.length < 255)
        {
            len += p.length;
            continue;
        }

        if (p.lengthLocation >= 128)
        {
            // must look into DecodedPacket data to find out the size
            uint8_t key = p.lengthLocation - 128;

            for (const auto& k : DecodedPacket.parameters)
            {
                if (k.info->key == key)
                {
                    int lngth = (k.Value.byteVal & info->lengthLocationMask) >> info->lengthLocationOffs;
                    lngth += info->sizeChange;
                    break;
                }
            }
        }
        else
        {
            // it's in data
            // there is one single case in the definition right now
            // and that offset is just at the beginning
            // so assuming that all params have the proper length set is safe
            unsigned int offs = 0;
            for (const auto& k : info->parameters)
            {
                if (k.key == p.lengthLocation) break;
                offs += k.length;
            }

            // this is not necessary for the existing cases!
            int lngth = (data[position + offs] & info->lengthLocationMask) >> info->lengthLocationOffs;
            lngth += info->sizeChange;

            len += lngth;
        }
    }

    return len;
}


