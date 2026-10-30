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

#include "TransportSession.h"

#include "CmdSecurity2.h"

#include "../GD.h"
#include "../PhysicalInterfaces/IZWaveInterface.h"
#include "../zwave/ZWAVECmdClasses.h"


namespace ZWave
{


TransportSession::TransportSession(uint32_t nID, IZWaveInterface* interf)
    :   completed(false),
        nodeID(nID),
        interface(interf),
        sessionID(0xff), // 0xff is an invalid id, a session id is only 4 bits
        retryCount(0),
        timerThread(this)
{

}

TransportSession::~TransportSession()
{
}

void TransportSession::FireTimeoutCallback()
{
}


void TransportSession::ResetSession()
{
    sessionID = 0xff;
    completed = false;
    retryCount = 0;
}


//*******************************************************************************************
// RECEIVING
// ******************************************************************************************

// TODO: a problem with this is that sendPacket is used, the packet is placed in the queue, not sent immediately
// that can be an issue if there are several packets in the queue
// maybe do something similar as for transport session TX?
// probably sendCmdPacket with callback id 0 should be enough
// but what happens if we enable ZIP and some session transport packet is received (ideally it should be handled at ZIP gateway level, but as I know their implementation, it might not be the case)?


bool TransportSessionRX::ReceivePacket(std::vector<uint8_t>& packet, int pos)
{
    if (int(packet.size()) < pos + 2 || !ZWAVEXml::ZWAVECmdClasses::IsTransportClass(packet[pos]))
        return false;

    ZWAVECommands::TransportFirstSegment firstSegment;
    ZWAVECommands::TransportSubsequentSegment subsequentSegment;

    if (firstSegment.Decode(packet, pos))
    {
        if (firstSegment.getDatagramSize() > SegmentPayloadSizeMax() * 10 || firstSegment.payload.size() > SegmentPayloadSizeMax())
            return false;

        timerThread.EndTimer();
        {
            std::unique_lock<std::mutex> lock(sessionMutex);

            ResetSession();
            sessionID = firstSegment.getSessionID();

            datagram.resize(firstSegment.getDatagramSize());
            std::copy(firstSegment.payload.begin(), firstSegment.payload.end(), datagram.begin());

            // check to see how many segments are still expected, stuff like that

            segmentCounter = firstSegment.payload.size();

            if (segmentCounter >= datagram.size()) // why would a single segment need encapsulation? Anyway, handle even if that's the case
            {
                completed = true;

                const uint8_t nodeid = nodeID;
                const uint8_t sessionid = sessionID;

                // copy it, just in case
                std::vector<uint8_t> datagramCopy(datagram);

                lock.unlock();

                if (datagramCopy.size())
                {
                    if (ZWAVEXml::ZWAVECmdClasses::IsTransportClass(datagramCopy[0]))
                        GD::out.printDebug("Transport Session RX: transport session encapsulated in transport session. Discarding.");
                    else
                    {
                        GD::out.printInfo("Transport Session RX: Received first segment, datagram complete, sending for processing");

                        if (interface)
                            interface->processPacket(nodeid, 0, datagramCopy, 0, 0);
                    }
                }
                else
                    GD::out.printDebug("Transport Session RX: Empty datagram");


                if (interface)
                {
                    ZWAVECommands::TransportSegmentComplete transportSegmentComplete;
                    transportSegmentComplete.setSessionID(sessionid);

                    PZWavePacket packetSend = std::make_shared<ZWavePacket>(transportSegmentComplete.GetEncoded());
                    packetSend->setSenderAddress(interface->getAddress());

                    packetSend->setDestinationAddress(nodeid);
                    packetSend->expectsResponse = false;
                    packetSend->transportSession = true;

                    interface->sendPacketImmediately(packetSend);
                }

                return true;
            }
        }
        timerThread.RestartTimer(800);

        GD::out.printInfo("Transport Session RX: Received first segment");

        return true;
    }
    else if (subsequentSegment.Decode(packet, pos))
    {
        if (subsequentSegment.getDatagramSize() > SegmentPayloadSizeMax() * 10 || subsequentSegment.payload.size() > SegmentPayloadSizeMax() || subsequentSegment.getDatagramSize() - subsequentSegment.payload.size() < subsequentSegment.getDatagramOffset())
            return false;

        timerThread.EndTimer();

        std::unique_lock<std::mutex> lock(sessionMutex);

        if (sessionID != subsequentSegment.getSessionID())
        {
            const uint8_t nodeid = nodeID;

            // either the last session did not end or the next one was not initiated with a first segment
            // handle the cases

            // for now just drop the old session, seems that the node decided to switch to another one

            ResetSession();
            sessionID = subsequentSegment.getSessionID();
            segmentCounter = 0;

            lock.unlock();

            // if the session was not initiated, send TransportSegmentWait with pending fragments = 0
            if (interface)
            {
                ZWAVECommands::TransportSegmentWait transportSegmentWait;
                transportSegmentWait.pendingFragments = 0;

                PZWavePacket packetSend = std::make_shared<ZWavePacket>(transportSegmentWait.GetEncoded());
                packetSend->setSenderAddress(interface->getAddress());

                packetSend->setDestinationAddress(nodeid);
                packetSend->expectsResponse = false;
                packetSend->transportSession = true;
                interface->sendPacketImmediately(packetSend);
            }

            timerThread.RestartTimer(800);

            GD::out.printInfo("Transport Session RX: Received subsequent segment, missing first segment, asked for it");
        }
        else
        {
            if (datagram.size() != subsequentSegment.getDatagramSize())
                datagram.resize(subsequentSegment.getDatagramSize());
            std::copy(subsequentSegment.payload.begin(), subsequentSegment.payload.end(), datagram.begin() + subsequentSegment.getDatagramOffset());

            const uint8_t nodeid = nodeID;

            // do some checks to see if a segment is missing, handle it - for the missing segment send TransportSegmentRequest

            if (segmentCounter < subsequentSegment.getDatagramOffset())
            {
                // this is not with the expected offset, send a TransportSegmentRequest

                ZWAVECommands::TransportSegmentRequest transportSegmentRequest;
                transportSegmentRequest.setSessionID(sessionID);
                transportSegmentRequest.datagramOffset2 = segmentCounter;

                lock.unlock();

                timerThread.RestartTimer(800);

                if (interface)
                {
                    PZWavePacket packetSend = std::make_shared<ZWavePacket>(transportSegmentRequest.GetEncoded());
                    packetSend->setDestinationAddress(nodeid);
                    packetSend->expectsResponse = false;
                    packetSend->transportSession = true;
                    packetSend->setSenderAddress(interface->getAddress());
                    interface->sendPacketImmediately(packetSend);
                }

                GD::out.printInfo("Transport Session RX: Received subsequent segment, missing a previous segment, asked for it");

                return false;
            }
            else if (segmentCounter == subsequentSegment.getDatagramOffset())
                segmentCounter += subsequentSegment.payload.size();

            // if nothing is missing and this is the last segment, send TransportSegmentComplete
            if (segmentCounter >= datagram.size())
            {
                const uint8_t sessionid = sessionID;

                if (!completed)
                {
                    completed = true;

                    // copy it, just in case
                    std::vector<uint8_t> datagramCopy(datagram);

                    lock.unlock();

                    if (datagramCopy.size())
                    {
                        if (ZWAVEXml::ZWAVECmdClasses::IsTransportClass(datagramCopy[0]))
                            GD::out.printDebug("Transport Session RX: transport session encapsulated in transport session. Discarding.");
                        else
                        {
                            GD::out.printInfo("Transport Session RX: Received last segment, datagram complete, sending for processing");

                            if (interface)
                                interface->processPacket(nodeid, 0, datagramCopy, 0, 0);
                        }
                    }
                    else
                        GD::out.printDebug("Transport Session RX: Empty datagram");
                }
                else
                {
                    lock.unlock();
                    GD::out.printInfo("Transport Session RX: Received subsequent segment for a complete datagram");
                }

                if (interface)
                {
                    GD::out.printInfo("Transport Session RX: Replying with transport segment complete");

                    ZWAVECommands::TransportSegmentComplete transportSegmentComplete;
                    transportSegmentComplete.setSessionID(sessionid);

                    PZWavePacket packetSend = std::make_shared<ZWavePacket>(transportSegmentComplete.GetEncoded());

                    packetSend->setSenderAddress(interface->getAddress());

                    packetSend->setDestinationAddress(nodeid);
                    packetSend->expectsResponse = false;
                    packetSend->transportSession = true;

                    interface->sendPacketImmediately(packetSend);
                }
            }
            else
            {
                lock.unlock();

                timerThread.RestartTimer(800);

                GD::out.printInfo("Transport Session RX: Received subsequent segment, waiting for datagram completion");
            }
        }

        return true;
    }

    return false;
}


void TransportSessionRX::FireTimeoutCallback()
{
    PZWavePacket packet;

    // a timeout has occurred, request the segment
    {
        std::lock_guard<std::mutex> lock(sessionMutex);

        if (++retryCount >= 2)
        {
            // do not retry anymore
            ResetSession();
            return;
        }

        GD::out.printInfo("Transport Session RX: Subsequent segment waiting timeout, requesting the segment");

        ZWAVECommands::TransportSegmentRequest transportSegmentRequest;
        transportSegmentRequest.setSessionID(sessionID);
        transportSegmentRequest.datagramOffset2 = segmentCounter; // TODO: if segmentCounter is 0, should I send the TransportSegmentWait with pending 0 instead?

        packet = std::make_shared<ZWavePacket>(transportSegmentRequest.GetEncoded());
        if (interface)
            packet->setSenderAddress(interface->getAddress());

        packet->setDestinationAddress(nodeID);
        packet->expectsResponse = false;
        packet->transportSession = true;
    }

    if (interface && packet)
        interface->sendPacketImmediately(packet);

    // this would lock if not called from a different thread
    std::thread(&ZWaveUtils::TimerThreadOneTime<TransportSession>::RestartTimer, &timerThread, 800).detach();
}



//*******************************************************************************************
// SENDING
// ******************************************************************************************


bool TransportSessionTX::SetPacket(PZWavePacket packet)
{
    if (packet == originalPacket)
        return true;
    else if (packet && packet->length() > SegmentPayloadSizeMax() * 10)
        return false;

    timerThread.EndTimer();

    GD::out.printInfo("Transport Session TX: Starting a new session for packet: " + BaseLib::HelperFunctions::getHexString(packet->payload()));

    std::lock_guard<std::mutex> lock(sessionMutex);
    segmentCounter = 0;

    completed = false;
    retryCount = 0;
    prevCounter = 0;

    pending = 0;

    // should I allow 0 for session id, too?
    if (packet)
    {
        packet->transportSession = true;

        if (sessionCnt > 0xf)
            sessionCnt = 0;
        ++sessionCnt;
        if (sessionCnt > 0xf)
            sessionCnt = 1;

        sessionID = sessionCnt;
    }

    originalPacket = packet;

    return true;
}


bool TransportSessionTX::ReceivePacket(std::vector<uint8_t>& packet, int pos)
{
    if (int(packet.size()) < pos + 2 || !ZWAVEXml::ZWAVECmdClasses::IsTransportClass(packet[pos]))
        return false;

    // care only about those two:
    ZWAVECommands::TransportSegmentWait segmentWait;
    ZWAVECommands::TransportSegmentRequest segmentRequest;
    ZWAVECommands::TransportSegmentComplete transportSegmentComplete;

    if (segmentWait.Decode(packet, pos))
    {
        // meaning: take a break in sending, 100ms * number of segments
        // when timeout, restart sending segments with the first one
        timerThread.EndTimer();

        GD::out.printInfo("Transport Session TX: Received a wait packet, resetting the session to first fragment");

        {
            std::lock_guard<std::mutex> lock(sessionMutex);
            segmentCounter = prevCounter = 0;

            pending = segmentWait.pendingFragments;
        }

        return true;
    }
    else if (segmentRequest.Decode(packet, pos))
    {
        std::unique_lock<std::mutex> lock(sessionMutex);

        if (segmentRequest.getSessionID() != sessionID)
            return false;

        segmentCounter = segmentRequest.getDatagramOffset();
        if (segmentCounter >= SegmentPayloadSizeMax()) prevCounter = segmentCounter - SegmentPayloadSizeMax();
        else prevCounter = 0;

        lock.unlock();

        timerThread.EndTimer();

        GD::out.printInfo("Transport Session TX: Received a segment request, resetting the session to the requested fragment");

        return true;
    }
    else if (transportSegmentComplete.Decode(packet, pos))
    {
        std::unique_lock<std::mutex> lock(sessionMutex);

        if (transportSegmentComplete.getSessionID() == sessionID)
        {
            prevCounter = 0;
            ResetSession();

            originalPacket.reset();

            segmentCounter = 0;

            completed = true;
            pending = 0;

            lock.unlock();
            timerThread.EndTimer();

            GD::out.printInfo("Transport Session TX: Received a transport segment complete, session ended");

            if (interface) interface->TXTransportSessionCompleted();

            return true;
        }
    }
    else if (!completed)
    {
        GD::out.printInfo("Transport Session TX: Received a fragment from the other node while having a TX session active, tie-breaking check");

        // Tie-breaking check ?
        std::unique_lock<std::mutex> lock(sessionMutex);

        // the algorithm shall be used to avoid a deadlock situation where both nodes consistently send Wait messages to the other node

        //A receiving node which is already transmitting segments should perform a tie-breaking check before
        //dropping an incoming segment. If the tie-breaking check is positive, the receiving node should accept
        //the incoming segment and abort the ongoing transmission.

        // the node 1 is the node currently transmitting segments - whence this session which is not completed
        // this is called the 'receiving node'
        if (originalPacket && segmentCounter < originalPacket->length()) // still has data to be sent?
        {
        // 1. The receiving node is currently transmitting a datagram.
        // this is the case, because if not the current code won't execute

        // 2. The recipient of the datagram being transmitted is also the originator of the received segment
        // this also must be true, or the current code won't execute - this is a transmitting session for a node that sent the packet handled here

        // 3. The receiving node has a lower NodeID than the originator
        // this must be the case, since this is node 1

        // so, abort the ongoing transmission and accept the incoming segment

            // abort, it will be retried, hopefully
            {
                //std::lock_guard<std::mutex> lockSess(sessionMutex);
                ResetSession();
            }

            lock.unlock();
            timerThread.EndTimer();

            GD::out.printInfo("Transport Session TX: Received a fragment from another node while having a TX session active, TX session dropped");

            return false; // this will make the make processRawPacket pass the packet further to processPacket which passes it up to the base class where 'receiving' sessions are handled, so the segment will be accepted
        }
    }

    return false;
}

PZWavePacket TransportSessionTX::getNextSegment()
{
    PZWavePacket packet;

    std::unique_lock<std::mutex> lock(sessionMutex);

    if (!originalPacket)
        return packet;

    const int datagramSize = originalPacket->length();

    if (segmentCounter >= static_cast<const unsigned int>(datagramSize))
        return packet;

    const uint8_t nodeid = nodeID;

    if (pending)
    {
        std::this_thread::sleep_for(std::chrono::milliseconds(pending * 100));
        pending = 0;
    }

    if (0 == segmentCounter)
    {
        GD::out.printInfo("Transport Session TX: Session object supplying first fragment");

        ZWAVECommands::TransportFirstSegment firstSegment;
        firstSegment.setSessionID(sessionID);
        firstSegment.setDatagramSize(datagramSize);

        const int len = std::min(datagramSize, static_cast<const int>(SegmentPayloadSizeMax()));
        firstSegment.payload.resize(len);

        std::copy(originalPacket->payload().begin(), originalPacket->payload().begin() + len, firstSegment.payload.begin());

        prevCounter = 0;
        segmentCounter += len;

        packet = std::make_shared<ZWavePacket>(firstSegment.GetEncoded());
        packet->transportSession = true;

        GD::out.printInfo("Transport Session TX: Session object first fragment: " + BaseLib::HelperFunctions::getHexString(packet->payload()));
    }
    else
    {
        GD::out.printInfo("Transport Session TX: Session object supplying subsequent fragment");

        ZWAVECommands::TransportSubsequentSegment subsequentSegment;

        subsequentSegment.setSessionID(sessionID);
        subsequentSegment.setDatagramSize(datagramSize);

        subsequentSegment.setDatagramOffset(segmentCounter);

        const int len = std::min(datagramSize - static_cast<const int>(segmentCounter), static_cast<const int>(SegmentPayloadSizeMax()));

        GD::out.printInfo("Transport Session TX: Session object supplying subsequent fragment, payload size: " + std::to_string(len));

        subsequentSegment.payload.resize(len);

        std::copy(originalPacket->payload().begin() + segmentCounter, originalPacket->payload().begin() + segmentCounter + len, subsequentSegment.payload.begin());

        prevCounter = segmentCounter;
        segmentCounter += len;

        GD::out.printInfo("Transport Session TX: Session object supplying subsequent fragment, encoding");

        packet = std::make_shared<ZWavePacket>(subsequentSegment.GetEncoded());
        packet->transportSession = true;

        GD::out.printInfo("Transport Session TX: Session object subsequent fragment: " + BaseLib::HelperFunctions::getHexString(packet->payload()));
    }

    if (segmentCounter >= static_cast<const unsigned int>(datagramSize)) // should it be marked like that? Indeed after last segment one expects a 'transport segment complete' response back
    {
        packet->expectsResponse = true;

        // starts segment complete timer
        lock.unlock();
        timerThread.RestartTimer(1000);

        GD::out.printInfo("Transport Session TX: Last subsequent fragment delivered, started segment complete timer");
    }

    if (interface)
        packet->setSenderAddress(interface->getAddress());
    packet->setDestinationAddress(nodeid);

    return packet;
}


void TransportSessionTX::FireTimeoutCallback()
{
    uint8_t nodeid = 0;

    // a timeout has occurred, send the segment again
    {
        std::unique_lock<std::mutex> lock(sessionMutex);

        if (++retryCount >= 2)
        {
            // do not retry anymore
            pending = 0;

            prevCounter = 0;

            ResetSession();

            originalPacket.reset();

            lock.unlock();

            if (interface)
                interface->TriggerTransportTimeout(); // this should do the cleanup

            return;
        }

        nodeid = nodeID;

        segmentCounter = prevCounter;
        if (prevCounter >= SegmentPayloadSizeMax()) prevCounter -= SegmentPayloadSizeMax();
        else prevCounter = 0;

        GD::out.printInfo("Transport Session TX: Segment complete timer timeout, trying to send the last segment again");
    }

    if (interface) interface->tryToSend(nodeid, false); // the 'wakeup' flag does not matter, this is for session, the flag matters only for packets that go in the queues
}



//*******************************************************************************************
// CONTAINERS
// ******************************************************************************************

// receiving end

// TODO: if something comes from another node than one the 'session' is receiving from, maybe send a 'wait' command back instead of accepting it?
// this is low priority, I should check the docs more carefully and implement according to them, but it should work ok even if not 'rejecting' other nodes while receiving from one

// More info: "A receiving node MAY return a segment wait command in response to a singlecast segment if the node is already receiving another segmented datagram."
// So it's not enforced to do that, I think the code should accept all incoming transport packets

bool TransportSessionsRX::ReceivePacket(uint32_t addr, std::vector<uint8_t>& packet, unsigned int offset)
{
    if (!interface || packet.size() <= offset)
        return false;

    const uint8_t cls = packet[offset];

    if (ZWAVEXml::ZWAVECmdClasses::IsTransportClass(cls))
    {
        std::lock_guard<std::mutex> lock(transportSessionMutex);

        if (transportSessionMap.find(addr) == transportSessionMap.end())
        {
            transportSessionMap.emplace(std::piecewise_construct, std::forward_as_tuple(addr), std::forward_as_tuple(addr, interface));
        }

        return transportSessionMap[addr].ReceivePacket(packet, offset);
    }

    return false;
}


// TODO: Receiving 'RX" frames from a certain node should abort transmission for the same node (should restart after receiving all frame), that's why 'IsActive' exists

bool TransportSessionsRX::IsActive(uint32_t addr)
{
    std::lock_guard<std::mutex> lock(transportSessionMutex);

    if (transportSessionMap.find(addr) == transportSessionMap.end())
        return false;

    return transportSessionMap[addr].IsActive();
}

void TransportSessionsRX::RemoveSession(uint32_t addr)
{
    std::lock_guard<std::mutex> lock(transportSessionMutex);

    transportSessionMap.erase(addr);
}

// transmission end

bool TransportSessionsTX::ReceivePacket(uint32_t addr, std::vector<uint8_t>& packet, unsigned int offset)
{
    if (!interface || packet.size() <= offset)
        return false;

    const uint8_t cls = packet[offset];

    if (ZWAVEXml::ZWAVECmdClasses::IsTransportClass(cls))
    {
        const uint8_t nodeID = static_cast<uint8_t>(addr);

        std::lock_guard<std::mutex> lock(transportSessionMutex);

        if (transportSessionMap.find(nodeID) == transportSessionMap.end())
            return false; // there is no session for this node for transmit, return false and do nothing, the session is initiated on this end

        return transportSessionMap[nodeID].ReceivePacket(packet, offset);
    }

    return false;
}





// TODO: Receiving 'RX" frames from a certain node should abort transmission for the same node (should restart after receiving all frame), that's why 'IsActive' exists

bool TransportSessionsTX::IsActive(uint32_t addr)
{
    const uint8_t nodeID = static_cast<uint8_t>(addr);

    std::lock_guard<std::mutex> lock(transportSessionMutex);

    if (transportSessionMap.find(nodeID) == transportSessionMap.end())
        return false;

    return transportSessionMap[nodeID].IsActive();

    // TODO: there is a problem: the code sends a 'transport segment complete' and marks the session as completed. The problem is that the other node might not receive the packet, in which case it might send again the last segment, trying to obtain a 'segment complete' back
}


bool TransportSessionsTX::IsActive()
{
    if (0 == activeSessionNode) return false;

    return IsActive(activeSessionNode);
}

PZWavePacket TransportSessionsTX::getNextSegment()
{
    PZWavePacket packet;

    std::lock_guard<std::mutex> lock(transportSessionMutex);

    if (transportSessionMap.find(activeSessionNode) == transportSessionMap.end())
        return packet;

    return transportSessionMap[activeSessionNode].getNextSegment();
}

PZWavePacket TransportSessionsTX::getPacket()
{
    PZWavePacket packet;

    std::lock_guard<std::mutex> lock(transportSessionMutex);

    if (transportSessionMap.find(activeSessionNode) == transportSessionMap.end())
        return packet;

    return transportSessionMap[activeSessionNode].getPacket();
}

bool TransportSessionsTX::SetPacket(PZWavePacket packet)
{
    if (!packet)
    {
        activeSessionNode = 0;
        return false;
    }
    else if (packet->length() > TransportSession::SegmentPayloadSizeMax() * 10)
        return false;

    activeSessionNode = static_cast<uint8_t>(packet->destinationAddress() & 0xff);

    std::lock_guard<std::mutex> lock(transportSessionMutex);

    if (transportSessionMap.find(activeSessionNode) == transportSessionMap.end())
        transportSessionMap.emplace(std::piecewise_construct, std::forward_as_tuple(activeSessionNode), std::forward_as_tuple(activeSessionNode, interface));

    return transportSessionMap[activeSessionNode].SetPacket(packet);
}


void TransportSessionsTX::RemoveSession(uint32_t addr)
{
    std::lock_guard<std::mutex> lock(transportSessionMutex);

    transportSessionMap.erase(addr);
}


}
