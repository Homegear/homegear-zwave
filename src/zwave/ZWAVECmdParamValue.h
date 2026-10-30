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

#ifndef ZWAVECMDPARAMVALUE_H
#define ZWAVECMDPARAMVALUE_H

#include <cstdint>

#include "ZWAVECmdParam.h"

#include <homegear-base/Variable.h>

#include <string>
#include <vector>

class DecodedPacket;

class ZWAVECmdParamValue
{
public:
    ZWAVECmdParamValue();
    virtual ~ZWAVECmdParamValue();
    ZWAVECmdParamValue(const ZWAVECmdParamValue& other);
    ZWAVECmdParamValue& operator=(const ZWAVECmdParamValue& other);


    std::string GetValueAsString(const std::shared_ptr<ZWAVEXml::ZWAVECmdClasses>& theclasses) const;

    // should not be called for a variant group (although it should be able to handle a simple case that has a size that can be computed at xml definition parse time)
    BaseLib::PVariable GetValueAsVariable(const std::shared_ptr<ZWAVEXml::ZWAVECmdClasses>& decoder);

    bool SetValueFromParamData(const std::vector<uint8_t>& data);

    bool HasSubparams() const
    {
        if (info) return info->HasSubparams();

        return false;
    }

    static bool SetDataFromVariable(const ZWAVEXml::ZWAVECmdParam* param, BaseLib::PVariable pvariable, std::vector<uint8_t>& data, int Precision = 2, int Size = 2);
    static BaseLib::PVariable GetVariableFromBinary(const ZWAVEXml::ZWAVECmdParam* param, std::vector<uint8_t>& data);

    static int GetNeededSize(double val, int precision);

    // call it only for variant group elements
    unsigned int ComputeSizeFromData(const std::vector<uint8_t>& data, const DecodedPacket& decodedPacket, unsigned int pos);

    const ZWAVEXml::ZWAVECmdParam* info;

    DecodedPacket *decodedPacket;

    std::vector<uint8_t> vec;

    union
    {
        uint8_t byteVal;
        int intVal;
        uint32_t uIntVal;
    } Value;

    uint8_t maskVal;

    int pos;
    int endpos;

    int counter;
    const ZWAVEXml::ZWAVECmdParam* vg;
private:
    static void DecodeBitmaskStructFromVariable(const ZWAVEXml::ZWAVECmdParam* param, BaseLib::PVariable pvariable, std::vector<uint8_t>& data, unsigned int byteNum = 0);
    static BaseLib::PVariable GetVariantGroupVariableFromData(const ZWAVEXml::ZWAVECmdParam* info, std::vector<uint8_t>& data);
    static BaseLib::PVariable GetStructByteVariableFromData(const ZWAVEXml::ZWAVECmdParam* info, uint8_t data);
    static BaseLib::PVariable GetBitmaskVariableFromData(const ZWAVEXml::ZWAVECmdParam* info, std::vector<uint8_t>& data);
    static BaseLib::PVariable GetDoubleVariableFromData(const ZWAVEXml::ZWAVECmdParam* info, const std::vector<uint8_t>& data); // need to scale it after conversion
    static BaseLib::PVariable GetDoubleVariableFromData(const ZWAVEXml::ZWAVECmdParam* info, const uint32_t uIntVal); // need to scale it after conversion
    static std::string VariantToString(const ZWAVEXml::ZWAVECmdParam* info, const std::vector<uint8_t>& data, const std::shared_ptr<ZWAVEXml::ZWAVECmdClasses>& decoder);
    static std::string ArrayToString(const ZWAVEXml::ZWAVECmdParam* info, const std::vector<uint8_t>& data);
};

#endif // ZWAVECMDPARAMVALUE_H
