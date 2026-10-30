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

#include "DecodedPacket.h"

#include "ZWAVECmdClass.h"

#include <iomanip>

#include "../GD.h"
#include "../ZWAVEDevicesDescription.h"

DecodedPacket::DecodedPacket()
    : cmdClass(nullptr), cmd(nullptr)
{
    //ctor
}

DecodedPacket::~DecodedPacket()
{
    //dtor
}

DecodedPacket::DecodedPacket(const DecodedPacket& other)
    : theclasses(other.theclasses), cmdClass(other.cmdClass), cmd(other.cmd), parameters(other.parameters)
{
    //copy ctor
}

DecodedPacket& DecodedPacket::operator=(const DecodedPacket& rhs)
{
    if (this == &rhs) return *this; // handle self assignment
    //assignment operator

    theclasses = rhs.theclasses;
    cmdClass = rhs.cmdClass;
    cmd = rhs.cmd;
    parameters = rhs.parameters;

    return *this;
}


void DecodedPacket::PrintDecoded(bool embedded)
{
    std::string message("Decoder: ");

    if (embedded) message += "Encapsulated packet: ";

    if (cmdClass) message += cmdClass->help + " : ";
    if (cmd) message += cmd->help;

    if(ZWave::GD::bl->debugLevel >= 4) ZWave::GD::out.printInfo(message);

    for (const auto &param : parameters)
    {
        message = "Decoder: ";

        if (param.vg /*&& param.vg->name != "vg"*/)
        {
            std::ostringstream ss;
            ss << param.vg->name << "[" << param.counter << "]: ";
            message += ss.str();
        }

        if (param.info) message += param.info->name + ": ";

        if (param.decodedPacket)
        {
            ZWave::GD::out.printInfo(message);

            param.decodedPacket->PrintDecoded(true);
        }
        else
        {
            message += param.GetValueAsString(theclasses);

            ZWave::GD::out.printInfo(message);
        }
    }
}


int DecodedPacket::GetScale(std::list<ZWAVECmdParamValue>::iterator scaleParamIter) const
{
    // TODO: check if this parameter could be found in a simpler manner, maybe using the 'offset' (actually the key)?
    if (scaleParamIter == parameters.end()) return 1;

    // might not be just before
    for(;scaleParamIter != parameters.begin();--scaleParamIter)
    {
        if (scaleParamIter->info && scaleParamIter->info->IsFloatDescription())
            break;
    }

    if (!scaleParamIter->info || !scaleParamIter->info->IsFloatDescription())
    {
        ZWave::GD::out.printDebug("Debug: There is no precision parameter before the double value!");

        return 1;
    }

    int scale = 0;

    BaseLib::PVariable variable = scaleParamIter->GetValueAsVariable(theclasses);

    bool foundPrecisionValue = false;
    if (variable && BaseLib::VariableType::tStruct == variable->type)
    {
        for (auto val : *(variable->structValue))
        {
            if (ZWave::ZWAVEParameter::IsPrecisionName(val.first))
            {
                scale = val.second->integerValue;
                foundPrecisionValue = true;
                break;
            }
        }
    }

    if (!foundPrecisionValue)
        ZWave::GD::out.printDebug("Debug: Precision value not found four double value!");

    int divisor = 1;
    for (; scale > 0; --scale) divisor *= 10;

    return divisor;
}

// called when decoding a packet and when encoding a packet
unsigned int DecodedPacket::GetOffset(const ZWAVEXml::ZWAVECmdParam* param, const ZWAVEXml::ZWAVECmdParam* vg, unsigned int pos)
{
    if (!param) return pos - 1;
    else if (255 == param->lengthLocation) return 255; // 255 is a special case, leave it alone

    // sometimes they use a big index that has no correspondent
    // usually inside of a variant group - means: look outside the variant, size seems to be in the param with the key: param->lengthLocation - 128

    const unsigned int key = (param->lengthLocation >= 128 ? param->lengthLocation - 128 : param->lengthLocation);

    // return the position of the decoded parameter that has the proper key
    // if 'param' is not in a variant group, vg is null, the first decoded parameter which matches the key is returned


    // if it's not a variant group case and it's the regular 'lengthLocation', just return the first parsed parameter that has the key
    // if it's a variant group case and the 'lengthLocation' says the parameter is outside the variant group, do the same
    if ((!vg && param->lengthLocation < 128) || (vg && param->lengthLocation >= 128)) // just return the first position for the parameter that has the key and it's not in a variant group element
    {
        for (const auto& p : parameters)
            if (p.info && key == p.info->key && !p.vg)
                return p.pos;
    }
    else if (vg && param->lengthLocation < 128) // a variant group, must look inside the variant group element
    {
        // it's better to start from the end
        for (auto it = parameters.rbegin(); it != parameters.rend(); ++it)
            if (it->info && key == it->info->key && vg == it->vg)
                return it->pos;
    }
    else // should not happen
        ZWave::GD::out.printDebug("Debug: A parameter that is not in a variant group has specified a length location with a value >= 128");

    return key;
}
