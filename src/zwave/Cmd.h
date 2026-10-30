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

#ifndef CMD_H
#define CMD_H

#include "Nonce.h"

#include <homegear-base/BaseLib.h>

#include <stdint.h>
#include <vector>
#include <array>
#include <string>

namespace ZWAVECommands
{

class Cmd
{
public:
    // default: COMMAND_CLASS_BASIC : BASIC_GET
    Cmd(uint8_t theClass = 0x20, uint8_t theCommand = 0x02);
    virtual ~Cmd();
    Cmd(const Cmd& other);
    Cmd& operator=(const Cmd& other);

    uint8_t GetClass() const
    {
        return m_Class;
    }
    void SetClass(uint8_t val)
    {
        m_Class = val;
    }
    uint8_t GetCmd() const
    {
        return m_Cmd;
    }
    void SetCmd(uint8_t val)
    {
        m_Cmd = val;
    }

    virtual bool IsReport() const
    {
        return false;
    }
    virtual bool IsSet() const
    {
        return false;
    }
    virtual bool IsGet() const
    {
        return false;
    }

    virtual bool ShouldBeSentOnlyEncrypted() const
    {
        return false;
    }

    virtual std::vector<uint8_t> GetEncoded(unsigned int reserveAdvance = 0) const;
    virtual bool Decode(const std::vector<uint8_t>& packet, unsigned int pos = 0);

protected:
    uint8_t m_Class;
    uint8_t m_Cmd;
};


class NoOperation : public Cmd
{
public:
    NoOperation() : Cmd(0, 0) {};

    virtual std::vector<uint8_t> GetEncoded(unsigned int reserveAdvance = 0) const;
    virtual bool Decode(const std::vector<uint8_t>& packet, unsigned int pos = 0);
};

// commands from COMMAND_CLASS_BASIC

class BasicGet : public Cmd
{
public:
    BasicGet() : Cmd(0x20, 0x02) {};

    virtual bool IsGet() const override
    {
        return true;
    }
};

class BasicSet : public Cmd
{
public:
    BasicSet() : Cmd(0x20, 0x01), m_Value(0) {};

    virtual std::vector<uint8_t> GetEncoded(unsigned int reserveAdvance = 0) const;
    virtual bool Decode(const std::vector<uint8_t>& packet, unsigned int pos = 0);

    uint8_t GetValue() const
    {
        return m_Value;
    }
    void SetValue(uint8_t val)
    {
        m_Value = val;
    }

    virtual bool IsSet() const override
    {
        return true;
    }

protected:
    uint8_t m_Value;
};

class BasicReport : public Cmd
{
public:
    BasicReport() : Cmd(0x20, 0x03), m_Value(0), m_Version(1), m_TargetValue(0), m_Duration(0) {};

    virtual std::vector<uint8_t> GetEncoded(unsigned int reserveAdvance = 0) const;
    virtual bool Decode(const std::vector<uint8_t>& packet, unsigned int pos = 0);

    uint8_t GetValue() const
    {
        return m_Value;
    }
    void SetValue(uint8_t val)
    {
        m_Value = val;
    }

    int GetVersion() const
    {
        return m_Version;
    }
    void SetVersion(int val)
    {
        if (val > 2) val = 2;

        m_Version = val;
    }

    uint8_t GetTargetValue() const
    {
        return m_TargetValue;
    }
    void SetTargetValue(uint8_t val)
    {
        m_TargetValue = val;
    }

    uint8_t GetDuration() const
    {
        return m_Duration;
    }
    void SetDuration(uint8_t val)
    {
        m_Duration = val;
    }

    virtual bool IsReport() const override
    {
        return true;
    }

protected:
    uint8_t m_Value;
    int m_Version;
    uint8_t m_TargetValue;
    uint8_t m_Duration;
};


class IpV4Address
{
public:
    IpV4Address();

    void SetPort(int port)
    {
        m_Port = port;
    }
    int GetPort() const
    {
        return m_Port;
    }

    bool Encode(std::vector<uint8_t>& res, unsigned int& index) const;
    bool Decode(const std::vector<uint8_t>& packet, unsigned int& index);

    //ipv4 for now...
    void SetAddressIpV4(uint32_t addr);
    uint32_t GetAddressIpV4() const;

    uint8_t m_Addr[16];
    int m_Port;
};




class BatteryGet : public Cmd
{
public:
    BatteryGet() : Cmd(0x80, 0x02) {};

    virtual bool IsGet() const
    {
        return true;
    }
};

class BatteryReport : public Cmd
{
public:
    BatteryReport() : Cmd(0x80, 0x03), m_Value(0) {};

    virtual std::vector<uint8_t> GetEncoded(unsigned int reserveAdvance = 0) const;
    virtual bool Decode(const std::vector<uint8_t>& packet, unsigned int pos = 0);

    uint8_t GetValue() const
    {
        return m_Value;
    }
    void SetValue(uint8_t val)
    {
        m_Value = val;
    }

    virtual bool IsReport() const
    {
        return true;
    }

    bool IsBatteryLow() const
    {
        return 0xFF == m_Value || 0x00 == m_Value;
    }

protected:
    uint8_t m_Value;
};


class WakeUpIntervalGet : public Cmd
{
public:
    WakeUpIntervalGet() : Cmd(0x84, 0x05) {};

    virtual bool IsGet() const
    {
        return true;
    }
};

class WakeUpNotification : public Cmd
{
public:
    WakeUpNotification() : Cmd(0x84, 0x07) {};
};

class WakeUpNoMoreInformation : public Cmd
{
public:
    WakeUpNoMoreInformation() : Cmd(0x84, 0x08) {};
};

class WakeUp : public Cmd
{
public:
    explicit WakeUp(uint8_t cmd) : Cmd(0x84, cmd), m_Seconds(0), m_NodeId(1) {};

    virtual std::vector<uint8_t> GetEncoded(unsigned int reserveAdvance = 0) const;
    virtual bool Decode(const std::vector<uint8_t>& packet, unsigned int pos = 0);


    int GetSeconds() const
    {
        return m_Seconds;
    }

    void SetSeconds(int seconds)
    {
        m_Seconds = seconds;
    }

    uint8_t GetNodeId() const
    {
        return m_NodeId;
    }

    void SetNodeId(uint8_t nodeId)
    {
        m_NodeId = nodeId;
    }

protected:
    int m_Seconds;
    uint8_t m_NodeId;
};

class WakeUpIntervalReport : public WakeUp
{
public:
    WakeUpIntervalReport() : WakeUp(0x06) {};

    virtual bool IsReport() const
    {
        return true;
    }
};

class WakeUpIntervalSet : public WakeUp
{
public:
    WakeUpIntervalSet() : WakeUp(0x04) {};

    virtual bool IsSet() const
    {
        return true;
    }
};



class SwitchBinaryGet : public Cmd
{
public:
    SwitchBinaryGet() : Cmd(0x25, 0x02) {};

    virtual bool IsGet() const
    {
        return true;
    }
};

class SwitchBinarySet : public Cmd
{
public:
    SwitchBinarySet() : Cmd(0x25, 0x01), m_Value(false), m_Version(1), m_Duration(false) {};

    virtual std::vector<uint8_t> GetEncoded(unsigned int reserveAdvance = 0) const;
    virtual bool Decode(const std::vector<uint8_t>& packet, unsigned int pos = 0);

    bool GetValue() const
    {
        return m_Value;
    }
    void SetValue(bool val)
    {
        m_Value = val;
    }

    int GetVersion() const
    {
        return m_Version;
    }
    void SetVersion(int val)
    {
        if (val > 2) val = 2;

        m_Version = val;
    }

    bool GetDuration() const
    {
        return m_Value;
    }
    void SetDuration(bool val)
    {
        m_Value = val;
    }

    virtual bool IsSet() const
    {
        return true;
    }
protected:
    bool m_Value;
    int m_Version;
    bool m_Duration;
};

class SwitchBinaryReport : public Cmd
{
public:
    SwitchBinaryReport() : Cmd(0x20, 0x03), m_Value(false), m_Version(1), m_TargetValue(false), m_Duration(false) {};

    virtual std::vector<uint8_t> GetEncoded(unsigned int reserveAdvance = 0) const;
    virtual bool Decode(const std::vector<uint8_t>& packet, unsigned int pos = 0);

    bool GetValue() const
    {
        return m_Value;
    }
    void SetValue(bool val)
    {
        m_Value = val;
    }

    int GetVersion() const
    {
        return m_Version;
    }
    void SetVersion(int val)
    {
        if (val > 2) val = 2;

        m_Version = val;
    }

    bool GetTargetValue() const
    {
        return m_TargetValue;
    }
    void SetTargetValue(bool val)
    {
        m_TargetValue = val;
    }

    bool GetDuration() const
    {
        return m_Duration;
    }
    void SetDuration(bool val)
    {
        m_Duration = val;
    }

    virtual bool IsReport() const
    {
        return true;
    }

protected:
    bool m_Value;
    int m_Version;

    bool m_TargetValue;
    bool m_Duration;
};





class VersionCommandClassGet : public Cmd
{
public:
    VersionCommandClassGet() : Cmd(0x86, 0x13), m_Value(0) {};

    virtual std::vector<uint8_t> GetEncoded(unsigned int reserveAdvance = 0) const;
    virtual bool Decode(const std::vector<uint8_t>& packet, unsigned int pos = 0);

    uint8_t GetValue() const
    {
        return m_Value;
    }
    void SetValue(uint8_t val)
    {
        m_Value = val;
    }

    virtual bool IsGet() const
    {
        return true;
    }

protected:
    uint8_t m_Value;
};

class VersionCommandClassReport : public Cmd
{
public:
    VersionCommandClassReport() : Cmd(0x86, 0x14), m_Value(0), m_Version(1) {};

    virtual std::vector<uint8_t> GetEncoded(unsigned int reserveAdvance = 0) const;
    virtual bool Decode(const std::vector<uint8_t>& packet, unsigned int pos = 0);

    uint8_t GetValue() const
    {
        return m_Value;
    }
    void SetValue(uint8_t val)
    {
        m_Value = val;
    }

    uint8_t GetVersion() const
    {
        return m_Version;
    }
    void SetVersion(uint8_t val)
    {
        m_Version = val;
    }

    virtual bool IsReport() const
    {
        return true;
    }

protected:
    uint8_t m_Value;
    uint8_t m_Version;
};


class VersionGet : public Cmd
{
public:
    VersionGet() : Cmd(0x86, 0x11) {}

    virtual bool IsGet() const
    {
        return true;
    }
};


class VersionReport : public Cmd
{
public:
    VersionReport() : Cmd(0x86, 0x12), commandVersion(1), LibraryType(0), ProtocolVersion(0), ProtocolSubversion(0), ApplicationVersion(0), ApplicationSubversion(0), HardwareVersion(0), NumberOfFirmwareTargets(0) {}

    virtual bool IsReport() const
    {
        return true;
    }

    virtual std::vector<uint8_t> GetEncoded(unsigned int reserveAdvance = 0) const;
    virtual bool Decode(const std::vector<uint8_t>& packet, unsigned int pos = 0);

    bool IsValid() const { return LibraryType || ProtocolVersion || ProtocolSubversion || ApplicationVersion || ApplicationSubversion || HardwareVersion; }

    uint8_t commandVersion; // 1 or 2

    uint8_t LibraryType;
    uint8_t ProtocolVersion;
    uint8_t ProtocolSubversion;

    uint8_t ApplicationVersion; // firmware 0 version for ver 2
    uint8_t ApplicationSubversion; // firmware 0 subversion for ver 2

    // from now on, only for ver 2
    uint8_t HardwareVersion;
    uint8_t NumberOfFirmwareTargets; // should be the number of the elements that follow

    std::vector<std::pair<uint8_t, uint8_t>> firmwareVersions; // pairs of version & subversion
};


class NodeNamingNameGet : public Cmd
{
public:
    NodeNamingNameGet() : Cmd(0x77, 0x02) {};

    virtual bool IsGet() const
    {
        return true;
    }
};

class NodeNamingLocationGet : public Cmd
{
public:
    NodeNamingLocationGet() : Cmd(0x77, 0x05) {};

    virtual bool IsGet() const
    {
        return true;
    }
};


class NodeNaming : public Cmd
{
public:
    explicit NodeNaming(uint8_t cmd) : Cmd(0x77, cmd) {}

    virtual std::vector<uint8_t> GetEncoded(unsigned int reserveAdvance = 0) const;
    virtual bool Decode(const std::vector<uint8_t>& packet, unsigned int pos = 0);

    void SetName(const std::string& name)
    {
        m_Name = name;
    }
    std::string GetName() const
    {
        return m_Name;
    }
protected:
    std::string m_Name;
};

class NodeNamingNameSet : public NodeNaming
{
public:
    NodeNamingNameSet() : NodeNaming(0x01) {};

    virtual bool IsSet() const
    {
        return true;
    }
};

class NodeNamingNameReport : public NodeNaming
{
public:
    NodeNamingNameReport() : NodeNaming(0x03) {};

    virtual bool IsReport() const
    {
        return true;
    }
};

class NodeNamingLocationSet : public NodeNaming
{
public:
    NodeNamingLocationSet() : NodeNaming(0x04) {};

    virtual bool IsSet() const
    {
        return true;
    }
};

class NodeNamingLocationReport : public NodeNaming
{
public:
    NodeNamingLocationReport() : NodeNaming(0x06) {};

    virtual bool IsReport() const
    {
        return true;
    }
};


class ZipNamingNameGet : public Cmd
{
public:
    ZipNamingNameGet() : Cmd(0x68, 0x02) {};

    virtual bool IsGet()
    {
        return true;
    }
};

class ZipNamingLocationGet : public Cmd
{
public:
    ZipNamingLocationGet() : Cmd(0x68, 0x05) {};

    virtual bool IsGet() const
    {
        return true;
    }
};


class ZipNaming : public Cmd
{
public:
    explicit ZipNaming(uint8_t cmd) : Cmd(0x68, cmd) {}

    virtual std::vector<uint8_t> GetEncoded(unsigned int reserveAdvance = 0) const;
    virtual bool Decode(const std::vector<uint8_t>& packet, unsigned int pos = 0);

    void SetName(const std::string& name)
    {
        m_Name = name;
    }
    std::string GetName() const
    {
        return m_Name;
    }
protected:
    std::string m_Name;
};

class ZipNamingNameSet : public ZipNaming
{
public:
    ZipNamingNameSet() : ZipNaming(0x01) {};

    virtual bool IsSet() const
    {
        return true;
    }
};

class ZipNamingNameReport : public ZipNaming
{
public:
    ZipNamingNameReport() : ZipNaming(0x03) {};

    virtual bool IsReport() const
    {
        return true;
    }
};

class ZipNamingLocationSet : public ZipNaming
{
public:
    ZipNamingLocationSet() : ZipNaming(0x04) {};

    virtual bool IsSet() const
    {
        return true;
    }
};

class ZipNamingLocationReport : public ZipNaming
{
public:
    ZipNamingLocationReport() : ZipNaming(0x06) {};

    virtual bool IsReport() const
    {
        return true;
    }
};

class Configuration : public Cmd
{
public:
    explicit Configuration(uint8_t cmd) : Cmd(0x70, cmd), m_ParamNo(0) {};

    void SetParamNumber(uint8_t paramNo)
    {
        m_ParamNo = paramNo;
    }
    uint8_t GetParamNumber() const
    {
        return m_ParamNo;
    }
protected:
    uint8_t m_ParamNo;
};

class ConfigurationGet : public Configuration
{
public:
    ConfigurationGet() : Configuration(0x05) {}

    virtual std::vector<uint8_t> GetEncoded(unsigned int reserveAdvance = 0) const;
    virtual bool Decode(const std::vector<uint8_t>& packet, unsigned int pos = 0);

    virtual bool IsGet() const
    {
        return true;
    }
};

class ConfigurationValue : public Configuration
{
public:
    explicit ConfigurationValue(uint8_t cmd) : Configuration(cmd), m_Value(0), m_Type(SIZE8) {}

    virtual std::vector<uint8_t> GetEncoded(unsigned int reserveAdvance = 0) const;
    virtual bool Decode(const std::vector<uint8_t>& packet, unsigned int pos = 0);

    void SetValue(int val)
    {
        m_Value = val;
    }
    int GetValue() const
    {
        return m_Value;
    }

    typedef enum
    {
        SIZE8 = 1,
        SIZE16 = 2,
        SIZE32 = 4
    } val_type;

    void SetType(val_type type)
    {
        m_Type = type;
    }
    val_type GetType() const
    {
        return m_Type;
    }

protected:
    int m_Value;
    val_type m_Type;
};

class ConfigurationSet : public ConfigurationValue
{
public:
    ConfigurationSet() : ConfigurationValue(0x04) {}

    virtual bool IsSet() const
    {
        return true;
    }
};


class ConfigurationReport : public ConfigurationValue
{
public:
    ConfigurationReport() : ConfigurationValue(0x06) {}

    virtual bool IsReport() const
    {
        return true;
    }
};


class MultiCmd : public Cmd
{
public:
    MultiCmd() : Cmd(0x8f, 0x01) {};

    virtual std::vector<uint8_t> GetEncoded(unsigned int reserveAdvance = 0) const;
    virtual bool Decode(const std::vector<uint8_t>& packet, unsigned int pos = 0);

    void SetPackets(const std::vector<std::vector<uint8_t>>& packets)
    {
        m_Packets = packets;
    }
    std::vector<std::vector<uint8_t>>& GetPackets()
    {
        return m_Packets;
    }

protected:
    std::vector<std::vector<uint8_t>> m_Packets;
};



class GatewayModeGet : public Cmd
{
public:
    GatewayModeGet() : Cmd(0x5f, 0x02) {};

    virtual bool IsGet() const
    {
        return true;
    }
};


class GatewayMode : public Cmd
{
public:
    explicit GatewayMode(int cmd) : Cmd(0x5f, cmd), m_Mode(true) {};

    void SetMode(bool mode)
    {
        m_Mode = mode;
    }
    bool GetMode() const
    {
        return m_Mode;
    }

    virtual std::vector<uint8_t> GetEncoded(unsigned int reserveAdvance = 0) const;
    virtual bool Decode(const std::vector<uint8_t>& packet, unsigned int pos = 0);
protected:
    bool m_Mode;
};

class GatewayModeSet : public GatewayMode
{
public:
    GatewayModeSet() : GatewayMode(0x01) {};

    virtual bool IsSet() const
    {
        return true;
    }
};

class GatewayModeReport : public GatewayMode
{
public:
    GatewayModeReport() : GatewayMode(0x03) {};

    virtual bool IsReport() const
    {
        return true;
    }
};


class GatewayUnsolicitedDestinationGet : public Cmd
{
public:
    GatewayUnsolicitedDestinationGet() : Cmd(0x5f, 0x09) {};

    virtual bool IsGet() const
    {
        return true;
    }
};

class GatewayUnsolicitedDestination : public Cmd
{
public:
    explicit GatewayUnsolicitedDestination(int cmd) : Cmd(0x5f, cmd)
    {
        m_Addr.SetPort(41231);
    };

    void SetPort(int port)
    {
        m_Addr.SetPort(port);
    }
    int GetPort() const
    {
        return m_Addr.GetPort();
    }

    //ipv4 for now...
    void SetAddressIpV4(uint32_t addr);
    uint32_t GetAddressIpV4() const;

    virtual std::vector<uint8_t> GetEncoded(unsigned int reserveAdvance = 0) const;
    virtual bool Decode(const std::vector<uint8_t>& packet, unsigned int pos = 0);
protected:
    IpV4Address m_Addr;
};

class GatewayUnsolicitedDestinationSet : public GatewayUnsolicitedDestination
{
public:
    GatewayUnsolicitedDestinationSet() : GatewayUnsolicitedDestination(0x08) {};

    virtual bool IsSet() const
    {
        return true;
    }
};

class GatewayUnsolicitedDestinationReport : public GatewayUnsolicitedDestination
{
public:
    GatewayUnsolicitedDestinationReport() : GatewayUnsolicitedDestination(0x0A) {};

    virtual bool IsReport() const
    {
        return true;
    }
};


class GatewayLockSet : public Cmd
{
public:
    GatewayLockSet() : Cmd(0x5f, 0x07), m_Lock(false), m_Show(true) {};

    bool GetShow() const
    {
        return m_Show;
    }
    void SetShow(bool show)
    {
        m_Show = show;
    }

    bool GetLock() const
    {
        return m_Lock;
    }
    void SetLock(bool lock)
    {
        m_Lock = lock;
    }

    virtual std::vector<uint8_t> GetEncoded(unsigned int reserveAdvance = 0) const;
    virtual bool Decode(const std::vector<uint8_t>& packet, unsigned int pos = 0);

    virtual bool IsSet() const
    {
        return true;
    }
protected:
    bool m_Lock;
    bool m_Show;
};

class GatewayPeerGet : public Cmd
{
public:
    GatewayPeerGet() : Cmd(0x5f, 0x05), m_Peer(0x01) {};

    uint8_t GetPeerProfile() const
    {
        return m_Peer;
    }
    void SetPerrProfile(uint8_t peerProfile)
    {
        m_Peer = peerProfile;
    }

    virtual std::vector<uint8_t> GetEncoded(unsigned int reserveAdvance = 0) const;
    virtual bool Decode(const std::vector<uint8_t>& packet, unsigned int pos = 0);

    virtual bool IsGet() const
    {
        return true;
    }
protected:
    uint8_t m_Peer;
};


class GatewayPeer : public Cmd
{
public:
    explicit GatewayPeer(int cmd) : Cmd(0x5f, cmd), m_Peer(0x01)
    {
        m_Addr.SetPort(41230);
    };

    uint8_t GetPeerProfile() const
    {
        return m_Peer;
    }
    void SetPeerProfile(uint8_t peerProfile)
    {
        m_Peer = peerProfile;
    }

    void SetPort(int port)
    {
        m_Addr.SetPort(port);
    }
    int GetPort() const
    {
        return m_Addr.GetPort();
    }

    //ipv4 for now...
    void SetAddressIpV4(uint32_t addr);
    uint32_t GetAddressIpV4() const;

    void SetName(const std::string& name)
    {
        m_Name = name;
    }

    std::string GetName() const
    {
        return m_Name;
    }

    virtual std::vector<uint8_t> GetEncoded(unsigned int reserveAdvance = 0) const;
    virtual bool Decode(const std::vector<uint8_t>& packet, unsigned int pos = 0);
protected:
    uint8_t m_Peer;
    IpV4Address m_Addr;
    std::string m_Name;
};


class GatewayPeerSet : public GatewayPeer
{
public:
    GatewayPeerSet() : GatewayPeer(0x04) {};

    virtual bool IsSet() const
    {
        return true;
    }
};

class GatewayPeerReport : public GatewayPeer
{
public:
    GatewayPeerReport() : GatewayPeer(0x06) {};

    virtual bool IsReport() const
    {
        return true;
    }
};

class GatewayNodeInfoGet : public Cmd
{
public:
    GatewayNodeInfoGet() : Cmd(0x5f, 0x0c) {};

    virtual bool IsGet() const
    {
        return true;
    }
};


class GatewayNodeInfo : public Cmd
{
public:
    explicit GatewayNodeInfo(int cmd) : Cmd(0x5f, cmd) {};

    std::vector<uint8_t> GetNonSecureClasses() const
    {
        return m_NonSecureClasses;
    }
    void SetNonSecureClasses(const std::vector<uint8_t>& cls)
    {
        m_NonSecureClasses = cls;
    }

    std::vector<uint8_t> GetSecureClasses() const
    {
        return m_SecureClasses;
    }
    void SetSecureClasses(const std::vector<uint8_t>& cls)
    {
        m_SecureClasses = cls;
    }

    virtual std::vector<uint8_t> GetEncoded(unsigned int reserveAdvance = 0) const;
    virtual bool Decode(const std::vector<uint8_t>& packet, unsigned int pos = 0);
protected:
    std::vector<uint8_t> m_NonSecureClasses;
    std::vector<uint8_t> m_SecureClasses;
};

class GatewayNodeInfoSet : public GatewayNodeInfo
{
public:
    GatewayNodeInfoSet() : GatewayNodeInfo(0x0b) {};

    virtual bool IsSet() const
    {
        return true;
    }
};

class GatewayNodeInfoReport : public GatewayNodeInfo
{
public:
    GatewayNodeInfoReport() : GatewayNodeInfo(0x0d) {};

    virtual bool IsReport() const
    {
        return true;
    }
};


// computing/checking the crc16 value seems to be ok for the transport class as well!!!

class Crc16Encap : public Cmd
{
public:
    Crc16Encap() : Cmd(0x56, 0x1), m_EncClass(0), m_EncCmd(0), m_DecCrc(0) {}

    virtual std::vector<uint8_t> GetEncoded(unsigned int reserveAdvance = 0) const;
    virtual bool Decode(const std::vector<uint8_t>& packet, unsigned int pos = 0);

    uint8_t GetEncClass() const
    {
        return m_EncClass;
    }
    void SetEncClass(uint8_t theclass)
    {
        m_EncClass = theclass;
    }

    uint8_t GetEncCmd() const
    {
        return m_EncCmd;
    }
    void SetEncCmd(uint8_t thecmd)
    {
        m_EncCmd = thecmd;
    }

    void SetEncCmdPacket(const std::vector<uint8_t>& cmd)
    {
        if (cmd.size() >= 2)
        {
            m_EncClass = cmd[0];
            m_EncCmd = cmd[1];
            m_EncCmdPacket = cmd;
        }
    }

    std::vector<uint8_t>& GetEncCmdPacket()
    {
        return m_EncCmdPacket;
    }

    static uint16_t CalcCrc(const std::vector<uint8_t>& packet, bool includeCrc16header = true);

    uint16_t GetDecCrc() { return m_DecCrc; }

    static uint16_t AccumCrc(uint8_t val, uint16_t crc); // can be used somewhere else to calculate crc16
protected:

    uint8_t m_EncClass;
    uint8_t m_EncCmd;
    std::vector<uint8_t> m_EncCmdPacket;

    uint16_t m_DecCrc;
};

class MailboxConfigurationGet : public Cmd
{
public:
    MailboxConfigurationGet() : Cmd(0x69, 0x1) {}

    virtual bool IsGet() const
    {
        return true;
    }
};

class MailboxInfo : public Cmd
{
public:
    explicit MailboxInfo(int cmd) : Cmd(0x69, cmd), m_mode(0) {};


    void SetPort(int port)
    {
        m_Addr.SetPort(port);
    }
    int GetPort() const
    {
        return m_Addr.GetPort();
    }

    //ipv4 for now...
    void SetAddressIpV4(uint32_t addr)
    {
        m_Addr.SetAddressIpV4(addr);
    }
    uint32_t GetAddressIpV4() const
    {
        return m_Addr.GetAddressIpV4();
    }

    uint8_t GetMode() const
    {
        return m_mode;
    }

    void SetMode(uint8_t mode)
    {
        m_mode = mode; // no check, set it according to specs
    }

    bool MailboxServiceEnabled() const
    {
        return (m_mode & 0x1) ? true : false;
    }

    bool MailboxProxyEnabled() const
    {
        return (m_mode & 0x2) ? true : false;
    }

    bool MailboxServiceSupported() const
    {
        uint8_t res = m_mode;
        res >>= 3;
        return (res & 0x1) ? true : false;
    }

    bool MailboxProxySupported() const
    {
        uint8_t res = m_mode;
        res >>= 3;
        return (res & 0x2) ? true : false;
    }

protected:
    uint8_t m_mode;
    IpV4Address m_Addr;
};


class MailboxConfigurationSet : public MailboxInfo
{
public:
    MailboxConfigurationSet() : MailboxInfo(0x02) {};

    virtual std::vector<uint8_t> GetEncoded(unsigned int reserveAdvance = 0) const;
    virtual bool Decode(const std::vector<uint8_t>& packet, unsigned int pos = 0);

    virtual bool IsSet() const
    {
        return true;
    }
};

class MailboxConfigurationReport : public MailboxInfo
{
public:
    MailboxConfigurationReport() : MailboxInfo(0x03), m_MailboxCapacity(0) {};

    virtual std::vector<uint8_t> GetEncoded(unsigned int reserveAdvance = 0) const;
    virtual bool Decode(const std::vector<uint8_t>& packet, unsigned int pos = 0);

    virtual bool IsReport() const
    {
        return true;
    }

    uint16_t GetMailboxCapacity() const
    {
        return m_MailboxCapacity;
    }

    void SetMailboxCapacity(uint16_t capacity)
    {
        m_MailboxCapacity = capacity;
    }

protected:
    uint16_t m_MailboxCapacity;
};


// some security classes

// 0x9f would be COMMAND_CLASS_SECURITY_2, but there is not enough information to be sure

class SecurityNonceGet : public Cmd
{
public:
    SecurityNonceGet() : Cmd(0x98, 0x40) {}

    virtual bool IsGet() const
    {
        return true;
    }
};


class SecurityNonceReport : public Cmd
{
public:
    SecurityNonceReport() : Cmd(0x98, 0x80)
    {
        nonce[0] = 0;
    }

    virtual bool IsReport() const
    {
        return true;
    }

    virtual std::vector<uint8_t> GetEncoded(unsigned int reserveAdvance = 0) const;
    virtual bool Decode(const std::vector<uint8_t>& packet, unsigned int pos = 0);

    void SetNonce(NonceGenerator& generator)
    {
        nonce = generator.GenerateNonce().nonce;
    }

    void SetTimestamp(NonceGenerator& generator)
    {
        generator.SetTimestamp(GetId());
    }

    uint8_t GetId() const
    {
        return nonce[0];
    }

    std::array<uint8_t, 8> nonce;
};


class SecurityMessageEncapsulation : public Cmd
{
public:
    explicit SecurityMessageEncapsulation(int cmd = 0x81) : Cmd(0x98, cmd), /*Properties(0),*/ ReceiverNonceId(0) {}

    virtual std::vector<uint8_t> GetEncoded(unsigned int reserveAdvance = 0) const;
    virtual bool Decode(const std::vector<uint8_t>& packet, unsigned int pos = 0);

    bool Decrypt(std::vector<uint8_t>& key, const std::array<uint8_t, 8>& s_nonce);
    bool Authenticate(uint8_t nodeIdSrc, uint8_t nodeIdTarget, std::vector<uint8_t>& key, const std::array<uint8_t, 8>& s_nonce);

    bool Encrypt(std::vector<uint8_t>& key, const std::array<uint8_t, 8>& s_nonce);
    bool AddAuthentication(uint8_t nodeIdSrc, uint8_t nodeIdTarget, std::vector<uint8_t>& key, const std::array<uint8_t, 8>& s_nonce);


    // use the following after decoding (or before encoding, if sending)
    uint8_t SequenceCounter() const
    {
        return Payload.at(0) & 0xf;
    }
    bool Sequenced() const
    {
        return Payload.at(0) & 0x10;
    }
    bool SecondFrame() const
    {
        return Payload.at(0) & 0x20;
    }

    void SetSequenceCounter(uint8_t seq)
    {
        if (Payload.size() == 0) Payload.resize(1);

        Payload[0] = (Payload[0] & 0x30) | (0xf & seq);
    }

    void SetSequenced(bool seq)
    {
        if (Payload.size() == 0) Payload.resize(1);

        Payload[0] = (Payload[0] & 0x2f) | (seq ? 0x10 : 0);
    }

    void SetSecondFrame(bool sec)
    {
        if (Payload.size() == 0) Payload.resize(1);

        Payload[0] = (Payload[0] & 0x1f) | (sec ? 0x20 : 0);
    }


    std::array<uint8_t, 8> InitializationVector;

    std::vector<uint8_t> Payload;

    uint8_t ReceiverNonceId;

    std::array<uint8_t, 8> MessageAuthenthicationCode;

protected:
    std::vector<uint8_t> GetEncKey(std::vector<uint8_t>& key, uint8_t init = 0xaa);
    std::vector<uint8_t> AuthSignature(uint8_t nodeIdSrc, uint8_t nodeIdTarget, std::vector<uint8_t>& key, const std::array<uint8_t, 8>& s_nonce);
};


class SecurityMessageEncapsulationNonceGet : public SecurityMessageEncapsulation
{
public:
    SecurityMessageEncapsulationNonceGet() : SecurityMessageEncapsulation(0xC1) {}

    virtual bool ShouldBeSentOnlyEncrypted() const
    {
        return true;
    }
};


class SecuritySchemeGet : public Cmd
{
public:
    SecuritySchemeGet() : Cmd(0x98, 0x04), schemes(0) {}

    virtual bool IsGet() const
    {
        return true;
    }

    virtual std::vector<uint8_t> GetEncoded(unsigned int reserveAdvance = 0) const;
    virtual bool Decode(const std::vector<uint8_t>& packet, unsigned int pos = 0);

    uint8_t schemes;
};


class SecuritySchemeReport : public Cmd
{
public:
    explicit SecuritySchemeReport(uint8_t cmd = 0x05) : Cmd(0x98, cmd), schemes(0) {}

    virtual bool IsReport() const
    {
        return true;
    }

    virtual std::vector<uint8_t> GetEncoded(unsigned int reserveAdvance = 0) const;
    virtual bool Decode(const std::vector<uint8_t>& packet, unsigned int pos = 0);

    uint8_t schemes;
};

class SecuritySchemeInherit : public SecuritySchemeReport
{
public:
    SecuritySchemeInherit() : SecuritySchemeReport(0x08) {}
};



class SecurityCommandsSupportedGet : public Cmd
{
public:
    SecurityCommandsSupportedGet() : Cmd(0x98, 0x02) {}

    virtual bool IsGet() const
    {
        return true;
    }

    virtual bool ShouldBeSentOnlyEncrypted() const
    {
        return true;
    }
};

class SecurityCommandsSupportedReport : public Cmd
{
public:
    SecurityCommandsSupportedReport() : Cmd(0x98, 0x03), reportsToFollow(0) {}

    virtual bool IsReport() const
    {
        return true;
    }

    virtual bool ShouldBeSentOnlyEncrypted() const
    {
        return true;
    }


    virtual std::vector<uint8_t> GetEncoded(unsigned int reserveAdvance = 0) const;
    virtual bool Decode(const std::vector<uint8_t>& packet, unsigned int pos = 0);

    uint8_t reportsToFollow;
    std::vector<uint8_t> classes;
};


// must be sent encapsulated in security packets

class NetworkKeySet : public Cmd
{
public:
    NetworkKeySet() : Cmd(0x98, 0x06) {}

    virtual bool IsSet() const
    {
        return true;
    }

    virtual bool IsGet() const
    {
        return true;
    }

    virtual bool ShouldBeSentOnlyEncrypted() const
    {
        return true;
    }

    virtual std::vector<uint8_t> GetEncoded(unsigned int reserveAdvance = 0) const;
    virtual bool Decode(const std::vector<uint8_t>& packet, unsigned int pos = 0);

    std::vector<uint8_t> key;
};


class NetworkKeyVerify : public Cmd
{
public:
    NetworkKeyVerify() : Cmd(0x98, 0x07) {}

    virtual bool IsReport() const
    {
        return true;
    }

    virtual bool ShouldBeSentOnlyEncrypted() const
    {
        return true;
    }
};



// some packing commands

// ******************************************************************************************************************************
// multi instance / multi channel

class MultiChannelCmdEncap : public Cmd
{
public:
    MultiChannelCmdEncap() : Cmd(0x60, 0x0D), SourceEndPoint(0), DestinationEndPoint(1) {}

    virtual std::vector<uint8_t> GetEncoded(unsigned int reserveAdvance = 0) const;
    virtual bool Decode(const std::vector<uint8_t>& packet, unsigned int pos = 0);

    uint8_t SourceEndPoint;
    uint8_t DestinationEndPoint;

    std::vector<uint8_t> Payload; // a command packet
};

class MultiInstanceCmdEncap : public Cmd
{
public:
    MultiInstanceCmdEncap() : Cmd(0x60, 0x06), Instance(1) {}

    virtual std::vector<uint8_t> GetEncoded(unsigned int reserveAdvance = 0) const;
    virtual bool Decode(const std::vector<uint8_t>& packet, unsigned int pos = 0);

    uint8_t Instance;

    std::vector<uint8_t> Payload; // a command packet
};

class MultiChannelEndpointGet : public Cmd
{
public:
    MultiChannelEndpointGet() : Cmd(0x60, 0x07) {}

    virtual bool IsGet() const
    {
        return true;
    }
};


class MultiChannelEndpointReport : public Cmd
{
public:
    MultiChannelEndpointReport() : Cmd(0x60, 0x08), identDynamic(0), endPointsNo(0) {}

    virtual bool IsReport() const
    {
        return true;
    }

    bool IsIdentical() const
    {
        return identDynamic & 0x40;
    }
    bool IsDynamic() const
    {
        return identDynamic & 0x80;
    }

    virtual std::vector<uint8_t> GetEncoded(unsigned int reserveAdvance = 0) const;
    virtual bool Decode(const std::vector<uint8_t>& packet, unsigned int pos = 0);

    uint8_t identDynamic;
    uint8_t endPointsNo;
};


class MultiChannelCapabilityGet : public Cmd
{
public:
    MultiChannelCapabilityGet() : Cmd(0x60, 0x09), endPoint(1) {}

    virtual bool IsGet() const
    {
        return true;
    }

    bool IsDynamic() const
    {
        return endPoint & 0x80;
    }

    virtual std::vector<uint8_t> GetEncoded(unsigned int reserveAdvance = 0) const;
    virtual bool Decode(const std::vector<uint8_t>& packet, unsigned int pos = 0);

    uint8_t endPoint;
};


class MultiChannelCapabilityReport : public Cmd
{
public:
    MultiChannelCapabilityReport() : Cmd(0x60, 0x0A), endPoint(1), genDevClass(0), specDevClass(0) {}

    virtual bool IsReport() const
    {
        return true;
    }

    bool IsDynamic() const
    {
        return endPoint & 0x80;
    }
    bool IsRemoval() const
    {
        return 0xff == genDevClass && 0x0 == specDevClass;
    }

    uint8_t GetEndPointID() const
    {
        return endPoint & 0xEF;
    }

    bool SupportsSecurity() const
    {
        for (uint8_t val : classes)
        {
            if (0x98 == val) return true;
            else if (0xEF == val) return false;
        }

        return false;
    }

    bool SupportsSecurity2() const
    {
        for (uint8_t val : classes)
        {
            if (0x9F == val) return true;
            else if (0xEF == val) return false;
        }

        return false;
    }

    virtual std::vector<uint8_t> GetEncoded(unsigned int reserveAdvance = 0) const;
    virtual bool Decode(const std::vector<uint8_t>& packet, unsigned int pos = 0);

    uint8_t endPoint;
    uint8_t genDevClass;
    uint8_t specDevClass;
    std::vector<uint8_t> classes;
};

class MultiChannelEndpointFind : public Cmd
{
public:
    MultiChannelEndpointFind() : Cmd(0x60, 0x0B), genDevClass(0xff), specDevClass(0xff) {}

    virtual bool IsGet() const
    {
        return true;
    }

    bool AllReported() const
    {
        return 0xff == genDevClass;
    }
    void SetAllReported()
    {
        genDevClass = 0xff;
        specDevClass = 0xff;
    }

    virtual std::vector<uint8_t> GetEncoded(unsigned int reserveAdvance = 0) const;
    virtual bool Decode(const std::vector<uint8_t>& packet, unsigned int pos = 0);

    uint8_t genDevClass;
    uint8_t specDevClass;
};


class MultiChannelEndpointFindReport : public Cmd
{
public:
    MultiChannelEndpointFindReport() : Cmd(0x60, 0x0C), reportsToFollow(0), genDevClass(0), specDevClass(0) {}

    virtual bool IsReport() const
    {
        return true;
    }

    virtual std::vector<uint8_t> GetEncoded(unsigned int reserveAdvance = 0) const;
    virtual bool Decode(const std::vector<uint8_t>& packet, unsigned int pos = 0);

    uint8_t reportsToFollow;
    uint8_t genDevClass;
    uint8_t specDevClass;

    std::vector<uint8_t> endPoints;
};




class MultiInstanceGet : public Cmd
{
public:
    MultiInstanceGet() : Cmd(0x60, 0x04), cmdClass(0) {}

    virtual bool IsGet() const
    {
        return true;
    }

    virtual std::vector<uint8_t> GetEncoded(unsigned int reserveAdvance = 0) const;
    virtual bool Decode(const std::vector<uint8_t>& packet, unsigned int pos = 0);

    uint8_t cmdClass;
};

class MultiInstanceReport : public Cmd
{
public:
    MultiInstanceReport() : Cmd(0x60, 0x05), cmdClass(0), instances(0) {}

    virtual bool IsReport() const
    {
        return true;
    }

    virtual std::vector<uint8_t> GetEncoded(unsigned int reserveAdvance = 0) const;
    virtual bool Decode(const std::vector<uint8_t>& packet, unsigned int pos = 0);

    uint8_t cmdClass;
    uint8_t instances;
};
// ******************************************************************************************************************************

class ManufacturerSpecificGet : public Cmd
{
public:
    ManufacturerSpecificGet() : Cmd(0x72, 0x04) {}

    virtual bool IsGet() const
    {
        return true;
    }
};


class ManufacturerSpecificReport : public Cmd
{
public:
    ManufacturerSpecificReport() : Cmd(0x72, 0x05), manufacturerID(0), productType(0), productID(0) {}

    virtual bool IsReport() const
    {
        return true;
    }

    virtual std::vector<uint8_t> GetEncoded(unsigned int reserveAdvance = 0) const;
    virtual bool Decode(const std::vector<uint8_t>& packet, unsigned int pos = 0);

    uint16_t manufacturerID;
    uint16_t productType;
    uint16_t productID;
};


class AssociationGroupingsGet : public Cmd
{
public:
    AssociationGroupingsGet() : Cmd(0x85, 0x5) {}

    virtual bool IsGet() const
    {
        return true;
    }
};


class AssociationGroupingsReport : public Cmd
{
public:
    AssociationGroupingsReport() : Cmd(0x85, 0x6), GroupingsNumber(1) {}

    virtual bool IsReport() const
    {
        return true;
    }

    virtual std::vector<uint8_t> GetEncoded(unsigned int reserveAdvance = 0) const;
    virtual bool Decode(const std::vector<uint8_t>& packet, unsigned int pos = 0);

    uint8_t GroupingsNumber;
};


class AssociationGet : public Cmd
{
public:
    AssociationGet() : Cmd(0x85, 0x2), GroupingsId(1) {}

    virtual bool IsGet() const
    {
        return true;
    }

    virtual std::vector<uint8_t> GetEncoded(unsigned int reserveAdvance = 0) const;
    virtual bool Decode(const std::vector<uint8_t>& packet, unsigned int pos = 0);

    uint8_t GroupingsId;
};


class AssociationChange : public Cmd
{
public:
    explicit AssociationChange(uint8_t cmd) : Cmd(0x85, cmd), GroupingsId(1), NodeIds(1,1) {}

    virtual bool IsSet() const
    {
        return true;
    }

    virtual std::vector<uint8_t> GetEncoded(unsigned int reserveAdvance = 0) const;
    virtual bool Decode(const std::vector<uint8_t>& packet, unsigned int pos = 0);

    uint8_t GroupingsId;
    std::vector<uint8_t> NodeIds;
};

class AssociationSet : public AssociationChange
{
public:
    AssociationSet() : AssociationChange(0x01) {}
};

class AssociationRemove : public AssociationChange
{
public:
    AssociationRemove() : AssociationChange(0x04) {}
};


class AssociationReport : public Cmd
{
public:
    AssociationReport() : Cmd(0x85, 0x3), GroupingsId(1), MaxNodes(1) {}

    virtual bool IsReport() const
    {
        return true;
    }

    virtual std::vector<uint8_t> GetEncoded(unsigned int reserveAdvance = 0) const;
    virtual bool Decode(const std::vector<uint8_t>& packet, unsigned int pos = 0);

    uint8_t GroupingsId;
    uint8_t MaxNodes;
    std::vector<uint8_t> Nodes;
};



// Firmware classes

class FirmwareMetaDataGet : public Cmd
{
public:
    FirmwareMetaDataGet() : Cmd(0x7A, 0x1) {}

    virtual bool IsGet() const
    {
        return true;
    }
};


class FirmwareMetaDataReport : public Cmd
{
public:
    FirmwareMetaDataReport() : Cmd(0x7A, 0x2), manufacturerID(0), firmwareID(0), crc16(0x1d0f) {}

    virtual bool IsReport() const
    {
        return true;
    }

    virtual std::vector<uint8_t> GetEncoded(unsigned int reserveAdvance = 0) const;
    virtual bool Decode(const std::vector<uint8_t>& packet, unsigned int pos = 0);

    uint16_t manufacturerID;
    uint16_t firmwareID;
    uint16_t crc16;
};

class FirmwareUpdateMetaDataRequestGet : public Cmd
{
public:
    FirmwareUpdateMetaDataRequestGet() : Cmd(0x7A, 0x3), manufacturerID(0), firmwareID(0), crc16(0) {}

    virtual bool IsGet() const
    {
        return true;
    }

    virtual std::vector<uint8_t> GetEncoded(unsigned int reserveAdvance = 0) const;
    virtual bool Decode(const std::vector<uint8_t>& packet, unsigned int pos = 0);

    uint16_t manufacturerID;
    uint16_t firmwareID;
    uint16_t crc16;
};

class FirmwareUpdateMetaDataRequestReport : public Cmd
{
public:
    FirmwareUpdateMetaDataRequestReport() : Cmd(0x7A, 0x4), status(0xff) {}

    virtual bool IsReport() const
    {
        return true;
    }

    virtual std::vector<uint8_t> GetEncoded(unsigned int reserveAdvance = 0) const;
    virtual bool Decode(const std::vector<uint8_t>& packet, unsigned int pos = 0);

    bool IsStatusOk() const { return 0xff == status; }
    bool InvalidIDs() const { return 0 == status; }
    bool NotFirmwareUpdateMode() const { return 0x1 == status; }

    uint8_t status;
};


class FirmwareUpdateMetaDataGet : public Cmd
{
public:
    FirmwareUpdateMetaDataGet() : Cmd(0x7A, 0x5), nrReports(0), reportNumber(1) {}

    virtual bool IsGet() const
    {
        return true;
    }

    virtual std::vector<uint8_t> GetEncoded(unsigned int reserveAdvance = 0) const;
    virtual bool Decode(const std::vector<uint8_t>& packet, unsigned int pos = 0);

    uint8_t nrReports;
    uint16_t reportNumber;
};

class FirmwareUpdateMetaDataReport : public Cmd
{
public:
    FirmwareUpdateMetaDataReport() : Cmd(0x7A, 0x6), isLast(false), reportNumber(1), crc16(0x1d0f), decodeCrc16(0x1d0f), version(2) {}

    virtual bool IsReport() const
    {
        return true;
    }

    virtual std::vector<uint8_t> GetEncoded(unsigned int reserveAdvance = 0) const;
    virtual bool Decode(const std::vector<uint8_t>& packet, unsigned int pos = 0);

    bool isValidCrc16() const { return crc16 == decodeCrc16; }

    bool isLast;
    uint16_t reportNumber;

    std::vector<uint8_t> data;

    uint16_t crc16; // for version 2, version 1 does not have it - the received value after decoding a packet, for encoding it will be calculated (not set here)
    uint16_t decodeCrc16; // this is computed from the packet when received, to be compared with the above (the received value)
    uint8_t version; // default 2, set it to 1 to use ver 1 - maybe support 3 as well?
};

class FirmwareUpdateMetaDataStatusReport : public Cmd
{
public:
    FirmwareUpdateMetaDataStatusReport() : Cmd(0x7A, 0x7), status(0xff) {}

    virtual bool IsReport() const
    {
        return true;
    }

    virtual std::vector<uint8_t> GetEncoded(unsigned int reserveAdvance = 0) const;
    virtual bool Decode(const std::vector<uint8_t>& packet, unsigned int pos = 0);

    bool IsStatusOk() const { return 0xff == status; }
    bool InvalidIDs() const { return 0 == status; }
    bool NotFirmwareUpdateMode() const { return 0x1 == status; }

    uint8_t status;
};

// ZWave Plus info

class ZWAVEPlusInfoGet : public Cmd
{
public:
    ZWAVEPlusInfoGet() : Cmd(0x5E, 0x1) {}

    virtual bool IsGet() const
    {
        return true;
    }
};


class ZWAVEPlusInfoReport : public Cmd
{
public:
    ZWAVEPlusInfoReport() : Cmd(0x5E, 0x2), version(0), roleType(0), nodeType(0), installerIconType(0), userIconType(0) {}

    virtual bool IsReport() const
    {
        return true;
    }

    virtual std::vector<uint8_t> GetEncoded(unsigned int reserveAdvance = 0) const;
    virtual bool Decode(const std::vector<uint8_t>& packet, unsigned int pos = 0);

    uint8_t version;
    uint8_t roleType;
    uint8_t nodeType;

    // only for version 2
    uint16_t installerIconType;
    uint16_t userIconType;
};


}

#endif // CMD_H
