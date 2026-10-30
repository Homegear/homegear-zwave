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

#ifndef ZWAVEPACKET_H_
#define ZWAVEPACKET_H_

#include <cstdint>

#include <homegear-base/BaseLib.h>

#include <vector>
#include <atomic>


#define MAX_SECENCAP_LEN 26

// this is for testing transport session TX
// it limits drastically the 'max payload size' before using a transport session to split packets
// also the payload size in a transport segment is reduced to 12, for testing
// this should allow testing transport session TX for 'regular' packets (that is, not big)

//#define TEST_TRANSPORT_SESSION 1

namespace ZWave
{

class ZWavePacket : public BaseLib::Systems::Packet
{
public:
    explicit ZWavePacket(const std::vector<uint8_t>& data, int offset = 0);

    virtual ~ZWavePacket();

    uint8_t length() { return _length; }
    int32_t senderAddress() { return _senderAddress; }
    int32_t destinationAddress() { return _destinationAddress; }
    std::vector<uint8_t>& payload() { return _payload; }

    uint8_t commandClass() const;
    uint8_t commandCode() const;
    uint8_t commandFirstByte() const;

    bool IsSecureCommandsGet() const
    {
        return (0x98 == commandClass() && 0x02 == commandCode()) || (0x9F == commandClass() && 0x0D == commandCode());
    }

    bool IsNonceGetEncap() const
    {
        return 0x98 == commandClass() && 0xC1 == commandCode();
    }

    bool OverflowsSecureEncapsulation() const { return _payload.size() > MAX_SECENCAP_LEN; }

    bool NeedsTransportSession() const
    {
        return NeedsTransportSession(_payload.size()); // TODO: check this! Seems to have a max of 45 bytes? Transport appears to be able to encapsulate max 39 bytes in a segment
    }

    static bool NeedsTransportSession(unsigned int payloadSize)
    {
#ifdef TEST_TRANSPORT_SESSION
        return payloadSize > 15; // radical, but need to be sure it will be used
#else
        return payloadSize > 45;
#endif
    }

    void setSenderAddress(uint32_t addr);
    void setDestinationAddress(uint32_t addr);

    void setPacketNumber(unsigned int packetNumber)
    {
        _packetNumber = packetNumber;
    }
    unsigned int getPacketNumber() const
    {
        return _packetNumber;
    }

    unsigned int getHeaderSize() const
    {
        return _headerSize;
    }

    uint16_t getType() const
    {
        uint16_t res = commandClass();
        res <<= 8;

        return res | commandCode();
    }

    void resize(int sz)
    {
        _payload.resize(sz);
        _length = sz;
    }

    std::vector<uint8_t> getData() const
    {
        if (_payload.size() < getHeaderSize() + 3) return std::vector<uint8_t>();

        return std::vector<uint8_t>(_payload.begin() + getHeaderSize() + 2, _payload.end());
    }

    std::vector<uint8_t> getBitPosition(uint32_t position, uint32_t size);
    void setBitPosition(uint32_t position, uint32_t size, const std::vector<uint8_t>& source);

    std::vector<uint8_t> getPosition(uint32_t position, uint32_t size);
    void setPosition(uint32_t position, const std::vector<uint8_t>& source);

#ifdef HAS_ZIP
    std::atomic_bool sent; // was used only for ZIP interface
#endif // HAS_ZIP

    std::atomic_ushort ack; // numbers of acks received for the packet

    std::atomic_uint port;

    std::atomic_bool expectsResponse;
    std::atomic_bool receivedExpectedResponse;
    std::atomic_bool receivedExpectedNonce;

    std::atomic_uint sendCount; // how many times it was sent (during this wakeup cycle if wakeup device)
    std::atomic_uint sendWakeupCount; // how may times it was seen a wakeup?

    std::atomic_ushort endPoint;
    //std::atomic_uint fakeAddr;

    std::atomic_bool hasWaitThread;

    std::atomic_bool secondSecureFrame;
    std::atomic_uchar secSeqNo;

    std::atomic_bool transportSession; // true if this packet is from a transport session (or it is sent with one)

    std::atomic_uchar callbackReply;

    std::string packetID; // will be used to remove 'duplicates' from the queue - only for packets defined in device xml file

private:
    uint8_t _length = 0;
    int32_t _senderAddress = 0;
    int32_t _destinationAddress = 0;
    std::vector<uint8_t> _payload;
    unsigned int _headerSize;
    unsigned int _packetNumber;
};

typedef std::shared_ptr<ZWavePacket> PZWavePacket;

}
#endif
