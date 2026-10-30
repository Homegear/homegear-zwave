/* Copyright 2013-2019 Homegear GmbH */

#include <algorithm>

#include "Serial.h"

#include "../GD.h"
#include "../zwave/Cmd.h"

#include "../zwave/ZWAVECmdClasses.h"

#define SERIAL_QUEUES_IMPL

namespace ZWave {

// suppose a max of 20 'get ver' and 60 'get' at startup, plus some packets sent by some other things (config, for example)
// round up tp be sure queues are big enough
static const int maxWakeupQueueSize = 200;
static const int maxOnlineQueueSize = 20000; // at startup, if there are many devices, there can be many packets queued
static const int maxTransportQueueSize = 10;

template<class Serial> SerialQueues<Serial>::SerialQueues()
 : _packetCount(1), serialInterface(nullptr)
{
    //ctor
    _out.init(GD::bl);

    _out.setPrefix(GD::out.getPrefix() + "Z-Wave serial queues: ");
}

template<class Serial> void SerialQueues<Serial>::CleanCmdQueues()
{
    {
        std::lock_guard<std::mutex> mutex_lock(_queuesMutex);
        m_Queues.clear();
        hasNoMoreInfoIn.clear();
    }
    {
        std::lock_guard<std::mutex> mutex_lock(_listeningQueueMutex);
        PacketsQueue emptyQueue;
        std::swap(m_ListeningQueue, emptyQueue);
    }
    std::unique_lock<std::mutex> lk(_countMutex);
    secureCount.clear();
}


template<class Serial> bool SerialQueues<Serial>::RemoveQueueFor(uint8_t nodeId)
{
    std::unique_lock<std::mutex> mutex_lock(_queuesMutex);
    auto it = m_Queues.find(nodeId);
    if (m_Queues.end() != it)
    {
        m_Queues.erase(it);
        hasNoMoreInfoIn.erase(nodeId);

        _out.printInfo("Removed wakeup queue for node: " + std::to_string(int(nodeId)));

        mutex_lock.unlock();
        ResetSecureCount(nodeId);

        return true;
    }

    return false;
}


template<class Serial> void SerialQueues<Serial>::RemoveSentPacket(uint8_t nodeId, bool wakeupDevice, PZWavePacket curpack, bool secure)
{
    if (!curpack) return;

    bool found = false;
    if (wakeupDevice)
    {
        std::unique_lock<std::mutex> mutex_lock(_queuesMutex);
        auto it = m_Queues.find(nodeId);
        if (m_Queues.end() != it && !it->second.empty())
        {
            const PZWavePacket pack = it->second.front();

            if (pack->getPacketNumber() == curpack->getPacketNumber() && pack->destinationAddress() == nodeId && pack->commandClass() == curpack->commandClass())
            {
                //curpack->sent = true;
                it->second.pop_front();
                found = true;

                if (it->second.empty()) m_Queues.erase(it);

                mutex_lock.unlock();

                DecSecurePacket(nodeId);

                _out.printInfo("Removed packet from wakeup queue: " + BaseLib::HelperFunctions::getHexString(curpack->payload()) + " retry count: " + std::to_string(curpack->sendCount) + " wakeup count: " + std::to_string(curpack->sendWakeupCount)
                           + ". The packet was" + (curpack->ack > 0 ? " " : " not ") + std::string("acknowledged") + (curpack->expectsResponse ?
                           std::string(" and it ") + (curpack->receivedExpectedResponse ? "received" : "did not receive") + " the expected response back." : std::string(".")));

                // sometimes this security request could fail (added non-securely?)
                // still update the peer as it is...
                // this is a hack, I should find a better solution
                if (!curpack->receivedExpectedResponse && curpack->IsSecureCommandsGet())
                    serialInterface->Security0.SecurityRequestFailed(nodeId, wakeupDevice, curpack->endPoint);
            }
        }
    }

    if (!wakeupDevice || !found) // somehow it ended up in the listening devices queue????
    {
        std::unique_lock<std::mutex> mutex_lock(_listeningQueueMutex);
        if (!m_ListeningQueue.empty())
        {
            const PZWavePacket pack = m_ListeningQueue.front();

            if (pack->getPacketNumber() == curpack->getPacketNumber() && pack->destinationAddress() == nodeId && pack->commandClass() == curpack->commandClass())
            {
                //curpack->sent = true;
                m_ListeningQueue.pop_front();

                mutex_lock.unlock();

                DecSecurePacket(nodeId);

                _out.printInfo("Removed packet from online queue: " + BaseLib::HelperFunctions::getHexString(curpack->payload()) + " retry count: " + std::to_string(curpack->sendCount) + " wakeup count: "
                           + std::to_string(curpack->sendWakeupCount) + ". The packet was" + (curpack->ack > 0 ? " " : " not ") + std::string("acknowledged") + (curpack->expectsResponse ?
                           std::string(" and it ") + (curpack->receivedExpectedResponse ? "received" : "did not receive") + " the expected response back." : std::string(".")));

                // sometimes this security request could fail (added non-securely?)
                // still update the peer as it is...
                // this is a hack, I should find a better solution
                if (!curpack->receivedExpectedResponse && curpack->IsSecureCommandsGet())
                    serialInterface->Security0.SecurityRequestFailed(nodeId, wakeupDevice, curpack->endPoint);
            }
        }
    }
}

template<class Serial> void SerialQueues<Serial>::EraseDuplicates(const PZWavePacket& myPacket, PacketsQueue& theQueue)
{
    if (!myPacket->packetID.empty())
    {
        theQueue.erase(std::remove_if(theQueue.begin(), theQueue.end(),
                       [&myPacket](PZWavePacket& colPacket){ return myPacket->packetID == colPacket->packetID && myPacket->destinationAddress() == colPacket->destinationAddress() && myPacket->endPoint == colPacket->endPoint; }),
                       theQueue.end());
    }
}

template<class Serial> void SerialQueues<Serial>::EraseDuplicatesFromDeviceQueue(const PZWavePacket& myPacket, PacketsQueue& theQueue)
{
    if (!myPacket->packetID.empty())
    {
        theQueue.erase(std::remove_if(theQueue.begin(), theQueue.end(),
                       [&myPacket](PZWavePacket& colPacket){ return myPacket->packetID == colPacket->packetID && myPacket->endPoint == colPacket->endPoint; }),
                       theQueue.end());
    }
}


template<class Serial> bool SerialQueues<Serial>::enqueuePacket(std::shared_ptr<BaseLib::Systems::Packet> packet, bool wakeupDevice, bool secureDevice)
{
    PZWavePacket myPacket(std::static_pointer_cast<ZWavePacket>(packet));
    if (!packet || !myPacket->payload().size()) return false;

    myPacket->setPacketNumber(_packetCount++);
    if (0 == _packetCount) _packetCount = 1; // if packet count flips over, don't let it 0, that is a special number, reserved for 'get nonce'

    const uint8_t addr = uint8_t(myPacket->destinationAddress() & 0xff);

    if (wakeupDevice)
    {
        std::lock_guard<std::mutex> mutex_lock(_queuesMutex);

        auto it = m_Queues.find(addr);
        if (m_Queues.end() == it)
        {
            PacketsQueue newqueue;
            m_Queues.insert(std::make_pair(addr, newqueue)).first->second.push_back(myPacket);

            if (GD::bl->debugLevel >= 6) _out.printInfo("Info: Number of packets in the wakeup queue: 1 for node: " + std::to_string(addr));
        }
        else
        {
            if (it->second.size() >= maxWakeupQueueSize)
            {
                _out.printError("Error: Too many sent packets are queued to be sent. Dropping packet.");

                return false;
            }

            const ZWAVECommands::WakeUpNoMoreInformation noMore;
            if (noMore.GetClass() == myPacket->commandClass() && noMore.GetCmd() == myPacket->commandCode())
            {
                if (hasNoMoreInfoIn.find(addr) != hasNoMoreInfoIn.end() && hasNoMoreInfoIn[addr])
                {
                    _out.printInfo("Info: No more information already in the queue, not adding");
                    return true;
                }
                else hasNoMoreInfoIn[addr] = true;
            }

            EraseDuplicatesFromDeviceQueue(myPacket, it->second);

            it->second.push_back(myPacket);

            if (GD::bl->debugLevel >= 6) _out.printInfo("Info: Number of packets in the wakeup queue: " + std::to_string(it->second.size()) + " for node: " + std::to_string(addr));
        }
    }
    else
    {
        std::lock_guard<std::mutex> mutex_lock(_listeningQueueMutex);

        if (m_ListeningQueue.size() >= maxOnlineQueueSize)
        {
            _out.printError("Error: Too many sent packets are queued to be sent. Dropping packet.");

            return false;
        }

        EraseDuplicates(myPacket, m_ListeningQueue);

        m_ListeningQueue.push_back(myPacket);

        if (GD::bl->debugLevel >= 6) _out.printInfo("Info: Number of packets in the listening queue: " + std::to_string(m_ListeningQueue.size()));
    }

    if (secureDevice) IncSecurePacket(addr);

    return true;
}

template<class Serial> bool SerialQueues<Serial>::enqueueTransportPacket(std::shared_ptr<BaseLib::Systems::Packet> packet)
{
    PZWavePacket myPacket(std::static_pointer_cast<ZWavePacket>(packet));
    if (!packet || !myPacket->payload().size()) return false;

    myPacket->setPacketNumber(_packetCount++);
    if (0 == _packetCount) _packetCount = 1; // if packet count flips over, don't let it 0, that is a special number, reserved for 'get nonce'

    std::lock_guard<std::mutex> mutex_lock(_transportQueueMutex);

    if (m_TransportQueue.size() >= maxTransportQueueSize)
    {
        _out.printError("Error: Too many sent transport packets are queued to be sent. Dropping packet.");

        return false;
    }

    m_TransportQueue.push(myPacket);

    if (GD::bl->debugLevel >= 6) _out.printInfo("Info: Number of packets in the transport queue: " + std::to_string(m_TransportQueue.size()));

    return true;
}


template<class Serial> PZWavePacket SerialQueues<Serial>::GetTransportPacket()
{
    PZWavePacket myPacket;

    std::lock_guard<std::mutex> mutex_lock(_transportQueueMutex);

    if (!m_TransportQueue.empty())
    {
        myPacket = m_TransportQueue.front();
        m_TransportQueue.pop();
    }

    return myPacket;
}


template<class Serial> PZWavePacket SerialQueues<Serial>::GetPacketFromQueues(uint32_t faddr, bool& wakeupDevice, bool trymore)
{
    const unsigned short int MaxLimitForRemoval = 11;

    const unsigned short int NumberOfAttemptsForWakeup = 2;
    const unsigned short int NumberOfAckForWakeup = 2;

    const unsigned short int NumberOfAttemptsForOnline = 3;
    const unsigned short int NumberOfAckForOnline = 3;

    const uint8_t addr = uint8_t(faddr & 0xff);

    // **************************************************************************************************************************************************************************************
    // this portion of the code picks a packet from the queues

    PZWavePacket myPacket;

    do
    {
        if (wakeupDevice)
        {
            _out.printInfo("Try to send packet for wakeup device");
            std::lock_guard<std::mutex> mutex_lock(_queuesMutex);
            auto it = m_Queues.find(addr);
            if (m_Queues.end() != it && !it->second.empty()) myPacket = it->second.front();
            else myPacket.reset();

            if (myPacket)
            {
                _out.printInfo(std::string("Packet is: ") + BaseLib::HelperFunctions::getHexString(myPacket->payload()) + " retry count: " + std::to_string(myPacket->sendCount) + " wakeup count: " + std::to_string(myPacket->sendWakeupCount)
                        + ". The packet was" + (myPacket->ack > 0 ? " " : " not ") + std::string("acknowledged") + (myPacket->expectsResponse ?
                            std::string(" and it ") + (myPacket->receivedExpectedResponse ? "received" : "did not receive") + " the expected response back." : std::string(".")));


                // special handling for packets that try to put the device to sleep
                const ZWAVECommands::WakeUpNoMoreInformation noMore;
                if (noMore.GetClass() == myPacket->commandClass() && noMore.GetCmd() == myPacket->commandCode())
                {
                    if (it->second.size() > 1) // there are more packets in the queue, put this one back at the other end and get the next one
                    {
                        _out.printDebug("Found a wakeup no more information packet, moving it to the back of the queue");
                        it->second.pop_front();
                        it->second.push_back(myPacket);
                        myPacket = it->second.front();
                    }
                    else
                    {
                        it->second.pop_front(); // will be sent only once, no retry, no care if it fails, so remove it
                        hasNoMoreInfoIn.erase(addr);
                        _out.printDebug("Popped up a wakeup no more information packet, sending...");
                    }
                }
            }
        }
        else // the address for listening devices does not matter, they'll be sent in order
        {
            _out.printInfo("Try to send packet for online device");

            do
            {
                std::unique_lock<std::mutex> mutex_lock(_listeningQueueMutex);

                if (!m_ListeningQueue.empty())
                {
                    myPacket = m_ListeningQueue.front();
                    mutex_lock.unlock();

                    if (myPacket)
                    {
                        const uint8_t nodeId = (uint8_t)(myPacket->destinationAddress() & 0xff);
                        const bool exists = serialInterface->DoesServiceExist(nodeId);

                        if (exists) break;
                        else
                        {
                            mutex_lock.lock();
                            if (!m_ListeningQueue.empty() && m_ListeningQueue.front() == myPacket) m_ListeningQueue.pop_front();
                            mutex_lock.unlock();
                            _out.printInfo(std::string("Removed packet from the online queue: ") + BaseLib::HelperFunctions::getHexString(myPacket->payload()) + " because the node with id " + std::to_string(int(nodeId)) + " does not exist");
                            myPacket.reset();
                        }
                    }
                    else m_ListeningQueue.pop_front();
                }
                else
                {
                    mutex_lock.unlock();
                    myPacket.reset();
                    break;
                }
            }
            while(true);

            if (myPacket) _out.printInfo(std::string("Packet is: ") + BaseLib::HelperFunctions::getHexString(myPacket->payload()) + " retry count: " + std::to_string(myPacket->sendCount) + " wakeup count: " + std::to_string(myPacket->sendWakeupCount)
                                               + ". The packet was" + (myPacket->ack > 0 ? " " : " not ") + std::string("acknowledged") + (myPacket->expectsResponse ?
                                         std::string(" and it ") + (myPacket->receivedExpectedResponse ? "received" : "did not receive") + " the expected response back." : std::string(".")));
        }

        // ***********************************************************************************************************
        // the packet is picked, now check it

        // ***********************************************************************************************************
        // this is a safety check
        // hopefully this does not happen, but better throw them away if it does
        // this is here only in case that somehow due of a bug the counter increases too much
        if (myPacket && myPacket->sendCount >= MaxLimitForRemoval)
        {
            _out.printError("Removing a packet that has a counter too big! Packet is: " + BaseLib::HelperFunctions::getHexString(myPacket->payload()) + " retry count: " + std::to_string(myPacket->sendCount) + " wakeup count: " + std::to_string(myPacket->sendWakeupCount)
                                               + ". The packet was" + (myPacket->ack > 0 ? " " : " not ") + std::string("acknowledged") + (myPacket->expectsResponse ?
                                         std::string(" and it ") + (myPacket->receivedExpectedResponse ? "received" : "did not receive") + " the expected response back." : std::string(".")));

            serialInterface->RemoveSentPacket(myPacket, false);
            myPacket.reset();

            continue;
        }
        // ***********************************************************************************************************

        if(!myPacket)
        {
            if (wakeupDevice)
            {
                // should I send here the command to put the node to sleep instead of this?
                // perhaps with some checks to see if it's really the case to send that packet...

                wakeupDevice = false;
                continue;
            }

            _out.printInfo("No packets to send!");

            return myPacket;
        }

        // a workaround for packets that despite many attempts and many timeouts, receive no response
        ++myPacket->sendCount;


        // ***********************************************************************************************************
        // from here, some limits are adjusted and checked for the packet

        // first, adjust the limits depending on the kind of packet and device

        const uint8_t cls = myPacket->commandClass();
        const uint8_t cmd = myPacket->commandCode();

        const bool secure = serialInterface->Security0.IsSecurePacket(myPacket);


        if (secure && serialInterface->IsServiceSecuredS2(addr))
        {
            if (0x98 == cls && 0x02 == cmd) // command classes get, not needed anymore, it's in S2 security mode
            {
                serialInterface->RemoveSentPacket(myPacket, true);
                myPacket.reset();
                continue;
            }
        }

        const bool secure2 = serialInterface->Security2.IsSecurePacket(myPacket);

        unsigned short int retryCountLimit = (wakeupDevice ? NumberOfAttemptsForWakeup : NumberOfAttemptsForOnline);
        unsigned short int ackCountLimit = (wakeupDevice ? NumberOfAckForWakeup : NumberOfAckForOnline);

        if (trymore)
        {
            retryCountLimit *= 2;
            ackCountLimit *= 2;
        }

        if (secure || secure2)
        {
            ++retryCountLimit; // one more for the nonce request
            if (myPacket->OverflowsSecureEncapsulation())
            {
                retryCountLimit *= 2; // secure encapsulated long frames will require two - or more - frames to send, so they need more allowed attempts
                ackCountLimit *= 2;
            }
        }

        if (/*!wakeupDevice && */isImportant(cls, cmd))
        {
            // prevent insisting if the 'get ver' already has an answer in the root device
            bool parentHasIt = false;
            if (myPacket->endPoint && ZWAVEXml::ZWAVECmdClasses::IsVersionCommandGetPacket(cls, cmd))
            {
                const uint8_t nodeId = uint8_t(myPacket->destinationAddress() & 0xff);
                // check to see if parent already has the version
                if (!serialInterface->SupportsVersion(nodeId, myPacket->endPoint)) // do not decrease the number of retries if the channel supports the version class, it's better to get it from it, not from the root device if that's the case
                    parentHasIt = serialInterface->IsVersionRetrievedInRootDevice(nodeId, myPacket->commandFirstByte());
            }

            if (!parentHasIt)
            {
                ++retryCountLimit;
                ++ackCountLimit;
            }
            else
            {
                unsigned short int lim = (secure || secure2) ? 3 : 2;

                if (IsSecureS2Important(cls, cmd)) ++lim; // this needs one more retry to be able to cover up all security levels

                if (retryCountLimit > lim && ackCountLimit > lim)
                {
                    --retryCountLimit;
                    --ackCountLimit;
                }
            }
        }

        // then check the limits for the packet, remove it from the queue if it's over them and try to get one more
        // or simply return the packet if it didn't reach those limits

        const unsigned short int nrAck = myPacket->ack;
        const bool wasAck = nrAck > 0;

        const bool overLimit = (myPacket->sendCount > retryCountLimit || nrAck >= ackCountLimit);
        const unsigned int sendcnt = myPacket->sendCount - 1;

        // all transport packets do not live more than one attempt, they will be retried if needed at another level
        // hopefully they won't end up in the queue but a safeguard should not hurt
        if ((!wakeupDevice || 0x55 == myPacket->commandClass()) && overLimit)
        {
            serialInterface->RemoveSentPacket(myPacket, false);
            myPacket.reset();

            _out.printInfo("Removed packet for listening device, because it did not receive a response after " + std::to_string(sendcnt) + " attempts. It was " + std::string(wasAck ? "acknowledged at least once, though." : "not even acknowledged."));
        }
        else if (wakeupDevice && overLimit) // maybe it went to sleep, try next time it wakes up
        {
            const bool isSecureCommandGet = myPacket->IsSecureCommandsGet();

            // a big ack count means that the device rejected the packet
            if (myPacket->sendWakeupCount > 1 || nrAck >= ackCountLimit || isSecureCommandGet)
            {
                serialInterface->RemoveSentPacket(myPacket, false);
                _out.printInfo("Removed packet for wakeup device, because it did not receive a response after " + std::to_string(sendcnt) + " attempts. It was " + std::string(wasAck ? "acknowledged at least once, though." : "not even acknowledged."));
            }
            else
            {
                myPacket->sendCount = 0;
                //myPacket->ack = 0;
                ++myPacket->sendWakeupCount;
            }

            myPacket.reset();

            // retry for the online queue, but only if it's something else than 'secure command get', because this one can fail for non securely added nodes
            if (!(isSecureCommandGet || nrAck >= ackCountLimit)) wakeupDevice = false;
        }
        else break;
    }
    while(true);

    return myPacket;
}

template<class Serial> void SerialQueues<Serial>::ResetSecureCount(uint8_t nodeId)
{
    std::unique_lock<std::mutex> lk(_countMutex);

    secureCount[nodeId] = 0;
}


template<class Serial> void SerialQueues<Serial>::IncSecurePacket(uint8_t nodeId)
{
    std::unique_lock<std::mutex> lk(_countMutex);

    if (secureCount.find(nodeId) != secureCount.end())
        ++secureCount[nodeId];
    else
        secureCount[nodeId] = 1;
}

template<class Serial> void SerialQueues<Serial>::DecSecurePacket(uint8_t nodeId)
{
    std::unique_lock<std::mutex> lk(_countMutex);

    if (secureCount[nodeId] > 0) --secureCount[nodeId];
}

template<class Serial> unsigned int SerialQueues<Serial>::GetSecurePacketsCount(uint8_t nodeId)
{
    std::unique_lock<std::mutex> lk(_countMutex);

    if (secureCount.find(nodeId) != secureCount.end()) return secureCount[nodeId];

    return 0;
}


}
