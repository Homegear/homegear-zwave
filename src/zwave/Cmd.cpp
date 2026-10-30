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

#include "Cmd.h"

namespace ZWAVECommands
{

Cmd::Cmd(uint8_t theClass, uint8_t theCmd)
    : m_Class(theClass), m_Cmd(theCmd)
{
    //ctor
}

Cmd::~Cmd()
{
    //dtor
}

Cmd::Cmd(const Cmd& other)
: m_Class(other.m_Class), m_Cmd(other.m_Cmd)
{
    //copy ctor
}

Cmd& Cmd::operator=(const Cmd& rhs)
{
    if (this == &rhs) return *this; // handle self assignment
    //assignment operator
    m_Class = rhs.m_Class;
    m_Cmd = rhs.m_Cmd;

    return *this;
}


std::vector<uint8_t> Cmd::GetEncoded(unsigned int reserveAdvance) const
{
    std::vector<uint8_t> res;
    res.resize(2 + reserveAdvance);

    res[0] = m_Class;
    res[1] = m_Cmd;

    return res;
}

bool Cmd::Decode(const std::vector<uint8_t>& packet, unsigned int pos)
{
    if (packet.size() < pos + 2) return false;

    if (m_Class != packet[pos] || m_Cmd != packet[pos + 1]) return false;

    return true;
}

// COMMAND_CLASS_NO_OPERATION


std::vector<uint8_t> NoOperation::GetEncoded(unsigned int reserveAdvance) const
{
    return Cmd::GetEncoded(reserveAdvance);
}

bool NoOperation::Decode(const std::vector<uint8_t>& packet, unsigned int pos)
{
    if (packet.size() < pos + 1) return false;

    if (0 != packet[pos]) return false;

    return true;
}

// commands from COMMAND_CLASS_BASIC


std::vector<uint8_t> BasicSet::GetEncoded(unsigned int reserveAdvance) const
{
    if (!reserveAdvance) reserveAdvance = 1;

    std::vector<uint8_t> res = Cmd::GetEncoded(reserveAdvance);

    res[2] = m_Value;

    return res;
}

bool BasicSet::Decode(const std::vector<uint8_t>& packet, unsigned int pos)
{
    if (packet.size() < pos + 3) return false;

    if (!Cmd::Decode(packet, pos)) return false;

    m_Value = packet[pos + 2];

    return true;
}


std::vector<uint8_t> BasicReport::GetEncoded(unsigned int reserveAdvance) const
{
    if (!reserveAdvance)
    {
        if (1 == m_Version) reserveAdvance = 1;
        else reserveAdvance = 3;
    }

    std::vector<uint8_t> res = Cmd::GetEncoded(reserveAdvance);

    res[2] = m_Value;

    if (m_Version > 1)
    {
        res[3] = m_TargetValue;
        res[4] = m_Duration;
    }

    return res;
}

bool BasicReport::Decode(const std::vector<uint8_t>& packet, unsigned int pos)
{
    if (packet.size() < pos + 3) return false;

    if (!Cmd::Decode(packet, pos)) return false;

    m_Value = packet[pos + 2];

    if (packet.size() == pos + 5)
    {
        m_Version = 2;
        m_TargetValue = packet[pos + 3];
        m_Duration = packet[pos + 4];
    }
    else m_Version = 1;

    return true;
}


IpV4Address::IpV4Address()
    : m_Port(0)
{
    for (int i = 0; i < 16; ++i) m_Addr[i] = 0;
}


void IpV4Address::SetAddressIpV4(uint32_t addr)
{
    for (int i = 0; i < 10; ++i) m_Addr[i] = 0;

    m_Addr[10] = 0xff;
    m_Addr[11] = 0xff;

    m_Addr[12] = addr & 0xff;
    m_Addr[13] = (addr >> 8) & 0xff;
    m_Addr[14] = (addr >> 16) & 0xff;
    m_Addr[15] = (addr >> 24) & 0xff;
}

uint32_t IpV4Address::GetAddressIpV4() const
{
    uint32_t res = m_Addr[15];
    res <<= 8;
    res += m_Addr[14];
    res <<= 8;
    res += m_Addr[13];
    res <<= 8;
    res += m_Addr[12];

    return res;
}


bool IpV4Address::Encode(std::vector<uint8_t>& res, unsigned int& index) const
{
    if (res.size() < index + 18) return false;

    for (unsigned int i = 0; i < 16; ++i)
        res[index++] = m_Addr[i];

    res[index++] = (m_Port >> 8) & 0xff;
    res[index++] = m_Port & 0xff;

    return true;
}

bool IpV4Address::Decode(const std::vector<uint8_t>& packet, unsigned int& index)
{
    if (packet.size() < index + 18) return false;

    for (unsigned int i = 0; i < 16; ++i)
        m_Addr[i] = packet[index++];

    m_Port = packet[index++];
    m_Port <<= 8;
    m_Port += packet[index++];

    return true;
}


std::vector<uint8_t> BatteryReport::GetEncoded(unsigned int reserveAdvance) const
{
    if (!reserveAdvance) reserveAdvance = 1;

    std::vector<uint8_t> res = Cmd::GetEncoded(reserveAdvance);

    res[2] = m_Value;

    return res;
}

bool BatteryReport::Decode(const std::vector<uint8_t>& packet, unsigned int pos)
{
    if (packet.size() < pos + 3) return false;

    if (!Cmd::Decode(packet, pos)) return false;

    m_Value = packet[pos + 2];

    return true;
}


std::vector<uint8_t> WakeUp::GetEncoded(unsigned int reserveAdvance) const
{
    if (reserveAdvance < 4) reserveAdvance = 4;

    std::vector<uint8_t> res = Cmd::GetEncoded(reserveAdvance);

    int seconds = m_Seconds;
    uint8_t v1 = (seconds & 0xFF);
    uint8_t v2 = ((seconds >> 8) & 0xFF);
    uint8_t v3 = ((seconds >> 16) & 0xFF);

    int index = 2;
    res[index++] = v3;
    res[index++] = v2;
    res[index++] = v1;

    res[index] = m_NodeId;

    return res;
}

bool WakeUp::Decode(const std::vector<uint8_t>& packet, unsigned int pos)
{
    if (packet.size() < pos + 6) return false;

    if (!Cmd::Decode(packet, pos)) return false;

    int index = pos + 2;

    int seconds;

    seconds = packet[index++] << 16;
    seconds += packet[index++] << 8;
    seconds += packet[index++];
    m_Seconds = seconds;

    m_NodeId = packet[index];

    return true;
}


std::vector<uint8_t> SwitchBinarySet::GetEncoded(unsigned int reserveAdvance) const
{
    if (!reserveAdvance && m_Version < 2) reserveAdvance = 1;
    else if (m_Version > 1 && reserveAdvance < 2) reserveAdvance = 2;

    std::vector<uint8_t> res = Cmd::GetEncoded(reserveAdvance);

    res[2] = (m_Value ? 0xFF : 0);

    if (m_Version > 1) res[3] = (m_Duration ? 0xFF : 0);

    return res;
}

bool SwitchBinarySet::Decode(const std::vector<uint8_t>& packet, unsigned int pos)
{
    if (packet.size() < pos + 3) return false;

    if (!Cmd::Decode(packet, pos)) return false;

    m_Value = (packet[pos + 2] ? true : false);

    if (packet.size() > pos + 3)
    {
        m_Version = 2;
        m_Duration = (packet[pos + 3] ? true : false);
    }

    return true;
}


std::vector<uint8_t> SwitchBinaryReport::GetEncoded(unsigned int reserveAdvance) const
{
    if (!reserveAdvance && m_Version < 2) reserveAdvance = 1;
    else if (m_Version > 1 && reserveAdvance < 3) reserveAdvance = 3;

    std::vector<uint8_t> res = Cmd::GetEncoded(reserveAdvance);

    res[2] = (m_Value ? 0xFF : 0);

    if (m_Version > 1)
    {
        res[3] = (m_TargetValue ? 0xFF : 0);
        res[4] = (m_Duration ? 0xFF : 0);
    }

    return res;
}

bool SwitchBinaryReport::Decode(const std::vector<uint8_t>& packet, unsigned int pos)
{
    if (packet.size() < pos + 3) return false;

    if (!Cmd::Decode(packet, pos)) return false;

    m_Value = (packet[pos + 2] ? true : false);

    if (packet.size() > pos + 3)
    {
        m_Version = 2;
        m_TargetValue = (packet[pos + 3] ? true : false);
        if (packet.size() > pos + 4) m_Duration = (packet[pos + 4] ? true : false);
        else m_Duration = false;
    }

    return true;
}

std::vector<uint8_t> VersionCommandClassGet::GetEncoded(unsigned int reserveAdvance) const
{
    if (!reserveAdvance) reserveAdvance = 1;

    std::vector<uint8_t> res = Cmd::GetEncoded(reserveAdvance);

    res[2] = m_Value;

    return res;
}

bool VersionCommandClassGet::Decode(const std::vector<uint8_t>& packet, unsigned int pos)
{
    if (packet.size() < pos + 3) return false;

    if (!Cmd::Decode(packet, pos)) return false;

    m_Value = packet[pos + 2];

    return true;
}


std::vector<uint8_t> VersionReport::GetEncoded(unsigned int reserveAdvance) const
{
    const int num = std::min(int(NumberOfFirmwareTargets), int(firmwareVersions.size()));

    if (1 == commandVersion)
    {
        if (reserveAdvance < 5) reserveAdvance = 5;
    }
    else
    {
        const unsigned int len = 7 + num * 2;
        if (reserveAdvance < len) reserveAdvance = len;
    }

    std::vector<uint8_t> res = Cmd::GetEncoded(reserveAdvance);

    res[2] = LibraryType;
    res[3] = ProtocolVersion;
    res[4] = ProtocolSubversion;

    res[5] = ApplicationVersion;
    res[6] = ApplicationSubversion;

    if (commandVersion > 1)
    {
        res[7] = HardwareVersion;
        res[8] = num;

        unsigned int index = 9;
        for (int cnt = 0; cnt < num; ++cnt)
        {
            res[index++] = firmwareVersions[cnt].first;
            res[index++] = firmwareVersions[cnt].second;
        }
    }

    return res;
}

bool VersionReport::Decode(const std::vector<uint8_t>& packet, unsigned int pos)
{
    if (packet.size() < pos + 7) return false;

    if (!Cmd::Decode(packet, pos)) return false;

    if (packet.size() >= pos + 9)
        commandVersion = 2;
    else
        commandVersion = 1;

    LibraryType = packet[pos + 2];
    ProtocolVersion = packet[pos + 3];
    ProtocolSubversion = packet[pos + 4];

    ApplicationVersion = packet[pos + 5];
    ApplicationSubversion = packet[pos + 6];

    if (commandVersion > 1)
    {
        HardwareVersion = packet[pos + 7];
        NumberOfFirmwareTargets = packet[pos + 8];

        firmwareVersions.reserve(NumberOfFirmwareTargets);

        pos += 9;
        for (unsigned int cnt = 0;cnt < NumberOfFirmwareTargets; ++cnt)
        {
            if (pos >= packet.size()) break;
            const uint8_t firmwareVer = packet[pos++];
            if (pos >= packet.size()) break;
            const uint8_t firmwareSubVer = packet[pos++];

            firmwareVersions.push_back(std::make_pair(firmwareVer, firmwareSubVer));
        }
    }
    else
    {
        NumberOfFirmwareTargets = 0;
        firmwareVersions.clear();
    }

    return true;
}


std::vector<uint8_t> VersionCommandClassReport::GetEncoded(unsigned int reserveAdvance) const
{
    if (reserveAdvance < 2) reserveAdvance = 2;

    std::vector<uint8_t> res = Cmd::GetEncoded(reserveAdvance);

    res[2] = m_Value;
    res[3] = m_Version;

    return res;
}

bool VersionCommandClassReport::Decode(const std::vector<uint8_t>& packet, unsigned int pos)
{
    if (packet.size() < pos + 4) return false;

    if (!Cmd::Decode(packet, pos)) return false;

    m_Value = packet[pos + 2];
    m_Version = packet[pos + 3];

    return true;
}


std::vector<uint8_t> NodeNaming::GetEncoded(unsigned int reserveAdvance) const
{
    unsigned int len = std::min<unsigned int>(m_Name.length(), 16);

    if (reserveAdvance < 3 + len) reserveAdvance = 3 + len;

    std::vector<uint8_t> res = Cmd::GetEncoded(reserveAdvance);

    res[2] = 0x01;

    for (unsigned int i = 0; i < len; ++i)
        res[3 + i] = m_Name.at(i);

    return res;
}

bool NodeNaming::Decode(const std::vector<uint8_t>& packet, unsigned int pos)
{
    if (packet.size() < pos + 3) return false;

    if (!Cmd::Decode(packet, pos)) return false;

    unsigned int len = packet.size() - pos - 3;

    m_Name = "";

    for (unsigned int i = 0; i < len; ++i)
        m_Name += (char)packet[pos + 3 + i];

    return true;
}

std::vector<uint8_t> ZipNaming::GetEncoded(unsigned int reserveAdvance) const
{
    unsigned int len = std::min<unsigned int>(m_Name.length(), 63);

    if (reserveAdvance < 2 + len) reserveAdvance = 2 + len;

    std::vector<uint8_t> res = Cmd::GetEncoded(reserveAdvance);

    for (unsigned int i = 0; i < len; ++i)
        res[2 + i] = m_Name.at(i);

    return res;
}

bool ZipNaming::Decode(const std::vector<uint8_t>& packet, unsigned int pos)
{
    if (packet.size() < pos + 2) return false;

    if (!Cmd::Decode(packet, pos)) return false;

    unsigned int len = packet.size() - pos - 2;

    m_Name = "";

    for (unsigned int i = 0; i < len; ++i)
    {
        char c = (char)packet[pos + 2 + i];
        if (c == '_' || c == '.') c = ' ';

        if (i < len - 1 || c !='-') m_Name += c;
    }

    return true;
}

std::vector<uint8_t> ConfigurationGet::GetEncoded(unsigned int reserveAdvance) const
{
    if (!reserveAdvance) reserveAdvance = 1;

    std::vector<uint8_t> res = Cmd::GetEncoded(reserveAdvance);

    res[2] = m_ParamNo;

    return res;
}

bool ConfigurationGet::Decode(const std::vector<uint8_t>& packet, unsigned int pos)
{
    if (packet.size() < pos + 3) return false;

    if (!Cmd::Decode(packet, pos)) return false;

    m_ParamNo = packet[pos + 2];

    return true;
}


std::vector<uint8_t> ConfigurationValue::GetEncoded(unsigned int reserveAdvance) const
{
    if (SIZE8 == m_Type)
    {
        if (reserveAdvance < 3) reserveAdvance = 3;
    }
    else if (SIZE16 == m_Type)
    {
        if (reserveAdvance < 4) reserveAdvance = 4;
    }
    else if (reserveAdvance < 6) reserveAdvance = 6;

    std::vector<uint8_t> res = Cmd::GetEncoded(reserveAdvance);

    res[2] = m_ParamNo;

    switch(m_Type)
    {
    case SIZE8:
        res[3] = 1;
        res[4] = (uint8_t)(m_Value & 0xff);
        break;
    case SIZE16:
        res[3] = 2;
        res[4] = (uint8_t)((m_Value >> 8) & 0xff);
        res[5] = (uint8_t)(m_Value & 0xff);
        break;
    case SIZE32:
    default:
        res[3] = 4;
        res[4] = (uint8_t)((m_Value >> 24) & 0xff);
        res[5] = (uint8_t)((m_Value >> 16) & 0xff);
        res[6] = (uint8_t)((m_Value >> 8) & 0xff);
        res[7] = (uint8_t)(m_Value & 0xff);
        break;
    }

    return res;
}

bool ConfigurationValue::Decode(const std::vector<uint8_t>& packet, unsigned int pos)
{
    unsigned int neededLen = 5;

    if (SIZE16 == m_Type) ++neededLen;
    else if (SIZE32 == m_Type) neededLen += 4;

    if (packet.size() < pos + neededLen) return false;

    if (!Cmd::Decode(packet, pos)) return false;

    m_ParamNo = packet[pos + 2];

    switch(packet[pos + 3] & 0x7)
    {
    case 1:
        m_Type = SIZE8;
        m_Value = packet[pos + 4];
        break;
    case 2:
        m_Type = SIZE16;
        m_Value = packet[pos + 4] << 8;
        m_Value += packet[pos + 5];
        break;
    case 4:
    default:
        m_Type = SIZE32;
        m_Value = packet[pos + 4] << 24;
        m_Value += packet[pos + 5] << 16;
        m_Value += packet[pos + 6] << 8;
        m_Value += packet[pos + 7];
        break;
    }

    return true;
}


std::vector<uint8_t> MultiCmd::GetEncoded(unsigned int reserveAdvance) const
{
    unsigned int neededLen = 1;
    for (const auto& packet : m_Packets)
        neededLen += packet.size();

    if (reserveAdvance < neededLen) reserveAdvance = neededLen;

    std::vector<uint8_t> res = Cmd::GetEncoded(reserveAdvance);
    res[2] = m_Packets.size();

    // now add them all into the result
    unsigned int index = 3;
    for (const auto& packet : m_Packets)
    {
        res[index++] = packet.size();

        std::copy(packet.begin(), packet.end(), res.begin() + index);
        index += packet.size();
    }

    return res;
}


bool MultiCmd::Decode(const std::vector<uint8_t>& packet, unsigned int pos)
{
    // at least command classs + command + number of commands
    if (packet.size() < pos + 3) return false;

    if (!Cmd::Decode(packet, pos)) return false;

    uint8_t cnt = packet[pos + 2];
    m_Packets.resize(cnt);

    unsigned int index = pos + 3;
    for (auto& command : m_Packets)
    {
        uint8_t cmdsz = packet[index++];
        command.resize(cmdsz);
        std::copy(packet.begin() + index, packet.begin() + index + cmdsz, command.begin());
        index += cmdsz;
    }

    return true;
}


std::vector<uint8_t> GatewayMode::GetEncoded(unsigned int reserveAdvance) const
{
    if (reserveAdvance < 1) reserveAdvance = 1;

    std::vector<uint8_t> res = Cmd::GetEncoded(reserveAdvance);

    res[2] = (m_Mode ? 0x01 : 0x02);

    return res;
}

bool GatewayMode::Decode(const std::vector<uint8_t>& packet, unsigned int pos)
{
    if (packet.size() < pos + 3) return false;

    if (!Cmd::Decode(packet, pos)) return false;

    m_Mode = (packet[pos + 2] == 0x01 ? true : false);

    return true;
}

void GatewayUnsolicitedDestination::SetAddressIpV4(uint32_t addr)
{
    m_Addr.SetAddressIpV4(addr);
}

uint32_t GatewayUnsolicitedDestination::GetAddressIpV4() const
{
    return m_Addr.GetAddressIpV4();
}


std::vector<uint8_t> GatewayUnsolicitedDestination::GetEncoded(unsigned int reserveAdvance) const
{
    if (reserveAdvance < 18) reserveAdvance = 18;

    std::vector<uint8_t> res = Cmd::GetEncoded(reserveAdvance);

    unsigned int index = 2;

    m_Addr.Encode(res, index);

    return res;
}

bool GatewayUnsolicitedDestination::Decode(const std::vector<uint8_t>& packet, unsigned int pos)
{
    if (packet.size() < pos + 20) return false;

    if (!Cmd::Decode(packet, pos)) return false;

    unsigned int index = pos + 2;

    return m_Addr.Decode(packet, index);
}

std::vector<uint8_t> GatewayLockSet::GetEncoded(unsigned int reserveAdvance) const
{
    if (reserveAdvance < 1) reserveAdvance = 1;

    std::vector<uint8_t> res = Cmd::GetEncoded(reserveAdvance);

    res[2] = (m_Lock ? 0x01 : 0x0) | (m_Show ? 0x02 : 0x0);

    return res;
}

bool GatewayLockSet::Decode(const std::vector<uint8_t>& packet, unsigned int pos)
{
    if (packet.size() < pos + 3) return false;

    if (!Cmd::Decode(packet, pos)) return false;

    uint8_t val = packet[pos + 2];

    m_Lock = val & 0x01;
    m_Show = val & 0x02;

    return true;
}

std::vector<uint8_t> GatewayPeerGet::GetEncoded(unsigned int reserveAdvance) const
{
    if (reserveAdvance < 1) reserveAdvance = 1;

    std::vector<uint8_t> res = Cmd::GetEncoded(reserveAdvance);

    res[2] = m_Peer;

    return res;
}

bool GatewayPeerGet::Decode(const std::vector<uint8_t>& packet, unsigned int pos)
{
    if (packet.size() < pos + 3) return false;

    if (!Cmd::Decode(packet, pos)) return false;

    m_Peer = packet[pos + 2];

    return true;
}

void GatewayPeer::SetAddressIpV4(uint32_t addr)
{
    m_Addr.SetAddressIpV4(addr);
}

uint32_t GatewayPeer::GetAddressIpV4() const
{
    return m_Addr.GetAddressIpV4();
}


std::vector<uint8_t> GatewayPeer::GetEncoded(unsigned int reserveAdvance) const
{
    unsigned int len = std::min<unsigned int>(m_Name.length(), 63);
    if (reserveAdvance < 21 + len) reserveAdvance = 21 + len;

    std::vector<uint8_t> res = Cmd::GetEncoded(reserveAdvance);

    res[2] = m_Peer;

    unsigned int index = 3;

    m_Addr.Encode(res, index);

    res[index++] = len;

    for (unsigned int i = 0; i < len; ++i)
        res[index++] = m_Name.at(i);

    return res;

}


bool GatewayPeer::Decode(const std::vector<uint8_t>& packet, unsigned int pos)
{
    if (packet.size() < pos + 23) return false;

    if (!Cmd::Decode(packet, pos)) return false;

    m_Peer = packet[pos + 2];

    unsigned int index = pos + 3;

    m_Addr.Decode(packet, index);

    unsigned int len = std::min<unsigned int>(packet[index++], packet.size() - pos - 23);

    m_Name = "";

    for (unsigned int i = 0; i < len; ++i)
    {
        char c = (char)packet[index++];
        if (c == '_' || c == '.') c = ' ';

        if (i < len - 1 || c !='-') m_Name += c;
    }

    return true;
}


std::vector<uint8_t> GatewayNodeInfo::GetEncoded(unsigned int reserveAdvance) const
{
    unsigned int len = m_NonSecureClasses.size();
    unsigned int seclen = m_SecureClasses.size();

    if (seclen) len += 2 + seclen;

    if (reserveAdvance < len) reserveAdvance = len;

    std::vector<uint8_t> res = Cmd::GetEncoded(reserveAdvance);

    unsigned int index = 2;

    for (auto val : m_NonSecureClasses)
        res[index++] = val;

    if (seclen)
    {
        res[index++] = 0xf1;
        res[index++] = 0x0;

        for (auto val : m_SecureClasses)
            res[index++] = val;
    }

    return res;
}

bool GatewayNodeInfo::Decode(const std::vector<uint8_t>& packet, unsigned int pos)
{
    if (packet.size() < pos + 2) return false;

    if (!Cmd::Decode(packet, pos)) return false;

    m_NonSecureClasses.resize(0);
    m_SecureClasses.resize(0);

    int reslen = packet.size() - pos - 2;

    m_NonSecureClasses.reserve(reslen);

    unsigned int index = pos + 2;

    for (; index < packet.size(); ++index)
    {
        if (index < packet.size() - 1 && packet[index] == 0xf1 && packet[index + 1] == 0x0) break;

        m_NonSecureClasses.push_back(packet[index]);
    }

    if (index < packet.size() - 1 && packet[index] == 0xf1 && packet[index + 1] == 0x0)
    {
        m_SecureClasses.reserve(packet.size() - index - 2);
        index += 2;
        for (; index < packet.size(); ++index)
            m_SecureClasses.push_back(packet[index]);
    }

    return true;
}

uint16_t Crc16Encap::AccumCrc(uint8_t val, uint16_t crc)
{
    static const uint16_t CRC16 = 0x1021;

    for (uint8_t bitMask = 0x80; bitMask; bitMask >>= 1)
    {
        const bool NewBit = ((val & bitMask) != 0) ^ ((crc & 0x8000) != 0);
        crc <<= 1;
        if (NewBit) crc ^= CRC16;
    }

    return crc;
}

uint16_t Crc16Encap::CalcCrc(const std::vector<uint8_t>& packet, bool includeCrc16header)
{
    auto data = packet.begin();
    int len = packet.size();

    if (len <= 0) return 0;

    uint16_t crc = 0x1d0f;

    if (includeCrc16header)
    {
        uint8_t startCmd[2] = { 0x56, 0x1 }; // crc16 encap class and cmd, they are included in the crc!

        for (int p = 0; p < 2; ++p)
            crc = AccumCrc(startCmd[p], crc);
    }
    else
    {
        len -= 2; // don't include the space for crc16
        if (len <= 0) return 0;
    }

    do {
        crc = AccumCrc(*data++, crc);
    } while (--len);

    return crc;
}

// not tested, should not be used
std::vector<uint8_t> Crc16Encap::GetEncoded(unsigned int reserveAdvance) const
{
    unsigned int len = m_EncCmdPacket.size();
    if (len < 2) len = 2;
    if (reserveAdvance < 2 + len) reserveAdvance = 2 + len; // 2 for crc

    std::vector<uint8_t> res = Cmd::GetEncoded(reserveAdvance);

    if (m_EncCmdPacket.size() >= 2) std::copy(m_EncCmdPacket.begin(), m_EncCmdPacket.end(), res.begin() + 2);
    else
    {
        res[2] = m_EncClass;
        res[3] = m_EncCmd;
    }

    uint16_t crc = CalcCrc(res);
    unsigned int pos = res.size() - 2;
    res[pos] = crc >> 8;
    res[pos + 1] = crc & 0xff;

    return res;
}

bool Crc16Encap::Decode(const std::vector<uint8_t>& packet, unsigned int pos)
{
    if (packet.size() < pos + 6) return false; // 2 for crc 16 encap cls & cmd, 2 for encapsulated cls & cmd, 2 for crc
    if (!Cmd::Decode(packet, pos)) return false;

    m_EncClass = packet[pos + 2];
    m_EncCmd = packet[pos + 3];

    const int len = packet.size() - pos - 4; // 2 for crc, 2 for class + cmd for enc16
    m_EncCmdPacket.resize(len);
    unsigned int index = pos + 2;

    std::copy(packet.begin() + index, packet.begin() + index + len, m_EncCmdPacket.begin());

    // here we could check if crc matches
    index += len;
    m_DecCrc = packet[index++];
    m_DecCrc <<= 8;
    m_DecCrc |= packet[index];

    return true;
}



std::vector<uint8_t> MailboxConfigurationSet::GetEncoded(unsigned int reserveAdvance) const
{
    if (reserveAdvance < 20) reserveAdvance = 20;

    std::vector<uint8_t> res = Cmd::GetEncoded(reserveAdvance);

    res[2] = m_mode;

    if (m_mode)
    {
        unsigned int index = 3;
        m_Addr.Encode(res, index);
    }

    return res;
}

bool MailboxConfigurationSet::Decode(const std::vector<uint8_t>& packet, unsigned int pos)
{
    if (packet.size() < pos + 20) return false;

    if (!Cmd::Decode(packet, pos)) return false;

    m_mode = packet[pos + 2];

    unsigned int index = pos + 3;

    return m_Addr.Decode(packet, index);
}


std::vector<uint8_t> MailboxConfigurationReport::GetEncoded(unsigned int reserveAdvance) const
{
    if (reserveAdvance < 22) reserveAdvance = 22;

    std::vector<uint8_t> res = Cmd::GetEncoded(reserveAdvance);

    res[2] = m_mode;
    res[3] = m_MailboxCapacity >> 8;
    res[4] = m_MailboxCapacity & 0xff;

    unsigned int index = 5;

    m_Addr.Encode(res, index);

    return res;
}

bool MailboxConfigurationReport::Decode(const std::vector<uint8_t>& packet, unsigned int pos)
{
    if (packet.size() < pos + 22) return false;

    if (!Cmd::Decode(packet, pos)) return false;

    unsigned int index = pos + 2;
    m_mode = packet[index++];

    m_MailboxCapacity = packet[index++];
    m_MailboxCapacity <<= 8;
    m_MailboxCapacity += packet[index++];

    return m_Addr.Decode(packet, index);
}

std::vector<uint8_t> SecurityNonceReport::GetEncoded(unsigned int reserveAdvance) const
{
    if (reserveAdvance < 8) reserveAdvance = 8;

    std::vector<uint8_t> res = Cmd::GetEncoded(reserveAdvance);

    std::copy(nonce.begin(), nonce.end(), res.begin() + 2);

    return res;
}

bool SecurityNonceReport::Decode(const std::vector<uint8_t>& packet, unsigned int pos)
{
    if (packet.size() < pos + 10) return false;

    if (!Cmd::Decode(packet, pos)) return false;

    std::copy(packet.begin() + pos + 2, packet.begin() + pos + 10, nonce.begin());

    return true;
}

std::vector<uint8_t> SecurityMessageEncapsulation::GetEncoded(unsigned int reserveAdvance) const
{
    if (reserveAdvance < 17 + Payload.size()) reserveAdvance = 17 + Payload.size();

    std::vector<uint8_t> res = Cmd::GetEncoded(reserveAdvance);

    std::copy(InitializationVector.begin(), InitializationVector.end(), res.begin() + 2);

    //res[10] = Properties;

    std::copy(Payload.begin(), Payload.end(), res.begin() + 10);

    int index = 10 + Payload.size();
    res[index++] = ReceiverNonceId;

    std::copy(MessageAuthenthicationCode.begin(), MessageAuthenthicationCode.end(), res.begin() + index);

    return res;
}

bool SecurityMessageEncapsulation::Decode(const std::vector<uint8_t>& packet, unsigned int pos)
{
    if (packet.size() < pos + 19) return false;

    if (!Cmd::Decode(packet, pos)) return false;

    std::copy(packet.begin() + pos + 2, packet.begin() + pos + 10, InitializationVector.begin());

    //Properties = packet[pos + 10];

    int PayloadSize = packet.size() - pos - 19; // IV len + MAC len = 16, 2 for cls & cmd codes, 1 for nonce ID
    Payload.resize(PayloadSize);

    int index = pos + 10;
    std::copy(packet.begin() + index, packet.begin() + index + PayloadSize, Payload.begin());

    index += PayloadSize;

    ReceiverNonceId = packet[index++];

    std::copy(packet.begin() + index, packet.begin() + index + 8, MessageAuthenthicationCode.begin());

    return true;
}

std::vector<uint8_t> SecurityMessageEncapsulation::GetEncKey(std::vector<uint8_t>& key, uint8_t init)
{
    std::vector<uint8_t> initEncKey(16, init);

    BaseLib::Security::Gcrypt gcryptEncKey(GCRY_CIPHER_AES, GCRY_CIPHER_MODE_ECB, 0);
    gcryptEncKey.setKey(key);

    std::vector<uint8_t> encEncKey;
    gcryptEncKey.encrypt(encEncKey, initEncKey);

    return encEncKey;
}

bool SecurityMessageEncapsulation::Decrypt(std::vector<uint8_t>& key, const std::array<uint8_t, 8>& s_nonce)
{
    if (s_nonce.empty() || !s_nonce[0]) return false;

    try
    {
        std::vector<uint8_t> encEncKey = GetEncKey(key);

        std::vector<uint8_t> IV(16);
        std::copy(InitializationVector.begin(), InitializationVector.end(), IV.begin());
        std::copy(s_nonce.begin(), s_nonce.end(), IV.begin()+8);

        std::vector<uint8_t> out(32, 0);

        BaseLib::Security::Gcrypt gcrypt(GCRY_CIPHER_AES, GCRY_CIPHER_MODE_OFB, 0);
        gcrypt.setKey(encEncKey);
        gcrypt.setIv(IV);

        gcrypt.decrypt(out, Payload);

        Payload = out;

        return true;
    }
    catch(...)
    {
    }

    return false;
}



bool SecurityMessageEncapsulation::Encrypt(std::vector<uint8_t>& key, const std::array<uint8_t, 8>& s_nonce)
{
    if (s_nonce.empty() || !s_nonce[0]) return false;

    try
    {
        ReceiverNonceId = s_nonce[0];
        std::vector<uint8_t> encEncKey = GetEncKey(key);

        std::vector<uint8_t> IV(16);
        std::copy(InitializationVector.begin(), InitializationVector.end(), IV.begin());
        std::copy(s_nonce.begin(), s_nonce.end(), IV.begin()+8);

        std::vector<uint8_t> out(32, 0);

        BaseLib::Security::Gcrypt gcrypt(GCRY_CIPHER_AES, GCRY_CIPHER_MODE_OFB, 0);
        gcrypt.setKey(encEncKey);
        gcrypt.setIv(IV);

        gcrypt.encrypt(out, Payload);

        Payload = out;

        return true;
    }
    catch(...)
    {
    }

    return false;
}

std::vector<uint8_t> SecurityMessageEncapsulation::AuthSignature(uint8_t nodeIdSrc, uint8_t nodeIdTarget, std::vector<uint8_t>& key, const std::array<uint8_t, 8>& s_nonce)
{
    std::vector<uint8_t> encIV;

    try
    {
        std::vector<uint8_t> checkVector(4 + Payload.size());

        checkVector[0] = m_Cmd;
        checkVector[1] = nodeIdSrc;
        checkVector[2] = nodeIdTarget;
        checkVector[3] = Payload.size();
        std::copy(Payload.begin(), Payload.end(), checkVector.begin() + 4);

        std::vector<uint8_t> encAuthKey = GetEncKey(key, 0x55);

        BaseLib::Security::Gcrypt gcryptEnc(GCRY_CIPHER_AES, GCRY_CIPHER_MODE_ECB, 0);
        gcryptEnc.setKey(encAuthKey);

        std::vector<uint8_t> IV(16);
        std::copy(InitializationVector.begin(), InitializationVector.end(), IV.begin());
        std::copy(s_nonce.begin(), s_nonce.end(), IV.begin()+8);

        const unsigned int rem = checkVector.size() % 16;
        if (rem) checkVector.resize(checkVector.size() + (16 - rem), 0);

        gcryptEnc.encrypt(encIV, IV);

        std::vector<uint8_t> block(16);

        const unsigned int nrBlocks = checkVector.size() / 16;
        for (unsigned int b = 0; b < nrBlocks; ++b)
        {
            for (unsigned int j = 0; j < 16; ++j) block[j] = checkVector[16 * b + j] ^ encIV[j];

            gcryptEnc.encrypt(encIV, block);
        }
    }
    catch(...)
    {
    }

    return encIV;
}


bool SecurityMessageEncapsulation::AddAuthentication(uint8_t nodeIdSrc, uint8_t nodeIdTarget, std::vector<uint8_t>& key, const std::array<uint8_t, 8>& s_nonce)
{
    try
    {
        const std::vector<uint8_t> encIV = AuthSignature(nodeIdSrc, nodeIdTarget, key, s_nonce);

        if (encIV.size() >= 8)
        {
            std::copy(encIV.begin(), encIV.begin() + 8, MessageAuthenthicationCode.begin());

            return true;
        }
    }
    catch(...)
    {
    }

    return false;
}


bool SecurityMessageEncapsulation::Authenticate(uint8_t nodeIdSrc, uint8_t nodeIdTarget, std::vector<uint8_t>& key, const std::array<uint8_t, 8>& s_nonce)
{
    try
    {
        const std::vector<uint8_t> encIV = AuthSignature(nodeIdSrc, nodeIdTarget, key, s_nonce);

        if (encIV.size() < 8) return false;

        for (unsigned int i = 0; i < 8; ++i)
            if (MessageAuthenthicationCode[i] != encIV[i]) return false;

        return true;
    }
    catch(...)
    {
    }

    return false;
}



std::vector<uint8_t> SecuritySchemeGet::GetEncoded(unsigned int reserveAdvance) const
{
    if (reserveAdvance < 1) reserveAdvance = 1;

    std::vector<uint8_t> res = Cmd::GetEncoded(reserveAdvance);

    res[2] = schemes;

    return res;
}

bool SecuritySchemeGet::Decode(const std::vector<uint8_t>& packet, unsigned int pos)
{
    if (packet.size() < pos + 3) return false;

    if (!Cmd::Decode(packet, pos)) return false;

    schemes = packet[pos + 2];

    return true;
}


std::vector<uint8_t> SecuritySchemeReport::GetEncoded(unsigned int reserveAdvance) const
{
    if (reserveAdvance < 1) reserveAdvance = 1;

    std::vector<uint8_t> res = Cmd::GetEncoded(reserveAdvance);

    res[2] = schemes;

    return res;
}


bool SecuritySchemeReport::Decode(const std::vector<uint8_t>& packet, unsigned int pos)
{
    if (packet.size() < pos + 3) return false;

    if (!Cmd::Decode(packet, pos)) return false;

    schemes = packet[pos + 2];

    return true;
}


std::vector<uint8_t> SecurityCommandsSupportedReport::GetEncoded(unsigned int reserveAdvance) const
{
    unsigned int neededSize = 1 + classes.size();
    if (reserveAdvance < neededSize) reserveAdvance = neededSize;

    std::vector<uint8_t> res = Cmd::GetEncoded(reserveAdvance);

    res[2] = reportsToFollow;
    std::copy(classes.begin(), classes.end(), res.begin() + 3);

    return res;
}

bool SecurityCommandsSupportedReport::Decode(const std::vector<uint8_t>& packet, unsigned int pos)
{
    if (packet.size() < pos + 3) return false;
    if (!Cmd::Decode(packet, pos)) return false;

    reportsToFollow = packet[pos + 2];

    unsigned int realsize = (unsigned int)(packet.size() - pos - 3);
    classes.resize(realsize);
    std::copy(packet.begin() + pos + 3, packet.end(), classes.begin());

    return true;
}

std::vector<uint8_t> NetworkKeySet::GetEncoded(unsigned int reserveAdvance) const
{
    if (reserveAdvance < key.size()) reserveAdvance = key.size();

    std::vector<uint8_t> res = Cmd::GetEncoded(reserveAdvance);

    std::copy(key.begin(), key.end(), res.begin() + 2);

    return res;
}

bool NetworkKeySet::Decode(const std::vector<uint8_t>& packet, unsigned int pos)
{
    if (packet.size() < pos + 3) return false;

    if (!Cmd::Decode(packet, pos)) return false;

    const int len = std::min(16, static_cast<int>(packet.size() - pos - 2));
    key.resize(len);

    std::copy(packet.begin() + pos + 2, packet.begin() + pos + 2 + len, key.begin());

    return true;
}




// ******************************************************************************************************************************
// multi instance / multi channel

std::vector<uint8_t> MultiChannelCmdEncap::GetEncoded(unsigned int reserveAdvance) const
{
    if (reserveAdvance < 2 + Payload.size()) reserveAdvance = 2 + Payload.size();

    std::vector<uint8_t> res = Cmd::GetEncoded(reserveAdvance);

    res[2] = SourceEndPoint;
    res[3] = DestinationEndPoint;

    std::copy(Payload.begin(), Payload.end(), res.begin() + 4);

    return res;
}

bool MultiChannelCmdEncap::Decode(const std::vector<uint8_t>& packet, unsigned int pos)
{
    if (packet.size() < pos + 4) return false;

    if (!Cmd::Decode(packet, pos)) return false;

    SourceEndPoint = packet[pos + 2];
    DestinationEndPoint = packet[pos + 3];

    Payload.resize(packet.size() - pos - 4);
    std::copy(packet.begin() + pos + 4, packet.end(), Payload.begin());

    return true;
}


std::vector<uint8_t> MultiInstanceCmdEncap::GetEncoded(unsigned int reserveAdvance) const
{
    if (reserveAdvance < 1 + Payload.size()) reserveAdvance = 1 + Payload.size();

    std::vector<uint8_t> res = Cmd::GetEncoded(reserveAdvance);

    res[2] = Instance;

    std::copy(Payload.begin(), Payload.end(), res.begin() + 3);

    return res;
}

bool MultiInstanceCmdEncap::Decode(const std::vector<uint8_t>& packet, unsigned int pos)
{
    if (packet.size() < pos + 3) return false;

    if (!Cmd::Decode(packet, pos)) return false;

    Instance = packet[pos + 2];

    Payload.resize(packet.size() - pos - 3);
    std::copy(packet.begin() + pos + 3, packet.end(), Payload.begin());

    return true;
}


bool MultiChannelEndpointReport::Decode(const std::vector<uint8_t>& packet, unsigned int pos)
{
    if (packet.size() < pos + 4) return false;

    if (!Cmd::Decode(packet, pos)) return false;

    identDynamic = packet[pos + 2];
    endPointsNo = packet[pos + 3];

    return true;
}

std::vector<uint8_t> MultiChannelEndpointReport::GetEncoded(unsigned int reserveAdvance) const
{
    if (reserveAdvance < 2) reserveAdvance = 2;

    std::vector<uint8_t> res = Cmd::GetEncoded(reserveAdvance);

    res[2] = identDynamic;
    res[3] = endPointsNo;

    return res;
}


std::vector<uint8_t> MultiChannelCapabilityGet::GetEncoded(unsigned int reserveAdvance) const
{
    if (reserveAdvance < 1) reserveAdvance = 1;

    std::vector<uint8_t> res = Cmd::GetEncoded(reserveAdvance);

    res[2] = endPoint;

    return res;
}

bool MultiChannelCapabilityGet::Decode(const std::vector<uint8_t>& packet, unsigned int pos)
{
    if (packet.size() < pos + 3) return false;

    if (!Cmd::Decode(packet, pos)) return false;

    endPoint = packet[pos + 2];

    return true;
}


std::vector<uint8_t> MultiChannelCapabilityReport::GetEncoded(unsigned int reserveAdvance) const
{
    if (reserveAdvance < 3 + classes.size()) reserveAdvance = 3 + classes.size();

    std::vector<uint8_t> res = Cmd::GetEncoded(reserveAdvance);

    res[2] = endPoint;
    res[3] = genDevClass;
    res[4] = specDevClass;

    std::copy(classes.begin(), classes.end(), res.begin() + 5);

    return res;
}

bool MultiChannelCapabilityReport::Decode(const std::vector<uint8_t>& packet, unsigned int pos)
{
    if (packet.size() < pos + 5) return false;

    if (!Cmd::Decode(packet, pos)) return false;

    endPoint = packet[pos + 2];
    genDevClass = packet[pos + 3];
    specDevClass = packet[pos + 4];

    classes.resize(packet.size() - pos - 5);
    std::copy(packet.begin() + pos + 5, packet.end(), classes.begin());

    return true;
}


bool MultiChannelEndpointFind::Decode(const std::vector<uint8_t>& packet, unsigned int pos)
{
    if (packet.size() < pos + 2) return false;

    if (!Cmd::Decode(packet, pos)) return false;

    genDevClass = packet[pos + 2];
    specDevClass = packet[pos + 3];

    return true;
}


std::vector<uint8_t> MultiChannelEndpointFindReport::GetEncoded(unsigned int reserveAdvance) const
{
    if (reserveAdvance < 3 + endPoints.size()) reserveAdvance = 3 + endPoints.size();

    std::vector<uint8_t> res = Cmd::GetEncoded(reserveAdvance);

    res[2] = reportsToFollow;
    res[3] = genDevClass;
    res[4] = specDevClass;

    std::copy(endPoints.begin(), endPoints.end(), res.begin() + 5);

    return res;
}

bool MultiChannelEndpointFindReport::Decode(const std::vector<uint8_t>& packet, unsigned int pos)
{
    if (packet.size() < pos + 3) return false;

    if (!Cmd::Decode(packet, pos)) return false;

    reportsToFollow = packet[pos + 2];
    genDevClass = packet[pos + 3];
    specDevClass = packet[pos + 4];

    endPoints.resize(packet.size() - pos - 5);
    std::copy(packet.begin() + pos + 5, packet.end(), endPoints.begin());

    return true;
}


std::vector<uint8_t> MultiChannelEndpointFind::GetEncoded(unsigned int reserveAdvance) const
{
    if (reserveAdvance < 2) reserveAdvance = 2;

    std::vector<uint8_t> res = Cmd::GetEncoded(reserveAdvance);

    res[2] = genDevClass;
    res[3] = specDevClass;

    return res;
}

bool MultiInstanceGet::Decode(const std::vector<uint8_t>& packet, unsigned int pos)
{
    if (packet.size() < pos + 3) return false;

    if (!Cmd::Decode(packet, pos)) return false;

    cmdClass = packet[pos + 2];

    return true;
}

std::vector<uint8_t> MultiInstanceGet::GetEncoded(unsigned int reserveAdvance) const
{
    if (reserveAdvance < 1) reserveAdvance = 1;

    std::vector<uint8_t> res = Cmd::GetEncoded(reserveAdvance);

    res[2] = cmdClass;

    return res;
}

bool MultiInstanceReport::Decode(const std::vector<uint8_t>& packet, unsigned int pos)
{
    if (packet.size() < pos + 4) return false;

    if (!Cmd::Decode(packet, pos)) return false;

    cmdClass = packet[pos + 2];
    instances = packet[pos + 3];

    return true;
}

std::vector<uint8_t> MultiInstanceReport::GetEncoded(unsigned int reserveAdvance) const
{
    if (reserveAdvance < 2) reserveAdvance = 2;

    std::vector<uint8_t> res = Cmd::GetEncoded(reserveAdvance);

    res[2] = cmdClass;
    res[3] = instances;

    return res;
}


// ******************************************************************************************************************************


std::vector<uint8_t> ManufacturerSpecificReport::GetEncoded(unsigned int reserveAdvance) const
{
    if (reserveAdvance < 6) reserveAdvance = 6;

    std::vector<uint8_t> res = Cmd::GetEncoded(reserveAdvance);

    res[2] = manufacturerID >> 8;
    res[3] = manufacturerID & 0xff;

    res[4] = productType >> 8;
    res[5] = productType & 0xff;

    res[6] = productID >> 8;
    res[7] = productID & 0xff;

    return res;
}

bool ManufacturerSpecificReport::Decode(const std::vector<uint8_t>& packet, unsigned int pos)
{
    if (packet.size() < pos + 8) return false;

    if (!Cmd::Decode(packet, pos)) return false;

    unsigned int index = pos + 2;

    manufacturerID = packet[index++];
    manufacturerID <<= 8;
    manufacturerID += packet[index++];

    productType = packet[index++];
    productType <<= 8;
    productType += packet[index++];

    productID = packet[index++];
    productID <<= 8;
    productID += packet[index];

    return true;
}

std::vector<uint8_t> AssociationGroupingsReport::GetEncoded(unsigned int reserveAdvance) const
{
    if (reserveAdvance < 1) reserveAdvance = 1;

    std::vector<uint8_t> res = Cmd::GetEncoded(reserveAdvance);

    res[2] = GroupingsNumber;

    return res;
}

bool AssociationGroupingsReport::Decode(const std::vector<uint8_t>& packet, unsigned int pos)
{
    if (packet.size() < pos + 3) return false;
    if (!Cmd::Decode(packet, pos)) return false;

    GroupingsNumber = packet[pos + 2];

    return true;
}

std::vector<uint8_t> AssociationGet::GetEncoded(unsigned int reserveAdvance) const
{
    if (reserveAdvance < 1) reserveAdvance = 1;

    std::vector<uint8_t> res = Cmd::GetEncoded(reserveAdvance);

    res[2] = GroupingsId;

    return res;
}

bool AssociationGet::Decode(const std::vector<uint8_t>& packet, unsigned int pos)
{
    if (packet.size() < pos + 3) return false;
    if (!Cmd::Decode(packet, pos)) return false;

    GroupingsId = packet[pos + 2];

    return true;
}

std::vector<uint8_t> AssociationChange::GetEncoded(unsigned int reserveAdvance) const
{
    if (reserveAdvance < 1 + NodeIds.size()) reserveAdvance = 1 + NodeIds.size();

    std::vector<uint8_t> res = Cmd::GetEncoded(reserveAdvance);

    res[2] = GroupingsId;

    std::copy(NodeIds.begin(), NodeIds.end(), res.begin() + 3);

    return res;
}

bool AssociationChange::Decode(const std::vector<uint8_t>& packet, unsigned int pos)
{
    if (packet.size() < pos + 4) return false;
    if (!Cmd::Decode(packet, pos)) return false;

    GroupingsId = packet[pos + 2];

    NodeIds.resize(packet.size() - pos - 3);

    std::copy(packet.begin() + pos + 3, packet.end(), NodeIds.begin());

    return true;
}


std::vector<uint8_t> AssociationReport::GetEncoded(unsigned int reserveAdvance) const
{
    if (reserveAdvance < 3 + Nodes.size()) reserveAdvance = 3 + Nodes.size();

    std::vector<uint8_t> res = Cmd::GetEncoded(reserveAdvance);

    res[2] = GroupingsId;
    res[3] = MaxNodes;
    res[4] = Nodes.size();

    std::copy(Nodes.begin(), Nodes.end(), res.begin() + 5);

    return res;
}

bool AssociationReport::Decode(const std::vector<uint8_t>& packet, unsigned int pos)
{
    if (packet.size() < pos + 6) return false;
    if (!Cmd::Decode(packet, pos)) return false;

    GroupingsId = packet[pos + 2];
    MaxNodes = packet[pos + 3];

    unsigned int cnt = packet[pos+4];

    if (cnt > packet.size() - pos - 5) cnt = packet.size() - pos - 5;

    Nodes.resize(cnt);

    std::copy(packet.begin() + pos + 5, packet.end(), Nodes.begin());

    return true;
}




// Firmware classes


std::vector<uint8_t> FirmwareMetaDataReport::GetEncoded(unsigned int reserveAdvance) const
{
    if (reserveAdvance < 6) reserveAdvance = 6;

    std::vector<uint8_t> res = Cmd::GetEncoded(reserveAdvance);

    res[2] = manufacturerID >> 8;
    res[3] = manufacturerID & 0xff;

    res[4] = firmwareID >> 8;
    res[5] = firmwareID & 0xff;

    res[6] = crc16 >> 8;
    res[7] = crc16 & 0xff;

    return res;
}

bool FirmwareMetaDataReport::Decode(const std::vector<uint8_t>& packet, unsigned int pos)
{
    if (packet.size() < pos + 8) return false;
    if (!Cmd::Decode(packet, pos)) return false;

    unsigned int index = pos + 2;

    manufacturerID = packet[index++];
    manufacturerID <<= 8;
    manufacturerID += packet[index++];

    firmwareID = packet[index++];
    firmwareID <<= 8;
    firmwareID += packet[index++];

    crc16 = packet[index++];
    crc16 <<= 8;
    crc16 += packet[index];

    return true;
}


std::vector<uint8_t> FirmwareUpdateMetaDataRequestGet::GetEncoded(unsigned int reserveAdvance) const
{
    if (reserveAdvance < 6) reserveAdvance = 6;

    std::vector<uint8_t> res = Cmd::GetEncoded(reserveAdvance);

    res[2] = manufacturerID >> 8;
    res[3] = manufacturerID & 0xff;

    res[4] = firmwareID >> 8;
    res[5] = firmwareID & 0xff;

    res[6] = crc16 >> 8;
    res[7] = crc16 & 0xff;

    return res;
}

bool FirmwareUpdateMetaDataRequestGet::Decode(const std::vector<uint8_t>& packet, unsigned int pos)
{
    if (packet.size() < pos + 8) return false;
    if (!Cmd::Decode(packet, pos)) return false;

    unsigned int index = pos + 2;

    manufacturerID = packet[index++];
    manufacturerID <<= 8;
    manufacturerID += packet[index++];

    firmwareID = packet[index++];
    firmwareID <<= 8;
    firmwareID += packet[index++];

    crc16 = packet[index++];
    crc16 <<= 8;
    crc16 += packet[index];

    return true;
}

std::vector<uint8_t> FirmwareUpdateMetaDataRequestReport::GetEncoded(unsigned int reserveAdvance) const
{
    if (reserveAdvance < 1) reserveAdvance = 1;

    std::vector<uint8_t> res = Cmd::GetEncoded(reserveAdvance);

    res[2] = status;

    return res;
}

bool FirmwareUpdateMetaDataRequestReport::Decode(const std::vector<uint8_t>& packet, unsigned int pos)
{
    if (packet.size() < pos + 3) return false;
    if (!Cmd::Decode(packet, pos)) return false;

    const unsigned int index = pos + 2;

    status = packet[index];

    return true;
}


std::vector<uint8_t> FirmwareUpdateMetaDataGet::GetEncoded(unsigned int reserveAdvance) const
{
    if (reserveAdvance < 3) reserveAdvance = 3;

    std::vector<uint8_t> res = Cmd::GetEncoded(reserveAdvance);

    res[2] = nrReports;

    res[3] = reportNumber >> 8;
    res[4] = reportNumber & 0xff;

    return res;
}

bool FirmwareUpdateMetaDataGet::Decode(const std::vector<uint8_t>& packet, unsigned int pos)
{
    if (packet.size() < pos + 5) return false;
    if (!Cmd::Decode(packet, pos)) return false;

    unsigned int index = pos + 2;

    nrReports = packet[index++];

    reportNumber = packet[index++];
    reportNumber <<= 8;
    reportNumber += packet[index++];

    return true;
}

std::vector<uint8_t> FirmwareUpdateMetaDataReport::GetEncoded(unsigned int reserveAdvance) const
{
    const unsigned int additional = (version == 2 ? 2 : 0);
    if (reserveAdvance < 2 + data.size() + additional) reserveAdvance = 2 + data.size() + additional;

    std::vector<uint8_t> res = Cmd::GetEncoded(reserveAdvance);

    res[2] = reportNumber >> 8;
    res[2] &= 0x7;
    res[2] |= (isLast ? 0x8 : 0);

    res[3] = reportNumber & 0xff;

    std::copy(data.begin(), data.end(), res.begin() + 4);

    uint16_t crc16t = 0x1d0f;
    for (unsigned int i = 0; i < res.size() - 2; ++i)
        crc16t = Crc16Encap::AccumCrc(res[i], crc16t);

    if (2 == version)
    {
        res[res.size() - 2] = crc16t >> 8;
        res[res.size() - 1] = crc16t & 0xff;
    }

    return res;
}

bool FirmwareUpdateMetaDataReport::Decode(const std::vector<uint8_t>& packet, unsigned int pos)
{
    if (packet.size() < pos + 5) return false;
    if (!Cmd::Decode(packet, pos)) return false;

    unsigned int index = pos + 2;

    reportNumber = packet[index++];
    isLast = reportNumber & 0x8;
    reportNumber &= 0x7;
    reportNumber <<= 8;
    reportNumber += packet[index];

    unsigned int cnt = packet.size() - pos - 5;
    if (cnt > 0)
    {
        data.resize(cnt);

        std::copy(packet.begin() + pos + 5, packet.end(), data.begin());

        if (2 == version && data.size() >= 2)
        {
            const unsigned int sz = data.size() - 2;
            crc16 = data[sz];
            crc16 <<= 8;
            crc16 += data[sz + 1];
            data.resize(sz);

            decodeCrc16 = 0x1d0f;
            for (unsigned int i = pos; i < packet.size() - 2; ++i)
                decodeCrc16 = Crc16Encap::AccumCrc(packet[i], decodeCrc16);
        }
    }
    else data.resize(0);

    return true;
}

std::vector<uint8_t> FirmwareUpdateMetaDataStatusReport::GetEncoded(unsigned int reserveAdvance) const
{
    if (reserveAdvance < 1) reserveAdvance = 1;

    std::vector<uint8_t> res = Cmd::GetEncoded(reserveAdvance);

    res[2] = status;

    return res;
}

bool FirmwareUpdateMetaDataStatusReport::Decode(const std::vector<uint8_t>& packet, unsigned int pos)
{
    if (packet.size() < pos + 3) return false;
    if (!Cmd::Decode(packet, pos)) return false;

    const unsigned int index = pos + 2;

    status = packet[index];

    return true;
}


std::vector<uint8_t> ZWAVEPlusInfoReport::GetEncoded(unsigned int reserveAdvance) const
{
    if (reserveAdvance < 3) reserveAdvance = 3;

    std::vector<uint8_t> res = Cmd::GetEncoded(reserveAdvance);

    res[2] = version;
    res[3] = roleType;
    res[4] = nodeType;

    if (reserveAdvance >= 7)
    {
        res[5] = installerIconType >> 8;
        res[6] = installerIconType & 0xff;
        res[7] = userIconType >> 8;
        res[8] = userIconType & 0xff;
    }

    return res;
}


bool ZWAVEPlusInfoReport::Decode(const std::vector<uint8_t>& packet, unsigned int pos)
{
    if (packet.size() < pos + 5) return false;
    if (!Cmd::Decode(packet, pos)) return false;

    unsigned int index = pos + 2;

    version = packet[index++];
    roleType = packet[index++];
    nodeType = packet[index++];

    if (packet.size() < pos + 9)
    {
        installerIconType = 0;
        userIconType = 0;

        return true;
    }

    return true;
}


}
