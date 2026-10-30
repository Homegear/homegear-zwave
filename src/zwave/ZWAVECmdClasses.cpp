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

#include "ZWAVECmdClasses.h"
#include "DecodedPacket.h"
#include "../GD.h"

namespace ZWAVEXml
{

// maybe should be loaded from an xml file?
std::map<uint8_t, SupportedClasses> ZWAVECmdClasses::supportedClasses =
{
  {
      0x01, // key for generic device
      // the SupportedClasses struct:
      {
          {}, // vector of classes supported by the generic devices
          // a map of pairs composed of the key for the specific devices and a vector of supported classes:
          {
              { 0x2, {0x2d,0x72,0x85} },
              { 0x3, {0x21,0x72,0x8f} }
          }
      }
  },
  {
      0x02, // key for generic device
      // the SupportedClasses struct:
      {
          {}, // vector of classes supported by the generic devices
          // a map of pairs composed of the key for the specific devices and a vector of supported classes:
          {
              { 0x2, {0x2d,0x72,0x85} },
              { 0x3, {0x21,0x72,0x8f} },
              { 0x7, {0x72,0x98} }
          }
      }
  },
  {
      0x03, // key for generic device
      // the SupportedClasses struct:
      {
          {}, // vector of classes supported by the generic devices
          // a map of pairs composed of the key for the specific devices and a vector of supported classes:
          {
              { 0x4, {0x72,0x94} },
              { 0x11, {0x72,0x94} },
              { 0x12, {0x30,0x72,0x85} }
          }
      }
  },
  {
      0x04, // key for generic device
      // the SupportedClasses struct:
      {
          {}, // vector of classes supported by the generic devices
          // a map of pairs composed of the key for the specific devices and a vector of supported classes:
          {
              { 0x1, {0x72,0x92,0x93} }
          }
      }
  },
  {
      0x05, // key for generic device
      // the SupportedClasses struct:
      {
          {}, // vector of classes supported by the generic devices
          // a map of pairs composed of the key for the specific devices and a vector of supported classes:
          {
          }
      }
  },
  {
      0x06, // key for generic device
      // the SupportedClasses struct:
      {
          {}, // vector of classes supported by the generic devices
          // a map of pairs composed of the key for the specific devices and a vector of supported classes:
          {
          }
      }
  },
  {
      0x07, // key for generic device
      // the SupportedClasses struct:
      {
          {}, // vector of classes supported by the generic devices
          // a map of pairs composed of the key for the specific devices and a vector of supported classes:
          {
          }
      }
  },
  {
      0x08, // key for generic device
      // the SupportedClasses struct:
      {
          {}, // vector of classes supported by the generic devices
          // a map of pairs composed of the key for the specific devices and a vector of supported classes:
          {
              { 0x2, {0x40,0x43,0x72} },
              { 0x3, {0x46,0x72,0x8f} },
              { 0x4, {0x43,0x72,0x8f} },
              { 0x5, {0x40,0x43,0x47,0x72} },
              { 0x6, {0x40,0x43,0x72} }
          }
      }
  },
  {
      0x09, // key for generic device
      // the SupportedClasses struct:
      {
          {}, // vector of classes supported by the generic devices
          // a map of pairs composed of the key for the specific devices and a vector of supported classes:
          {
              { 0x1, {0x50} }
          }
      }
  },
  {
      0x0F, // key for generic device
      // the SupportedClasses struct:
      {
          {}, // vector of classes supported by the generic devices
          // a map of pairs composed of the key for the specific devices and a vector of supported classes:
          {
          }
      }
  },
  {
      0x10, // key for generic device
      // the SupportedClasses struct:
      {
          {0x25}, // vector of classes supported by the generic devices
          // a map of pairs composed of the key for the specific devices and a vector of supported classes:
          {
              { 0x1, {0x27} },
              { 0x2, {0x2b,0x2c,0x72} },
              { 0x3, {0x27,0x2b,0x2c,0x72} },
              { 0x4, {0x25} },
              { 0x5, {0x25, 0x72} },
              { 0x6, {0x25} }
          }
      }
  },
  {
      0x11, // key for generic device
      // the SupportedClasses struct:
      {
          {0x26}, // vector of classes supported by the generic devices
          // a map of pairs composed of the key for the specific devices and a vector of supported classes:
          {
              { 0x1, {0x27} },
              { 0x2, {0x2b,0x2c,0x72} },
              { 0x3, {0x72} },
              { 0x4, {0x27,0x2b,0x2c,0x72} },
              { 0x5, {0x25,0x72} },
              { 0x6, {0x25,0x72} },
              { 0x7, {0x25,0x72} }
          }
      }
  },
  {
      0x12, // key for generic device
      // the SupportedClasses struct:
      {
          {}, // vector of classes supported by the generic devices
          // a map of pairs composed of the key for the specific devices and a vector of supported classes:
          {
              { 0x1, {} },
              { 0x2, {} },
              { 0x3, {} },
              { 0x4, {} }
          }
      }
  },
  {
      0x13, // key for generic device
      // the SupportedClasses struct:
      {
          {}, // vector of classes supported by the generic devices
          // a map of pairs composed of the key for the specific devices and a vector of supported classes:
          {
              { 0x1, {0x25,0x28} },
              { 0x2, {0x26,0x29} }
          }
      }
  },
  {
      0x14, // key for generic device
      // the SupportedClasses struct:
      {
          {}, // vector of classes supported by the generic devices
          // a map of pairs composed of the key for the specific devices and a vector of supported classes:
          {
              { 0x1, {0x23,0x24,0x72} },
              { 0x2, {0x23,0x24,0x2f,0x33,0x72} }
          }
      }
  },
  {
      0x15, // key for generic device
      // the SupportedClasses struct:
      {
          {}, // vector of classes supported by the generic devices
          // a map of pairs composed of the key for the specific devices and a vector of supported classes:
          {
              { 0x1, {0x23,0x2e,0x72} },
              { 0x2, {0x23,0x2e,0x2f,0x34,0x72} }
          }
      }
  },
  {
      0x16, // key for generic device
      // the SupportedClasses struct:
      {
          {}, // vector of classes supported by the generic devices
          // a map of pairs composed of the key for the specific devices and a vector of supported classes:
          {
              { 0x1, {0x37,0x39,0x72} }
          }
      }
  },
  {
      0x17, // key for generic device
      // the SupportedClasses struct:
      {
          {}, // vector of classes supported by the generic devices
          // a map of pairs composed of the key for the specific devices and a vector of supported classes:
          {
          }
      }
  },
  {
      0x18, // key for generic device
      // the SupportedClasses struct:
      {
          {}, // vector of classes supported by the generic devices
          // a map of pairs composed of the key for the specific devices and a vector of supported classes:
          {
          }
      }
  },
  {
      0x20, // key for generic device
      // the SupportedClasses struct:
      {
          {0x30}, // vector of classes supported by the generic devices
          // a map of pairs composed of the key for the specific devices and a vector of supported classes:
          {
          }
      }
  },
  {
      0x21, // key for generic device
      // the SupportedClasses struct:
      {
          {0x31}, // vector of classes supported by the generic devices
          // a map of pairs composed of the key for the specific devices and a vector of supported classes:
          {
          }
      }
  },
  {
      0x30, // key for generic device
      // the SupportedClasses struct:
      {
          {0x35}, // vector of classes supported by the generic devices
          // a map of pairs composed of the key for the specific devices and a vector of supported classes:
          {
          }
      }
  },
  {
      0x31, // key for generic device
      // the SupportedClasses struct:
      {
          {}, // vector of classes supported by the generic devices
          // a map of pairs composed of the key for the specific devices and a vector of supported classes:
          {
                { 0x1, {0x32,0x72} },
                { 0x2, {0x3c,0x3d,0x72} }
          }
      }
  },
  {
      0x40, // key for generic device
      // the SupportedClasses struct:
      {
          {0x76}, // vector of classes supported by the generic devices
          // a map of pairs composed of the key for the specific devices and a vector of supported classes:
          {
                { 0x1, {0x62} },
                { 0x2, {0x62,0x72} },
                { 0x3, {0x62,0x63,0x72,0x98} },
                { 0x4, {0x63,0x72,0x98} }
          }
      }
  },
  {
      0x50, // key for generic device
      // the SupportedClasses struct:
      {
          {0x72,0x88}, // vector of classes supported by the generic devices
          // a map of pairs composed of the key for the specific devices and a vector of supported classes:
          {
                { 0x1, {0x90} }
          }
      }
  },
  {
      0xA1, // key for generic device
      // the SupportedClasses struct:
      {
          {}, // vector of classes supported by the generic devices
          // a map of pairs composed of the key for the specific devices and a vector of supported classes:
          {
                { 0x1, {0x71,0x72,0x85,0x9c} },
                { 0x2, {0x71,0x72,0x80,0x85,0x9c} },
                { 0x3, {0x71,0x72,0x9c} },
                { 0x4, {0x71,0x72,0x80,0x9c} },
                { 0x5, {0x71,0x72,0x80,0x85,0x9c} },
                { 0x6, {0x71,0x72,0x85,0x9c} },
                { 0x7, {0x71,0x72,0x80,0x85,0x9c} },
                { 0x8, {0x71,0x72,0x9c} },
                { 0x9, {0x71,0x72,0x80,0x9c} },
                { 0xA, {0x71,0x72,0x80,0x85,0x9c} },
                { 0xB, {0x71,0x72,0x85} }
          }
      }
  }
};

std::vector<uint8_t> ZWAVECmdClasses::zwavePlusCommon = { 0x5a,0x59,0x72,0x73,0x85 };

std::map<uint8_t, std::vector<uint8_t>> ZWAVECmdClasses::zwavePlusRoleClasses =
{
    {
         0x0, {}
    },
    {
         0x1, {}
    },
    {
         0x2, {}
    },
    {
         0x3, {0x84}
    },
    {
         0x4, {0x84}
    },
    {
         0x5, {}
    },
    {
         0x6, {0x84}
    },
    {
         0x7, {}
    }
};


std::map<uint16_t, std::vector<uint8_t>> ZWAVECmdClasses::zwavePlusClasses =
{
{ 0x0100, {0x56,0x22}},
{ 0x0200, {}},
{ 0x0300, {0x62,0x63,0x80}},
{ 0x0400, {0x26}},
{ 0x0500, {0x56,0x60,0x8E,0x84,0x22}},
{ 0x0600, {0x26}},
{ 0x0700, {0x25}},
{ 0x0800, {0x60,0x8E,0x25}},
{ 0x0900, {}},
{ 0x0a00, {0x84}},
{ 0x0b00, {0x5b}},
{ 0x0b01, {0x5b}},
{ 0x0c00, {0x30}},
{ 0x0c01, {0x30}},
{ 0x0c02, {0x30}},
{ 0x0c03, {0x30}},
{ 0x0c04, {0x30}},
{ 0x0c05, {0x30}},
{ 0x0c06, {0x30}},
{ 0x0c07, {0x30}},
{ 0x0c08, {0x30}},
{ 0x0c09, {0x30}},
{ 0x0c0a, {0x30}},
{ 0x0c0b, {0x30}},
{ 0x0cff, {0x30}},
{ 0x0d00, {0x30,0x31}},
{ 0x0d01, {0x30,0x31}},
{ 0x0d02, {0x30,0x31}},
{ 0x0d03, {0x30,0x31}},
{ 0x0d04, {0x30,0x31}},
{ 0x0d05, {0x30,0x31}},
{ 0x0d06, {0x30,0x31}},
{ 0x0d07, {0x30,0x31}},
{ 0x0d08, {0x30,0x31}},
{ 0x0d09, {0x30,0x31}},
{ 0x0d0a, {0x30,0x31}},
{ 0x0d0b, {0x30,0x31}},
{ 0x0d0c, {0x30,0x31}},
{ 0x0d0d, {0x30,0x31}},
{ 0x0d0e, {0x30,0x31}},
{ 0x0d0f, {0x30,0x31}},
{ 0x0d10, {0x30,0x31}},
{ 0x0d11, {0x30,0x31}},
{ 0x0d12, {0x30,0x31}},
{ 0x0d13, {0x30,0x31}},
{ 0x0d14, {0x30,0x31}},
{ 0x0d15, {0x30,0x31}},
{ 0x0d16, {0x30,0x31}},
{ 0x0d17, {0x30,0x31}},
{ 0x0d18, {0x30,0x31}},
{ 0x0d19, {0x30,0x31}},
{ 0x0d1a, {0x30,0x31}},
{ 0x0d1b, {0x30,0x31}},
{ 0x0d1c, {0x30,0x31}},
{ 0x0d1d, {0x30,0x31}},
{ 0x0d1e, {0x30,0x31}},
{ 0x0d1f, {0x30,0x31}},
{ 0x0d20, {0x30,0x31}},
{ 0x0d21, {0x30,0x31}},
{ 0x0d22, {0x30,0x31}},
{ 0x0dff, {0x30,0x31}},
{ 0x0e00, {0x56,0x60,0x8e,0x84,0x22}},
{ 0x0f00, {}},
{ 0x1000, {0x56,0x32}},
{ 0x1100, {0x60,0x84,0x22}},
{ 0x1200, {0x43,0x40}},
{ 0x1300, {0x43}},
{ 0x1400, {0x56,0x60,0x8e,0x84,0x22}},
{ 0x1500, {0x26,0x25}},
{ 0x1600, {0x5b}},
{ 0x1700, {0x56,0x32}},
{ 0x1800, {0x26,0x25}},
{ 0x1900, {0x26,0x25}},
{ 0x1a00, {0x26,0x25}}
};



ZWAVECmdClasses::ZWAVECmdClasses()
{
    //ctor
}

ZWAVECmdClasses::~ZWAVECmdClasses()
{
    //dtor
}

int ZWAVECmdClasses::NumberOfFollowingParams(uint8_t cls)
{
    if (0x31 == cls || 0x9f == cls) return 2; // command class sensor multilevel, also seems to be the same for security 2, although not documented
    else if (0x32 == cls || 0x9C == cls || 0x71 == cls || 0x23 == cls) return 1; // command classes: meter, alarm sensor, notification - also command class zip

    return 0;
}

std::string ZWAVECmdClasses::TransformNameToHomegear(const std::string& name)
{
    std::string result = name;

    for (auto & c: result)
    {
        c = toupper(c);
        if (c == ' ') c = '_';
    }

    return result;
}


void ZWAVECmdClasses::Parse(char *str)
{
    rapidxml::xml_document doc;    // character type defaults to char

    doc.parse<0>(str);    // 0 means default parse flags

    for (rapidxml::xml_node *rnode = doc.first_node(); rnode; rnode = rnode->next_sibling())
    {
        if (rnode->type() != rapidxml::node_element) continue;

        const std::string name = rnode->name();

        if (name == "zw_classes")
        {
            for (rapidxml::xml_node *node = rnode->first_node(); node; node = node->next_sibling())
            {
                if (node->type() != rapidxml::node_element) continue;

                const std::string nodename = node->name();
                if (nodename == "cmd_class")
                {
                    ZWAVECmdClass cmdclass;
                    cmdclass.Parse(node);

                    // skip classes that should not be exposed
                    if (!ShouldBeExposed(cmdclass.key)) continue;

                    // a hack
                    const_cast<ZWAVECmdClass&>(*classes.insert(cmdclass).first).BuildMaps();
                }
                else if (nodename == "bas_dev")
                {
                    ZWAVEDevice baseDevice;
                    baseDevice.Parse(node);
                    baseDevices.insert(baseDevice);
                }
                else if (nodename == "gen_dev")
                {
                    ZWAVEGenericDevice device;
                    device.Parse(node);
                    genericDevices.insert(device);
                }
            }
        }
    }
}


DecodedPacket ZWAVECmdClasses::Decode(std::shared_ptr<ZWAVECmdClasses> thisdecoder, std::vector<uint8_t>& packet, int& pos, uint8_t ver)
{
    DecodedPacket decoded;
    decoded.theclasses = thisdecoder;

    if (pos >= (int)packet.size()) return decoded;

    const uint8_t key = packet[pos++];

    auto pcmdcls = thisdecoder->GetClass(key, ver);

    if (pcmdcls && pcmdcls->key == key)
        pcmdcls->Decode(decoded.theclasses, decoded, packet, pos);
    else
    {
        // class not found error log message

        if(ZWave::GD::bl->debugLevel >= 4) ZWave::GD::out.printInfo(std::string("Decode: Class not found: 0x") + BaseLib::HelperFunctions::getHexString((int)key));
    }

    return decoded;
}


bool ZWAVECmdClasses::IsConfigClass(uint8_t code)
{
    return 0x9b == code || 0x70 == code || 0x3a == code || 0x3c == code || 0x9e == code || 0x4a == code || 0x60 == code || 0x5E == code || 0x72 == code || 0x73 == code || 0x68 == code || 0x2d == code || 0x75 == code
           || IsAssociationClass(code);
    // COMMAND_CLASS_ASSOCIATION_COMMAND_CONFIGURATION || COMMAND_CLASS_CONFIGURATION || COMMAND_CLASS_DCP_CONFIG || COMMAND_CLASS_METER_TBL_CONFIG ||
    // COMMAND_CLASS_SENSOR_CONFIGURATION || COMMAND_CLASS_TARIFF_CONFIGURATION || COMMAND_CLASS_MULTI_CHANNEL || COMMAND_CLASS_ZWAVEPLUS_INFO || COMMAND_CLASS_MANUFACTURER_SPECIFIC ||
    // COMMAND_CLASS_POWERLEVEL || COMMAND_CLASS_ZIP_NAMING || COMMAND_CLASS_SCENE_CONTROLLER_CONF || COMMAND_CLASS_PROTECTION
}

bool ZWAVECmdClasses::IsAssociationClass(uint8_t code)
{
    return 0x85 == code || 0x8e == code || 0x7d == code || 0x5c == code || 0x59 == code;
    // COMMAND_CLASS_ASSOCIATION || COMMAND_CLASS_MULTI_CHANNEL_ASSOCIATION/COMMAND_CLASS_MULTI_INSTANCE_ASSOCIATION ||
    // COMMAND_CLASS_REMOTE_ASSOCIATION || COMMAND_CLASS_IP_ASSOCIATION || COMMAND_CLASS_ASSOCIATION_GRP_INFO
}

bool ZWAVECmdClasses::ShouldBeExposed(uint8_t code)
{
    if (0 == code || 0x8F == code || 0x52 == code || 0x4d == code || 0x34 == code || 0x98 == code || 0x54 == code ||
            0x67 == code || 0x9f == code || 0x5f == code || 0x61 == code || 0x4f == code || 0x23 == code || 0x58 == code ||
            0x7A == code || 0x56 == code || 0x86 == code || 0x60 == code || 0x72 == code ||
            0x55 == code
            )
        return false;

    // NO_COMMAND | COMMAND_CLASS_MULTI_CMD | COMMAND_CLASS_NETWORK_MANAGEMENT_PROXY | COMMAND_CLASS_NETWORK_MANAGEMENT_BASIC |
    // COMMAND_CLASS_NETWORK_MANAGEMENT_INCLUSION | COMMAND_CLASS_SECURITY | COMMAND_CLASS_NETWORK_MANAGEMENT_PRIMARY |
    // COMMAND_CLASS_NETWORK_INSTALLATION_MAINTENTANCE | COMMAND_CLASS_SECURITY_2 | COMMAND_CLASS_ZIP_GATEWAY | COMMAND_CLASS_ZIP_PORTAL
    // COMMAND_CLASS_ZIP_6LOWPAN | COMMAND_CLASS_ZIP | COMMAND_CLASS_ZIP_ND
    // COMMAND_CLASS_FIRMWARE_UPDATE_MD | COMMAND_CLASS_CRC_16_ENCAP | COMMAND_CLASS_VERSION | MULTICHANNEL | MANUFACTURER
    // COMMAND_CLASS_TRANSPORT

    return true;
}


bool ZWAVECmdClasses::IsWakeupPacket(uint8_t codecls, uint8_t codecmd)
{
    // COMMAND_CLASS_WAKE_UP : WAKE_UP_NOTIFICATION || COMMAND_CLASS_BATTERY : BATTERY_REPORT
    return (0x84 == codecls && 0x07 == codecmd); /*|| (0x80 == codecls && 0x03 == codecmd);*/ // some devices seem to send only a 'battery report'?
}

bool ZWAVECmdClasses::IsVersionCommandReportPacket(uint8_t codecls, uint8_t codecmd)
{
    return 0x86 == codecls && 0x14 == codecmd;
}

bool ZWAVECmdClasses::IsVersionCommandGetPacket(uint8_t codecls, uint8_t codecmd)
{
    return 0x86 == codecls && 0x13 == codecmd;
}

bool ZWAVECmdClasses::IsVersionReportPacket(uint8_t codecls, uint8_t codecmd)
{
    return 0x86 == codecls && 0x12 == codecmd;
}

bool ZWAVECmdClasses::ShouldNotSendGet(uint8_t code)
{
    // don't send get version again, also don't ask for power level report, also avoid sending 'gets' for multi channel or security, will be dealt with by either gateway (for zip) or serial interface
    // config get should also not be sent, the '1' configuration parameter might not exist, or it could be 'read only'
    // also some devices do not reply to 'basic get' so better do not send it at initialization
    // I also excluded switch all get, since the multi-channel device does not reply to it
    // supervision is also excluded
    return 0x86 == code || 0x73 == code || 0x60 == code || 0x98 == code || 0x70 == code || 0x20 == code || 0x27 == code ||
        0x6C == code // supervision
        /*|| IsZWAVEPlusInfo(code)*/;
}

bool ZWAVECmdClasses::IsSecurityClass(uint8_t codecls)
{
    return 0x98 == codecls;
}

bool ZWAVECmdClasses::IsSecurity2Class(uint8_t codecls)
{
    return 0x9F == codecls;
}

bool ZWAVECmdClasses::IsSecurityClassesGet(uint8_t codecls, uint8_t cmd)
{
    return IsSecurityClass(codecls) && 0x02 == cmd;
}

bool ZWAVECmdClasses::IsSecurity2ClassesGet(uint8_t codecls, uint8_t cmd)
{
    return IsSecurity2Class(codecls) && 0x0D == cmd;
}

bool ZWAVECmdClasses::IsSecurityClassesReport(uint8_t codecls, uint8_t cmd)
{
    return IsSecurityClass(codecls) && 0x03 == cmd;
}

bool ZWAVECmdClasses::IsSecurity2ClassesReport(uint8_t codecls, uint8_t cmd)
{
    return IsSecurity2Class(codecls) && 0x0E == cmd;
}


bool ZWAVECmdClasses::IsNonceGet(uint8_t codecls, uint8_t codecmd)
{
    return IsSecurityClass(codecls) && 0x40 == codecmd;
}

bool ZWAVECmdClasses::IsNonceReport(uint8_t codecls, uint8_t codecmd)
{
    return IsSecurityClass(codecls) && 0x80 == codecmd;
}

bool ZWAVECmdClasses::IsNonceGet2(uint8_t codecls, uint8_t codecmd)
{
    return IsSecurity2Class(codecls) && 0x01 == codecmd;
}

bool ZWAVECmdClasses::IsNonceReport2(uint8_t codecls, uint8_t codecmd)
{
    return IsSecurity2Class(codecls) && 0x02 == codecmd;
}

bool ZWAVECmdClasses::IsSchemeInherit(uint8_t codecls, uint8_t codecmd)
{
    return IsSecurityClass(codecls) && 0x08 == codecmd;
}

bool ZWAVECmdClasses::IsSecurityEncapsulation(uint8_t codecls, uint8_t codecmd)
{
    return IsSecurityClass(codecls) && (0x81 == codecmd || 0xC1 == codecmd);
}

bool ZWAVECmdClasses::IsSecurity2Encapsulation(uint8_t codecls, uint8_t codecmd)
{
    return IsSecurity2Class(codecls) && 0x03 == codecmd;
}

bool ZWAVECmdClasses::ShouldBeSentOnlyEncrypted(uint8_t codecls, uint8_t codecmd)
{
    return IsSecurityClass(codecls) && (0x08 == codecmd || 0x06 == codecmd || 0x07 == codecmd || 0x02 == codecmd || 0x03 == codecmd || 0x0D == codecmd);
}

bool ZWAVECmdClasses::ShouldNotBeSentEncrypted(uint8_t codecls, uint8_t codecmd)
{
    return (IsSecurityClass(codecls) && (0x04 == codecmd || 0x05 == codecmd || 0x40 == codecmd /*|| 0x80 == codecmd*/ || 0x81 == codecmd || 0xC1 == codecmd))
        || (IsSecurity2Class(codecls) && (0x01 == codecmd || 0x02 == codecmd)) // nonce get, nonce report
        || IsTransportClass(codecls) || 0x5E == codecls /* zwave+ should also work unencryted */ || 0x56 == codecls /* crc16 */;
}

uint8_t ZWAVECmdClasses::ExpectedCmdResponse(uint8_t codecls, uint8_t codecmd)
{
    uint8_t expectedcmd = codecmd + 1; //usually

    if ((0x69 == codecls && 0x1 == codecmd) // MAILBOX_GET is an exception
        || 0x92 == codecls || 0x93 == codecls)
        expectedcmd = codecmd + 2;

    return expectedcmd;
}




}
