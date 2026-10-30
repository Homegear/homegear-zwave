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

#ifndef SERIAL_HL_H
#define SERIAL_HL_H

#include <cstdint>

#include <homegear-base/BaseLib.h>

#include "../ZWavePacket.h"
#include "../zwave/Nonce.h"
#include "../zwave/ZWAVEService.h"

namespace ZWave
{

class TransportSessionsTX;

template<class Serial> class SerialHL {
public:
    explicit SerialHL(Serial *container);
    ~SerialHL();

    bool processPacketHighLevel(uint32_t addr, uint8_t epid, std::vector<uint8_t>& data, int offset, uint8_t callbackReply);
    void SendConfigPackets(bool askForSecurity, bool askForSecurity2, uint8_t security2Level, uint8_t nodeId, bool isWakeup, bool supportsWakeup, bool hasAssociations, bool SupportsMulti, bool supportsMultiAssoc, bool askManufacturerInfo = true, uint8_t epid = 0);
    bool ReceiveAndHandleTransportSessionPacket(uint8_t nodeID, std::vector<uint8_t>& data, unsigned int pos);

    static PZWavePacket MultiEncapsulate(PZWavePacket packToEncapsulate, uint8_t endpId);

    BaseLib::Output _out;

protected:
    bool HandleCommandToNodeOne(uint32_t addr, uint8_t epid, const std::vector<uint8_t>& data, int offset, uint8_t callbackReply);
    bool HandleMultiChannel(uint32_t addr, uint8_t epid, std::vector<uint8_t>& data, int offset);

    Serial* m_container;
public:
    TransportSessionsTX* transportSessionsTX;
};

}

#ifndef SERIAL_HL_IMPL
#include "SerialHL.hpp"
#endif // SERIAL_HL_IMPL

#endif
