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

#ifndef TRANSPORT_SESSION_H
#define TRANSPORT_SESSION_H

#include <cstdint>

#include <thread>
#include <atomic>
#include <map>

#include "../GD.h"

#include "../utils/Threading.h"
#include "../utils/Event.h"
#include "../utils/CallbackTimer.h"

#include "../ZWavePacket.h"
#include "CmdSecurity2.h"

namespace ZWave
{

class IZWaveInterface;

class TransportSession
{
public:
    TransportSession(uint32_t nID, IZWaveInterface* interf);
    virtual ~TransportSession();

    uint8_t getSessionID() const
    {
        return sessionID;
    }

    uint32_t getNodeID() const
    {
        return nodeID;
    }

    void setNodeID(uint32_t addr)
    {
        nodeID = addr;
    }

    virtual void ResetSession();

    constexpr static unsigned int SegmentPayloadSizeMax()
    {
#ifdef TEST_TRANSPORT_SESSION
        return 12;
#else
        return 39;
#endif
    }

    bool IsActive() const { return sessionID != 0xff && !completed; }

protected:
    // TODO: this is very rudimentary, but it should work. After verifying that it works maybe it should be improved with a tracking list of segments
    // what must be supported has only a 'first segment' and two subsequent segments - for this particular case it is very easy
    // but one may support more segments, in this implementation the limit is set for now to 10
    unsigned int segmentCounter = 0;
    std::atomic_bool completed;

    uint32_t nodeID;
    IZWaveInterface* interface;

    std::atomic_uchar sessionID;

    uint8_t retryCount;

    friend class ZWaveUtils::TimerThreadOneTime<TransportSession>;
    ZWaveUtils::TimerThreadOneTime<TransportSession> timerThread;

    std::mutex sessionMutex;

    virtual void FireTimeoutCallback();
};

class TransportSessionRX : public TransportSession
{
public:
    TransportSessionRX(uint32_t nID = 0, IZWaveInterface* interf = nullptr) : TransportSession(nID, interf) {}

     // if transport session encapsulated, decode it and complete the datagram
     // check if something is not missing, if yes, needs to send back the proper request
    bool ReceivePacket(std::vector<uint8_t>& packet, int pos);

protected:
// the decoded datagram
    std::vector<uint8_t> datagram;

    virtual void FireTimeoutCallback() override;
};

class TransportSessionTX : public TransportSession
{
public:
    TransportSessionTX(uint32_t nID = 0, IZWaveInterface* interf = nullptr) : TransportSession(nID, interf), prevCounter(0), pending(0), sessionCnt(1) {}

    bool SetPacket(PZWavePacket packet); // will split it in segments

    bool ReceivePacket(std::vector<uint8_t>& packet, int pos);

    PZWavePacket getPacket() const { return originalPacket; }

    PZWavePacket getNextSegment();

protected:

    PZWavePacket originalPacket;

    unsigned int prevCounter;
    std::atomic_int pending;

    uint8_t sessionCnt;
    virtual void FireTimeoutCallback() override;
};


class TransportSessions
{
public:
    TransportSessions(IZWaveInterface* interf) : interface(interf) {}
    virtual ~TransportSessions() {}

    virtual bool ReceivePacket(uint32_t addr, std::vector<uint8_t>& packet, unsigned int offset) = 0;

    virtual bool IsActive(uint32_t addr) = 0;
    virtual void RemoveSession(uint32_t addr) = 0;
protected:
    std::mutex transportSessionMutex;

    IZWaveInterface* interface;
};

class TransportSessionsRX : public TransportSessions
{
public:
    explicit TransportSessionsRX(IZWaveInterface* interf = nullptr) : TransportSessions(interf) {}

    virtual bool ReceivePacket(uint32_t addr, std::vector<uint8_t>& packet, unsigned int offset) override;
    virtual bool IsActive(uint32_t addr) override;

    virtual void RemoveSession(uint32_t addr) override;
protected:
    std::map<uint32_t, TransportSessionRX> transportSessionMap;
};


class TransportSessionsTX : public TransportSessions
{
public:
    explicit TransportSessionsTX(IZWaveInterface* interf = nullptr) : TransportSessions(interf), activeSessionNode(0) {}

    virtual bool ReceivePacket(uint32_t addr, std::vector<uint8_t>& packet, unsigned int offset) override;
    virtual bool IsActive(uint32_t addr) override;

    bool IsActive();

    virtual void RemoveSession(uint32_t addr) override;

    uint8_t activeNode() const { return activeSessionNode; }

    bool SetPacket(PZWavePacket packet);
    PZWavePacket getNextSegment();
    PZWavePacket getPacket();
protected:
    std::map<uint8_t, TransportSessionTX> transportSessionMap;
    std::atomic<uint8_t> activeSessionNode;
};


}

#endif
