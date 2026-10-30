/* Copyright 2013-2019 Homegear GmbH */

#include "SerialSecurity0.h"

#include "../GD.h"
#include "../zwave/Cmd.h"

#include "Serial.h"

#define SERIAL_SECURITY0_IMPL

namespace ZWave
{

template<class Serial> SerialSecurity0<Serial>::SerialSecurity0(Serial *container)
    : m_container(container)
{
}


template<class Serial> bool SerialSecurity0<Serial>::HandleSecurityReport(uint32_t addr, uint8_t epid, std::vector<uint8_t>& data, int offset)
{
    if (data.size() < size_t(offset + 2))
        return false;

    const uint8_t cls = data[offset];
    const uint8_t cmd = data[offset + 1];

    ZWAVECommands::SecurityCommandsSupportedReport secureClassesReport;
    ZWAVECommands::SecuritySchemeReport schemeReport;
    ZWAVECommands::SecurityNonceReport nonceReport;

    if (cls == nonceReport.GetClass() && cmd == nonceReport.GetCmd())
    {
        if (nonceReport.Decode(data, offset))
        {
            _out.printDebug("Received nonce...");
            {
                std::lock_guard<std::mutex> lock(noncesMutex);
                nonces[addr] = Nonce(nonceReport.nonce);
            }

            m_container->tryToSend(addr, IsWakeupDevice(addr));
        }
        else
            _out.printDebug("Couldn't decode nonce report...");

        return true;
    }
    else if (cls == secureClassesReport.GetClass() && cmd == secureClassesReport.GetCmd())
    {
        if (secureClassesReport.Decode(data, offset))
        {
            _out.printDebug("Handling security classes supported report...");

            uint16_t fakeAddr = m_container->GetFakeAddress(addr, epid);

            // get info and put it into the service
            std::unique_lock<std::mutex> lock(m_container->_servicesMutex);

            if (m_container->services.find(fakeAddr) != m_container->services.end())
            {
                ZWAVEService& service = m_container->services[fakeAddr];

                if (service.secureClasses != secureClassesReport.classes)
                {
                    if (0 == service.nrSecureReports)
                    {
                        service.secureClasses = secureClassesReport.classes;
                    }
                    else // just append
                    {
                        service.secureClasses.insert(service.secureClasses.end(), secureClassesReport.classes.begin(), secureClassesReport.classes.end());
                    }
                    service.nrSecureReports = secureClassesReport.reportsToFollow;
                    service.secureVersions.resize(0);
                    service.secureVersionsRetrieved.resize(0);

                    const bool isWakeup = service.IsWakeupDevice();
                    const bool supportsWakeup = service.SupportsWakeupClass();
                    const bool supportsAssociation = service.SupportsAssociation();
                    const bool supportsMulti = service.SupportsMulti();
                    const bool supportsMultiAssociation = service.SupportsMultiAssociation();

                    _out.printInfo("Supported security classes: " + BaseLib::HelperFunctions::getHexString(service.secureClasses));

                    lock.unlock();

                    //if (0 != epid)
                    //    _out.printDebug("Received security classes for an end point. Should not happen."); // apparently it should

                    if (0 == epid)
                        m_container->HighLevel.SendConfigPackets(false, false, 0, addr, isWakeup, supportsWakeup, supportsAssociation, supportsMulti, supportsMultiAssociation, false, epid);
                    else
                        m_container->HighLevel.SendConfigPackets(false, false, 0, addr, isWakeup, false, supportsAssociation, false, supportsMultiAssociation, false, epid);

                    if (GD::family)
                    {
                        _out.printDebug("Updating peer from security classes report...");
                        lock.lock();
                        if (m_container->services.find(fakeAddr) != m_container->services.end())
                            GD::family->updatePeer(&m_container->services[fakeAddr], m_container->getID());
                    }
                }
            }
            else
                _out.printDebug("Received a packet for a deleted service");
        }
        else
            _out.printDebug("Couldn't decode security classes supported report...");

        return true;
    }
    else if (cls == schemeReport.GetClass() && cmd == schemeReport.GetCmd())
    {
        if (schemeReport.Decode(data, offset))
        {
            _out.printInfo("Received security report response");
        }
        else
            _out.printDebug("Couldn't decode security report response...");

        return true;
    }

    return false;
}

template<class Serial> void SerialSecurity0<Serial>::HandleNonceGet(uint8_t nodeID, uint8_t callbackReply)
{
    _out.printInfo("Sending nonce to node as response to nonce get: 0x" + BaseLib::HelperFunctions::getHexString(nodeID));

    const uint8_t callbackId = callbackReply ? callbackReply : m_container->getNextCallbackId();

    sendNonce(nodeID, callbackId);
}


template<class Serial> std::vector<uint8_t> SerialSecurity0<Serial>::DecodeAndHandleSecureEncapsulateReceived(uint8_t nodeID, uint8_t callbackReply, uint8_t cls, uint8_t cmdcode, const std::vector<uint8_t>& data, int pos, bool& sequenced, bool& firstInSequence, uint8_t& sequenceId)
{
    std::vector<uint8_t> out;

    if (m_container->IsInNetworkAdminMode() && m_container->GetAdminNodeID() == nodeID)
        return out;
    else if (!ZWAVEXml::ZWAVECmdClasses::IsSecurityEncapsulation(cls, cmdcode))
        return out;

    bool decrypted = false;
    bool receivedS0 = false;

    if (0x81 == cmdcode)
    {
        ZWAVECommands::SecurityMessageEncapsulation cmd;
        if (cmd.Decode(data, pos))
            receivedS0 = true;
        else
        {
            _out.printDebug("Couldn't decode security packet!");
            return out;
        }


        receivedS0 = true;

        std::unique_lock<std::mutex> lock(nonceGenMutex);
        Nonce *s_nonce = nonceGenerators[nodeID].GetNonce(cmd.ReceiverNonceId);

        //_out.printDebug("Receiver nonce id: " + std::to_string(int(cmd.ReceiverNonceId)));

        if (s_nonce && !s_nonce->Expired())
        {
            if (cmd.Authenticate(nodeID, 1, m_container->psk, s_nonce->nonce))
            {
                _out.printDebug("Authenticated!!!!");

                if (cmd.Decrypt(m_container->psk, s_nonce->nonce))
                {
                    lock.unlock();
                    setLastEncryptedPacketReceived(nodeID, data);

                    if (cmd.Sequenced())
                    {
                        sequenced = true;
                        sequenceId = cmd.SequenceCounter();
                        if (cmd.SecondFrame())
                        {
                            firstInSequence = false;
                            _out.printInfo("Received sequenced security packet, second frame, sequence number: " + std::to_string(int(sequenceId)));
                        }
                        else
                        {
                            {
                                // a new sequence begins, remove whatever is still left (if) in the sequenced packets map
                                std::lock_guard<std::mutex> lockSeq(_sequencedSecurityMutex);
                                sequencedPackets[nodeID].clear();
                            }
                            firstInSequence = true;
                            _out.printInfo("Received sequenced security packet, first frame, sequence number: " + std::to_string(int(sequenceId)));
                            _out.printDebug("This is the first security sequenced frame, it should be 'nonce get' encapsulation");
                        }
                    }
                    out = cmd.Payload;

                    decrypted = true;

                    //m_container->serialImplementation.sendAck();

                    setSecuredNode(nodeID);
                    lock.lock();
                }
                //else
                //    m_container->serialImplementation.sendAck();
                //m_container->serialImplementation.sendNack();

                //s_nonce->Expire(); // do not allow using it again
            }
            else
            {
                _out.printDebug("NOT Authenticated!!!!");
                //m_container->serialImplementation.sendNack();
                //m_container->serialImplementation.sendAck();
            }

            // all nonces should be expired when a packet is received, even if it has an invalid MAC
            nonceGenerators[nodeID].ExpireAll();
            lock.unlock();
        }
        else
        {
            if (isEncryptedAlreadyReceived(nodeID, data))
            {
                _out.printDebug("Encrypted packet already received, sending ACK");
                //m_container->serialImplementation.sendAck();
            }
            else
            {
                _out.printDebug("Encrypted packet with invalid nonce (1)");
                //m_container->serialImplementation.sendNack();
                //m_container->serialImplementation.sendAck();
            }
        }
    }
    else
    {
        ZWAVECommands::SecurityMessageEncapsulationNonceGet cmd;
        if (cmd.Decode(data, pos))
            receivedS0 = true;
        else
        {
            _out.printDebug("Couldn't decode security packet!");
            return out;
        }


        std::unique_lock<std::mutex> lock(nonceGenMutex);
        Nonce *s_nonce = nonceGenerators[nodeID].GetNonce(cmd.ReceiverNonceId);

        if (s_nonce && !s_nonce->Expired())
        {
            if (cmd.Authenticate(nodeID, 1, m_container->psk, s_nonce->nonce))
            {
                _out.printDebug("Authenticated!!!!");

                if (cmd.Decrypt(m_container->psk, s_nonce->nonce))
                {
                    lock.unlock();
                    setLastEncryptedPacketReceived(nodeID, data);

                    if (cmd.Sequenced())
                    {
                        sequenced = true;
                        sequenceId = cmd.SequenceCounter();

                        if (cmd.SecondFrame())
                        {
                            firstInSequence = false;
                            _out.printInfo("Received sequenced security packet, second frame, sequence number: " + std::to_string(int(sequenceId)));
                        }
                        else
                        {
                            {
                                // a new sequence begins, remove whatever is still left (if) in the sequenced packets map
                                std::lock_guard<std::mutex> lockSeq(_sequencedSecurityMutex);
                                sequencedPackets[nodeID].clear();
                            }
                            firstInSequence = true;
                            _out.printInfo("Received sequenced security packet, first frame, sequence number: " + std::to_string(int(sequenceId)));
                        }
                    }

                    out = cmd.Payload;

                    decrypted = true;

                    //m_container->serialImplementation.sendAck();

                    setSecuredNode(nodeID);
                    lock.lock();
                }
                //else
                //  m_container->serialImplementation.sendAck();
                //m_container->serialImplementation.sendNack();

                //s_nonce->Expire(); // do not allow using it again
            }
            else
            {
                _out.printDebug("NOT Authenticated!!!!");
                //m_container->serialImplementation.sendNack();
                //m_container->serialImplementation.sendAck();
            }

            // all nonces should be expired when a packet is received, even if it has an invalid MAC
            nonceGenerators[nodeID].ExpireAll();
            lock.unlock();
        }
        else
        {
            if (isEncryptedAlreadyReceived(nodeID, data))
            {
                _out.printDebug("Encrypted packet already received");
                //m_container->serialImplementation.sendAck();
            }
            else
            {
                _out.printDebug("Encrypted packet with invalid nonce (2)");
                //m_container->serialImplementation.sendNack();
                //m_container->serialImplementation.sendAck();
            }
        }

        //const uint8_t callbackId = callbackReply ? callbackReply : getNextCallbackId();
        sendNonce(nodeID, callbackReply/*callbackId*/);
    }

    if (receivedS0)
    {
        std::unique_lock<std::mutex> lock(m_container->_servicesMutex);
        m_container->services[nodeID].isSecured = true;

        if (decrypted)
            _out.printInfo("Decoded packet: " + BaseLib::HelperFunctions::getHexString(out));
    }

    return out;
}


template<class Serial> bool SerialSecurity0<Serial>::HandleSequencedSecurityEncap(uint8_t nodeID, std::vector<uint8_t>& data, bool sequenced, bool firstInSequence, uint8_t sequenceId)
{
    if (!sequenced)
        return false;

    std::lock_guard<std::mutex> lock(_sequencedSecurityMutex);

    if (firstInSequence)
    {
        _out.printInfo("Saving the first frame in the sequence for later");
        // put 'data' in the map
        sequencedPackets[nodeID][sequenceId].swap(data);
        data.clear(); // ensure it's zero (might have something old in the map for this sequence id)
    }
    else
    {
        auto it = sequencedPackets[nodeID].find(sequenceId); // find the first in sequence
        if (it != sequencedPackets[nodeID].end()) // if found (hopefully)
        {
            it->second.insert(it->second.end(), data.begin(), data.end()); // append the second frame
            data.swap(it->second); // swap it in 'data'
            sequencedPackets[nodeID].erase(it); // remove the first frame from the map
        }
        else
        {
            _out.printDebug("Did not find the first packet in the sequence for the second one, quite odd");
            data.clear(); // cannot do anything with an incomplete packet
        }
    }

    return true;
}

template<class Serial> void SerialSecurity0<Serial>::_sendNonce(uint8_t nodeId, uint8_t callbackid, bool response)
{
    //++m_container->detachedThreads;

    ZWAVECommands::SecurityNonceReport nonceReport;

    {
        std::lock_guard<std::mutex> lock(nonceGenMutex);
        Nonce &theNonce = nonceGenerators[nodeId].GenerateNonce();
        nonceReport.nonce = theNonce.nonce;
    }

    std::vector<uint8_t> responseData(19);

    responseData[0] = (uint8_t)ZWaveResponseCodes::SOF;
    responseData[1] = 17; // length of frame
    responseData[2] = (response ? uint8_t(ZWaveDirection::ANS) : uint8_t(ZWaveDirection::REQ)); // response
    responseData[3] = (uint8_t)ZWaveFunctionIds::ZW_SEND_DATA; // func send data
    responseData[4] = nodeId; // node id
    responseData[5] = 10; // payload length

    std::vector<uint8_t> cmd = nonceReport.GetEncoded();
    std::copy(cmd.begin(), cmd.end(), responseData.begin() + 6);


    responseData[16] = uint8_t(ZWaveTransmitOptions::TransmitACK) | uint8_t(ZWaveTransmitOptions::TransmitAutoRoute) | uint8_t(ZWaveTransmitOptions::TransmitExplore);
    responseData[17] = callbackid;

    m_container->addCrc8(responseData);

    m_container->rawSend(responseData);

    //--m_container->detachedThreads;
}

template<class Serial> void SerialSecurity0<Serial>::sendNonce(uint8_t nodeId, uint8_t callbackid, bool response)
{
    auto curPack = m_container->curSendingPacket;
    if (curPack && curPack->expectsResponse)
        m_container->waitingThread.RestartWaitThread(nodeId, 3);

    //std::thread(&SerialSecurity0<Serial>::_sendNonce, this, nodeId, callbackid, response).detach();
    _sendNonce(nodeId, callbackid, response);
}


template<class Serial> void SerialSecurity0<Serial>::RequestNonce(uint8_t nodeId, std::unique_lock<std::mutex> &lock/*, bool wakeup*/)
{
    // send a 'get nonce'
    _out.printInfo("Nonce needed for encryption. Requesting nonce...");

    ZWAVECommands::SecurityNonceGet nonceGet;

    PZWavePacket packet = std::make_shared<ZWavePacket>(nonceGet.GetEncoded());
    packet->setDestinationAddress(nodeId);
    packet->expectsResponse = true;
    packet->setPacketNumber(0);

    lock.lock();
    m_container->curSendingPacket = packet;
    lock.unlock();

    m_container->sendCmdPacket(nodeId, m_container->getNextCallbackId(), packet->payload());
    //std::vector<uint8_t> response;
    //sendCmdPacketWaitResponse(nodeId, getNextCallbackId(), *(packet->payload()), nonceGet.GetClass(), 0x80, response);
}


template<class Serial> std::vector<uint8_t> SerialSecurity0<Serial>::SecureEncapsulate(uint8_t nodeId, const Nonce& nodeNonce, PZWavePacket myPacket)
{
    // use the nonce to encrypt the packet and send it
    // for now pack it into simple 'security message encapsulation', but 'security message encapsulation nonce get' should be used if more than one such encrypted cmd is in the queue

    const bool overflow = myPacket->OverflowsSecureEncapsulation();

    Nonce serverNonce;
    serverNonce.GenerateNonce();
    /*
    {
        std::lock_guard<std::mutex> lock(nonceGenMutex);
        serverNonce = nonceGenerators[nodeId].GenerateNonce();
    }
    */

    std::vector<uint8_t> encodedPacket;


    if (m_container->queues.GetSecurePacketsCount(nodeId) > 1 || overflow)
    {
        _out.printInfo("Have nonce, encrypting packet with nonce get...");

        ZWAVECommands::SecurityMessageEncapsulationNonceGet encCmd;

        if (overflow)
        {
            _out.printInfo("Bigger than 26 bytes, will require two security frames to transmit");

            if (myPacket->secondSecureFrame)
            {
                encCmd.Payload.resize(1 + myPacket->payload().size() - MAX_SECENCAP_LEN);

                encCmd.Payload[0] = myPacket->secSeqNo | 0x30; // sequenced, second frame

                std::copy(myPacket->payload().begin() + MAX_SECENCAP_LEN, myPacket->payload().end(), encCmd.Payload.begin() + 1);
            }
            else
            {
                encCmd.Payload.resize(1 + MAX_SECENCAP_LEN);

                myPacket->secSeqNo = m_container->getNextSequenceNumber();
                encCmd.Payload[0] = myPacket->secSeqNo | 0x10; // sequenced, first frame

                std::copy(myPacket->payload().begin(), myPacket->payload().begin() + MAX_SECENCAP_LEN, encCmd.Payload.begin() + 1);
            }
        }
        else
        {
            encCmd.Payload.resize(1 + myPacket->payload().size());
            myPacket->secSeqNo = 0;
            encCmd.Payload[0] = 0; //m_container->getNextSequenceNumber();

            std::copy(myPacket->payload().begin(), myPacket->payload().end(), encCmd.Payload.begin() + 1);
        }

        std::copy(serverNonce.nonce.begin(), serverNonce.nonce.end(), encCmd.InitializationVector.begin());

        encCmd.Encrypt(m_container->psk, nodeNonce.nonce);
        encCmd.AddAuthentication(1, nodeId, m_container->psk, nodeNonce.nonce);

        encodedPacket = encCmd.GetEncoded();
    }
    else
    {
        _out.printInfo("Have nonce, encrypting packet with simple security encapsulation...");

        ZWAVECommands::SecurityMessageEncapsulation encCmd;

        encCmd.Payload.resize(1 + myPacket->payload().size());
        myPacket->secSeqNo = 0;
        encCmd.Payload[0] = 0; //m_container->getNextSequenceNumber();

        std::copy(myPacket->payload().begin(), myPacket->payload().end(), encCmd.Payload.begin() + 1);

        std::copy(serverNonce.nonce.begin(), serverNonce.nonce.end(), encCmd.InitializationVector.begin());

        encCmd.Encrypt(m_container->psk, nodeNonce.nonce);
        encCmd.AddAuthentication(1, nodeId, m_container->psk, nodeNonce.nonce);

        encodedPacket = encCmd.GetEncoded();
    }

    return encodedPacket;
}


template<class Serial> bool SerialSecurity0<Serial>::SendSecurePacket(uint8_t nodeId, PZWavePacket myPacket, std::unique_lock<std::mutex>& lock/*, bool wakeup*/)
{
    // will encode if there is a nonce, or else, ask for a new nonce
    // first, check the nonce
    Nonce nodeNonce;
    {
        std::lock_guard<std::mutex> nonceLock(noncesMutex);
        if (!nonces[nodeId].Expired())
        {
            // copy it then expire it
            nodeNonce = nonces[nodeId];
            nonces[nodeId].Expire();
        }
    }

    if (nodeNonce.Expired())
        RequestNonce(nodeId, lock/*, wakeup*/);
    else
    {
        std::vector<uint8_t> encodedPacket = SecureEncapsulate(nodeId, nodeNonce, myPacket);

        if (!encodedPacket.empty())
        {
            // if it's a 'nonce get' type don't use a callback id, the nonce should be the used as a 'callback'
            const uint8_t callbackReply = myPacket->callbackReply;
            m_container->sendCmdPacket(nodeId, callbackReply ? callbackReply : m_container->getNextCallbackId(), encodedPacket);

            return true;
        }
    }

    return false;
}

template<class Serial> bool SerialSecurity0<Serial>::IsSecurePacket(const PZWavePacket packet)
{
    if (!packet)
        return false;

    uint8_t cls = packet->commandClass();
    uint8_t cmd = packet->commandCode();

    const uint8_t nodeId = (uint8_t)packet->destinationAddress();

    if (ZWAVEXml::ZWAVECmdClasses::IsSecurityClassesGet(cls, cmd))
    {
        //_out.printDebug("Security classes get, " + std::string(service.isSecured ? "secured" : "not secured") + ", class is " + std::string(supports ? "supported" : "not supported") + " securely, it is" + std::string(nonSecureSupport ? " " : " not ") + "supported unsecurely");
        return true;
    }

    if (packet->endPoint) // it will be packed into a multichannel cmd encap
    {
        cls = 0x60;
        cmd = 0x0D;
    }

    if (ZWAVEXml::ZWAVECmdClasses::ShouldNotBeSentEncrypted(cls, cmd))
        return false;
    else if (ZWAVEXml::ZWAVECmdClasses::ShouldBeSentOnlyEncrypted(cls, cmd))
        return true;


    std::lock_guard<std::mutex> lock(m_container->_servicesMutex);

    if (m_container->services.find(nodeId) == m_container->services.end())
        return false;

    ZWAVEService& service = m_container->services[nodeId];

    // if the packet is 'wake up no more info' and it's supported non securely, do not complicate things by all that security things, just send it
    // do the same if it's not supported securely, but it's not reported as being supported non securely
    const ZWAVECommands::WakeUpNoMoreInformation noMore;
    if (noMore.GetClass() == cls && noMore.GetCmd() == cmd && (service.SupportsCommandClassNonSecure(cls) || !service.SupportsCommandClassSecure(cls)))
        return false;

    return service.isSecured;
}


template<class Serial> void SerialSecurity0<Serial>::SecurityRequestFailed(uint8_t nodeId, bool wakeupDevice, uint8_t epid)
{
    bool supportsWakeup = false;
    bool supportsAssoc = false;
    bool supportsMulti = false;
    bool supportsMultiAssoc = false;
    bool isServiceValid = false;
    {
        std::lock_guard<std::mutex> lock(m_container->_servicesMutex);
        if (m_container->services.find(nodeId) != m_container->services.end())
        {
            ZWAVEService& service = m_container->services[nodeId];
            supportsWakeup = service.SupportsWakeupClass();
            supportsAssoc = service.SupportsAssociation();
            supportsMulti = service.SupportsMulti();
            supportsMultiAssoc = service.SupportsMultiAssociation();
            isServiceValid = service.IsValid();
            service.isSecured = false;
            service.attemptedAskingForSecurity = true;
            service.tryIncludeSecurely = false;
            service.RemoveSecurityClassFromNonSecure();
        }
    }

    if (isServiceValid)
    {
        if (0 == epid)
            m_container->HighLevel.SendConfigPackets(false, false, 0, nodeId, wakeupDevice, supportsWakeup, supportsAssoc, supportsMulti, supportsMultiAssoc, false, 0);
        else
            m_container->HighLevel.SendConfigPackets(false, false, 0, nodeId, wakeupDevice, false, supportsAssoc, false, supportsMultiAssoc, false, epid);

        if (GD::family)
        {
            std::lock_guard<std::mutex> lock(m_container->_servicesMutex);
            if (m_container->services.find(nodeId) != m_container->services.end())
            {
                _out.printDebug("Updating peer from security commands get failure...");
                ZWAVEService& service = m_container->services[nodeId];
                GD::family->updatePeer(&service, m_container->getID());
            }
        }
    }
}


template<class Serial> bool SerialSecurity0<Serial>::SecurityKeySet(uint8_t nodeId, bool isWakeup, bool isController)
{
    try
    {
        if (nodeId <= 1)
            return false;

        _out.printDebug("Security Key Set: Trying to set network key for node: 0x" + BaseLib::HelperFunctions::getHexString(nodeId));

        std::vector<uint8_t> response;

        // now deal with security
        ZWAVECommands::SecuritySchemeGet schemeGet;
        std::vector<uint8_t> packet = schemeGet.GetEncoded();
        m_container->sendCmdPacketWaitResponse(nodeId, m_container->getNextCallbackId(), packet, schemeGet.GetClass(), 0x05 /* security scheme report */, response, 10); // options to not route and discover

        if (Serial::CmdFunction(response))
        {
            Serial::RemoveCrcAndCallback(response);

            int pos = Serial::CommandIndex(response);
            ZWAVECommands::SecuritySchemeReport schemeReport;

            if (schemeReport.Decode(response, pos) && 0 == schemeReport.schemes)
            {
                _out.printInfo("Security Key Set: Security scheme is supported, getting nonce");

                // since security is supported, use a bigger timeout interval from now on

                ZWAVECommands::SecurityNonceGet nonceGet;
                // the response is handled elsewhere
                packet = nonceGet.GetEncoded();
                m_container->sendCmdPacketWaitResponse(nodeId, m_container->getNextCallbackId(), packet, nonceGet.GetClass(), 0x80, response, 10);

                // from now on, encrypted style
                // key set / key verify

                Nonce nodeNonce;
                {
                    std::lock_guard<std::mutex> nonceLock(noncesMutex);
                    if (!nonces[nodeId].Expired())
                    {
                        // copy it then expire it
                        nodeNonce = nonces[nodeId];
                        nonces[nodeId].Expire();
                    }
                }

                if (!nodeNonce.Expired()) // just in case
                {
                    _out.printInfo("Security Key Set: Have nonce, trying to send encrypted network key");

                    Nonce serverNonce;
                    serverNonce.GenerateNonce();
                    /*
                    {
                        std::lock_guard<std::mutex> lock(nonceGenMutex);
                        serverNonce = nonceGenerators[nodeId].GenerateNonce();
                    }
                    */

                    ZWAVECommands::NetworkKeySet keySetCmd;
                    keySetCmd.key = m_container->psk;
                    packet = keySetCmd.GetEncoded();

                    ZWAVECommands::SecurityMessageEncapsulation encCmd;

                    std::vector<uint8_t> tmpPsk = { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 };

                    encCmd.Payload.resize(1 + packet.size());
                    encCmd.Payload[0] = 0;
                    std::copy(packet.begin(), packet.end(), encCmd.Payload.begin() + 1);
                    std::copy(serverNonce.nonce.begin(), serverNonce.nonce.end(), encCmd.InitializationVector.begin());
                    encCmd.Encrypt(tmpPsk, nodeNonce.nonce);
                    encCmd.AddAuthentication(1, nodeId, tmpPsk, nodeNonce.nonce);
                    packet = encCmd.GetEncoded();

                    m_container->sendCmdPacketWaitResponse(nodeId, m_container->getNextCallbackId(), packet, encCmd.GetClass(), 0x81, response, 10);

                    // now verity if encoded properly
                    if (Serial::CmdFunction(response))
                    {
                        _out.printDebug("Security Key Set: Got reply, checking...");

                        Serial::RemoveCrcAndCallback(response);

                        pos = Serial::CommandIndex(response);

                        // payload size should be 3, apparently in some cases the size could be bigger, the packet seems to have some more bytes appended to it (2 in the noticed issue that it's attempted to be solved here)
                        const size_t needed_size = static_cast<size_t>(pos) + 22;
                        if (needed_size < response.size()) // 22 is from IV len + MAC len = 16, 2 for cls & cmd codes, 1 for nonce ID, 3 for payload which contains one byte for sequence and two bytes for encapsulated class and command
                        {
                            response.resize(needed_size);
                            _out.printDebug("Security Key Set: The reply packet is bigger than expected, resized");
                        }

                        if (encCmd.Decode(response, pos))
                        {
                            // now decrypt
                            _out.printDebug("Security Key Set: It's a security encapsulation, trying to authenticate and decrypt");

                            std::unique_lock<std::mutex> lock(nonceGenMutex);
                            Nonce *s_nonce = nonceGenerators[nodeId].GetNonce(encCmd.ReceiverNonceId);

                            if (s_nonce && !s_nonce->Expired()) // should not happen
                            {
                                if (encCmd.Authenticate(nodeId, 1, m_container->psk, s_nonce->nonce))
                                {
                                    _out.printDebug("Security Key Set: Key Verify Authenticated!!!!");

                                    if (encCmd.Decrypt(m_container->psk, s_nonce->nonce))
                                    {
                                        lock.unlock();
                                        if (encCmd.Sequenced())
                                        {
                                            _out.printError("Received sequenced key verify security packet, cannot handle correctly");
                                            m_container->serialImplementation.sendNack();

                                            return false;
                                        }

                                        _out.printDebug("Security Key Set: Decrypted!!!!");
                                        // the first byte of the payload contains info about sequencing, that's why it's skipped
                                        response.resize(encCmd.Payload.size() > 0 ? encCmd.Payload.size() - 1 : 0);
                                        if (encCmd.Payload.size() > 1)
                                            std::copy(encCmd.Payload.begin() + 1, encCmd.Payload.end(), response.begin());

                                        // verify
                                        ZWAVECommands::NetworkKeyVerify keyVerify;
                                        if (keyVerify.Decode(response))
                                        {
                                            _out.printDebug("Security Key Set: Network Key verified!");
                                            {
                                                std::lock_guard<std::mutex> lockServ(m_container->_servicesMutex);
                                                ZWAVEService& service = m_container->services[nodeId];
                                                service.isSecured = true;
                                            }

                                            //m_container->serialImplementation.sendAck();

                                            if (isController)
                                            {
                                                ZWAVECommands::SecuritySchemeInherit inhCmd;
                                                packet = inhCmd.GetEncoded();
                                                PZWavePacket pack = std::make_shared<ZWavePacket>(packet);
                                                pack->setDestinationAddress(nodeId);
                                                pack->expectsResponse = true;
                                                m_container->enqueuePacket(pack, isWakeup, false);
                                            }

                                            if (GD::family)
                                            {
                                                std::shared_ptr<ZWaveCentral> central = std::dynamic_pointer_cast<ZWaveCentral>(GD::family->getCentral());
                                                if (central)
                                                    central->AddPairingMessage("l10n.zwave.pairing.securityKeySet");
                                            }

                                            return true;
                                        }
                                        else
                                            _out.printDebug("Security Key Set: Odd, the packet was authenticated and decrypted correctly, but the response was not key verify");

                                        lock.lock();
                                    }
                                    else
                                        _out.printDebug("Security Key Set: Key Verify NOT Decrypted!!!!");

                                    //s_nonce->Expire();
                                }
                                else
                                    _out.printDebug("Security Key Set: Key Verify NOT Authenticated!!!!");

                                // all nonces should be expired when receiving a packet, even with an invalid MAC
                                nonceGenerators[nodeId].ExpireAll();
                                lock.unlock();
                            }
                            else
                            {
                                if (!s_nonce)
                                    _out.printDebug("Security Key Set: Key Verify Encrypted packet with invalid nonce");
                                else
                                    _out.printDebug("Security Key Set: Key Verify Encrypted packet with a nonce with timeout");
                            }

                            //m_container->serialImplementation.sendNack();
                            //m_container->serialImplementation.sendAck();
                        }
                        else
                            _out.printDebug("Security Key Set: Expected key verify security encapsulated response, couldn't decode");
                    }
                    else
                        _out.printDebug("Security Key Set: Unexpected response for key verify");
                }
                else
                    _out.printDebug("Security Key Set: No valid nonce for key verify");
            }
            else
                _out.printInfo("Security Key Set: Security scheme not supported");
        }
        else
            _out.printDebug("Security Key Set: Unexpected response for security scheme");

        if (GD::family)
        {
            std::shared_ptr<ZWaveCentral> central = std::dynamic_pointer_cast<ZWaveCentral>(GD::family->getCentral());
            if (central)
                central->AddPairingMessage("l10n.zwave.pairing.securityKeyNotSet");
        }
    }
    catch(const std::exception& ex)
    {
        _out.printEx(__FILE__, __LINE__, __PRETTY_FUNCTION__, ex.what());
    }

    return false;
}

}
