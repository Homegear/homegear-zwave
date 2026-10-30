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

#include "NetworkManagement.h"

#ifdef HAS_ZIP


#include "ZIPConnection.h"

#include "../GD.h"

#include "Cmd.h"


#define COMMAND_CLASS_NETWORK_MANAGEMENT_INCLUSION 0x34
#define COMMAND_CLASS_NETWORK_MANAGEMENT_BASIC     0x4D

#define NODE_ADD                                   0x01
#define NODE_REMOVE                                0x03
#define FAILED_NODE_REMOVE                         0x07
#define FAILED_NODE_REPLACE                        0x09

#define DEFAULT_SET                                0x06



#define NODE_ADD_KEYS_SET_EX_ACCEPT_BIT 0x01
#define NODE_ADD_KEYS_REPORT_REQUEST_CSA_BIT 0x01
#define NODE_ADD_KEYS_SET_CSA_GRANTED_BIT 0x02
#define NODE_ADD_DSK_SET_EX_ACCEPT_BIT 0x80


#define SECURITY_0_NETWORK_KEY_BIT 0x80
#define SECURITY_2_ACCESS_CLASS_KEY 0x04
#define SECURITY_2_AUTHENTICATED_CLASS_KEY 0x02
#define SECURITY_2_UNAUTHENTICATED_CLASS_KEY 0x01

#define EVENTS_NO 12

NetworkManagement::s2_transition_t NetworkManagement::s2_transition_table[EVENTS_NO] =
{
    {NetworkManagement::INC_IDLE, INCLUDING_START, NO_ACTION, NetworkManagement::AWAITING_KEYS_REPORT},
    /* To support inclusion-on-behalf we accept keys report without explicit INCLUDING_START */
    {NetworkManagement::INC_IDLE, KEYS_REPORT_RECEIVED, &NetworkManagement::KeysReportReceived, NetworkManagement::AWAITING_DSK_REPORT},
    {NetworkManagement::AWAITING_KEYS_REPORT, KEYS_REPORT_RECEIVED, &NetworkManagement::KeysReportReceived, NetworkManagement::AWAITING_DSK_REPORT},

    {NetworkManagement::AWAITING_DSK_REPORT, DSK_REPORT_RECEIVED, &NetworkManagement::DSKReportReceived, NetworkManagement::AWAITING_STATUS_DONE},
    {NetworkManagement::AWAITING_DSK_REPORT, STATUS_RECEIVED, &NetworkManagement::ReportInclusionDone,  NetworkManagement::AWAITING_STATUS_DONE},

    {NetworkManagement::AWAITING_STATUS_DONE, STATUS_RECEIVED, &NetworkManagement::ReportInclusionDone, NetworkManagement::INC_IDLE},
    /* This transition rule is for nonsecure inclusion */
    {NetworkManagement::AWAITING_KEYS_REPORT, STATUS_RECEIVED, &NetworkManagement::ReportInclusionDone, NetworkManagement::INC_IDLE},
    /* Keys Report can arrive at any time, solicited or unsolicited, so let us just accept it whenever */
    {NetworkManagement::INC_IDLE, REMOVE_STATUS_RECEIVED, NO_ACTION, NetworkManagement::INC_IDLE},
    {NetworkManagement::INC_IDLE, FAILED_REMOVE_STATUS_RECEIVED, NO_ACTION, NetworkManagement::INC_IDLE},
    {NetworkManagement::INC_IDLE, FAILED_REPLACE_STATUS_RECEIVED, NO_ACTION, NetworkManagement::INC_IDLE},

    {NetworkManagement::STATE_ANY, KEYS_REPORT_RECEIVED, &NetworkManagement::KeysReportReceived, NetworkManagement::AWAITING_DSK_REPORT},

    {NetworkManagement::STATE_ANY, ABORT_EVENT, NO_ACTION, NetworkManagement::INC_IDLE}
};


NetworkManagement::NetworkManagement(std::shared_ptr<ZIPConnection> conn)
    : inclusion_context{0, 0},
      connection(conn),
      inclusion_state(INC_IDLE),
      inclusion_mode(NORMAL_INCLUSION),
      granted_keys(0),
      dsk_len(0)
{
    //ctor
}

NetworkManagement::~NetworkManagement()
{
    //dtor
}



bool NetworkManagement::CmdAddNode(bool secure, bool highPower)
{
    ZWave::GD::out.printInfo("Network Management: Start node inclusion");

    if (!IsIdle())
    {
        if(ZWave::GD::bl->debugLevel >= 4) ZWave::GD::out.printDebug("Network Management: Not idle, giving up...");
        return false;
    }

    int idx = 0;
    uint8_t buf[MAX_BUF_CMD];

    buf[idx++] = COMMAND_CLASS_NETWORK_MANAGEMENT_INCLUSION;
    buf[idx++] = NODE_ADD;
    buf[idx++] = connection->GetUniqueSeqNo();
    buf[idx++] = 0x0; // reserved
    buf[idx++] = (secure ? 0x07 : 0x01); /* ADD_NODE_S2 | ANY */

    buf[idx] = 0x01;

    if (highPower) buf[idx] |= 0x04 | 0x20 | 0x80; // auto route and explore only for 'high power'
    else buf[idx] |= 0x02;

    connection->ForceConnectionIdle();
    bool res = connection->SendAsync(buf, ++idx);

    if(!res && ZWave::GD::bl->debugLevel >= 4) ZWave::GD::out.printInfo("Network Management: Connection busy, try again later");

    return res;
}

bool NetworkManagement::CmdRemoveNode(bool highPower)
{
    if(ZWave::GD::bl->debugLevel >= 4) ZWave::GD::out.printInfo("Network Management: Start node removal");

    if (!IsIdle())
    {
        ZWave::GD::out.printDebug("Network Management: Not idle, giving up...");
        return false;
    }

    int idx = 0;
    uint8_t buf[MAX_BUF_CMD];

    buf[idx++] = COMMAND_CLASS_NETWORK_MANAGEMENT_INCLUSION;
    buf[idx++] = NODE_REMOVE;
    buf[idx++] = connection->GetUniqueSeqNo();
    buf[idx++] = 0;

    buf[idx] = 0x01; /* NODE_REMOVE_ANY */

    //buf[idx] = 0x0;
    // has no option for 'high power' for remove

    connection->ForceConnectionIdle();
    bool res = connection->SendAsync(buf, ++idx);

    if(!res && ZWave::GD::bl->debugLevel >= 4) ZWave::GD::out.printInfo("Network Management: Connection busy, try again later");

    return res;
}


bool NetworkManagement::CmdRemoveFailedNode(uint8_t nodeId)
{
    ZWave::GD::out.printInfo("Network Management: Start failed node removal");

    if (!IsIdle())
    {
        if(ZWave::GD::bl->debugLevel >= 4) ZWave::GD::out.printDebug("Network Management: Not idle, giving up...");
        return false;
    }

    int idx = 0;
    uint8_t buf[MAX_BUF_CMD];

    buf[idx++] = COMMAND_CLASS_NETWORK_MANAGEMENT_INCLUSION;
    buf[idx++] = FAILED_NODE_REMOVE;
    buf[idx++] = connection->GetUniqueSeqNo();
    buf[idx++] = nodeId;

    connection->ForceConnectionIdle();
    bool res = connection->SendAsync(buf, idx);

    if(!res && ZWave::GD::bl->debugLevel >= 4) ZWave::GD::out.printInfo("Network Management: Connection busy, try again later");

    return res;
}

bool NetworkManagement::CmdReplaceFailedNode(uint8_t nodeId)
{
    if(ZWave::GD::bl->debugLevel >= 4) ZWave::GD::out.printInfo("Network Management: Start failed node replacement");

    if (!IsIdle())
    {
        if(ZWave::GD::bl->debugLevel >= 4) ZWave::GD::out.printDebug("Network Management: Not idle, giving up...");
        return false;
    }

    int idx = 0;
    uint8_t buf[MAX_BUF_CMD];

    buf[idx++] = COMMAND_CLASS_NETWORK_MANAGEMENT_INCLUSION;
    buf[idx++] = FAILED_NODE_REPLACE;
    buf[idx++] = connection->GetUniqueSeqNo();
    buf[idx++] = nodeId;
    buf[idx++] = 0;
    buf[idx++] = 0x01; // start replace

    connection->ForceConnectionIdle();
    bool res = connection->SendAsync(buf, idx);

    if (!res) ZWave::GD::out.printInfo("Network Management: Connection busy, try again later");

    return res;
}


bool NetworkManagement::CmdSetDefault()
{
    if(ZWave::GD::bl->debugLevel >= 4) ZWave::GD::out.printInfo("Network Management: Reset!");

    if (!IsIdle())
    {
        if(ZWave::GD::bl->debugLevel >= 4) ZWave::GD::out.printDebug("Network Management: Not idle, giving up...");
        return false;
    }

    int idx = 0;
    uint8_t buf[MAX_BUF_CMD];

    buf[idx++] = COMMAND_CLASS_NETWORK_MANAGEMENT_BASIC;
    buf[idx++] = DEFAULT_SET;
    buf[idx++] = connection->GetUniqueSeqNo();

    connection->ForceConnectionIdle();
    bool res = connection->SendAsync(buf, idx);

    if (!res) ZWave::GD::out.printInfo("Network Management: Connection busy, try again later");

    return res;
}


bool NetworkManagement::CmdLearnModeSet(bool enable)
{
    if(ZWave::GD::bl->debugLevel >= 4) ZWave::GD::out.printInfo("Network Management: Learn mode");

    if (!IsIdle())
    {
        if(ZWave::GD::bl->debugLevel >= 4) ZWave::GD::out.printDebug("Network Management: Not idle, giving up...");
        return false;
    }

    int idx = 0;
    uint8_t buf[MAX_BUF_CMD];

    buf[idx++] = COMMAND_CLASS_NETWORK_MANAGEMENT_BASIC;
    buf[idx++] = 0x01; // LEARN_MODE_SET
    buf[idx++] = connection->GetUniqueSeqNo();
    buf[idx++] = 0; // reserved
    buf[idx++] = (enable ? 0x02 : 0); // LEARN_MODE_NWI or disable

    LearnModeStart();

    connection->ForceConnectionIdle();
    bool res =  connection->SendAsync(buf, idx);

    if(!res && ZWave::GD::bl->debugLevel >= 4) ZWave::GD::out.printInfo("Network Management: Connection busy, try again later");

    return res;
}

bool NetworkManagement::CmdLearnModeExclusionSet()
{
    if(ZWave::GD::bl->debugLevel >= 4) ZWave::GD::out.printInfo("Network Management: Learn mode");

    if (!IsIdle())
    {
        if(ZWave::GD::bl->debugLevel >= 4) ZWave::GD::out.printDebug("Network Management: Not idle, giving up...");
        return false;
    }

    int idx = 0;
    uint8_t buf[MAX_BUF_CMD];

    buf[idx++] = COMMAND_CLASS_NETWORK_MANAGEMENT_BASIC;
    buf[idx++] = 0x01; // LEARN_MODE_SET
    buf[idx++] = connection->GetUniqueSeqNo();
    buf[idx++] = 0; // reserved
    buf[idx++] = 3;

    LearnModeStart();

    connection->ForceConnectionIdle();
    bool res = connection->SendAsync(buf, idx);

    if (!res) ZWave::GD::out.printInfo("Network Management: Connection busy, try again later");

    return res;
}


bool NetworkManagement::CmdRequestNetworkUpdate()
{
    if(ZWave::GD::bl->debugLevel >= 4) ZWave::GD::out.printInfo("Network Management: Update network");

    if (!IsIdle())
    {
        if(ZWave::GD::bl->debugLevel >= 4) ZWave::GD::out.printDebug("Network Management: Not idle, giving up...");
        return false;
    }

    int idx = 0;
    uint8_t buf[MAX_BUF_CMD];

    buf[idx++] = COMMAND_CLASS_NETWORK_MANAGEMENT_BASIC;
    buf[idx++] = 0x03; //COMMAND_NETWORK_UPDATE_REQUEST
    buf[idx++] = connection->GetUniqueSeqNo();

    connection->ForceConnectionIdle();
    bool res = connection->SendAsync(buf, idx);

    if (!res) ZWave::GD::out.printInfo("Network Management: Connection busy, try again later");

    return res;
}


void NetworkManagement::CommandHandler(evt_handler_struct evt)
{
    switch (evt.type)
    {
    case APPROVE_REQUESTED_KEYS:
    {
        inclusion_context.requested_keys = evt.requested_keys.requested_keys;
        inclusion_context.csa_inclusion_requested = evt.requested_keys.csa_requested;

        if(ZWave::GD::bl->debugLevel >= 4) ZWave::GD::out.printInfo("Network Management: The joining node requests these keys:");
        if (evt.requested_keys.requested_keys & SECURITY_2_ACCESS_CLASS_KEY)
        {
            if(ZWave::GD::bl->debugLevel >= 4) ZWave::GD::out.printInfo("Network Management: Security 2 Access/High Security key");
        }
        if (evt.requested_keys.requested_keys & SECURITY_2_AUTHENTICATED_CLASS_KEY)
        {
            if(ZWave::GD::bl->debugLevel >= 4) ZWave::GD::out.printInfo("Network Management: Security 2 Authenticated/Normal key");
        }
        if (evt.requested_keys.requested_keys & SECURITY_2_UNAUTHENTICATED_CLASS_KEY)
        {
            if(ZWave::GD::bl->debugLevel >= 4) ZWave::GD::out.printInfo("Network Management: Security 2 Unauthenticated/Ad-hoc key");
        }
        if (evt.requested_keys.requested_keys & SECURITY_0_NETWORK_KEY_BIT)
        {
            if(ZWave::GD::bl->debugLevel >= 4) ZWave::GD::out.printInfo("Network Management: Security S0 key");
        }
        if (evt.requested_keys.csa_requested)
        {
            if(ZWave::GD::bl->debugLevel >= 4) ZWave::GD::out.printInfo("Network Management: and client side authentication");
        }

        if(ZWave::GD::bl->debugLevel >= 4) ZWave::GD::out.printInfo("Network Management: For now they are automatically accepted.");
    }
    break;
    case APPROVE_DSK:
    {
        if(ZWave::GD::bl->debugLevel >= 4) ZWave::GD::out.printInfo("Network Management: The joining node is reporting this device specific key:");

        std::vector<unsigned char> received_dsk(evt.dsk_report.dsk, evt.dsk_report.dsk + evt.dsk_report.input_dsk_length);
        ZWave::GD::out.printBinary(received_dsk);
    }
    break;
    default:
        break;
    }
}


void NetworkManagement::KeysReportReceived(std::vector<uint8_t>& packet)
{
    if (packet.size() < 5) return;

    if (packet[3] & NODE_ADD_KEYS_REPORT_REQUEST_CSA_BIT) inclusion_mode = CSA_INCLUSION;

    evt_handler_buf.requested_keys.requested_keys = packet[4];
    evt_handler_buf.requested_keys.csa_requested = (packet[3] & NODE_ADD_KEYS_REPORT_REQUEST_CSA_BIT) ? 1 : 0;
    evt_handler_buf.type = APPROVE_REQUESTED_KEYS;

    CommandHandler(evt_handler_buf);
}

void NetworkManagement::DSKReportReceived(std::vector<uint8_t>& packet)
{
    if (packet.size() < 5) return;

    memcpy(evt_handler_buf.dsk_report.dsk, packet.data() + 4, 16);
    memcpy(dsk, packet.data() + 4, 16);
    /* TODO DSK_SET dsk_len hardcoded to 15 now. but should be copied from
    DSK_REPORT
    as the line commented out below */
    //    dsk_len = packet_buf[3];
    dsk_len = 15;
    evt_handler_buf.dsk_report.input_dsk_length = packet[3] & 0x0F;
    evt_handler_buf.type = APPROVE_DSK;

    CommandHandler(evt_handler_buf);
}



void NetworkManagement::ReportInclusionDone(std::vector<uint8_t>& packet)
{
    if(ZWave::GD::bl->debugLevel >= 4) ZWave::GD::out.printInfo("Network Management: Inclusion done");
}

bool NetworkManagement::IsPacketValid(const uint8_t *packet, uint16_t len)
{
    if (len < 3) return false;

    if (packet[0] == COMMAND_CLASS_NETWORK_MANAGEMENT_INCLUSION && packet[1] >= INCLUDING_START)
    {
        /* Only event numbers less than INCLUDING_START are allowed from the
         * network.
         * Otherwise internal events could be triggered externally by sending
         * maliciously
         * crafted messages.
         * Command number (packet[1]) is treated as an event number from this point
         * onwards. */
        return false;
    }

    return true;
}

void NetworkManagement::ProcessEvent(uint16_t evt, std::vector<uint8_t>& packet)
{
    if(ZWave::GD::bl->debugLevel >= 4) ZWave::GD::out.printInfo("Network Management: Processing network management event");

    uint8_t i;
    s2_inclusion_event_t event = (s2_inclusion_event_t)evt;

    for (i = 0; i < EVENTS_NO; ++i)
    {
        if (inclusion_state == s2_transition_table[i].state || STATE_ANY == s2_transition_table[i].state)
        {
            if (event == s2_transition_table[i].event || EVT_ANY == s2_transition_table[i].event)
            {
                // Found a match. Execute action and update state if new state is
                // different from S2_INC_STATE_ANY.
                if (STATE_ANY != s2_transition_table[i].new_state && inclusion_state != s2_transition_table[i].new_state)
                {
                    inclusion_state = s2_transition_table[i].new_state;
                    if (s2_transition_table[i].action) (this->*s2_transition_table[i].action)(packet);
                }
            }
        }
    }
}

void NetworkManagement::SendNodeAddKeysSet()
{
    int idx = 0;
    uint8_t buf[MAX_BUF_CMD];

    uint8_t param1 = NODE_ADD_KEYS_SET_EX_ACCEPT_BIT;
    if (CSA_INCLUSION == inclusion_mode) param1 |= NODE_ADD_KEYS_SET_CSA_GRANTED_BIT;

    buf[idx++] = COMMAND_CLASS_NETWORK_MANAGEMENT_INCLUSION;
    buf[idx++] = NODE_ADD_KEYS_SET;
    buf[idx++] = connection->GetUniqueSeqNo();
    buf[idx++] = param1;
    buf[idx++] = granted_keys;

    connection->SendAsync(buf, idx);
}



void NetworkManagement::GrantKeys(uint8_t granted_keys, uint8_t csa_accepted)
{
    granted_keys = granted_keys;
    inclusion_mode = csa_accepted ? CSA_INCLUSION : NORMAL_INCLUSION;

    SendNodeAddKeysSet();
}

void NetworkManagement::SetInputDSK(uint8_t *input_dsk, uint8_t len)
{
    int idx = 0;
    uint8_t buf[MAX_BUF_CMD];

    if (len > 2 || len == 1) return; /* Only DSK length currently supported is 2 or 0*/

    // self.client.sendData(pack("!4BH",
    // COMMAND_CLASS_NETWORK_MANAGEMENT_INCLUSION,NODE_ADD_DSK_SET, 0
    // ,NODE_ADD_DSK_SET_EX_ACCEPT_BIT | 2,dsk ))
    if (input_dsk)
    {
        memcpy(dsk, input_dsk, len);
        dsk_len = len;
    }

    uint8_t param1 = NODE_ADD_KEYS_SET_EX_ACCEPT_BIT;
    if (CSA_INCLUSION == inclusion_mode) param1 |= NODE_ADD_KEYS_SET_CSA_GRANTED_BIT;

    buf[idx++] = COMMAND_CLASS_NETWORK_MANAGEMENT_INCLUSION;
    buf[idx++] = NODE_ADD_DSK_SET;
    buf[idx++] = connection->GetUniqueSeqNo();
    buf[idx++] = NODE_ADD_DSK_SET_EX_ACCEPT_BIT | dsk_len;
    memcpy(buf + idx, dsk, dsk_len);
    idx += dsk_len;

    connection->SendAsync(buf, idx);
}

void NetworkManagement::ParseInclusionPacket(const uint8_t *packet, uint16_t len)
{
    if (len < 1) return;

    if (packet[0] != COMMAND_CLASS_NETWORK_MANAGEMENT_INCLUSION || !IsPacketValid(packet, len)) return;

    std::vector<uint8_t> packet_buf(packet, packet + len);

    ProcessEvent(packet[1], packet_buf);
}

void NetworkManagement::LearnModeStart()
{
    std::vector<uint8_t> packet_buf;
    ProcessEvent(INCLUDING_START, packet_buf);
}

void NetworkManagement::AbortInclusion()
{
    std::vector<uint8_t> packet_buf;
    ProcessEvent(ABORT_EVENT, packet_buf);
    connection->ForceConnectionIdle();
}

#endif // HAS_ZIP


