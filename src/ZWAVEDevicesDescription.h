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

#ifndef ZWAVEDEVICESDESCRIPTION_H
#define ZWAVEDEVICESDESCRIPTION_H

#include <cstdint>

#include <homegear-base/BaseLib.h>

#include "zwave/ZWAVEService.h"
#include "zwave/ZWAVECmdClasses.h"

namespace ZWave
{


class ZWAVEFunction : public BaseLib::DeviceDescription::Function
{
public:
    explicit ZWAVEFunction(BaseLib::SharedObjects* baseLib) : BaseLib::DeviceDescription::Function(baseLib) {}
    virtual ~ZWAVEFunction() {}
};

class ZWAVEDescPacket : public BaseLib::DeviceDescription::Packet
{
public:
    explicit ZWAVEDescPacket(BaseLib::SharedObjects* baseLib) : BaseLib::DeviceDescription::Packet(baseLib) {}
    virtual ~ZWAVEDescPacket() {}
};

class ZWAVELogicalStructDefaultOne : public BaseLib::DeviceDescription::LogicalStruct
{
public:
    explicit ZWAVELogicalStructDefaultOne(BaseLib::SharedObjects* baseLib);
	virtual ~ZWAVELogicalStructDefaultOne() {}

    virtual std::shared_ptr<BaseLib::Variable> getDefaultValue() override;
};

class ZWAVELogicalStructDefaultThermostat : public BaseLib::DeviceDescription::LogicalStruct
{
public:
    explicit ZWAVELogicalStructDefaultThermostat(BaseLib::SharedObjects* baseLib);
	virtual ~ZWAVELogicalStructDefaultThermostat() {}

    virtual std::shared_ptr<BaseLib::Variable> getDefaultValue() override;
};


class ZWAVEParameter : public BaseLib::DeviceDescription::Parameter
{
public:
    ZWAVEParameter(BaseLib::SharedObjects* baseLib, PParameterGroup parent, const ZWAVEXml::ZWAVECmdParam* param);
    ZWAVEParameter(BaseLib::SharedObjects* baseLib, PParameterGroup parent);
    virtual ~ZWAVEParameter();

    static bool IsPrecisionName(const std::string& name)
    {
        return 0 == name.compare(0, 9, "PRECISION") || (name.size() > 9 && 0 == name.compare(name.length() - 9, 9, "PRECISION"));
    }

    static bool IsSizeName(const std::string& name)
    {
        return 0 == name.compare(0, 4, "SIZE") || (name.size() > 4 && 0 == name.compare(name.length() - 4, 4, "SIZE"));
    }

    bool isConfig;
    int channelNo;
    std::string description;

    const ZWAVEXml::ZWAVECmdParam* m_param;

    std::shared_ptr<ZWAVEParameter> parentParameter; // set it if it's a 'child' parameter that just details some part of a complex parameter
};

class ZWAVEDevicesDescription : public BaseLib::DeviceDescription::Devices
{
public:
    ZWAVEDevicesDescription(BaseLib::SharedObjects* baseLib, IDevicesEventSink* eventHandler, int32_t family);
    virtual ~ZWAVEDevicesDescription();


    BaseLib::DeviceDescription::PHomegearDevice AddDevice(uint64_t id, uint32_t deviceType, const ZWAVEService *service, const BaseLib::DeviceDescription::PHomegearDevice modelDevice, std::shared_ptr<ZWAVEXml::ZWAVECmdClasses> classes);

    static uint32_t GetType(uint8_t clsKey, uint8_t cmdKey)
    {
        uint32_t result = clsKey;
        result <<= 8;
        result |= cmdKey;

        return result;
    }

    uint64_t getMaxDeviceType() const;

    static std::string GetBaseHomegearName(const std::string& valueKey);

    void FillDevicesMap(std::map<uint64_t, std::map<uint32_t, uint32_t>>& devicesTypeMap);

    bool CheckDevice(BaseLib::DeviceDescription::PHomegearDevice device);

    void RemoveDeviceType(uint32_t deviceType, uint32_t version);
protected:
    std::mutex devicesMutex;

    void AddFunction(BaseLib::DeviceDescription::PHomegearDevice device, int channelNo, const ZWAVEXml::ZWAVECmdClass* pcmdcls);
    void AddPacket(BaseLib::DeviceDescription::PHomegearDevice device, int channelNo, const ZWAVEXml::ZWAVECmdClass& cls, const ZWAVEXml::ZWAVECmd& cmd);
    void AddPackets(BaseLib::DeviceDescription::PHomegearDevice device, int channelNo, const ZWAVEXml::ZWAVECmdClass& cls, const ZWAVEXml::ZWAVECmdGetSetReportCommands& cmds);

    void AddSubparams(PFunction function, PParameter parameter, bool config, const ZWAVEXml::ZWAVECmdParam* param);

    void AddParameter(PFunction function, PParameter parameter, bool config);
    void AddConfigReadonlyParameter(PFunction function, const std::string& name, bool stringVal);
    void AddConfigReadonlyBoolParameter(PFunction function, const std::string& name);
    void AddReadonlyBoolParameter(PFunction function, const std::string& name);
    void AddBoolParameter(PFunction function, const std::string& name);

    void AddParamPacket(const std::string& id, const ZWAVEXml::ZWAVECmd* cmd, PParameter parameter);

    static void SetDevicePacket(BaseLib::DeviceDescription::PHomegearDevice device, BaseLib::DeviceDescription::PPacket packet);

    void SetLogicalAndPhysical(PParameter parameter, const ZWAVEXml::ZWAVECmdParam* param);
    void SetLogicalAndPhysicalInteger(PParameter parameter, uint32_t minval, uint32_t maxval, const ZWAVEXml::ZWAVECmdParam* param);
    void SetLogicalAndPhysicalEnum(PParameter parameter, const ZWAVEXml::ZWAVECmdParam* param);
    void SetLogicalAndPhysicalString(PParameter parameter);
    void SetLogicalAndPhysicalArray(PParameter parameter);
    void SetLogicalAndPhysicalStruct(PParameter parameter);
    void SetLogicalAndPhysicalDouble(PParameter parameter);
    void SetLogicalAndPhysicalBool(PParameter parameter);
    void SetLogicalAndPhysicalAction(PParameter parameter);

    BaseLib::DeviceDescription::PHomegearDevice CloneDevice(const BaseLib::DeviceDescription::PHomegearDevice device);
    BaseLib::DeviceDescription::PFunction CloneFunction(const BaseLib::DeviceDescription::PFunction func);

    static void CleanupDevice(BaseLib::DeviceDescription::PHomegearDevice device);

    static bool IsDefaultValue1(PParameter parameter, const ZWAVEXml::ZWAVECmdParam* param);
};

}

#endif // ZWAVEDEVICESDESCRIPTION_H
