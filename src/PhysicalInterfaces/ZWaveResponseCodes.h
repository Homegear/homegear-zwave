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

#ifndef IZWAVERESPONSECODES_H_
#define IZWAVERESPONSECODES_H_

#include <cstdint>

namespace ZWave
{

enum class ZWaveResponseCodes : uint8_t
{
    SOF = 0x01, // start of frame
    ACK = 0x06, // acknowledge - command was received by the node
    NACK = 0x15, // not acknowledge - try again
    CAN = 0x18 // cancel, send again - means network was jammed, try again?
};

enum class ZWaveDirection : uint8_t
{
    REQ = 0x00, // request - for example unsolicited messages or callbacks
    ANS = 0x01  // answer/response to a request, doesn't matter if from this node or the other
};

}

#endif
