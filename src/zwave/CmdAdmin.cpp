#include "CmdAdmin.h"

namespace ZWAVECommands
{

std::vector<uint8_t> NetworkManagementInclusionNodeAddStatus::GetEncoded(unsigned int reserveAdvance) const
{
    if (reserveAdvance < commandClasses.size() + 10) reserveAdvance = 10 + commandClasses.size();

    std::vector<uint8_t> res = Cmd::GetEncoded(reserveAdvance);

    res[2] = seqNo;
    res[3] = status;
    res[4] = reserved;
    res[5] = nodeId;

    unsigned int cnt = nodeInfoLen - 5;
    if (cnt != commandClasses.size()) cnt = commandClasses.size();
    res[6] = cnt + 5;
    res[7] = Properties1;
    res[8] = Properties2;
    res[9] = basicDeviceClass;
    res[10] = genericDeviceClass;
    res[11] = specificDeviceClass;

    std::copy(commandClasses.begin(), commandClasses.end(), res.begin() + 12);

    return res;
}

bool NetworkManagementInclusionNodeAddStatus::Decode(const std::vector<uint8_t>& packet, unsigned int pos)
{
    if (packet.size() < pos + 13) return false;
    if (!Cmd::Decode(packet, pos)) return false;

    seqNo = packet[pos + 2];
    status = packet[pos + 3];
    reserved = packet[pos + 4];
    nodeId = packet[pos + 5];

    nodeInfoLen = packet[pos + 6];
    Properties1 = packet[pos + 7];
    Properties2 = packet[pos + 8];
    basicDeviceClass = packet[pos + 9];
    genericDeviceClass = packet[pos + 10];
    specificDeviceClass = packet[pos + 11];

    unsigned int cnt = nodeInfoLen - 5;
    if (cnt > packet.size() - pos - 12) cnt = packet.size() - pos - 12;

    commandClasses.resize(cnt);

    std::copy(packet.begin() + pos + 12, packet.end(), commandClasses.begin());

    return true;
}



std::vector<uint8_t> NetworkManagementInclusionNodeAdd::GetEncoded(unsigned int reserveAdvance) const
{
    if (reserveAdvance < 4) reserveAdvance = 4;

    std::vector<uint8_t> res = Cmd::GetEncoded(reserveAdvance);

    res[2] = seqNo;
    res[3] = 0;
    res[4] = mode;
    res[5] = txOptions;

    return res;
}

bool NetworkManagementInclusionNodeAdd::Decode(const std::vector<uint8_t>& packet, unsigned int pos)
{
    if (packet.size() < pos + 6) return false;
    if (!Cmd::Decode(packet, pos)) return false;

    seqNo = packet[pos + 2];
    mode = packet[pos + 4];
    txOptions = packet[pos + 5];

    return true;
}


std::vector<uint8_t> NetworkManagementInclusionNodeRemove::GetEncoded(unsigned int reserveAdvance) const
{
    if (reserveAdvance < 3) reserveAdvance = 3;

    std::vector<uint8_t> res = Cmd::GetEncoded(reserveAdvance);

    res[2] = seqNo;
    res[3] = 0;
    res[4] = mode;

    return res;
}

bool NetworkManagementInclusionNodeRemove::Decode(const std::vector<uint8_t>& packet, unsigned int pos)
{
    if (packet.size() < pos + 5) return false;
    if (!Cmd::Decode(packet, pos)) return false;

    seqNo = packet[pos + 2];
    mode = packet[pos + 4];

    return true;
}

std::vector<uint8_t> NetworkManagementInclusionNodeRemoveStatus::GetEncoded(unsigned int reserveAdvance) const
{
    if (reserveAdvance < 3) reserveAdvance = 3;

    std::vector<uint8_t> res = Cmd::GetEncoded(reserveAdvance);

    res[2] = seqNo;
    res[3] = status;
    res[4] = nodeId;

    return res;
}

bool NetworkManagementInclusionNodeRemoveStatus::Decode(const std::vector<uint8_t>& packet, unsigned int pos)
{
    if (packet.size() < pos + 5) return false;
    if (!Cmd::Decode(packet, pos)) return false;

    seqNo = packet[pos + 2];
    status = packet[pos + 3];
    nodeId = packet[pos + 4];

    return true;
}


std::vector<uint8_t> NetworkManagementInclusionFailedNodeRemove::GetEncoded(unsigned int reserveAdvance) const
{
    if (reserveAdvance < 2) reserveAdvance = 2;

    std::vector<uint8_t> res = Cmd::GetEncoded(reserveAdvance);

    res[2] = seqNo;
    res[3] = nodeId;

    return res;
}

bool NetworkManagementInclusionFailedNodeRemove::Decode(const std::vector<uint8_t>& packet, unsigned int pos)
{
    if (packet.size() < pos + 4) return false;
    if (!Cmd::Decode(packet, pos)) return false;

    seqNo = packet[pos + 2];
    nodeId = packet[pos + 3];

    return true;
}

std::vector<uint8_t> NetworkManagementInclusionFailedNodeRemoveStatus::GetEncoded(unsigned int reserveAdvance) const
{
    if (reserveAdvance < 3) reserveAdvance = 3;

    std::vector<uint8_t> res = Cmd::GetEncoded(reserveAdvance);

    res[2] = seqNo;
    res[3] = status;
    res[4] = nodeId;

    return res;
}

bool NetworkManagementInclusionFailedNodeRemoveStatus::Decode(const std::vector<uint8_t>& packet, unsigned int pos)
{
    if (packet.size() < pos + 5) return false;
    if (!Cmd::Decode(packet, pos)) return false;

    seqNo = packet[pos + 2];
    status = packet[pos + 3];
    nodeId = packet[pos + 4];

    return true;
}


std::vector<uint8_t> NetworkManagementInclusionFailedNodeReplace::GetEncoded(unsigned int reserveAdvance) const
{
    if (reserveAdvance < 4) reserveAdvance = 4;

    std::vector<uint8_t> res = Cmd::GetEncoded(reserveAdvance);

    res[2] = seqNo;
    res[3] = nodeId;
    res[4] = txOptions;
    res[5] = mode;

    return res;
}

bool NetworkManagementInclusionFailedNodeReplace::Decode(const std::vector<uint8_t>& packet, unsigned int pos)
{
    if (packet.size() < pos + 6) return false;
    if (!Cmd::Decode(packet, pos)) return false;

    seqNo = packet[pos + 2];
    nodeId = packet[pos + 3];
    txOptions = packet[pos + 4];
    mode = packet[pos + 5];

    return true;
}


std::vector<uint8_t> NetworkManagementInclusionFailedNodeReplaceStatus::GetEncoded(unsigned int reserveAdvance) const
{
    if (reserveAdvance < 3) reserveAdvance = 3;

    std::vector<uint8_t> res = Cmd::GetEncoded(reserveAdvance);

    res[2] = seqNo;
    res[3] = status;
    res[4] = nodeId;

    return res;
}

bool NetworkManagementInclusionFailedNodeReplaceStatus::Decode(const std::vector<uint8_t>& packet, unsigned int pos)
{
    if (packet.size() < pos + 5) return false;
    if (!Cmd::Decode(packet, pos)) return false;

    seqNo = packet[pos + 2];
    status = packet[pos + 3];
    nodeId = packet[pos + 4];

    return true;
}



std::vector<uint8_t> InclusionControllerInitiate::GetEncoded(unsigned int reserveAdvance) const
{
    if (reserveAdvance < 2) reserveAdvance = 2;

    std::vector<uint8_t> res = Cmd::GetEncoded(reserveAdvance);

    res[2] = nodeId;
    res[3] = stepId;

    return res;
}

bool InclusionControllerInitiate::Decode(const std::vector<uint8_t>& packet, unsigned int pos)
{
    if (packet.size() < pos + 4) return false;
    if (!Cmd::Decode(packet, pos)) return false;

    nodeId = packet[pos + 2];
    stepId = packet[pos + 3];

    return true;
}



std::vector<uint8_t> InclusionControllerComplete::GetEncoded(unsigned int reserveAdvance) const
{
    if (reserveAdvance < 2) reserveAdvance = 2;

    std::vector<uint8_t> res = Cmd::GetEncoded(reserveAdvance);

    res[2] = stepId;
    res[3] = status;

    return res;
}

bool InclusionControllerComplete::Decode(const std::vector<uint8_t>& packet, unsigned int pos)
{
    if (packet.size() < pos + 4) return false;
    if (!Cmd::Decode(packet, pos)) return false;

    stepId = packet[pos + 2];
    status = packet[pos + 3];

    return true;
}


std::vector<uint8_t> TimeDateReport::GetEncoded(unsigned int reserveAdvance) const
{
    if (reserveAdvance < 4) reserveAdvance = 4;

    std::vector<uint8_t> res = Cmd::GetEncoded(reserveAdvance);

    res[2] = static_cast<uint8_t>((year >> 8) & 0xff);
    res[3] = static_cast<uint8_t>(year & 0xff);
    res[4] = month;
    res[5] = day;

    return res;
}

bool TimeDateReport::Decode(const std::vector<uint8_t>& packet, unsigned int pos)
{
    if (packet.size() < pos + 6) return false;
    if (!Cmd::Decode(packet, pos)) return false;

    year = static_cast<unsigned short int>(packet[pos + 2]) << 8;
    year |= packet[pos + 3];
    month = packet[pos + 4];
    day = packet[pos + 5];

    return true;
}

std::vector<uint8_t> TimeTimeReport::GetEncoded(unsigned int reserveAdvance) const
{
    if (reserveAdvance < 3) reserveAdvance = 3;

    std::vector<uint8_t> res = Cmd::GetEncoded(reserveAdvance);

    res[2] = hour;
    res[3] = minute;
    res[4] = second;

    return res;
}

bool TimeTimeReport::Decode(const std::vector<uint8_t>& packet, unsigned int pos)
{
    if (packet.size() < pos + 5) return false;
    if (!Cmd::Decode(packet, pos)) return false;

    hour = packet[pos + 2];
    minute = packet[pos + 3];
    second = packet[pos + 4];

    return true;
}

std::vector<uint8_t> TimeOffsetReport::GetEncoded(unsigned int reserveAdvance) const
{
    if (reserveAdvance < 9) reserveAdvance = 9;

    std::vector<uint8_t> res = Cmd::GetEncoded(reserveAdvance);

    res[2] = hourTZO;
    res[3] = minuteTZO;

    res[4] = minuteOffsetDST;

    res[5] = monthStartDST;
    res[6] = dayStartDST;
    res[7] = hourStartDST;

    res[8] = monthEndDST;
    res[9] = dayEndDST;
    res[10] = hourEndDST;

    return res;
}

bool TimeOffsetReport::Decode(const std::vector<uint8_t>& packet, unsigned int pos)
{
    if (packet.size() < pos + 11) return false;
    if (!Cmd::Decode(packet, pos)) return false;

    hourTZO = packet[pos + 2];
    minuteTZO = packet[pos + 3];

    minuteOffsetDST = packet[pos + 4];

    monthStartDST = packet[pos + 5];
    dayStartDST = packet[pos + 6];
    hourStartDST = packet[pos + 7];

    monthEndDST = packet[pos + 8];
    dayEndDST = packet[pos + 9];
    hourEndDST = packet[pos + 10];

    return true;
}


}
