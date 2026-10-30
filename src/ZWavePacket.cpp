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

#include "ZWavePacket.h"

#include "GD.h"

#include "zwave/Cmd.h"
#include "PhysicalInterfaces/SerialSecurity2.h"

namespace ZWave
{
ZWavePacket::ZWavePacket(const std::vector<uint8_t>& data, int offset)
    :
#ifdef HAS_ZIP
    sent(false),
#endif // HAS_ZIP
    ack(0), port(0), expectsResponse(false), receivedExpectedResponse(false),receivedExpectedNonce(false),
    sendCount(0), sendWakeupCount(0),
    endPoint(0), hasWaitThread(true), secondSecureFrame(false), secSeqNo(0),
    transportSession(false), callbackReply(0),
    _headerSize(offset), _packetNumber(0)
{
    _payload = data;
    _length = data.size();
}



ZWavePacket::~ZWavePacket()
{
}

uint8_t ZWavePacket::commandClass() const
{
    if (_payload.size() > _headerSize) return _payload[_headerSize];

    return 0;
}

uint8_t ZWavePacket::commandCode() const
{
    if (_payload.size() > _headerSize + 1)
    {
        if (commandClass() == 0x55 || commandClass() == 0x4F) // transport or zip_6lowpan
            return _payload[_headerSize + 1] & 0xF8;

        return _payload[_headerSize + 1];
    }

    return 0;
}

uint8_t ZWavePacket::commandFirstByte() const
{
    if (_payload.size() > _headerSize + 2) return _payload[_headerSize + 2];

    return 0;
}


void ZWavePacket::setSenderAddress(uint32_t addr)
{
    _senderAddress = (int32_t)addr;
}

void ZWavePacket::setDestinationAddress(uint32_t addr)
{
    _destinationAddress = (int32_t)addr;
}


std::vector<uint8_t> ZWavePacket::getBitPosition(uint32_t position, uint32_t size)
{
    try
    {
        if (size % 8 || position % 8) // either size is not a full integral bytes, or it doesn't start at a byte boundary (or both, of course)
        {
            if (size > 8) GD::bl->out.printWarning("getBitPosition is used for a size that is not multiple of 8 but bigger than one byte. Is that intended?");
            else if (position / 8 < (position + size) / 8 && (size + position) % 8) GD::bl->out.printWarning("getBitPosition is used for a value that spans over byte boundary. Is that intended?");

            return BaseLib::BitReaderWriter::getPosition(_payload, getHeaderSize() * 8 + 16 + position, size);
        }
        else return getPosition(position / 8, size / 8);
    }
    catch(const std::exception& ex)
    {
        GD::out.printEx(__FILE__, __LINE__, __PRETTY_FUNCTION__, ex.what());
    }

    return std::vector<uint8_t>();
}

void ZWavePacket::setBitPosition(uint32_t position, uint32_t size, const std::vector<uint8_t>& source)
{
	try
	{
	    if (size % 8 || position % 8) // either size is not a full integral bytes, or it doesn't start at a byte boundary (or both, of course)
        {
            if (size > 8) GD::bl->out.printWarning("setBitPosition is used for a size that is not multiple of 8 but bigger than one byte. Is that intended?");
            else if (position / 8 < (position + size) / 8 && (size + position) % 8) GD::bl->out.printWarning("setBitPosition is used for a value that spans over byte boundary. Is that intended?");

            std::vector<uint8_t> data;
            const unsigned int requiredSize = size / 8 + ((size & 7) != 0 ? 1 : 0);
            if (source.size() < requiredSize)
            {
                data.resize(requiredSize, 0);
                std::copy(source.begin(), source.end(), data.begin() + requiredSize - source.size());
            }
            else data = source;

            //std::reverse(data.begin(), data.end());

            BaseLib::BitReaderWriter::setPositionBE(getHeaderSize() * 8 + 16 + position, size, _payload, data);
        }
	    else
	    {
	        std::vector<uint8_t> data;

	        size /= 8;
	        if (source.size() < size)
            {
                data.resize(size, 0);
                std::copy(source.begin(), source.end(), data.begin() + size - source.size());
            }
            else data = source;

            setPosition(getHeaderSize() + 2 + position / 8, data);
	    }
	}
	catch(const std::exception& ex)
	{
		GD::bl->out.printEx(__FILE__, __LINE__, __PRETTY_FUNCTION__, ex.what());
	}
}

std::vector<uint8_t> ZWavePacket::getPosition(uint32_t position, uint32_t size)
{
    try
    {
        const int index = getHeaderSize() + 2 + position;
        if (_payload.size() < index + size) return std::vector<uint8_t>();

        std::vector<uint8_t> res(_payload.begin() + index, _payload.begin() + index + size);

        return res;
    }
    catch(const std::exception& ex)
    {
        GD::out.printEx(__FILE__, __LINE__, __PRETTY_FUNCTION__, ex.what());
    }

    return std::vector<uint8_t>();
}

void ZWavePacket::setPosition(uint32_t position, const std::vector<uint8_t>& source)
{
    if (source.empty()) return;

    try
    {
        if (_payload.size() < position + source.size())
        {
            _length = position + source.size();
            _payload.resize(_length);
        }

        std::copy(source.begin(), source.end(), _payload.begin() + position);
    }
    catch(const std::exception& ex)
    {
        GD::bl->out.printEx(__FILE__, __LINE__, __PRETTY_FUNCTION__, ex.what());
    }
}



}
