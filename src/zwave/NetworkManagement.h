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

#ifndef NETWORKMANAGEMENT_H
#define NETWORKMANAGEMENT_H

#include "../../config.h"

#ifdef HAS_ZIP

#include <stdint.h>
#include <vector>
#include <atomic>
#include <memory>

#define NO_ACTION 0


#define NODE_ADD_KEYS_REPORT 0x11
#define NODE_ADD_KEYS_SET 0x12
#define NODE_ADD_DSK_REPORT 0x13
#define NODE_ADD_DSK_SET 0x14
#define NODE_ADD_STATUS  0x02
#define NODE_REMOVE_STATUS 0x04
#define FAILED_NODE_REMOVE_STATUS 0x08
#define FAILED_NODE_REPLACE_STATUS 0x0A

class ZIPConnection;

class NetworkManagement
{
public:
    explicit NetworkManagement(std::shared_ptr<ZIPConnection> conn);
    virtual ~NetworkManagement();

    // commands

    bool CmdAddNode(bool secure, bool highPower);
    bool CmdRemoveNode(bool highPower);
    bool CmdRemoveFailedNode(uint8_t nodeId);
    bool CmdReplaceFailedNode(uint8_t nodeId);

    bool CmdSetDefault();
    bool CmdLearnModeSet(bool enable = true);
    bool CmdLearnModeExclusionSet();
    bool CmdRequestNetworkUpdate();

    void AbortInclusion();

    void ParseInclusionPacket(const uint8_t *packet, uint16_t len);
    void GrantKeys(uint8_t granted_keys, uint8_t csa_accepted);
    void SetInputDSK(uint8_t *input_dsk, uint8_t len);

    bool IsIdle()
    {
        return INC_IDLE == inclusion_state;
    }
private:

    typedef enum
    {
        APPROVE_REQUESTED_KEYS,
        APPROVE_DSK
    } net_mgmt_evt_codes_t;

    typedef struct
    {
        net_mgmt_evt_codes_t type;
        union
        {
            /** Event dispatched when joining node requests security keys */
            struct
            {
                uint8_t requested_keys;
                /** Client side authentication requested flag */
                uint8_t csa_requested;
            } requested_keys;
            /** Event dispatched when joining node has sent its public key */
            struct
            {
                uint8_t input_dsk_length;
                uint8_t dsk[16];
            } dsk_report;
        };
    } evt_handler_struct;



    typedef enum
    {
        INC_IDLE = 0,
        AWAITING_KEYS_REPORT,
        AWAITING_DSK_REPORT,
        AWAITING_STATUS_DONE,
        STATE_ANY
    } s2_inclusion_state_t;

    typedef enum
    {
        NORMAL_INCLUSION = 0,
        CSA_INCLUSION
    } s2_inclusion_mode_t;

    typedef enum
    {
        /* Including node events */
        KEYS_REPORT_RECEIVED = NODE_ADD_KEYS_REPORT,
        DSK_REPORT_RECEIVED = NODE_ADD_DSK_REPORT,
        STATUS_RECEIVED = NODE_ADD_STATUS,
        /* Joining node events*/
        NODE_ADD_KEYS_SET_RECEIVED = NODE_ADD_KEYS_SET,
        NODE_ADD_DSK_SET_RECEIVED = NODE_ADD_DSK_SET,
        /* Removing node events */
        REMOVE_STATUS_RECEIVED = NODE_REMOVE_STATUS,
        FAILED_REMOVE_STATUS_RECEIVED = FAILED_NODE_REMOVE_STATUS,
        FAILED_REPLACE_STATUS_RECEIVED = FAILED_NODE_REPLACE_STATUS,
        /* Common events */
        INCLUDING_START = 0x80,
        JOINING_START,
        ABORT_EVENT,
        EVT_ANY = 0xFF,
    } s2_inclusion_event_t;

    typedef void (NetworkManagement::*s2_action_t)(std::vector<uint8_t>& packet);

    typedef struct
    {
        s2_inclusion_state_t state;
        s2_inclusion_event_t event;
        s2_action_t action;
        s2_inclusion_state_t new_state;
    } s2_transition_t;

    struct
    {
        uint8_t requested_keys;
        uint8_t csa_inclusion_requested;
    } inclusion_context;

    static s2_transition_t s2_transition_table[];

    evt_handler_struct evt_handler_buf;

    std::shared_ptr<ZIPConnection> connection;

    std::atomic<s2_inclusion_state_t> inclusion_state;

    s2_inclusion_mode_t inclusion_mode;
    uint8_t granted_keys;

    uint8_t dsk[16];
    uint8_t dsk_len;

    void LearnModeStart();

    static bool IsPacketValid(const uint8_t *packet, uint16_t len);
    void ProcessEvent(uint16_t evt, std::vector<uint8_t>& packet);

    void KeysReportReceived(std::vector<uint8_t>& packet);
    void DSKReportReceived(std::vector<uint8_t>& packet);
    void ReportInclusionDone(std::vector<uint8_t>& packet);

    void CommandHandler(evt_handler_struct evt);

    void SendNodeAddKeysSet();
};

#endif // NETWORKMANAGEMENT_H

#endif
