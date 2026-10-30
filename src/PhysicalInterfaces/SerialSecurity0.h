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

#ifndef SERIAL_SECURITY0_H
#define SERIAL_SECURITY0_H

#include <cstdint>

#include <homegear-base/BaseLib.h>

#include <map>

#include "../ZWavePacket.h"
#include "../zwave/Nonce.h"
#include "../zwave/ZWAVEService.h"

namespace ZWave
{

template<class Serial> class SerialSecurity0 {
public:
    explicit SerialSecurity0(Serial *container);

    void HandleNonceGet(uint8_t nodeID, uint8_t callbackReply);
    std::vector<uint8_t> DecodeAndHandleSecureEncapsulateReceived(uint8_t nodeID, uint8_t callbackReply, uint8_t cls, uint8_t cmdcode, const std::vector<uint8_t>& data, int pos, bool& sequenced, bool& firstInSequence, uint8_t& sequenceId);
    bool HandleSequencedSecurityEncap(uint8_t nodeID, std::vector<uint8_t>& data, bool sequenced, bool firstInSequence, uint8_t sequenceId);
    bool HandleSecurityReport(uint32_t addr, uint8_t epid, std::vector<uint8_t>& data, int offset);
    bool SecurityKeySet(uint8_t nodeId, bool isWakeup, bool isController = false);
    bool SendSecurePacket(uint8_t nodeId, PZWavePacket myPacket, std::unique_lock<std::mutex>& lock/*, bool wakeup*/);
    bool IsSecurePacket(const PZWavePacket packet);
    void SecurityRequestFailed(uint8_t nodeId, bool wakeupDevice, uint8_t epid);

    BaseLib::Output _out;

protected:
    void _sendNonce(uint8_t nodeId, uint8_t callbackid, bool response);
    void sendNonce(uint8_t nodeId, uint8_t callbackid, bool response = true);
    void RequestNonce(uint8_t nodeId, std::unique_lock<std::mutex>& lock/*, bool wakeup*/);

    std::vector<uint8_t> SecureEncapsulate(uint8_t nodeId, const Nonce& nodeNonce, PZWavePacket myPacket);

    bool IsWakeupDevice(uint8_t nodeId) { return m_container->IsWakeupDevice(nodeId); }

    bool isEncryptedAlreadyReceived(uint8_t nodeID, const std::vector<uint8_t>& data)
    {
        if (0 == nodeID) return false;

        bool alreadyReceived = false;

        std::lock_guard<std::mutex> lock(m_container->_servicesMutex);

        if (m_container->services.find(nodeID) == m_container->services.end()) return false;

        ZWAVEService& service = m_container->services[nodeID];

        auto curTime = std::chrono::system_clock::now();

        alreadyReceived = service.lastEncryptedPacket == data;

        std::chrono::duration<double> dif = curTime - service.lastEncryptedPacketTime;

        return alreadyReceived && dif.count() < 30.;
    }

    void setLastEncryptedPacketReceived(uint8_t nodeID, const std::vector<uint8_t>& data)
    {
        if (0 == nodeID) return;

        std::lock_guard<std::mutex> lock(m_container->_servicesMutex);

        if (m_container->services.find(nodeID) == m_container->services.end()) return;

        ZWAVEService& service = m_container->services[nodeID];

        service.lastEncryptedPacket = data;
        service.lastEncryptedPacketTime = std::chrono::system_clock::now();
    }

    void setSecuredNode(uint8_t nodeID)
    {
        if (nodeID <= 1) return;

        std::lock_guard<std::mutex> lock(m_container->_servicesMutex);
        ZWAVEService& service = m_container->services[nodeID];
        service.isSecured = true;
    }

    std::mutex nonceGenMutex;
    std::map<uint8_t, NonceGenerator> nonceGenerators; // each node has its own nonce generator

    std::mutex noncesMutex;
    std::map<uint8_t, Nonce> nonces; // here we store the nonces sent by nodes

    std::mutex _sequencedSecurityMutex;
    std::map<uint8_t, std::map<uint8_t, std::vector<uint8_t>>> sequencedPackets;

    Serial* m_container;
};

}

#ifndef SERIAL_SECURITY0_IMPL
#include "SerialSecurity0.hpp"
#endif // SERIAL_SECURITY0_IMPL

#endif // SERIAL_SECURITY0_H
