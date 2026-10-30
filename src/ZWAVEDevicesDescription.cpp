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

#include "ZWAVEDevicesDescription.h"
#include "GD.h"

#include <locale>

namespace ZWave
{


ZWAVELogicalStructDefaultOne::ZWAVELogicalStructDefaultOne(BaseLib::SharedObjects* baseLib) : LogicalStruct(baseLib)
{
}

std::shared_ptr<BaseLib::Variable> ZWAVELogicalStructDefaultOne::getDefaultValue()
{
    return std::shared_ptr<BaseLib::Variable>(new BaseLib::Variable(1));
}

ZWAVELogicalStructDefaultThermostat::ZWAVELogicalStructDefaultThermostat(BaseLib::SharedObjects* baseLib) : LogicalStruct(baseLib)
{
}

std::shared_ptr<BaseLib::Variable> ZWAVELogicalStructDefaultThermostat::getDefaultValue()
{
    return std::shared_ptr<BaseLib::Variable>(new BaseLib::Variable(0x1)); // the test thermostat refuses to reply to any value I tried. 1 means 'heating', it should work for well behaving thermostats
}


ZWAVEParameter::ZWAVEParameter(BaseLib::SharedObjects* baseLib, PParameterGroup parent, const ZWAVEXml::ZWAVECmdParam* param)
    : Parameter(baseLib, parent), isConfig(false), channelNo(-1), m_param(param)
{
}

ZWAVEParameter::ZWAVEParameter(BaseLib::SharedObjects* baseLib, PParameterGroup parent)
    : Parameter(baseLib, parent), isConfig(false), channelNo(-1), m_param(nullptr)
{
}

ZWAVEParameter::~ZWAVEParameter()
{
}

ZWAVEDevicesDescription::ZWAVEDevicesDescription(BaseLib::SharedObjects* baseLib, IDevicesEventSink* eventHandler, int32_t family)
    : BaseLib::DeviceDescription::Devices(baseLib, eventHandler, family)
{
    //ctor
}

ZWAVEDevicesDescription::~ZWAVEDevicesDescription()
{
    //dtor
}

uint64_t ZWAVEDevicesDescription::getMaxDeviceType() const
{
    if (_devices.empty())
        return 1;

    uint64_t res = 1;
    for (const auto& dev : _devices)
    {
        for(const auto& sdev : dev->supportedDevices)
            res = std::max(res, sdev->typeNumber + 1);
    }

    return res;
}

void ZWAVEDevicesDescription::FillDevicesMap(std::map<uint64_t, std::map<uint32_t, uint32_t>>& devicesTypeMap)
{
    if (_devices.empty())
        return;

    for (const auto& dev : _devices)
    {
        for(const auto& sdev : dev->supportedDevices)
        {
            uint64_t value;

            std::string toparse;
            if (sdev->id.substr(0, 2) == "0x")
                toparse = sdev->id.substr(2);
            else
                toparse = sdev->id;

            std::istringstream ss(toparse);
            ss >> std::hex >> value;

            uint32_t version = sdev->maxFirmwareVersion;
            version <<= 16;
            version |= sdev->minFirmwareVersion;

            devicesTypeMap[value].insert(std::make_pair(version, sdev->typeNumber));

            _bl->out.printInfo("Adding device: " + sdev->id + " with type number: " + std::to_string(sdev->typeNumber));
        }
    }
}

void ZWAVEDevicesDescription::CleanupDevice(BaseLib::DeviceDescription::PHomegearDevice device)
{
    // erase all functions that are added here
    for (auto it = device->functions.begin(); it != device->functions.end();)
    {
        std::shared_ptr<ZWAVEFunction> f = std::dynamic_pointer_cast<ZWAVEFunction>(it->second);
        if (f)
            it = device->functions.erase(it);
        else ++it;
    }

    // and the packets
    for (auto it = device->packetsById.begin(); it != device->packetsById.end();)
    {
        std::shared_ptr<ZWAVEDescPacket> p = std::dynamic_pointer_cast<ZWAVEDescPacket>(it->second);
        if (p)
            it = device->packetsById.erase(it);
        else ++it;
    }

    for (auto it = device->packetsByMessageType.begin(); it != device->packetsByMessageType.end();)
    {
        std::shared_ptr<ZWAVEDescPacket> p = std::dynamic_pointer_cast<ZWAVEDescPacket>(it->second);
        if (p)
            it = device->packetsByMessageType.erase(it);
        else ++it;
    }

    for (auto it = device->packetsByFunction1.begin(); it != device->packetsByFunction1.end();)
    {
        std::shared_ptr<ZWAVEDescPacket> p = std::dynamic_pointer_cast<ZWAVEDescPacket>(it->second);
        if (p)
            it = device->packetsByFunction1.erase(it);
        else ++it;
    }

    for (auto it = device->packetsByFunction2.begin(); it != device->packetsByFunction2.end();)
    {
        std::shared_ptr<ZWAVEDescPacket> p = std::dynamic_pointer_cast<ZWAVEDescPacket>(it->second);
        if (p)
            it = device->packetsByFunction2.erase(it);
        else ++it;
    }

    // Currently this is not used in the ZWAVE module
    // afaik, this is used only in HomeMatic modules, I don't know yet the purpose
    for (auto it = device->valueRequestPackets.begin(); it != device->valueRequestPackets.end(); ++it)
    {
        for (auto iit = it->second.begin(); iit != it->second.end();)
        {
            std::shared_ptr<ZWAVEDescPacket> p = std::dynamic_pointer_cast<ZWAVEDescPacket>(iit->second);
            if (p)
                iit = it->second.erase(iit);
            else ++iit;
        }
    }

    //GD::out.printDebug("There are " + std::to_string(device->packetsByMessageType.size()) + " packets already existing");
}


BaseLib::DeviceDescription::PHomegearDevice ZWAVEDevicesDescription::CloneDevice(const BaseLib::DeviceDescription::PHomegearDevice device)
{
    BaseLib::DeviceDescription::PHomegearDevice clonedDevice;

    clonedDevice = std::make_shared<BaseLib::DeviceDescription::HomegearDevice>(_bl);

    // just copy it, but then 'clone' everything that can be altered
    *clonedDevice = *device;

    for (auto& func : clonedDevice->functions)
        func.second = CloneFunction(func.second);

    return clonedDevice;
}

BaseLib::DeviceDescription::PFunction ZWAVEDevicesDescription::CloneFunction(const BaseLib::DeviceDescription::PFunction func)
{
    BaseLib::DeviceDescription::PFunction clonedFunc;

    std::shared_ptr<ZWAVEFunction> f = std::dynamic_pointer_cast<ZWAVEFunction>(func);
    if (f)
        clonedFunc = std::make_shared<ZWAVEFunction>(_bl);
    else
        clonedFunc = std::make_shared<BaseLib::DeviceDescription::Function>(_bl);

    *clonedFunc = *func;

    return clonedFunc;
}


void ZWAVEDevicesDescription::RemoveDeviceType(uint32_t deviceType, uint32_t version)
{
    std::lock_guard<std::mutex> lock(devicesMutex);

    bool found = false;
    for(auto it = _devices.begin(); it != _devices.end() && !found; ++it)
    {
        for(unsigned int j = 0; j < (*it)->supportedDevices.size(); ++j)
        {
            if((*it)->supportedDevices[j]->matches(deviceType, version))
            {
                _devices.erase(it);

                found = true;

                break;
            }
        }
    }
}


BaseLib::DeviceDescription::PHomegearDevice ZWAVEDevicesDescription::AddDevice(uint64_t id, uint32_t deviceType, const ZWAVEService *service, const BaseLib::DeviceDescription::PHomegearDevice modelDevice, std::shared_ptr<ZWAVEXml::ZWAVECmdClasses> classes)
{
    BaseLib::DeviceDescription::PHomegearDevice device;

    if (!service || !classes /*|| find(deviceType, 0x0, -1)*/)
        return device;

    uint32_t version = service->versionReport.ApplicationVersion;
    version <<= 8;
    version |= service->versionReport.ApplicationSubversion;

    // it might be added again when all class versions are retrieved

    int deviceIndex = -1;


    PSupportedDevice supportedDevice;

    GD::out.printDebug("Trying to find a supported device description");

    {
        std::lock_guard<std::mutex> lock(devicesMutex);

        for(unsigned int i = 0; i < _devices.size(); ++i)
        {
            for(unsigned int j = 0; j < _devices[i]->supportedDevices.size(); ++j)
            {
                if(_devices[i]->supportedDevices[j]->matches(deviceType, version))
                {
                    deviceIndex = i;
                    //_devices[i].reset(); // not correct if there are devices loaded from xml files

                    device = CloneDevice(_devices[i]);
                    device->hasBattery = service->HasBattery();
                    supportedDevice = device->supportedDevices[j];

                    // if there are, a 'cleanup' should be done, for things added by a previous 'AddDevice' (for a previous version)
                    // but the things loaded from xml should be left alone

                    CleanupDevice(device);

                    break;
                }
            }
        }
    }


    if (deviceIndex < 0)
    {
        GD::out.printDebug("No supported device description was found, creating a new generic one");

        device = std::make_shared<HomegearDevice>(_bl);
        // should copy here some things from modelDevice

        device->runProgram = modelDevice->runProgram;
        device->hasBattery = service->HasBattery();

        // start filling up info from service and classes
        device->version = 0;

        supportedDevice = std::make_shared<SupportedDevice>(_bl);

        supportedDevice->id = std::to_string(id);
        supportedDevice->typeNumber = deviceType;

        ZWAVEXml::ZWAVEGenericDevice zdevice;
        zdevice.key = service->GetGenericDevice();
        auto gendevit = classes->genericDevices.find(zdevice);
        if (gendevit != classes->genericDevices.end())
        {
            supportedDevice->description = gendevit->help;

            if (service->info.size() > 1)
            {
                ZWAVEXml::ZWAVEDevice specdev;
                specdev.key = service->GetSpecificDevice();
                auto specdevit = gendevit->specificDevices.find(specdev);
                if (specdevit != gendevit->specificDevices.end())
                    supportedDevice->description += " : " + specdevit->help;
            }
        }

        device->supportedDevices.push_back(supportedDevice);
    }



    {
        std::lock_guard<std::mutex> lock(devicesMutex);

        // properties
        device->receiveModes = (service->IsWakeupDevice() ? BaseLib::DeviceDescription::HomegearDevice::ReceiveModes::Enum::wakeUp : BaseLib::DeviceDescription::HomegearDevice::ReceiveModes::Enum::always);

        //if (deviceIndex < 0)
            _devices.push_back(device);
        //else
        // _devices[deviceIndex] = device;
    }

    bool hasBasicClass = false;

    GD::out.printDebug("Adding channel zero");

    // copy the '0' function
    uint32_t channelNo = 0;

    if (modelDevice->functions.find(0) == modelDevice->functions.end())
    {
        PFunction function = std::make_shared<ZWAVEFunction>(_bl);
        function->channel = 0;
        function->type = std::string("ZWAVE_CHANNEL_0");
        device->functions[0] = function;
    }
    else
        device->functions[0] = CloneFunction(modelDevice->functions[0]);

    AddConfigReadonlyParameter(device->functions[0], "IP_ADDRESS", false);
    AddConfigReadonlyParameter(device->functions[0], "PEER_ID", false);
    AddConfigReadonlyParameter(device->functions[0], "SERVICE_NAME", true);
    AddConfigReadonlyParameter(device->functions[0], "SERVICE_HOSTNAME", true);
    AddConfigReadonlyParameter(device->functions[0], "MANUFACTURER_ID", false);
    AddConfigReadonlyParameter(device->functions[0], "PRODUCT_TYPE", false);
    AddConfigReadonlyParameter(device->functions[0], "PRODUCT_ID", false);
    AddConfigReadonlyParameter(device->functions[0], "NODE_PORT", false);
    AddConfigReadonlyParameter(device->functions[0], "NODE_ID", false);
    AddConfigReadonlyParameter(device->functions[0], "ENDPOINT_ID", false);
    AddConfigReadonlyBoolParameter(device->functions[0], "SECURE");

    AddConfigReadonlyBoolParameter(device->functions[0], "SECURE2");
    AddConfigReadonlyBoolParameter(device->functions[0], "SUPPORTSECURITY2");
    AddConfigReadonlyParameter(device->functions[0], "SECURE2LEVEL", false);

    AddConfigReadonlyBoolParameter(device->functions[0], "LISTENING");

    AddConfigReadonlyParameter(device->functions[0], "LIBRARY_TYPE", false);
    AddConfigReadonlyParameter(device->functions[0], "PROTOCOL_VERSION", false);
    AddConfigReadonlyParameter(device->functions[0], "PROTOCOL_SUBVERSION", false);
    AddConfigReadonlyParameter(device->functions[0], "APPLICATION_VERSION", false);
    AddConfigReadonlyParameter(device->functions[0], "APPLICATION_SUBVERSION", false);
    AddConfigReadonlyParameter(device->functions[0], "HARDWARE_VERSION", false);

    AddConfigReadonlyParameter(device->functions[0], "BASIC_DEVICE_TYPE", false);
    AddConfigReadonlyParameter(device->functions[0], "GENERIC_DEVICE_TYPE", false);
    AddConfigReadonlyParameter(device->functions[0], "SPECIFIC_DEVICE_TYPE", false);
    AddConfigReadonlyParameter(device->functions[0], "BASIC_DEVICE_NAME", true);
    AddConfigReadonlyParameter(device->functions[0], "GENERIC_DEVICE_NAME", true);
    AddConfigReadonlyParameter(device->functions[0], "SPECIFIC_DEVICE_NAME", true);
    AddConfigReadonlyParameter(device->functions[0], "BASIC_DEVICE_DESC", true);
    AddConfigReadonlyParameter(device->functions[0], "GENERIC_DEVICE_DESC", true);
    AddConfigReadonlyParameter(device->functions[0], "SPECIFIC_DEVICE_DESC", true);

    AddConfigReadonlyBoolParameter(device->functions[0], "MULTI_CHANNEL");
    AddConfigReadonlyParameter(device->functions[0], "CHANNELS", false);

    AddReadonlyBoolParameter(device->functions[0], "CONFIG_PENDING");
    AddReadonlyBoolParameter(device->functions[0], "UNREACH");
    AddBoolParameter(device->functions[0], "STICKY_UNREACH");
    if (service->HasBattery())
        AddReadonlyBoolParameter(device->functions[0], "LOWBAT");

    // TODO: maybe deep copy or something, because a match between some ids in the 'model' and the dynamically generated can mess things up by altering the 'model'

    // now copy the other functions

    GD::out.printDebug("Cloning functions");

    for (const auto& func : modelDevice->functions)
    {
        if (0 == func.second->channel)
            continue; // already dealt with
        device->functions[func.second->channel] = CloneFunction(func.second);
    }

    // now the rest

    GD::out.printDebug("Copying packets by id");

    for (auto it = modelDevice->packetsById.begin(); it != modelDevice->packetsById.end(); ++it)
    {
        device->packetsById[it->second->id] = it->second;
    }

    //GD::out.printDebug("There are " + std::to_string(modelDevice->packetsByMessageType.size()) + " packets already existing in the model device");
    GD::out.printDebug("Copying packets by message type");

    for (auto it = modelDevice->packetsByMessageType.begin(); it != modelDevice->packetsByMessageType.end(); ++it)
    {
        device->packetsByMessageType.insert(std::pair<uint32_t, BaseLib::DeviceDescription::PPacket>(it->second->type, it->second));
    }

    GD::out.printDebug("Copying packets by function");

    for (auto it = modelDevice->packetsByFunction1.begin(); it != modelDevice->packetsByFunction1.end(); ++it)
    {
        device->packetsByFunction1.insert(std::pair<std::string, BaseLib::DeviceDescription::PPacket>(it->second->function1, it->second));
    }

    for (auto it = modelDevice->packetsByFunction2.begin(); it != modelDevice->packetsByFunction2.end(); ++it)
    {
        device->packetsByFunction2.insert(std::pair<std::string, BaseLib::DeviceDescription::PPacket>(it->second->function2, it->second));
    }

    GD::out.printDebug("Copying value request packets");

    for (auto it = modelDevice->valueRequestPackets.begin(); it != modelDevice->valueRequestPackets.end(); ++it)
    {
        for (auto iit = it->second.begin(); iit != it->second.end(); ++iit)
        {
            device->valueRequestPackets[it->first][iit->first] = iit->second;
        }
    }

    // keep the channels separated from the ones from xml files (except the channel 0)
    for (const auto& func : device->functions)
        channelNo = std::max(channelNo, func.second->channel);
    ++channelNo;

    GD::out.printDebug("Dealing with regular command classes");

    for (unsigned int i = 2; i < service->info.size(); ++i)
    {
        uint8_t key = service->info[i];

        if (ZWAVEXml::ZWAVECmdClasses::ShouldBeExposed(key))
        {
            if (0xEF == key)
                break; // do not care for control classes

            // here version of the class should be used - I'll do that after having the version retrieved from the node

            int ver = service->GetSupportedClassVersion(key);
            if (!ver)
                ver = 1;

            auto pcmdcls = classes->GetClass(key, ver);
            if (pcmdcls && pcmdcls->commands.size()) // ignore empty command classes
            {
                if (0x20 == pcmdcls->key)
                    hasBasicClass = true;

                AddFunction(device, channelNo, pcmdcls);

                ++channelNo;
            }
            else
                GD::out.printDebug("Unknown class: " + BaseLib::HelperFunctions::getHexString((int)key) + " for version: " + std::to_string(ver));
        }

        if (!service->isSerial)
            i += ZWAVEXml::ZWAVECmdClasses::NumberOfFollowingParams(key);
    }

    // now the secure classes
    GD::out.printDebug("Dealing with secure command classes");

    for (unsigned int i = 0; i < service->secureClasses.size(); ++i)
    {
        uint8_t key = service->secureClasses[i];

        if (service->SupportsCommandClassNonSecure(key))
            continue; // it was already added by the non secure code above

        if (ZWAVEXml::ZWAVECmdClasses::ShouldBeExposed(key))
        {
            if (0xEF == key)
                break; // do not care for control classes

            // here version of the class should be used - I'll do that after having the version retrieved from the node

            int ver = service->GetSupportedClassVersion(key);
            if (!ver)
                ver = 1;

            auto pcmdcls = classes->GetClass(key, ver);
            if (pcmdcls && pcmdcls->commands.size()) // ignore empty command classes
            {
                if (0x20 == pcmdcls->key)
                    hasBasicClass = true;

                AddFunction(device, channelNo, pcmdcls);

                ++channelNo;
            }
            else
                GD::out.printDebug("Unknown class: " + BaseLib::HelperFunctions::getHexString((int)key) + " for version: " + std::to_string(ver));
        }

        if (!service->isSerial)
            i += ZWAVEXml::ZWAVECmdClasses::NumberOfFollowingParams(key);
    }



    // add the COMMAND_CLASS_BASIC even if not advertised, it is required to be supported
    // for the gateway it is not added because the command does not make sense
    if (!hasBasicClass && !service->IsGateway())
    {
        GD::out.printDebug("Adding basic command class");

        auto pcmdcls = classes->GetClass(0x20, 0x01);
        if (pcmdcls && pcmdcls->commands.size())
            AddFunction(device, channelNo, pcmdcls);

        /*
        ZWAVEXml::ZWAVECmdClass theclass;
        theclass.key = 0x20;
        theclass.version = 1;

        PFunction function = std::make_shared<ZWAVEFunction>(_bl);
        function->channel = channelNo;
        function->type = "ZWAVE_CHANNEL_COMMAND_CLASS_BASIC";
        function->variablesId = "zwave_values_COMMAND_CLASS_BASIC";

        device->functions[function->channel] = function;

        auto cmdclsit = classes->classes.find(theclass);
        if (cmdclsit != classes->classes.end())
        {
            for (const auto& cmd : cmdclsit->commands)
                AddPacket(device, channelNo, *cmdclsit, cmd);

            for (const auto& cmdpack : cmdclsit->getSetReportMap)
                AddPackets(device, channelNo, *cmdclsit, cmdpack.second);
        }
        */
    }

    return device;
}


void ZWAVEDevicesDescription::AddFunction(std::shared_ptr<HomegearDevice> device, int channelNo, const ZWAVEXml::ZWAVECmdClass* pcmdcls)
{
    PFunction function = std::make_shared<ZWAVEFunction>(_bl);
    function->channel = channelNo;
    function->type = std::string("ZWAVE_CHANNEL_") + pcmdcls->name/*std::to_string(channelNo)*/;

    unsigned int nrCfgCmds = pcmdcls->NumberOfConfigCommands();

    if (nrCfgCmds || ZWAVEXml::ZWAVECmdClasses::IsConfigClass(pcmdcls->key))
    {
        function->configParametersId = std::string("zwave_config_") + pcmdcls->name/*std::to_string(channelNo)*/;
        if (!function->configParameters)
            function->configParameters = std::make_shared<ConfigParameters>(_bl);
    }

    if (nrCfgCmds < pcmdcls->commands.size() && !ZWAVEXml::ZWAVECmdClasses::IsConfigClass(pcmdcls->key))
    {
        function->variablesId = std::string("zwave_values_") + pcmdcls->name/*std::to_string(channelNo)*/;
        if (!function->variables)
            function->variables = std::make_shared<Variables>(_bl);
    }


    // parameters ordered and parameters in 'variables' member for function should be filled, too
    // similarly for configParameters

    // also those should appear in 'parameterGroups'?

    device->functions[function->channel] = function;

    // deal with each command from the class

    // each one will add a 'packet'
    for (const auto& cmd : pcmdcls->commands)
        AddPacket(device, channelNo, *pcmdcls, cmd);


    for (const auto& cmdpack : pcmdcls->getSetReportMap)
        AddPackets(device, channelNo, *pcmdcls, cmdpack.second);

    // maybe also associatedVariables ???

    for(Parameters::iterator j = function->variables->parameters.begin(); j != function->variables->parameters.end(); ++j)
    {
        for(std::vector<std::shared_ptr<Parameter::Packet>>::iterator k = j->second->getPackets.begin(); k != j->second->getPackets.end(); ++k)
        {
            PacketsById::iterator packetIterator = device->packetsById.find((*k)->id);
            if(packetIterator != device->packetsById.end())
            {
                packetIterator->second->associatedVariables.push_back(j->second);
                if(function->physicalChannelIndexOffset != 0)
                    packetIterator->second->channelIndexOffset = function->physicalChannelIndexOffset;
                device->valueRequestPackets[function->channel][(*k)->id] = packetIterator->second;
            }
        }
        for(std::vector<std::shared_ptr<Parameter::Packet>>::iterator k = j->second->setPackets.begin(); k != j->second->setPackets.end(); ++k)
        {
            PacketsById::iterator packetIterator = device->packetsById.find((*k)->id);
            if(packetIterator != device->packetsById.end())
            {
                packetIterator->second->associatedVariables.push_back(j->second);
                if(function->physicalChannelIndexOffset != 0)
                    packetIterator->second->channelIndexOffset = function->physicalChannelIndexOffset;
            }
        }
        for(std::vector<std::shared_ptr<Parameter::Packet>>::iterator k = j->second->eventPackets.begin(); k != j->second->eventPackets.end(); ++k)
        {
            PacketsById::iterator packetIterator = device->packetsById.find((*k)->id);
            if(packetIterator != device->packetsById.end())
            {
                packetIterator->second->associatedVariables.push_back(j->second);
                if(function->physicalChannelIndexOffset != 0)
                    packetIterator->second->channelIndexOffset = function->physicalChannelIndexOffset;
            }
        }
    }


    for(Parameters::iterator j = function->configParameters->parameters.begin(); j != function->configParameters->parameters.end(); ++j)
    {
        for(std::vector<std::shared_ptr<Parameter::Packet>>::iterator k = j->second->getPackets.begin(); k != j->second->getPackets.end(); ++k)
        {
            PacketsById::iterator packetIterator = device->packetsById.find((*k)->id);
            if(packetIterator != device->packetsById.end())
            {
                packetIterator->second->associatedVariables.push_back(j->second);
                if(function->physicalChannelIndexOffset != 0)
                    packetIterator->second->channelIndexOffset = function->physicalChannelIndexOffset;
                device->valueRequestPackets[function->channel][(*k)->id] = packetIterator->second;
            }
        }
        for(std::vector<std::shared_ptr<Parameter::Packet>>::iterator k = j->second->setPackets.begin(); k != j->second->setPackets.end(); ++k)
        {
            PacketsById::iterator packetIterator = device->packetsById.find((*k)->id);
            if(packetIterator != device->packetsById.end())
            {
                packetIterator->second->associatedVariables.push_back(j->second);
                if(function->physicalChannelIndexOffset != 0)
                    packetIterator->second->channelIndexOffset = function->physicalChannelIndexOffset;
            }
        }
        for(std::vector<std::shared_ptr<Parameter::Packet>>::iterator k = j->second->eventPackets.begin(); k != j->second->eventPackets.end(); ++k)
        {
            PacketsById::iterator packetIterator = device->packetsById.find((*k)->id);
            if(packetIterator != device->packetsById.end())
            {
                packetIterator->second->associatedVariables.push_back(j->second);
                if(function->physicalChannelIndexOffset != 0)
                    packetIterator->second->channelIndexOffset = function->physicalChannelIndexOffset;
            }
        }
    }
}

void ZWAVEDevicesDescription::AddPacket(BaseLib::DeviceDescription::PHomegearDevice device, int channelNo, const ZWAVEXml::ZWAVECmdClass& cls, const ZWAVEXml::ZWAVECmd& cmd)
{
    // needs special handling
    if (cmd.IsGetSetReport())
        return;

    BaseLib::DeviceDescription::PPacket packet = std::make_shared<ZWAVEDescPacket>(_bl);

    packet->id = cls.name + "." + cmd.name;
    packet->direction = (cmd.IsReport() ? BaseLib::DeviceDescription::Packet::Direction::toCentral : BaseLib::DeviceDescription::Packet::Direction::fromCentral);
    packet->channel = channelNo;
    packet->type = GetType(cls.key, cmd.key);
    packet->subtype = cls.version;
    packet->repeat = false;

    auto function = device->functions[channelNo];

    // add variables

    bool isConfig = (ZWAVEXml::ZWAVECmdClasses::IsConfigClass(cls.key) || cmd.IsConfigCommand());

    for (const auto& param : cmd.parameters)
    {
        if (param.name == "Seq. No" || param.name == "Marker")
            continue;

        std::shared_ptr<ZWAVEParameter> parameter = (isConfig ? std::make_shared<ZWAVEParameter>(_bl, function->configParameters, &param) : std::make_shared<ZWAVEParameter>(_bl, function->variables, &param));

        parameter->channelNo = channelNo;
        parameter->isConfig = isConfig;

        parameter->id = cmd.name + "." + ZWAVEXml::ZWAVECmdClasses::TransformNameToHomegear(param.name);

        parameter->metadata = param.name;
        parameter->description = param.comment;

        parameter->readable = true;

        const bool writeable = cmd.IsSet() || cmd.IsGet() || !cmd.IsReport();
        parameter->writeable = writeable;

        // logical, physical, cast... later
        SetLogicalAndPhysical(parameter, &param);

        AddParamPacket(packet->id, &cmd, parameter);
        AddParameter(function, parameter, isConfig);

        AddSubparams(function, parameter, isConfig, &param);
    }

    // if it's a 'notification' command - it has no variables
    if (cmd.IsNotification())
    {
        std::shared_ptr<ZWAVEParameter> parameter = (isConfig ? std::make_shared<ZWAVEParameter>(_bl, function->configParameters, nullptr) : std::make_shared<ZWAVEParameter>(_bl, function->variables, nullptr));

        parameter->channelNo = channelNo;
        parameter->isConfig = isConfig;

        parameter->id = cmd.name + ".ACTION";

        parameter->metadata = "NOTIFICATION";
        parameter->description = "NOTIFICATION";

        parameter->readable = false;
        parameter->writeable = true; // probably should allow to send this 'notification' from homegear to the node, might be a command, not only an event

        SetLogicalAndPhysicalAction(parameter);

        parameter->physical->operationType = BaseLib::DeviceDescription::IPhysical::OperationType::command;

        AddParamPacket(packet->id, &cmd, parameter);
        AddParameter(function, parameter, isConfig);
    }

    // here binary payload should be filled?

    SetDevicePacket(device, packet);
}


void ZWAVEDevicesDescription::AddSubparams(PFunction function, PParameter parameter, bool isConfig, const ZWAVEXml::ZWAVECmdParam* param)
{
    if (!param)
        return;

    // TODO: handle all 'complex' values that can have 'subvalues' to ease up setting/getting them
    // the simple ones don't need such parameters
    // for example BYTE, CONST, WORD, DWORD, BIT_24 and probably MULTI_ARRAY and ARRAY are simple and should not need this

    // CONST is just a byte but it has an enumeration that says what each value represents - more complex than ENUM, has flagmasks
    // ENUM is again just one byte, but like a CONST, it has an enumeration attached to it that says what the value represents, simple enums, not many such values exist
    // ENUM_ARRAY is just an array of enums, it's just as a regular array, but each value is some enum as before, simple, should not need special handling

    // MULTI_ARRAY is again just one byte, it just have an odd interpretation and description, based on some other value in the packet - I don't see how it could be handled with subparams

    // MARKER is one or two bytes signifying an end of something and beginning of something else, they are usually handled automatically and should not be handled here as having sub values

    // TODO: Look more into the following: BITMASK, CONST, VARIANT_GROUP
    // VARIANT_GROUP can be a nightmare and I have no idea yet if and how should be handled here - currently it's exposed as a logical array - 'translated' as an array of structs

    // VARIANT is just an array with a specified (variable) length, either in a previous parameter or with a marker at the end or until the packet ends - no need to handle it here

    // BITMASK is quite ugly because it's not consistent in the xml file - it's an array of bytes but the interpretation differs depending on various factors

    // STRUCT_BYTE is just one byte but it's composed of 'fields' that are masked and shifted, so expose each of them as a separate parameter
    if (ZWAVEXml::ZWAVECmdParam::Type::STRUCT_BYTE == param->type)
    {
        for (auto &prm : param->parameters) // parameters are 'bit params': either bit 'fields', bit flags, or field 'enums'
        {
            if (prm.name == "Res" || prm.name.substr(0, 8) == "Reserved")
                continue;

            std::shared_ptr<ZWAVEParameter> childparameter = (isConfig ? std::make_shared<ZWAVEParameter>(_bl, function->configParameters, &prm) : std::make_shared<ZWAVEParameter>(_bl, function->variables, &prm));
            childparameter->parentParameter = std::dynamic_pointer_cast<ZWAVEParameter>(parameter);

            childparameter->channelNo = function->channel;
            childparameter->isConfig = isConfig;

            childparameter->id = parameter->id + "__" + ZWAVEXml::ZWAVECmdClasses::TransformNameToHomegear(prm.name);

            childparameter->metadata = prm.name;
            childparameter->description = prm.comment;

            childparameter->readable = parameter->readable;
            childparameter->writeable = parameter->writeable;

            // logical, physical, cast... later
            SetLogicalAndPhysical(childparameter, &prm);

            // the above sets the wrong index, copy the one from parent
            if (parameter->physical)
            {
                childparameter->physical->startIndex = param->key;
                if (parameter->writeable && param->isLastParam)
                    childparameter->physical->operationType = IPhysical::OperationType::Enum::command;
                else
                    childparameter->physical->operationType = IPhysical::OperationType::Enum::store;
            }

            childparameter->getPackets = parameter->getPackets;
            childparameter->setPackets = parameter->setPackets;
            childparameter->eventPackets = parameter->eventPackets;
            AddParameter(function, childparameter, isConfig);
        }
    }
    // BITMASK is quite nasty, it has no consistency in the classes xml file

    //VARIANT and VARIANT groups are also quite nasty, I'm not really sure if and how they should be handled here
}


void ZWAVEDevicesDescription::AddPackets(BaseLib::DeviceDescription::PHomegearDevice device, int channelNo, const ZWAVEXml::ZWAVECmdClass& cls, const ZWAVEXml::ZWAVECmdGetSetReportCommands& cmds)
{
    BaseLib::DeviceDescription::PPacket getPacket;
    BaseLib::DeviceDescription::PPacket setPacket;
    BaseLib::DeviceDescription::PPacket reportPacket;

    if (cmds.getCmd)
    {
        getPacket =  std::make_shared<ZWAVEDescPacket>(_bl);
        getPacket->channel = channelNo;
        getPacket->direction = Packet::Direction::fromCentral;

        getPacket->id = cls.name + "." + cmds.getCmd->name;
        getPacket->type = GetType(cls.key, cmds.getCmd->key);
        getPacket->subtype = cls.version;
        getPacket->repeat = false;

        if (cmds.reportCmd)
        {
            getPacket->responseType = GetType(cls.key, cmds.reportCmd->key);
            getPacket->responseTypeId = cls.name + "." + cmds.reportCmd->name;
        }
    }

    if (cmds.setCmd)
    {
        setPacket = std::make_shared<ZWAVEDescPacket>(_bl);
        setPacket->channel = channelNo;
        setPacket->direction = Packet::Direction::fromCentral;

        setPacket->id = cls.name + "." + cmds.setCmd->name;
        setPacket->type = GetType(cls.key, cmds.setCmd->key);
        setPacket->subtype = cls.version;
        setPacket->repeat = false;
    }

    if (cmds.reportCmd)
    {
        reportPacket = std::make_shared<ZWAVEDescPacket>(_bl);
        reportPacket->channel = channelNo;
        reportPacket->direction = Packet::Direction::toCentral;

        reportPacket->id = cls.name + "." + cmds.reportCmd->name;
        reportPacket->type = GetType(cls.key, cmds.reportCmd->key);
        reportPacket->subtype = cls.version;
        reportPacket->repeat = false;

        if (cmds.reportCmd->parameters.size() == 0)
            _bl->out.printDebug("WARNING: Report from get/set/report group has no parameters! Report: " + cls.name + "." + cmds.reportCmd->name);
    }


    auto function = device->functions[channelNo];

    bool isConfig = (ZWAVEXml::ZWAVECmdClasses::IsConfigClass(cls.key) ||
                     (cmds.getCmd && cmds.getCmd->IsConfigCommand()) ||
                     (cmds.setCmd && cmds.setCmd->IsConfigCommand()) ||
                     (cmds.reportCmd && cmds.reportCmd->IsConfigCommand()));

    for (const auto& param : cmds.paramsNameMap)
    {
        if (param.first == "Seq. No" || param.first == "Marker")
            continue;

        std::shared_ptr<ZWAVEParameter> parameter = (isConfig ? std::make_shared<ZWAVEParameter>(_bl, function->configParameters, param.second.param) : std::make_shared<ZWAVEParameter>(_bl, function->variables, param.second.param));

        parameter->channelNo = channelNo;
        parameter->isConfig = isConfig;

        parameter->id = cmds.name + "." + ZWAVEXml::ZWAVECmdClasses::TransformNameToHomegear(param.first);

        parameter->metadata = param.first;
        parameter->description = param.second.param->comment;

        if (param.second.m_hasReport || !(param.second.m_hasSet && param.second.m_hasGet))
            parameter->readable = true;
        else
            parameter->readable = false;

        if ((param.second.m_hasSet || param.second.m_hasGet) && param.first != "Seq. No" && param.first != "Marker")
            parameter->writeable = true;
        else
            parameter->writeable = false;

        if (!parameter->writeable)
            parameter->readable = true;

        if (!param.second.m_hasSet && !param.second.m_hasGet && !param.second.m_hasReport)
            parameter->writeable = true;

        if (param.second.m_hasSet && cmds.setCmd)
            AddParamPacket(setPacket->id, cmds.setCmd, parameter);
        else if (param.second.m_hasSet && !cmds.setCmd)
            _bl->out.printDebug("Parameter with 'set' but no 'set' command was found");

        if (param.second.m_hasGet && cmds.getCmd)
            AddParamPacket(getPacket->id, cmds.getCmd, parameter);
        else if (param.second.m_hasGet && !cmds.getCmd)
            _bl->out.printDebug("Parameter with 'get' but no 'get' command was found");

        if (param.second.m_hasReport && cmds.reportCmd)
            AddParamPacket(reportPacket->id, cmds.reportCmd, parameter);
        else if (param.second.m_hasReport && !cmds.reportCmd)
            _bl->out.printDebug("Parameter with 'report' but no 'report' command was found");

        SetLogicalAndPhysical(parameter, param.second.param);

        AddParameter(function, parameter, isConfig);

        AddSubparams(function, parameter, isConfig, param.second.param);
    }


    if (cmds.getCmd)
        SetDevicePacket(device, getPacket);
    if (cmds.setCmd)
        SetDevicePacket(device, setPacket);
    if (cmds.reportCmd)
        SetDevicePacket(device, reportPacket);
}

bool ZWAVEDevicesDescription::IsDefaultValue1(PParameter parameter, const ZWAVEXml::ZWAVECmdParam* param)
{
    if (!parameter)
        return false;

    if (parameter->id == "CONFIGURATION.PARAMETER_NUMBER" || parameter->id == "CENTRAL_SCENE_NOTIFICATION.SCENE_NUMBER" ||
            parameter->id == "THERMOSTAT_SETPOINT.LEVEL" ||
            parameter->id == "COMMAND_SCHEDULE.SCHEDULE_ID" || parameter->id == "SCHEDULE_STATE.SCHEDULE_ID" ||
            parameter->id == "SWITCH_COLOR.COLOR_COMPONENT_ID" ||
            (parameter->id.size() >= 19 && parameter->id.substr(parameter->id.size() - 19) == "GROUPING_IDENTIFIER") ||
            (parameter->id.size() >= 8 && parameter->id.substr(parameter->id.size() - 8) == "GROUP_ID") ||
            (parameter->id.size() >= 8 && parameter->id.substr(parameter->id.size() - 8) == "SCENE_ID") ||
            (param && param->IsNodeEncapsulationType()))
        return true;

    return false;
}


void ZWAVEDevicesDescription::SetLogicalAndPhysicalInteger(PParameter parameter, uint32_t minval, uint32_t maxval, const ZWAVEXml::ZWAVECmdParam* param)
{
    BaseLib::DeviceDescription::PLogicalInteger logical = std::make_shared<BaseLib::DeviceDescription::LogicalInteger>(_bl);
    BaseLib::DeviceDescription::PPhysicalInteger physical = std::make_shared<BaseLib::DeviceDescription::PhysicalInteger>(_bl);

    logical->minimumValue = (0xffffffff == maxval ? -2147483648 : minval);
    logical->maximumValue = (0xffffffff == maxval ? 2147483647 : maxval);

    physical->sizeDefined = true;

    if (0xff == maxval)
        physical->size = 1;
    else if (0xffff == maxval)
        physical->size = 2;
    else if (0xffffff == maxval)
        physical->size = 3;
    else
        physical->size = 4;

    logical->defaultValue = (IsDefaultValue1(parameter, param) ? 1 : 0);

    if (parameter->id == "ALARM.ZWAVE_ALARM_TYPE" || parameter->id == "NOTIFICATION.NOTIFICATION_TYPE" || parameter->id == "BASIC.VALUE" /*|| parameter->id == "NOTIFICATION.V1_ALARM_TYPE" || parameter->id == "NOTIFICATION.EVENT"*/)
        logical->defaultValue = 0xFF;
//    else if (parameter->id == "THERMOSTAT_SETPOINT_CAPABILITIES.PROPERTIES1")
//        logical->defaultValue = 0x2;

    // I should actually grab them from 'get'????
    if (param && logical->defaultValue == 0 && parameter->id != "NOTIFICATION.NOTIFICATION_TYPE")
    {
        for (const auto& p : param->parameters)
        {
            if (p.name.substr(0, 8) != "Reserved")
            {
                logical->defaultValue = p.mask;
                if (ZWAVEXml::ZWAVECmdParam::Type::STRUCT_BYTE == param->type)
                    logical->defaultValue = p.mask >> p.shifter;
                //break;
            }
        }
    }
    //physical->endianess = IPhysical::Endianess::Enum::little;


    parameter->logical = logical;
    parameter->physical = physical;
}

void ZWAVEDevicesDescription::SetLogicalAndPhysicalEnum(PParameter parameter, const ZWAVEXml::ZWAVECmdParam* param)
{
    BaseLib::DeviceDescription::PLogicalEnumeration logical = std::make_shared<BaseLib::DeviceDescription::LogicalEnumeration>(_bl);
    BaseLib::DeviceDescription::PPhysicalInteger physical = std::make_shared<BaseLib::DeviceDescription::PhysicalInteger>(_bl);


    logical->minimumValue = 0;
    logical->maximumValue = param->enums.size() - 1;

    int maxVal = logical->maximumValue;

    bool defvalset = false;
    for (const auto& enumval : param->enums)
    {
        logical->values.push_back(BaseLib::DeviceDescription::EnumerationValue(enumval.name, enumval.value));

        if (enumval.value > maxVal)
            maxVal = enumval.value;

        if ((!defvalset && enumval.name.substr(0, 8) != "Reserved" && enumval.name.substr(0, 13) != "not supported") || enumval.name == "First")
        {
            logical->defaultValue = enumval.value;
            defvalset = true;
        }
    }

    if (maxVal > logical->maximumValue)
        logical->maximumValue = maxVal;

    if (IsDefaultValue1(parameter, param))
        logical->defaultValue = 1; // override what's set above for special values
    else if (parameter->id == "SWITCH_ALL.MODE")
        logical->defaultValue = 0xFF;

    parameter->logical = logical;
    parameter->physical = physical;
}


void ZWAVEDevicesDescription::SetLogicalAndPhysicalString(PParameter parameter)
{
    parameter->logical = std::make_shared<BaseLib::DeviceDescription::LogicalString>(_bl);
    parameter->physical = std::make_shared<BaseLib::DeviceDescription::PhysicalString>(_bl);
}

void ZWAVEDevicesDescription::SetLogicalAndPhysicalArray(PParameter parameter)
{
    parameter->logical = std::make_shared<BaseLib::DeviceDescription::LogicalArray>(_bl);
    parameter->physical = std::make_shared<BaseLib::DeviceDescription::Physical>(_bl);
}


void ZWAVEDevicesDescription::SetLogicalAndPhysicalStruct(PParameter parameter)
{
    if (IsDefaultValue1(parameter, NULL))
        parameter->logical = std::make_shared<ZWAVELogicalStructDefaultOne>(_bl);
    else if (parameter->id == "THERMOSTAT_SETPOINT_CAPABILITIES.PROPERTIES1")
        parameter->logical = std::make_shared<ZWAVELogicalStructDefaultThermostat>(_bl);
    else
        parameter->logical = std::make_shared<BaseLib::DeviceDescription::LogicalStruct>(_bl);

    parameter->physical = std::make_shared<BaseLib::DeviceDescription::Physical>(_bl);
}

void ZWAVEDevicesDescription::SetLogicalAndPhysicalDouble(PParameter parameter)
{
    parameter->logical = std::make_shared<BaseLib::DeviceDescription::LogicalDecimal>(_bl);
    parameter->physical = std::make_shared<BaseLib::DeviceDescription::Physical>(_bl);
}


void ZWAVEDevicesDescription::SetLogicalAndPhysicalBool(PParameter parameter)
{
    parameter->logical = std::make_shared<BaseLib::DeviceDescription::LogicalBoolean>(_bl);
    parameter->physical = std::make_shared<BaseLib::DeviceDescription::Physical>(_bl);
}


void ZWAVEDevicesDescription::SetLogicalAndPhysicalAction(PParameter parameter)
{
    parameter->logical = std::make_shared<BaseLib::DeviceDescription::LogicalAction>(_bl);
    parameter->physical = std::make_shared<BaseLib::DeviceDescription::PhysicalInteger>(_bl);
}





void ZWAVEDevicesDescription::SetLogicalAndPhysical(PParameter parameter, const ZWAVEXml::ZWAVECmdParam* param)
{
    if (!param || !parameter)
        return;


    switch(param->type)
    {
    case ZWAVEXml::ZWAVECmdParam::Type::BYTE:
        if (param->enums.size())
            SetLogicalAndPhysicalEnum(parameter, param);
        else
            SetLogicalAndPhysicalInteger(parameter, 0, 0xff, param);
        break;
    case ZWAVEXml::ZWAVECmdParam::Type::WORD:
        SetLogicalAndPhysicalInteger(parameter, 0, 0xffff, param);
        break;
    case ZWAVEXml::ZWAVECmdParam::Type::DWORD:
        if (param->precisionSizeScaleParam)
            SetLogicalAndPhysicalDouble(parameter);
        else
            SetLogicalAndPhysicalInteger(parameter, 0, 0xffffffff, param);
        break;
    case ZWAVEXml::ZWAVECmdParam::Type::BIT_24:
        SetLogicalAndPhysicalInteger(parameter, 0, 0xffffff, param);
        break;

    case ZWAVEXml::ZWAVECmdParam::Type::ENUM:
    case ZWAVEXml::ZWAVECmdParam::Type::CONST:
        SetLogicalAndPhysicalEnum(parameter, param);
        break;


    case ZWAVEXml::ZWAVECmdParam::Type::VARIANT:
    case ZWAVEXml::ZWAVECmdParam::Type::ARRAY:
        if (ZWAVEXml::ZWAVECmdParam::DISPLAY_ASCII == param->display)
            SetLogicalAndPhysicalString(parameter);
        else if (param->precisionSizeScaleParam)
            SetLogicalAndPhysicalDouble(parameter);
        else
            SetLogicalAndPhysicalArray(parameter);
        break;



    case ZWAVEXml::ZWAVECmdParam::Type::STRUCT_BYTE:
        // might be implemented with a 'struct' or in the worst case scenario with integer
        SetLogicalAndPhysicalStruct(parameter);
        //SetLogicalAndPhysicalInteger(parameter, 0, 0xff, param); // for now

        break;

    case ZWAVEXml::ZWAVECmdParam::Type::BITMASK:
        // an array of bytes with specified bitflags
        SetLogicalAndPhysicalArray(parameter);
        break;

    // there is a single case of this type in the xml file - it's an array of 'enums'
    case ZWAVEXml::ZWAVECmdParam::Type::ENUM_ARRAY:
        SetLogicalAndPhysicalArray(parameter);
        break;

    // not many cases, but they exist - just a byte, but odd interpretation
    case ZWAVEXml::ZWAVECmdParam::Type::MULTI_ARRAY:
        SetLogicalAndPhysicalInteger(parameter, 0, 0xff, param);
        break;


    // this is a group of params, the problem is that they might be repeated in the data
    // that is, in general it's an array of structs
    case ZWAVEXml::ZWAVECmdParam::Type::VARIANT_GROUP:
        SetLogicalAndPhysicalArray(parameter);
        break;

    default:
        break;
    }

    if (parameter->physical)
    {
        parameter->physical->startIndex = param->key;
        if (parameter->writeable && param->isLastParam)
            parameter->physical->operationType = IPhysical::OperationType::Enum::command;
        else
            parameter->physical->operationType = IPhysical::OperationType::Enum::store;
    }
}



void ZWAVEDevicesDescription::AddParamPacket(const std::string& id, const ZWAVEXml::ZWAVECmd* cmd, PParameter parameter)
{
    if (!cmd)
        return;

    std::shared_ptr<Parameter::Packet> paramPacket = std::make_shared<Parameter::Packet>();
    paramPacket->id = id;

    if (cmd->IsGet())
    {
        paramPacket->type = Parameter::Packet::Type::Enum::get;
        parameter->getPackets.push_back(paramPacket);
    }
    else if (cmd->IsSet())
    {
        paramPacket->type = Parameter::Packet::Type::Enum::set;
        parameter->setPackets.push_back(paramPacket);
    }
    else
    {
        paramPacket->type = Parameter::Packet::Type::Enum::event;
        parameter->eventPackets.push_back(paramPacket);
    }
}


void ZWAVEDevicesDescription::AddParameter(PFunction function, PParameter parameter, bool config)
{
    if (config)
    {
        if (function->configParameters->parameters.find(parameter->id) == function->configParameters->parameters.end())
            function->configParameters->parametersOrdered.push_back(parameter); // a vector
        else
        {
            for (unsigned int i = 0; i < function->configParameters->parametersOrdered.size(); ++i)
                if (function->configParameters->parametersOrdered[i]->id == parameter->id)
                {
                    function->configParameters->parametersOrdered[i] = parameter;
                    break;
                }
        }

        function->configParameters->parameters[parameter->id] = parameter; // a map
    }
    else
    {
        if (function->variables->parameters.find(parameter->id) == function->variables->parameters.end())
            function->variables->parametersOrdered.push_back(parameter); // a vector
        else
        {
            for (unsigned int i = 0; i < function->variables->parametersOrdered.size(); ++i)
                if (function->variables->parametersOrdered[i]->id == parameter->id)
                {
                    function->variables->parametersOrdered[i] = parameter;
                    break;
                }
        }

        function->variables->parameters[parameter->id] = parameter; // a map
    }
}

void ZWAVEDevicesDescription::AddConfigReadonlyParameter(PFunction function, const std::string& name, bool stringVal)
{
    std::shared_ptr<ZWAVEParameter> parameter = std::make_shared<ZWAVEParameter>(_bl, function->configParameters);

    parameter->channelNo = 0;
    parameter->isConfig = true;

    parameter->id = name;

    parameter->metadata = name;
    parameter->description = name;

    parameter->readable = true;
    parameter->writeable = false;

    if (stringVal)
        SetLogicalAndPhysicalString(parameter);
    else
        SetLogicalAndPhysicalInteger(parameter, 0, 0xffffffff, nullptr);

    AddParameter(function, parameter, true);
}


void ZWAVEDevicesDescription::AddConfigReadonlyBoolParameter(PFunction function, const std::string& name)
{
    std::shared_ptr<ZWAVEParameter> parameter = std::make_shared<ZWAVEParameter>(_bl, function->configParameters);

    parameter->channelNo = 0;
    parameter->isConfig = true;

    parameter->id = name;

    parameter->metadata = name;
    parameter->description = name;

    parameter->readable = true;
    parameter->writeable = false;

    SetLogicalAndPhysicalBool(parameter);

    AddParameter(function, parameter, true);
}



void ZWAVEDevicesDescription::AddReadonlyBoolParameter(PFunction function, const std::string& name)
{
    std::shared_ptr<ZWAVEParameter> parameter = std::make_shared<ZWAVEParameter>(_bl, function->configParameters);

    parameter->channelNo = 0;
    parameter->isConfig = false;

    parameter->id = name;

    parameter->metadata = name;
    parameter->description = name;

    parameter->readable = true;
    parameter->writeable = false;

    SetLogicalAndPhysicalBool(parameter);

    AddParameter(function, parameter, false);
}

void ZWAVEDevicesDescription::AddBoolParameter(PFunction function, const std::string& name)
{
    std::shared_ptr<ZWAVEParameter> parameter = std::make_shared<ZWAVEParameter>(_bl, function->configParameters);

    parameter->channelNo = 0;
    parameter->isConfig = false;

    parameter->id = name;

    parameter->metadata = name;
    parameter->description = name;

    parameter->readable = true;
    parameter->writeable = true;

    SetLogicalAndPhysicalBool(parameter);

    AddParameter(function, parameter, false);
}


void ZWAVEDevicesDescription::SetDevicePacket(BaseLib::DeviceDescription::PHomegearDevice device, BaseLib::DeviceDescription::PPacket packet)
{
    device->packetsByMessageType.insert(std::pair<uint32_t, BaseLib::DeviceDescription::PPacket>(packet->type, packet));
    device->packetsById[packet->id] = packet;

    if(!packet->function1.empty())
        device->packetsByFunction1.insert(std::pair<std::string, BaseLib::DeviceDescription::PPacket>(packet->function1, packet));
    if(!packet->function2.empty())
        device->packetsByFunction2.insert(std::pair<std::string, BaseLib::DeviceDescription::PPacket>(packet->function2, packet));
}


std::string ZWAVEDevicesDescription::GetBaseHomegearName(const std::string& valueKey)
{
    std::string baseKey;

    std::string::size_type pos = valueKey.find('.');
    if (std::string::npos != pos)
        baseKey = valueKey.substr(0, pos);

    return baseKey;
}



bool ZWAVEDevicesDescription::CheckDevice(BaseLib::DeviceDescription::PHomegearDevice device)
{
    try
    {
        if (!device)
        {
            _bl->out.printDebug("No device was passed to CheckDevice");

            return false;
        }

        _bl->out.printDebug("Checking device data structures...");

        bool valid = true;

        for (const auto& packet : device->packetsById)
        {
            const int channelNo = packet.second->channel;
            auto function = device->functions[channelNo];

            for (const auto& payload : packet.second->binaryPayloads)
            {
                if (!payload->parameterId.empty())
                {
                    bool found = false;
                    for (const auto& param : packet.second->associatedVariables)
                    {
                        if (param->id == payload->parameterId)
                        {
                            found = true;
                            break;
                        }
                    }

                    if (!found)
                    {
                        _bl->out.printDebug("Could not find associated variable " + payload->parameterId + " for packet: " + packet.second->id + " in payloads");
                        valid = false;
                    }
                }
            }

            if (function->variables)
            {
                for (const auto& variable : packet.second->associatedVariables)
                {
                    bool found = false;
                    if (function->variables)
                        found = function->variables->parameters.find(variable->id) != function->variables->parameters.end();

                    if (!found && function->configParameters)
                        found = function->configParameters->parameters.find(variable->id) != function->configParameters->parameters.end();

                    if (!found)
                    {
                        _bl->out.printDebug("Could not find associated variable " + variable->id + " for packet: " + packet.second->id + " in channel variables");
                        valid = false;
                    }
                }
            }
        }

        for (const auto& function : device->functions)
        {
            if (function.second->variables)
                for (const auto& variable : function.second->variables->parameters)
                {
                    const auto& param = variable.second;

                    // now check the get, set and event packets
                    for (const auto& packet : param->getPackets)
                    {
                        if (device->packetsById.find(packet->id) == device->packetsById.end())
                        {
                            valid = false;
                            _bl->out.printDebug("Could not find get packet " + packet->id + " for variable: " + param->id + " in device packets");
                        }

                    }
                    for (const auto& packet : param->setPackets)
                    {
                        if (device->packetsById.find(packet->id) == device->packetsById.end())
                        {
                            valid = false;
                            _bl->out.printDebug("Could not find set packet " + packet->id + " for variable: " + param->id + " in device packets");
                        }
                    }
                    for (const auto& packet : param->eventPackets)
                    {
                        if (device->packetsById.find(packet->id) == device->packetsById.end())
                        {
                            valid = false;
                            _bl->out.printDebug("Could not find event packet " + packet->id + " for variable: " + param->id + " in device packets");
                        }
                    }
                }

            if (function.second->configParameters)
                for (const auto& variable : function.second->configParameters->parameters)
                {
                    const auto& param = variable.second;

                    // now check the get, set and event packets
                    for (const auto& packet : param->getPackets)
                    {
                        if (device->packetsById.find(packet->id) == device->packetsById.end())
                        {
                            valid = false;
                            _bl->out.printDebug("Could not find get packet " + packet->id + " for config variable: " + param->id + " in device packets");
                        }
                    }
                    for (const auto& packet : param->setPackets)
                    {
                        if (device->packetsById.find(packet->id) == device->packetsById.end())
                        {
                            valid = false;
                            _bl->out.printDebug("Could not find set packet " + packet->id + " for config variable: " + param->id + " in device packets");
                        }
                    }
                    for (const auto& packet : param->eventPackets)
                    {
                        if (device->packetsById.find(packet->id) == device->packetsById.end())
                        {
                            valid = false;
                            _bl->out.printDebug("Could not find event packet " + packet->id + " for config variable: " + param->id + " in device packets");
                        }
                    }
                }
        }

        return valid;
    }
    catch(const std::exception& ex)
    {
        _bl->out.printEx(__FILE__, __LINE__, __PRETTY_FUNCTION__, ex.what());
    }

    return false;
}




}
