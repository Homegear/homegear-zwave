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

#ifndef SERIALQUEUES_H
#define SERIALQUEUES_H

#include <cstdint>

#include <queue>

#include "../ZWavePacket.h"

namespace ZWave
{

template<class Serial> class SerialQueues
{
public:
    typedef std::list<PZWavePacket> PacketsQueue;

    SerialQueues();

    void CleanCmdQueues();

    bool enqueuePacket(std::shared_ptr<BaseLib::Systems::Packet> packet, bool wakeupDevice, bool secureDevice);
    bool enqueueTransportPacket(std::shared_ptr<BaseLib::Systems::Packet> packet);

    PZWavePacket GetPacketFromQueues(uint32_t addr, bool& wakeupDevice, bool trymore);
    void RemoveSentPacket(uint8_t nodeId, bool wakeupDevice, PZWavePacket curpack, bool secure);

    PZWavePacket GetTransportPacket();

    // works only for wakeup, there is only one queue for online devices, needs special handling
    bool RemoveQueueFor(uint8_t nodeId);

    void SetSerialInterface(Serial* serial)
    {
        serialInterface = serial;
    }

    void IncSecurePacket(uint8_t nodeId);
    void DecSecurePacket(uint8_t nodeId);
    void ResetSecureCount(uint8_t nodeId);
    unsigned int GetSecurePacketsCount(uint8_t nodeId);

protected:

    static void EraseDuplicates(const PZWavePacket& myPacket, PacketsQueue& theQueue);
    static void EraseDuplicatesFromDeviceQueue(const PZWavePacket& myPacket, PacketsQueue& theQueue);

    static bool IsSecureS2Important(uint8_t cls, uint8_t cmd)
    {
        return 0x9F == cls && 0x0D == cmd;
    }

    static bool isImportant(uint8_t cls, uint8_t cmd)
    {
        const bool importantMultiChannel = (0x60 == cls && (0x07 == cmd || 0x09 == cmd || 0x0B == cmd));
        const bool importantManufacturer = (0x72 == cls && 0x04 == cmd);
        const bool importantVersion = (0x86 == cls && 0x13 == cmd);
        const bool importantZWavePlus = (0x5e == cls && 0x2 == cmd);
        const bool importantWakeSet = (0x84 == cls && 0x04 == cmd);
        const bool importantAssocSet = (0x85 == cls || 0x8E == cls) && 0x01 == cmd; // association or multi channel association set

        const bool isCommandClassesGet = IsSecureS2Important(cls, cmd) || (0x98 == cls && 0x02 == cmd);

        return importantWakeSet || importantAssocSet || importantMultiChannel || importantManufacturer || importantVersion || importantZWavePlus || isCommandClassesGet; // for now, in the future maybe more should be added
    }

    std::atomic_int _packetCount;

    // this will be very similar with the queues from connections pool
    std::mutex _queuesMutex;

    std::map<uint8_t, PacketsQueue> m_Queues;
    std::map<uint8_t, bool> hasNoMoreInfoIn;

    // for the devices that are always listening, use a single queue
    std::mutex _listeningQueueMutex;
    PacketsQueue m_ListeningQueue;

    std::mutex _transportQueueMutex;
    std::queue<PZWavePacket> m_TransportQueue;

    // each node will have here the number of secure commands in the queue
    std::mutex _countMutex;
    std::map<uint8_t, unsigned int> secureCount;

    BaseLib::Output _out;

    Serial* serialInterface;
};

}

#ifndef SERIAL_QUEUES_IMPL
#include "SerialQueues.hpp"
#endif // SERIAL_QUEUES_IMPL

#endif // SERIALQUEUES_H
