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

#ifndef SERIAL_SECURITY2_H
#define SERIAL_SECURITY2_H

#include <cstdint>

#include <homegear-base/BaseLib.h>

#include <map>
#include <mutex>

#include "../ZWavePacket.h"
#include "../zwave/Nonce.h"
#include "../zwave/ZWAVEService.h"

#include "../zwave/Cmd.h"
#include "../zwave/CmdSecurity2.h"

namespace ZWave
{

template<class Serial> class SerialSecurity2 {
public:
    explicit SerialSecurity2(Serial *container);

    bool SecurityKeyExchange(uint8_t nodeId, bool isWakeup, bool isController, int maxLevel, const std::vector<uint8_t>& dskStart, int& maxLevelGranted, bool grantOnlyMaxLevel = false);

    void ResetPasswords();

    std::vector<uint8_t> DecodeAndHandleSecureEncapsulateReceived(uint8_t nodeID, uint8_t callbackReply, uint8_t cls, uint8_t cmdcode, const std::vector<uint8_t>& data, int pos);
    void HandleNonceGet(uint8_t nodeID, uint8_t callbackReply, uint8_t seqNo);
    bool HandleSecurityReport(uint32_t addr, uint8_t epid, std::vector<uint8_t>& data, int offset);
    bool SendSecurePacket(uint8_t nodeId, PZWavePacket myPacket, std::unique_lock<std::mutex>& lock/*, bool wakeup*/);
    bool ValidSeqNo(uint8_t nodeId, uint8_t seqNo);

    // invalid very seldom, either no entry or type 'free'
    // it it's invalid and want to send something, send first a 'nonce get'
    // if it's invalid and something is received, send a 'nonce report'
    bool IsInvalidSpan(uint8_t nodeId);

    // if it's valid:

    // if not in REI mode, but in SPAN mode:

    bool IsSpanOk(uint8_t nodeId);


    // want to send something, just use it to encrypt as normal
    // receive something, decrypt with it as normal (but if decryption fails, put it in REI mode, generate a REI and send a nonce report with the REI, the next packet will be encrypted with the new REI and a SEI sent with it)

    // if in REI mode:
    // want to send a packet: make a SEI, init with SEI and REI, encrypt normally but send the encap packet with the SEI as extension)
    // receive a packet, have REI, packet has SEI, init as above, decrypt, if that fails do as above for 'valid'

    bool IsSecurePacket(const PZWavePacket packet);

    static bool NeedsTransportSession(int payloadSize)
    {
        return ZWavePacket::NeedsTransportSession(payloadSize);
    }

    BaseLib::Output _out;
protected:
    bool IsWakeupDevice(uint8_t nodeId) { return m_container->IsWakeupDevice(nodeId); }

    void _sendNonce(uint8_t nodeId, uint8_t callbackid, const std::vector<uint8_t>& REI, bool response);
    void sendNonce(uint8_t nodeId, uint8_t callbackid, const std::vector<uint8_t>& REI, bool response = true);
    void RequestNonce(uint8_t nodeId, std::unique_lock<std::mutex>& lock/*, bool wakeup*/);

    bool CancelS2KEX(uint8_t nodeId, uint8_t type = 0x06 /*KEX_FAIL_CANCEL*/);
    bool CancelS2KEXSecure(uint8_t nodeId, uint8_t type, ZWAVECommands::S2Nonces& nonces, const std::vector<uint8_t>& keyCCM);
    void SetSecurityNotSet();

    bool Decrypt(uint8_t nodeId, ZWAVECommands::Security2Encapsulation& securityEncap, ZWAVECommands::S2Nonces& nonces, const std::vector<uint8_t>& keyCCM);

    void AddNewSpanEntry(uint8_t nodeId);

    std::vector<uint8_t> GetPersonalizationString(uint8_t nodeId);
    std::vector<uint8_t> GetKeyCCM(uint8_t nodeId);

    Serial* m_container;

    std::mutex PRNGmutex;
    ZWAVECommands::PRNG prng;


    std::vector<uint8_t> pskS0Legacy;
    std::vector<uint8_t> pskS21;
    std::vector<uint8_t> pskS22;
    std::vector<uint8_t> pskS23;

    ZWAVECommands::PermanentNetworkKey S0LegacyNetworkKey;
    ZWAVECommands::PermanentNetworkKey S21NetworkKey;
    ZWAVECommands::PermanentNetworkKey S22NetworkKey;
    ZWAVECommands::PermanentNetworkKey S23NetworkKey;

    std::mutex SPANmutex;
    std::map<uint8_t, std::shared_ptr<ZWAVECommands::SPANEntry>> SPANEntries;

    uint8_t getNextSequenceNumber()
    {
        ++seqNum;

        return seqNum;
    }

    std::atomic_uchar seqNum;
};

}

#ifndef SERIAL_SECURITY2_IMPL
#include "SerialSecurity2.hpp"
#endif // SERIAL_SECURITY2_IMPL

#endif // SERIAL_SECURITY2_H
