/* Copyright 2013-2019 Homegear GmbH */

#include "SerialSecurity2.h"

#include "../GD.h"
#include "../zwave/Cmd.h"

#include "Serial.h"

#define SERIAL_SECURITY2_IMPL

namespace ZWave
{

template<class Serial> SerialSecurity2<Serial>::SerialSecurity2(Serial *container)
    : m_container(container)
{
    std::random_device r;
    std::seed_seq seed{r(), r(), r(), r(), r(), r(), r(), r()};
    auto rndgen = std::bind(std::uniform_int_distribution<>(0, 255), std::mt19937(seed));

    std::array<uint8_t, 32> seedarr;
    std::generate_n(seedarr.begin(), 32, rndgen);

    prng.ReInit(seedarr);

    std::mt19937 gen(r());
    std::uniform_int_distribution<uint8_t> dist(0, 0xff);

    seqNum = dist(gen);
}

template<class Serial> void SerialSecurity2<Serial>::ResetPasswords()
{
    if (m_container->psk.empty())
        return;

    std::vector<std::vector<uint8_t>> keys(4);

    // for now, in the future use different keys!
    keys[0] = pskS0Legacy = m_container->psk;
    keys[1] = pskS21 = m_container->pskS21;
    keys[2] = pskS22 = m_container->pskS22;
    keys[3] = pskS23 = m_container->pskS23;

    bool hasDuplicates = false;
    for (int i = 0; i < 3; ++i)
        for (int j = i + 1; j < 4; ++j)
            if (keys[i] == keys[j])
            {
                hasDuplicates = true;
                break;
            }

    // make them different
    // this fixed a very strange behavior of the test device, so ENSURE THEY ARE DIFFERENT!
    // very, very important!!!!

    if (hasDuplicates)
    {
        //pskS0Legacy.back() = 0x7; // don't!!!
        pskS21.back() = 0x03;
        pskS22.back() = 0x04;
        pskS23.back() = 0x09;

        _out.printDebug("The keys for S2 should be different, they were changed to ensure that");
    }

    S0LegacyNetworkKey.Reset(pskS0Legacy);
    S21NetworkKey.Reset(pskS21);
    S22NetworkKey.Reset(pskS22);
    S23NetworkKey.Reset(pskS23);
}

//TODO: in certain stages it must be encrypted, see table 15 from documentation1!!!!
//only the 'temp key' is used for that
template<class Serial> bool SerialSecurity2<Serial>::CancelS2KEX(uint8_t nodeId, uint8_t type)
{
    ZWAVECommands::Security2KEXFail kexFail;
    kexFail.failType = type;
    auto packet = kexFail.GetEncoded();
    const bool res = m_container->sendCmdPacket(nodeId, m_container->getNextCallbackId(), packet);

    SetSecurityNotSet();

    return res;
}

template<class Serial> bool SerialSecurity2<Serial>::CancelS2KEXSecure(uint8_t nodeId, uint8_t type, ZWAVECommands::S2Nonces& nonces, const std::vector<uint8_t>& keyCCM)
{
    ZWAVECommands::Security2KEXFail kexFail;
    kexFail.failType = type;
    auto packet = kexFail.GetEncoded();

    ZWAVECommands::Security2Encapsulation securityEncap;

    securityEncap.seqNum = getNextSequenceNumber();
    securityEncap.nodeID = nodeId;
    securityEncap.homeID = m_container->_homeId;

    // Pack normally, no extension whatsoever, the nonce should be already agreed upon, of canceling won't work
    securityEncap.nonce = nonces.NextNonce();

    securityEncap.keyCCM = keyCCM;
    securityEncap.CCMCypherText = packet;

    std::vector<uint8_t> rawPacket = securityEncap.GetEncoded();

    SetSecurityNotSet();

    if (!rawPacket.empty())
    {
        m_container->sendCmdPacket(nodeId, m_container->getNextCallbackId(), rawPacket);

        return true;
    }

    return false;
}



template<class Serial> void SerialSecurity2<Serial>::SetSecurityNotSet()
{
    if (GD::family)
    {
        std::shared_ptr<ZWaveCentral> central = std::dynamic_pointer_cast<ZWaveCentral>(GD::family->getCentral());
        if (central)
            central->AddPairingMessage("l10n.zwave.pairing.securityKeyNotSet");
    }
}

template<class Serial> bool SerialSecurity2<Serial>::Decrypt(uint8_t nodeId, ZWAVECommands::Security2Encapsulation& securityEncap, ZWAVECommands::S2Nonces& nonces, const std::vector<uint8_t>& keyCCM)
{
    bool decrypted = false;

    //_out.printInfo("Security 2: Key: " + BaseLib::HelperFunctions::getHexString(keyCCM));
    //_out.printInfo("Security 2: Trying to decrypt: " + BaseLib::HelperFunctions::getHexString(securityEncap.encrypted));


    ZWAVECommands::AAD AADobj;
    AADobj.setValues(m_container->_homeId, nodeId, securityEncap);
    const std::vector<uint8_t> aad = AADobj.getAAD();
    //_out.printInfo("Security 2: AAD: " + BaseLib::HelperFunctions::getHexString(aad));

    // the documentation states that 'up to 5' should be tried before giving up, I see no problem in trying 5
    for (int i = 0; i < 5; ++i)
    {
        std::vector<uint8_t> nonce = nonces.NextNonce();
        //_out.printInfo("Security 2: Nonce: " + BaseLib::HelperFunctions::getHexString(nonce));

        ZWAVECommands::Security2Encapsulation secCopy = securityEncap;
        decrypted = secCopy.Decrypt(keyCCM, nonce, aad);

        if (decrypted)
        {
            securityEncap = secCopy;
            break;
        }
    }

    return decrypted;
}

template<class Serial> void SerialSecurity2<Serial>::AddNewSpanEntry(uint8_t nodeId)
{
    std::lock_guard<std::mutex> lock(SPANmutex);

    if (SPANEntries.find(nodeId) != SPANEntries.end())
    {
        SPANEntries[nodeId]->nonceType = ZWAVECommands::SPANEntry::Free;

        return;
    }

    SPANEntries[nodeId] = std::make_shared<ZWAVECommands::SPANEntry>();
}

template<class Serial> bool SerialSecurity2<Serial>::IsInvalidSpan(uint8_t nodeId)
{
    std::lock_guard<std::mutex> lock(SPANmutex);

    if (SPANEntries.find(nodeId) == SPANEntries.end())
        return true;

    return SPANEntries[nodeId]->nonceType == ZWAVECommands::SPANEntry::Free;
}


template<class Serial> bool SerialSecurity2<Serial>::IsSpanOk(uint8_t nodeId)
{
    std::lock_guard<std::mutex> lock(SPANmutex);

    if (SPANEntries.find(nodeId) == SPANEntries.end())
        return false;

    return SPANEntries[nodeId]->nonceType == ZWAVECommands::SPANEntry::SPAN;
}


template<class Serial> bool SerialSecurity2<Serial>::ValidSeqNo(uint8_t nodeId, uint8_t seqNo)
{
    std::lock_guard<std::mutex> lock(SPANmutex);

    if (SPANEntries.find(nodeId) == SPANEntries.end())
        return true;
    else if (SPANEntries[nodeId]->sequenceNo == seqNo)
        return false;

    return true;
}

template<class Serial> bool SerialSecurity2<Serial>::IsSecurePacket(const PZWavePacket packet)
{
    if (!packet)
        return false;

    uint8_t cls = packet->commandClass();
    uint8_t cmd = packet->commandCode();

    const uint8_t nodeId = (uint8_t)packet->destinationAddress();

    if (ZWAVEXml::ZWAVECmdClasses::IsSecurity2ClassesGet(cls, cmd))
    {
        //_out.printDebug("Security S2 classes get, " + std::string(service.isSecured2 ? "secured" : "not secured") + ", class is " + std::string(supports ? "supported" : "not supported") + " securely, it is" + std::string(nonSecureSupport ? " " : " not ") + "supported unsecurely");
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

    //if (cls == 0x72 && service.SupportsCommandClassNonSecure(cls))
    //    return false;

    return service.isSecured2; // should support all classes securely, except those explicitly to be used non S2 encapsulated in the documentation (like zwave+, or the obvious ones, like transport)
}


template<class Serial> std::vector<uint8_t> SerialSecurity2<Serial>::DecodeAndHandleSecureEncapsulateReceived(uint8_t nodeID, uint8_t callbackReply, uint8_t cls, uint8_t cmdcode, const std::vector<uint8_t>& data, int pos)
{
    std::vector<uint8_t> res;

    if (m_container->IsInNetworkAdminMode() && m_container->GetAdminNodeID() == nodeID)
        return res;

    ZWAVECommands::Security2Encapsulation securityEncap;

    if (securityEncap.Decode(data, pos))
    {
        //_out.printInfo("Security 2: received security S2 encapsulated packet");

        if (!ValidSeqNo(nodeID, securityEncap.seqNum))
        {
            //m_container->serialImplementation.sendAck();

            return res; // already received, bail out
        }

        bool decrypted = false;
        bool sendTheNonce = false;

        // first, check it: might have an extension!
        if (securityEncap.isExtension())
        {
            // TODO: check if it can have more than one extension attached
            if (1 == securityEncap.extensions.size()) // and just a single one
            {
                if (securityEncap.extensions[0].getType() == 0x1 && securityEncap.extensions[0].isCritical()) // and only this type, SPAN extension, containing sender's entropy input byte
                {
                    // is should have a SEI in it!!!!
                    _out.printInfo("Security 2: SEI: " + BaseLib::HelperFunctions::getHexString(securityEncap.extensions[0].extension));

                    // use it together with REI for nonces, the generator is initialized like this:
                    auto keyCCM = GetKeyCCM(nodeID);
                    auto PersonalizationString = GetPersonalizationString(nodeID);

                    // the SPAN should have a REI in it!!!!
                    std::lock_guard<std::mutex> lock(SPANmutex);
                    if (SPANEntries.find(nodeID) != SPANEntries.end() && SPANEntries[nodeID]->nonceType == ZWAVECommands::SPANEntry::ReceiverEI)
                    {
                        SPANEntries[nodeID]->nonces.Reset(securityEncap.extensions[0].extension /* sender entropy */, SPANEntries[nodeID]->REI /* receiver entropy */, PersonalizationString);
                        SPANEntries[nodeID]->REI.clear();
                        SPANEntries[nodeID]->nonceType = ZWAVECommands::SPANEntry::SPAN;

                        if (Decrypt(nodeID, securityEncap, SPANEntries[nodeID]->nonces, keyCCM))
                            decrypted = true;
                        //else sendTheNonce = true; // TODO: should I send a nonce even in this case? Maybe not, might end in an 'endless loop'
                    }
                    else
                        sendTheNonce = true; // we don't have a REI, want it
                    // if cannot decrypt, send nonce report with SOS and REI
                }
                else
                {
                    _out.printDebug("Security 2: Unknown extension type, ignoring packet");
                }
            }
            else
            {
                _out.printDebug("Security 2: Expected one extension, ignoring packet");
            }
        }
        else
        {
            auto keyCCM = GetKeyCCM(nodeID);

            // no extension, just decrypt it
            std::lock_guard<std::mutex> lock(SPANmutex);

            if (SPANEntries.find(nodeID) != SPANEntries.end() && SPANEntries[nodeID]->nonceType == ZWAVECommands::SPANEntry::SPAN && Decrypt(nodeID, securityEncap, SPANEntries[nodeID]->nonces, keyCCM))
                decrypted = true;
            else
                sendTheNonce = true;
        }


        if (decrypted)
        {
            {
                std::unique_lock<std::mutex> lock(m_container->_servicesMutex);

                m_container->services[nodeID].isSecured2 = true;
            }

            _out.printInfo("Decrypted: " + BaseLib::HelperFunctions::getHexString(securityEncap.CCMCypherText));

//#define TEST_TRANSPORT_RX
#ifdef TEST_TRANSPORT_RX
            static int testCounter = 0;
            if (securityEncap.CCMCypherText.size() > 12 && securityEncap.CCMCypherText[0] != 0x9F && ++testCounter == 1)
            {
                decrypted = false;
                sendTheNonce = true;
                _out.printInfo("Security 2: Trying to force a transport session RX, pretending to fail decryption!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!");
            }
            else
#endif

                return securityEncap.CCMCypherText;
        }

        if (sendTheNonce)
        {
            _out.printInfo("Security 2: Could not decrypt the packet, trying to send the nonce");

            //m_container->serialImplementation.sendAck();

            // if it cannot be decrypt, generate a new REI and send it with a nonce report
            std::vector<uint8_t> REI;
            {
                std::lock_guard<std::mutex> lock(PRNGmutex);
                REI = prng.getRandom();
            }

            AddNewSpanEntry(nodeID);

            {
                std::lock_guard<std::mutex> lock(SPANmutex);
                SPANEntries[nodeID]->sequenceNo = securityEncap.seqNum;
                REI = SPANEntries[nodeID]->REI = REI;
                SPANEntries[nodeID]->REIfromOther = false;
                SPANEntries[nodeID]->nonceType = ZWAVECommands::SPANEntry::ReceiverEI; // if this type is set, we have the REI, next time we receive a packet, it should have a SEI attached
            }

            _out.printInfo("Sending nonce to node: 0x" + BaseLib::HelperFunctions::getHexString(nodeID));
            const uint8_t callbackId = callbackReply ? callbackReply : m_container->getNextCallbackId();

            sendNonce(nodeID, callbackId, REI/*, false*/);

            res.clear();
            return res;
        }
    }

    //m_container->serialImplementation.sendAck();

    return res;
}

template<class Serial> void SerialSecurity2<Serial>::_sendNonce(uint8_t nodeId, uint8_t callbackid, const std::vector<uint8_t>& REI, bool response)
{
    //++m_container->detachedThreads;

    ZWAVECommands::Security2NonceReport nonceReport;

    nonceReport.setSPANoutofSync(true);

    std::copy(REI.begin(), REI.end(), nonceReport.ReceiversEntropyInput.begin());
    nonceReport.seqNum = getNextSequenceNumber();

    std::vector<uint8_t> responseData(29);

    responseData[0] = (uint8_t)ZWaveResponseCodes::SOF;
    responseData[1] = 27; // length of frame
    responseData[2] = (response ? uint8_t(ZWaveDirection::ANS) : uint8_t(ZWaveDirection::REQ)); // response
    responseData[3] = (uint8_t)ZWaveFunctionIds::ZW_SEND_DATA; // func send data
    responseData[4] = nodeId; // node id
    responseData[5] = 20; // payload length

    std::vector<uint8_t> cmd = nonceReport.GetEncoded();
    std::copy(cmd.begin(), cmd.end(), responseData.begin() + 6);

    responseData[26] = uint8_t(ZWaveTransmitOptions::TransmitACK) | uint8_t(ZWaveTransmitOptions::TransmitAutoRoute) | uint8_t(ZWaveTransmitOptions::TransmitExplore);
    responseData[27] = callbackid;

    m_container->addCrc8(responseData);

    m_container->rawSend(responseData);

    //--m_container->detachedThreads;
}

template<class Serial> void SerialSecurity2<Serial>::sendNonce(uint8_t nodeId, uint8_t callbackid, const std::vector<uint8_t>& REI, bool response)
{
    auto curPack = m_container->curSendingPacket;
    if (curPack && curPack->expectsResponse)
        m_container->waitingThread.RestartWaitThread(nodeId, 3);

    //std::thread(&SerialSecurity2<Serial>::_sendNonce, this, nodeId, callbackid, REI, response).detach();
    _sendNonce(nodeId, callbackid, REI, response);
}


template<class Serial> void SerialSecurity2<Serial>::RequestNonce(uint8_t nodeId, std::unique_lock<std::mutex> &lock/*, bool wakeup*/)
{
    // send a 'get nonce'
    _out.printInfo("Nonce needed for S2 encryption. Requesting nonce...");

    ZWAVECommands::Security2NonceGet nonceGet;
    nonceGet.seqNum = getNextSequenceNumber();

    PZWavePacket packet = std::make_shared<ZWavePacket>(nonceGet.GetEncoded());
    packet->setDestinationAddress(nodeId);
    packet->expectsResponse = true;
    packet->setPacketNumber(0);

    lock.lock();
    m_container->curSendingPacket = packet;
    lock.unlock();

    m_container->sendCmdPacket(nodeId, m_container->getNextCallbackId(), packet->payload());
}



template<class Serial> void SerialSecurity2<Serial>::HandleNonceGet(uint8_t nodeID, uint8_t callbackReply, uint8_t seqNo)
{
    if (m_container->IsInNetworkAdminMode() && m_container->GetAdminNodeID() == nodeID)
        return;

    // must check seqNo to avoid duplicates!

    // check seq no
    if (ValidSeqNo(nodeID, seqNo))
    {
        // then just make a REI and reply with a nonce report
        // but put the REI in the SPAN entry and invalidate nonce

        std::vector<uint8_t> REI;
        {
            std::lock_guard<std::mutex> lock(PRNGmutex);
            REI = prng.getRandom();
        }

        AddNewSpanEntry(nodeID);

        {
            std::lock_guard<std::mutex> lock(SPANmutex);
            SPANEntries[nodeID]->sequenceNo = seqNo;
            REI = SPANEntries[nodeID]->REI = REI;
            SPANEntries[nodeID]->REIfromOther = false;
            SPANEntries[nodeID]->nonceType = ZWAVECommands::SPANEntry::ReceiverEI; // if this type is set, we have the REI, next time we send a packet, send the SEI in an extension
        }

        _out.printInfo("Sending nonce to node as response to nonce get: 0x" + BaseLib::HelperFunctions::getHexString(nodeID));

        const uint8_t callbackId = callbackReply ? callbackReply : m_container->getNextCallbackId();

        sendNonce(nodeID, callbackId, REI);
    }
    else // it's invalid if it's duplicated
    {
        std::vector<uint8_t> REI;
        {
            std::lock_guard<std::mutex> lock(SPANmutex);
            // just send the already existing REI if it's in that state
            if (SPANEntries[nodeID]->nonceType == ZWAVECommands::SPANEntry::ReceiverEI)
                REI = SPANEntries[nodeID]->REI;
        }

        if (!REI.empty())
        {
            _out.printInfo("Sending nonce to node as response to nonce get: 0x" + BaseLib::HelperFunctions::getHexString(nodeID));

            const uint8_t callbackId = callbackReply ? callbackReply : m_container->getNextCallbackId();

            sendNonce(nodeID, callbackId, REI);
        }
    }
}




template<class Serial> bool SerialSecurity2<Serial>::HandleSecurityReport(uint32_t addr, uint8_t epid, std::vector<uint8_t>& data, int offset)
{
    if (m_container->IsInNetworkAdminMode() && m_container->GetAdminNodeID() == addr)
        return false;

    ZWAVECommands::Security2NonceReport nonceReport;
    ZWAVECommands::Security2CommandsSupportedReport secure2ClassesReport;

    const uint8_t cls = data[offset];
    const uint8_t cmd = data[offset + 1];

    if (cls == nonceReport.GetClass() && cmd == nonceReport.GetCmd())
    {
        if (nonceReport.Decode(data, offset))
        {
            /*
            {
                std::unique_lock<std::mutex> lock(m_container->_servicesMutex);
                m_container->services[addr].isSecured2 = true;
            }
            */

            // Nonce report can come in two cases:
            // either a 'nonce get' was explicitly sent (because we want to send something)
            // or the other end couldn't decode something we sent

            // check seq no
            if (!nonceReport.isSPANoutofSync())
                return false; // might be a MPAN out of sync, we don't support multicasts, so bail out
            else if (!ValidSeqNo(addr, nonceReport.seqNum))
                return false;

            // valid nonce report, refresh SPAN, set REI

            _out.printInfo("Received S2 nonce report for node: 0x" + BaseLib::HelperFunctions::getHexString(addr));

            AddNewSpanEntry(addr);

            bool requeryCommandClasses = false;
            if (0 == epid)
            {
                std::lock_guard<std::mutex> lock(SPANmutex);
                SPANEntries[addr]->sequenceNo = nonceReport.seqNum;
                SPANEntries[addr]->REI.resize(16);
                std::copy(nonceReport.ReceiversEntropyInput.begin(), nonceReport.ReceiversEntropyInput.end(), SPANEntries[addr]->REI.begin());
                SPANEntries[addr]->nonceType = ZWAVECommands::SPANEntry::ReceiverEI; // if this type is set, we have the REI, next time we send a packet, send the SEI in an extension
                SPANEntries[addr]->REIfromOther = true;

                // check to see if it's during a security classes query
                if (SPANEntries[addr]->queryingSecurity)
                    requeryCommandClasses = true;
            }

            const bool isWakeup = IsWakeupDevice(addr);

            if (requeryCommandClasses)
            {
                std::unique_lock<std::mutex> lock(m_container->_servicesMutex);

                if (m_container->services.find(addr) != m_container->services.end())
                {
                    ZWAVEService& service = m_container->services[addr];
                    if (service.security2Level > 0)
                        --service.security2Level;
                    //else requeryCommandClasses = false;

                    int secLevel = service.security2Level;
                    _out.printInfo("Will requery S2 command classes for node: 0x" + BaseLib::HelperFunctions::getHexString(addr) + " and security level " + std::to_string(secLevel));
                }
            }

            m_container->curSendingPacket.reset(); // no need to wait for it, needs to be resent and encrypted with the new nonce
            m_container->waitingThread.NotifyCmdFinished();
            m_container->tryToSend(addr, isWakeup);

            return true;
        }
        else
            _out.printDebug("Couldn't decode S2 nonce report...");

        return false;
    }
    else if (cls == secure2ClassesReport.GetClass() && cmd == secure2ClassesReport.GetCmd())
    {
        if (secure2ClassesReport.Decode(data, offset))
        {
            {
                std::unique_lock<std::mutex> lock(m_container->_servicesMutex);
                m_container->services[addr].isSecured2 = true;
            }

            _out.printDebug("Handling security S2 classes supported report...");

            uint16_t fakeAddr = m_container->GetFakeAddress(addr, epid);

            if (0 == epid)
            {
                std::lock_guard<std::mutex> lock(SPANmutex);

                SPANEntries[addr]->queryingSecurity = false;
            }

            // get info and put it into the service
            std::unique_lock<std::mutex> lock(m_container->_servicesMutex);

            if (m_container->services.find(fakeAddr) != m_container->services.end())
            {
                ZWAVEService& service = m_container->services[fakeAddr];

                service.isSecured2 = true;

                //NOTE: "A node receiving this command on any other Security Class than its highest granted Security Class MUST respond with the Security 2 Commands Supported Report Command containing no command classes"
                // so receiving an empty list might mean we're at the wrong security level?
                if ((service.secureClasses != secure2ClassesReport.commands && !secure2ClassesReport.commands.empty()) || (secure2ClassesReport.commands.empty() && service.secureClasses.empty()))
                {
                    service.secureClasses = secure2ClassesReport.commands;
                    if (service.secureClasses.empty())
                    {
                        _out.printDebug("Empty list of S2 security classes reported, setting a default");

                        // don't leave this empty, it might create issues with checks
                        // the node must support all 'unsecure' classes as secure, so just copy them
                        for (unsigned int i = 2; i < service.info.size(); ++i)
                        {
                            const uint8_t clscode = service.info[i];
                            if (0xEF == clscode)
                                break;
                            else if (ZWAVEXml::ZWAVECmdClasses::IsTransportClass(clscode) || 0x5E == clscode /* zwave+ should also work unencryted */ || 0x56 == clscode || ZWAVEXml::ZWAVECmdClasses::IsSecurity2Class(clscode) || ZWAVEXml::ZWAVECmdClasses::IsSecurityClass(clscode))
                                continue;

                            service.secureClasses.push_back(clscode);
                        }
                    }

                    service.secureVersions.resize(0);
                    service.secureVersionsRetrieved.resize(0);

                    const bool isWakeup = service.IsWakeupDevice();
                    const bool supportsWakeup = service.SupportsWakeupClass();
                    const bool supportsAssociation = service.SupportsAssociation();
                    const bool supportsMulti = service.SupportsMulti();
                    const bool supportsMultiAssociation = service.SupportsMultiAssociation();

                    _out.printInfo("Supported security S2 classes: " + BaseLib::HelperFunctions::getHexString(service.secureClasses));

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

    return false;
}

template<class Serial> std::vector<uint8_t> SerialSecurity2<Serial>::GetPersonalizationString(uint8_t nodeId)
{
    std::lock_guard<std::mutex> lock(m_container->_servicesMutex);

    if (m_container->services.find(nodeId) == m_container->services.end())
        return S23NetworkKey.PersonalizationString; // just return something, might not work but if the service is missing it does not matter

    ZWAVEService& service = m_container->services[nodeId];

    switch(service.security2Level)
    {
    case 0:
        return S0LegacyNetworkKey.PersonalizationString; // I'm not sure I should even have this here, it actually works in S0 mode after key exchange
    case 1:
        return S21NetworkKey.PersonalizationString;
    case 2:
        return S22NetworkKey.PersonalizationString;
    case 3:
    default:
        return S23NetworkKey.PersonalizationString;
    }

    return S23NetworkKey.PersonalizationString;
}

template<class Serial> std::vector<uint8_t> SerialSecurity2<Serial>::GetKeyCCM(uint8_t nodeId)
{
    std::lock_guard<std::mutex> lock(m_container->_servicesMutex);

    if (m_container->services.find(nodeId) == m_container->services.end())
        return S23NetworkKey.KeyCCM; // just return something, might not work but if the service is missing it does not matter

    ZWAVEService& service = m_container->services[nodeId];

    switch(service.security2Level)
    {
    case 0:
        return S0LegacyNetworkKey.KeyCCM; // I'm not sure I should even have this here, it actually works in S0 mode after key exchange
    case 1:
        return S21NetworkKey.KeyCCM;
    case 2:
        return S22NetworkKey.KeyCCM;
    case 3:
    default:
        return S23NetworkKey.KeyCCM;
    }

    return S23NetworkKey.KeyCCM;
}



template<class Serial> bool SerialSecurity2<Serial>::SendSecurePacket(uint8_t nodeId, PZWavePacket myPacket, std::unique_lock<std::mutex>& lock/*, bool wakeup*/)
{
    if (!myPacket)
        return false;

    _out.printInfo("Trying to send secure S2 packet to node: " + BaseLib::HelperFunctions::getHexString(nodeId));

    // the nonce might be:
    // 1. Invalid. In that case, first request nonce and return false from here
    if (IsInvalidSpan(nodeId))
    {
        RequestNonce(nodeId, lock/*, wakeup*/);
        return false;
    }
    else if (!IsSpanOk(nodeId))
    {
        bool needsNonce = false;

        {
            // REI needs to be from the other side for sending!
            std::unique_lock<std::mutex> spanlock(SPANmutex);
            if (SPANEntries.find(nodeId) != SPANEntries.end() && SPANEntries[nodeId]->nonceType == ZWAVECommands::SPANEntry::ReceiverEI && !SPANEntries[nodeId]->REIfromOther)
                needsNonce = true;
        }

        if (needsNonce)
        {
            RequestNonce(nodeId, lock/*, wakeup*/);
            return false;
        }
    }

    if (0 == myPacket->endPoint)
    {
        std::unique_lock<std::mutex> spanlock(SPANmutex);
        if (SPANEntries.find(nodeId) != SPANEntries.end())
        {
            ZWAVECommands::Security2CommandsSupportedGet getClasses;
            if (myPacket->commandClass() == getClasses.GetClass() && myPacket->commandCode() == getClasses.GetCmd())
                SPANEntries[nodeId]->queryingSecurity = true;
            else
                SPANEntries[nodeId]->queryingSecurity = false;
        }
    }

    ZWAVECommands::Security2Encapsulation securityEncap;

    securityEncap.seqNum = getNextSequenceNumber();
    securityEncap.nodeID = nodeId;
    securityEncap.homeID = m_container->_homeId;

    // 2. REI type - pack the packet by adding a SEI extension
    if (!IsSpanOk(nodeId))
    {
        securityEncap.setExtension(true);

        std::vector<uint8_t> SEI;
        {
            std::lock_guard<std::mutex> lockprng(PRNGmutex);
            SEI = prng.getRandom();
        }

        // retrieve it for the granted level
        const std::vector<uint8_t> PersonalizationString = GetPersonalizationString(nodeId);

        {
            std::unique_lock<std::mutex> spanlock(SPANmutex);
            if (SPANEntries.find(nodeId) != SPANEntries.end() && SPANEntries[nodeId]->nonceType == ZWAVECommands::SPANEntry::ReceiverEI)
            {
                SPANEntries[nodeId]->nonces.Reset(SEI /* sender entropy */, SPANEntries[nodeId]->REI /* receiver entropy */, PersonalizationString);
                SPANEntries[nodeId]->REI.clear();
                SPANEntries[nodeId]->nonceType = ZWAVECommands::SPANEntry::SPAN;
            }
            else
                return false; // try again
        }

        ZWAVECommands::Security2Encapsulation::Extension extension;
        extension.properties = 1; // sets type
        extension.setCritical();
        extension.extension = SEI;
        securityEncap.extensions.push_back(extension);
    }

    // 3. Normal - pack normally, no extension whatsoever

    {
        std::unique_lock<std::mutex> spanlock(SPANmutex);
        if (!SPANEntries[nodeId] || SPANEntries[nodeId]->nonceType != ZWAVECommands::SPANEntry::SPAN)
            return false;

        securityEncap.nonce = SPANEntries[nodeId]->nonces.NextNonce();
    }

    securityEncap.keyCCM = GetKeyCCM(nodeId);
    securityEncap.CCMCypherText.resize(myPacket->payload().size());
    std::copy(myPacket->payload().begin(), myPacket->payload().end(), securityEncap.CCMCypherText.begin());

    std::vector<uint8_t> rawPacket = securityEncap.GetEncoded();

    if (!rawPacket.empty())
    {
        if (NeedsTransportSession(rawPacket.size())) // must support transport if it supports S2, so no need to check
        {
            PZWavePacket myTransportPacket = std::make_shared<ZWavePacket>(rawPacket);

            myTransportPacket->setSenderAddress(m_container->getAddress());
            myTransportPacket->setDestinationAddress(nodeId);

            m_container->HighLevel.transportSessionsTX->SetPacket(myTransportPacket);

            m_container->waitingThread.NotifyCmdFinished(); // stop the wait thread here for the secure packet!

            /*
            myTransportPacket = m_container->HighLevel.transportSessionsTX.getNextSegment();
            if (m_container->transportSessionsRX->IsActive(nodeId)) return true; // while receiving segments for the same addr is active, do not send transport segments

            //m_container->curSendingPacket = myTransportPacket;

            return m_container->sendCmdPacket(nodeId, m_container->getNextCallbackId(), *(myTransportPacket->payload()));
            */

            m_container->tryToSend(nodeId, false); // transport does not care about 'wakeup' flag

            return true;
        }
        else
        {
            const uint8_t callbackReply = myPacket->callbackReply;
            return m_container->sendCmdPacket(nodeId, callbackReply ? callbackReply : m_container->getNextCallbackId(), rawPacket);
        }
    }

    return false;
}

template<class Serial> bool SerialSecurity2<Serial>::SecurityKeyExchange(uint8_t nodeId, bool isWakeup, bool isController, int maxLevel, const std::vector<uint8_t>& dskStart, int& maxLevelGranted, bool grantOnlyMaxLevel)
{
    try
    {
        maxLevelGranted = 0;

        if (nodeId <= 1)
            return false;

        _out.printDebug("Security 2 Key Exchange: Trying to exchange network keys for node: " + BaseLib::HelperFunctions::getHexString(nodeId));

        std::vector<uint8_t> response;

        // step 2: send KEX get
        ZWAVECommands::Security2KEXGet kexGet;
        std::vector<uint8_t> packet = kexGet.GetEncoded();
        m_container->sendCmdPacketWaitResponse(nodeId, m_container->getNextCallbackId(), packet, kexGet.GetClass(), 0x05 /* kex report */, response, 12); // options to not route and discover

        if (Serial::CmdFunction(response))
        {
            Serial::RemoveCrcAndCallback(response);

            int pos = Serial::CommandIndex(response);
            ZWAVECommands::Security2KEXReport kexReport;

            if (kexReport.Decode(response, pos))
            {
                bool S0LegacyGranted = false;
                bool S20Granted = false;
                bool S21Granted = false;
                bool S22Granted = false;

                // step 3: receive KEX report
                _out.printInfo("Security 2 KEX Report");

                // step 4: verify, cancel S2 bootstrapping if needed

                if (kexReport.isEcho() || kexReport.isRequestCSA())
                {
                    // cancel
                    if (kexReport.isEcho())
                        _out.printDebug("Security 2 KEX Report: ECHO set");
                    else
                        _out.printDebug("Security 2 KEX Report: CSA authentication requested");

                    CancelS2KEX(nodeId, 0x02 /*KEX_FAIL_KEX_SCHEME*/);

                    return false;
                }

                if (!(kexReport.KEXschemes & 0x2))
                {
                    _out.printDebug("Security 2 KEX Report: KEX scheme 1 not supported");

                    CancelS2KEX(nodeId, 0x02 /*KEX_FAIL_KEX_SCHEME*/);

                    return false;
                }

                if (0x01 != kexReport.ECDHprofiles)
                {
                    _out.printDebug("Security 2 KEX Report: Invalid supported ECDH profiles");

                    CancelS2KEX(nodeId, 0x03 /*KEX_FAIL_KEX_CURVES*/);

                    return false;
                }

                // now check the requested keys. I will grant all keys up to 'maxLevel'
                bool grantsSomeKey = false;

                if (grantOnlyMaxLevel)
                {
                    if (0 == maxLevel && kexReport.S0LegacyRequested())
                        grantsSomeKey = true;
                    else if (1 == maxLevel && kexReport.S20Requested())
                        grantsSomeKey = true;
                    else if (2 == maxLevel && kexReport.S21Requested())
                        grantsSomeKey = true;
                    else if (3 == maxLevel && kexReport.S22Requested())
                        grantsSomeKey = true;
                }
                else
                {
                    if (kexReport.S0LegacyRequested())
                        grantsSomeKey = true;
                    else if (maxLevel > 0 && kexReport.S20Requested())
                        grantsSomeKey = true;
                    else if (maxLevel > 1 && kexReport.S21Requested())
                        grantsSomeKey = true;
                    else if (maxLevel > 2 && kexReport.S22Requested())
                        grantsSomeKey = true;
                }

                if (!grantsSomeKey)
                {
                    _out.printDebug("Security 2 KEX Report: No keys to be granted");

                    CancelS2KEX(nodeId, 0x01 /*KEX_FAIL_KEX_KEY*/);

                    return false;
                }

                kexReport.setEcho(); // set echo, it will be used later with echo set


                // step 4: send a KEX set
                ZWAVECommands::Security2KEXSet kexSet;

                // complete it
                kexSet.ECDHprofile = 0x01;
                kexSet.KEXscheme = 0x02;

                bool needsDSKinput = false;
                bool needsDSKdisplay = false;

                ZWAVECommands::SPANEntry::SecurityKeyType highestKeyGranted = ZWAVECommands::SPANEntry::ECDHTempKey; // 0 - means no key granted

                // grant all requested keys up to maxLevel
                if (kexReport.S0LegacyRequested() && (!grantOnlyMaxLevel || 0 == maxLevel))
                {
                    kexSet.keys |= 0x80;
                    highestKeyGranted = ZWAVECommands::SPANEntry::S0;

                    _out.printInfo("Security 2, granting S0 legacy");
                }

                if (maxLevel > 0 && kexReport.S20Requested() && (!grantOnlyMaxLevel || 1 == maxLevel))
                {
                    kexSet.keys |= 0x01;
                    needsDSKdisplay = true;
                    highestKeyGranted = ZWAVECommands::SPANEntry::Unauthenticated;

                    _out.printInfo("Security 2, granting Unauthenticated level");
                }

                if (maxLevel > 1 && kexReport.S21Requested() && (!grantOnlyMaxLevel || 2 == maxLevel))
                {
                    kexSet.keys |= 0x02;
                    needsDSKinput = true;
                    needsDSKdisplay = true;
                    highestKeyGranted = ZWAVECommands::SPANEntry::Authenticated;

                    _out.printInfo("Security 2, granting Authenticated level");
                }

                if (maxLevel > 2 && kexReport.S22Requested() && (!grantOnlyMaxLevel || 3 == maxLevel))
                {
                    kexSet.keys |= 0x04;
                    needsDSKinput = true;
                    needsDSKdisplay = true;
                    highestKeyGranted = ZWAVECommands::SPANEntry::AccessControl;

                    _out.printInfo("Security 2, granting Access Control level");
                }

                if (needsDSKinput && dskStart.size() < 2)
                {
                    _out.printDebug("Security 2 KEX Report: DSK input needed");

                    CancelS2KEX(nodeId, 0x06 /*KEX_FAIL_CANCEL*/);

                    return false;
                }

                // step 5: send it, be careful that in theory the receiving node might cancel S2 bootstrapping after this (step 6 is the other end verification)

                packet = kexSet.GetEncoded();
                m_container->sendCmdPacketWaitResponse(nodeId, m_container->getNextCallbackId(), packet, kexSet.GetClass(), 0x08 /* public key report */, response, 35); // options to not route and discover

                kexSet.setEcho(); // set echo, it will be used later with echo set

                // step 7: receive public key from node, if authentication is used dsk bytes 0 and 1 are obfuscated, must be completed with the passed dskStart (step 8)

                if (Serial::CmdFunction(response))
                {
                    Serial::RemoveCrcAndCallback(response);

                    pos = Serial::CommandIndex(response);
                    ZWAVECommands::Security2PublicKeyReport keyReport;

                    if (keyReport.Decode(response, pos))
                    {
                        if (keyReport.isIncludingNode())
                        {
                            _out.printDebug("Security 2 public key report: Included node pretends it's including node");

                            CancelS2KEX(nodeId, 0x02 /*KEX_FAIL_KEX_SCHEME*/);

                            return false;
                        }
                        else if (32 != keyReport.ECDHPublicKey.size())
                        {
                            _out.printDebug("Security 2 public key report: Public key has wrong length, it's " + std::to_string(int(keyReport.ECDHPublicKey.size())) + " bytes");

                            CancelS2KEX(nodeId);

                            return false;
                        }

                        _out.printInfo("Security 2 public key report received");

                        if (needsDSKdisplay)
                        {
                            unsigned int startI = 0;

                            // "If authentication is used, the DSK bytes 1..2 MUST be obfuscated by zeros"
                            if (needsDSKinput && dskStart.size() >= 2)
                            {
                                keyReport.ECDHPublicKey[0] = dskStart[0];
                                keyReport.ECDHPublicKey[1] = dskStart[1];
                                startI = 2;
                            }

                            // if sent more than two values, check them to match
                            for (unsigned int i = startI; i < dskStart.size(); ++i)
                            {
                                if (dskStart[i] != keyReport.ECDHPublicKey[i])
                                {
                                    _out.printDebug("Security 2 public key report: DSK start does not match");

                                    CancelS2KEX(nodeId);

                                    return false;
                                }
                            }
                        }

                        // "A node supporting the S2 Authenticated or S2 Access Control Security Class MUST keep the same Learn Mode ECDH key pair for the lifetime of the node." Should I do this?
                        ZWAVECommands::ECDH ecdh;
                        {
                            std::lock_guard<std::mutex> lock(PRNGmutex);
                            ecdh.GenerateKeyPair(prng); // INFO: Checked correctness
                        }

                        ecdh.otherPublicKey = keyReport.ECDHPublicKey;

                        _out.printDebug("Security 2: ECDH 'other' public key: " + BaseLib::HelperFunctions::getHexString(keyReport.ECDHPublicKey));

                        // step 9: send local public key

                        keyReport.setIncludingNode(); // now key from including node
                        keyReport.ECDHPublicKey = ecdh.publicKey;

                        _out.printDebug("Security 2: ECDH 'local' public key: " + BaseLib::HelperFunctions::getHexString(ecdh.publicKey));

                        packet = keyReport.GetEncoded();


                        _out.printInfo("Security 2 sending public key report, packet: " + BaseLib::HelperFunctions::getHexString(packet));

                        m_container->sendCmdPacketWaitResponse(nodeId, m_container->getNextCallbackId(), packet, keyReport.GetClass(), 0x01 /* security 2 nonce get */, response, 12); // options to not route and discover

                        // step 10 is not relevant, we won't support client side auth in the first stage

                        // step 13: receive a nonce get, 11 and 12 are done only if receiving that
                        if (Serial::CmdFunction(response))
                        {
                            Serial::RemoveCrcAndCallback(response);

                            pos = Serial::CommandIndex(response);
                            ZWAVECommands::Security2NonceGet nonceGet;

                            if (nonceGet.Decode(response, pos))
                            {
                                _out.printInfo("Security 2 nonce get received");
                                // step 11: compute the elliptic curve shared secret - this is 100% correct
                                // Inclusion Step 1: Create a shared secret between Node A and Node B

                                // no need to call this, it will be called by 'TempExpand'
                                //auto sharedSecret = ecdh.calculateSharedSecret(); // this is 100% correct
                                //_out.printInfo("Security 2 shared secret calculated: " + BaseLib::HelperFunctions::getHexString(sharedSecret));

                                // step 12: compute the temporary symmetric key (11 & 12 should work, I already tried that 'locally')

                                // Inclusion Step 2: Derive shared symmetric key for key exchange

                                //To convert the ECDH Shared Secret into a 16-byte Pseudo Random Key (PRK).
                                //CKDF-TempExtract takes as input the ECDH Shared Secret along with KeyPub_A and KeyPub_B
                                // Temporary symmetric keys are derived based on CKDF-TempExpand, by giving the PRK, KeyPub_A and KeyPub_B as input
                                // This returns the following keys:

                                // Temporary CCM Key, combined Encryption and Authentication Key, denoted TempKeyCCM
                                // Temporary Personalization String, denoted TempPersonalizationString

                                ecdh.CKDF_TempExpand(); // don't swap keys, to have the sequence ECDH Shared Secret | KeyPub_A | KeyPub_B

                                _out.printInfo("Security 2 CKDF temp expanded");

                                // step 14: send the nonce report
                                ZWAVECommands::Security2NonceReport nonceReport;

                                nonceReport.seqNum = getNextSequenceNumber();
                                nonceReport.setSPANoutofSync(true);

                                std::vector<uint8_t> REI;
                                {
                                    std::lock_guard<std::mutex> lock(PRNGmutex);
                                    REI = prng.getRandom(); // save it because it will be used together with SEI (senders entropy input) for nonces
                                }

                                _out.printInfo("Security 2 got REI: " + BaseLib::HelperFunctions::getHexString(REI));

                                std::copy(REI.begin(), REI.end(), nonceReport.ReceiversEntropyInput.begin());

                                // TODO: might need to implement sendCmdPacketWaitResponse that waits for a packet with a command from certain class, no matter what command is, and puts it in 'response'

                                _out.printInfo("Security 2 sending nonce report");

                                packet = nonceReport.GetEncoded();
                                m_container->sendCmdPacketWaitResponse(nodeId, m_container->getNextCallbackId(), packet, keyReport.GetClass(), 0x03 /* security 2 KEX set echo, but S2 encapsulated */, response, 12); // options to not route and discover


                                // step 15: from here all frames except nonce get & nonce report must be encrypted using the temporary symmetric key computed at step 12
                                if (Serial::CmdFunction(response))
                                {
                                    Serial::RemoveCrcAndCallback(response);

                                    pos = Serial::CommandIndex(response);

                                    // now what is received should be encrypted with the temporary key
                                    // decrypt it and check it against the old sent KEX set
                                    ZWAVECommands::Security2Encapsulation securityEncap;

                                    // SPAN ext with SEI, KEX set with echo

                                    if (securityEncap.Decode(response, pos))
                                    {
                                        _out.printInfo("Security 2, received security S2 encapsulated packet");

                                        // first, check it: must have an extension!
                                        if (securityEncap.isExtension())
                                        {
                                            if (1 == securityEncap.extensions.size()) // and just a single one
                                            {
                                                if (securityEncap.extensions[0].getType() == 0x1 && securityEncap.extensions[0].isCritical()) // and only this type, SPAN extension, containing sender's entropy input byte
                                                {
                                                    // is should have a SEI in it!!!!
                                                    _out.printInfo("Security 2: SEI: " + BaseLib::HelperFunctions::getHexString(securityEncap.extensions[0].extension));

                                                    // use it together with REI for nonces, the generator is initialized like this:
                                                    ZWAVECommands::S2Nonces nonces(securityEncap.extensions[0].extension /* sender entropy */, REI /* receiver entropy */, ecdh.TempPersonalizationString);

                                                    if (Decrypt(nodeId, securityEncap, nonces, ecdh.TempKeyCCM))
                                                    {
                                                        //m_container->serialImplementation.sendAck();

                                                        _out.printInfo("Security 2: Decrypted: " + BaseLib::HelperFunctions::getHexString(securityEncap.CCMCypherText));

                                                        // if managed to decrypt it, check the contained KEX set with echo against the saved one to ensure matching

                                                        std::vector<uint8_t> decrypted = securityEncap.CCMCypherText;

                                                        // ***************************************************************************************************************************************************

                                                        ZWAVECommands::Security2KEXSet kexSetEcho;
                                                        if (kexSetEcho.Decode(decrypted, 0))
                                                        {
                                                            // step 16: check against what was received at step 5 (sent from this node, composed in step 4)

                                                            // either reply with a KEX_FAIL (step 17)

                                                            if (kexSet.properties != kexSetEcho.properties)
                                                            {
                                                                _out.printDebug("Security 2: KEX set echo mismatch, properties");
                                                                CancelS2KEXSecure(nodeId, 0x07 /*KEX_FAIL_AUTH*/, nonces, ecdh.TempKeyCCM);

                                                                return false;
                                                            }
                                                            else if (kexSet.KEXscheme != kexSetEcho.KEXscheme)
                                                            {
                                                                _out.printDebug("Security 2: KEX set echo mismatch, KEX scheme");
                                                                CancelS2KEXSecure(nodeId, 0x07 /*KEX_FAIL_AUTH*/, nonces, ecdh.TempKeyCCM);

                                                                return false;
                                                            }
                                                            else if (kexSet.ECDHprofile != kexSetEcho.ECDHprofile)
                                                            {
                                                                _out.printDebug("Security 2: KEX set echo mismatch, ECDH profile");
                                                                CancelS2KEXSecure(nodeId, 0x07 /*KEX_FAIL_AUTH*/, nonces, ecdh.TempKeyCCM);

                                                                return false;
                                                            }
                                                            else if (kexSet.keys != kexSetEcho.keys)
                                                            {
                                                                _out.printDebug("Security 2: KEX set echo mismatch, keys");
                                                                CancelS2KEXSecure(nodeId, 0x07 /*KEX_FAIL_AUTH*/, nonces, ecdh.TempKeyCCM);

                                                                return false;
                                                            }

                                                            _out.printInfo("Security 2: KEX Set Echo is correct");


                                                            // TODO: there is a lot to do here regarding this protocol:
                                                            // take care of nonces desyncronizations? That is quite cumbersome and requires a rethinking of the whole process

                                                            // or reply with a KEX report echo using the report received at step 3 (step 18)
                                                            // of course, this must be encrypted and encapsulated in a Security2Encapsulation
                                                            ZWAVECommands::Security2Encapsulation securityEncapSend;

                                                            securityEncapSend.nodeID = nodeId;
                                                            securityEncapSend.homeID = m_container->_homeId;
                                                            securityEncapSend.keyCCM = ecdh.TempKeyCCM;

                                                            securityEncapSend.properties = 0;
                                                            securityEncapSend.CCMCypherText = kexReport.GetEncoded();

                                                            securityEncapSend.seqNum = getNextSequenceNumber();

                                                            securityEncapSend.nonce = nonces.NextNonce();

                                                            _out.printInfo("Security 2 sending KEX report echo");

                                                            packet = securityEncapSend.GetEncoded();
                                                            _out.printInfo("Security 2: Encrypted S2 encap packet to send: " + BaseLib::HelperFunctions::getHexString(packet));

                                                            response.clear();

                                                            m_container->sendCmdPacketWaitResponse(nodeId, m_container->getNextCallbackId(), packet, keyReport.GetClass(), 0x03 /* security 2 KEX report echo, but S2 encapsulated */, response, 12); // options to not route and discover


                                                            // step 19: the included node might abort bootstrapping if the above echo is not ok
                                                            // or jump at step 30 if no keys were granted to terminate with security 2 Transfer End command. The node will continue to be included non-securely

                                                            // AUTHENTICATION END
                                                            // START KEY EXCHANGE

                                                            // steps 20 - 29 are executed in a loop for each granted key

                                                            bool transferEnded = false;
                                                            for (int keyno = 0; keyno < 4 || !transferEnded; ++keyno) // at most 4 keys
                                                            {
                                                                if (Serial::CmdFunction(response))
                                                                {
                                                                    Serial::RemoveCrcAndCallback(response);

                                                                    pos = Serial::CommandIndex(response);

                                                                    if (securityEncap.Decode(response, pos))
                                                                    {
                                                                        _out.printInfo("Security 2, received security S2 encapsulated packet");

                                                                        if (Decrypt(nodeId, securityEncap, nonces, ecdh.TempKeyCCM))
                                                                        {
                                                                            //m_container->serialImplementation.sendAck();

                                                                            _out.printInfo("Security 2: Decrypted: " + BaseLib::HelperFunctions::getHexString(securityEncap.CCMCypherText));
                                                                            if (securityEncap.isExtension() && securityEncap.extensions.size())
                                                                                _out.printInfo("Odd, it has extension");
                                                                            // it's correct, received a 9F09 = Security2NetworkKeyGet - that is, step 20!

                                                                            ZWAVECommands::Security2NetworkKeyGet networkKeyGet;
                                                                            ZWAVECommands::Security2TransferEnd transferEndCmd; // might be this one to end the transfer

                                                                            if (networkKeyGet.Decode(securityEncap.CCMCypherText, 0))
                                                                            {
                                                                                // step 20: else will send a Security 2 Network Key Get

                                                                                // 9F0901 received first for the test

                                                                                // encoding for the key is in Table 19, Requested Keys
                                                                                // - only one bit must be set for such a request (as opposed for requested keys or granted keys)
                                                                                // - bit 0x7 - lowest security level, S0 secure legacy devices
                                                                                // - bit 0x0 (the first incoming for the test device) S2 unauthenticated class
                                                                                // - bit 0x1 S2 authenticated class
                                                                                // - bit 0x2 highest, S2 access control class

                                                                                if (keyno >= 4)
                                                                                {
                                                                                    _out.printDebug("Security 2: Trying to grant too many keys");
                                                                                }

                                                                                bool grantKey = false;
                                                                                int keyLevel = 0; // use this to grab the proper key

                                                                                if (networkKeyGet.S0LegacyRequested() && (!grantOnlyMaxLevel || 0 == maxLevel))
                                                                                {
                                                                                    grantKey = true;
                                                                                    keyLevel = 0;
                                                                                }
                                                                                else if (maxLevel > 0 && networkKeyGet.S20Requested() && (!grantOnlyMaxLevel || 1 == maxLevel))
                                                                                {
                                                                                    grantKey = true;
                                                                                    keyLevel = 1;
                                                                                }
                                                                                else if (maxLevel > 1 && networkKeyGet.S21Requested() && (!grantOnlyMaxLevel || 2 == maxLevel))
                                                                                {
                                                                                    grantKey = true;
                                                                                    keyLevel = 2;
                                                                                }
                                                                                else if (maxLevel > 2 && networkKeyGet.S22Requested() && (!grantOnlyMaxLevel || 3 == maxLevel))
                                                                                {
                                                                                    grantKey = true;
                                                                                    keyLevel = 3;
                                                                                }

                                                                                if (grantKey)
                                                                                {
                                                                                    // step 22: send security 2 network key report
                                                                                    ZWAVECommands::Security2NetworkKeyReport networkKeyReport;
                                                                                    networkKeyReport.grantedKey = networkKeyGet.requestedKey;

                                                                                    // TODO: for now, 'fake' a different key for different levels, but in the end use different ones, set in config file for each security level

                                                                                    switch(keyLevel)
                                                                                    {
                                                                                    case 0:
                                                                                        std::copy(pskS0Legacy.begin(), pskS0Legacy.end(), networkKeyReport.key.begin());
                                                                                        break;
                                                                                    case 1:
                                                                                        std::copy(pskS21.begin(), pskS21.end(), networkKeyReport.key.begin());
                                                                                        break;
                                                                                    case 2:
                                                                                        std::copy(pskS22.begin(), pskS22.end(), networkKeyReport.key.begin());
                                                                                        break;
                                                                                    case 3:
                                                                                    default:
                                                                                        std::copy(pskS23.begin(), pskS23.end(), networkKeyReport.key.begin());
                                                                                        break;
                                                                                    }

                                                                                    ZWAVECommands::Security2Encapsulation securityEncapKeySend;
                                                                                    securityEncapKeySend.nodeID = nodeId;
                                                                                    securityEncapKeySend.homeID = m_container->_homeId;
                                                                                    securityEncapKeySend.keyCCM = ecdh.TempKeyCCM;
                                                                                    securityEncapKeySend.properties = 0;
                                                                                    securityEncapKeySend.CCMCypherText = networkKeyReport.GetEncoded();
                                                                                    securityEncapKeySend.seqNum = getNextSequenceNumber();

                                                                                    securityEncapKeySend.nonce = nonces.NextNonce();

                                                                                    _out.printInfo("Security 2 sending Network key");

                                                                                    packet = securityEncapKeySend.GetEncoded();
                                                                                    _out.printInfo("Security 2: Encrypted S2 encap packet to send: " + BaseLib::HelperFunctions::getHexString(packet));

                                                                                    response.clear();

                                                                                    // TODO: might be fooled by a duplicate, do something about it!!!
                                                                                    // maybe implement a function to allow re-entering in wait?
                                                                                    m_container->sendCmdPacketWaitResponse(nodeId, m_container->getNextCallbackId(), packet, securityEncapKeySend.GetClass(), 0xff /*0x03*/ /* security 2 KEX report echo, but S2 encapsulated */, response, 12); // options to not route and discover

                                                                                    // step 23: if the key report contains a key that was not agreed to be granted, the including node will cancel
                                                                                    // else it will do key derivation
                                                                                    // step 24: security network key estabilished, both nodes have the shared network key (for the current security level)

                                                                                    // step 25: including node will send a nonce get, receive it

                                                                                    if (Serial::CmdFunction(response))
                                                                                    {
                                                                                        Serial::RemoveCrcAndCallback(response);

                                                                                        pos = Serial::CommandIndex(response);

                                                                                        if (nonceGet.Decode(response, pos))
                                                                                        {
                                                                                            // step 26: send a nonce report, based on recently exchanged network key

                                                                                            _out.printInfo("Security 2 nonce get received");

                                                                                            nonceReport.seqNum = getNextSequenceNumber();
                                                                                            nonceReport.setSPANoutofSync(true);

                                                                                            std::vector<uint8_t> keyREI;
                                                                                            {
                                                                                                std::lock_guard<std::mutex> lock(PRNGmutex);
                                                                                                keyREI = prng.getRandom(); // save it because it will be used together with SEI (senders entropy input) for nonces
                                                                                            }

                                                                                            _out.printInfo("Security 2 got key REI: " + BaseLib::HelperFunctions::getHexString(keyREI));

                                                                                            std::copy(keyREI.begin(), keyREI.end(), nonceReport.ReceiversEntropyInput.begin());


                                                                                            _out.printInfo("Security 2 sending nonce report");

                                                                                            packet = nonceReport.GetEncoded();
                                                                                            m_container->sendCmdPacketWaitResponse(nodeId, m_container->getNextCallbackId(), packet, keyReport.GetClass(), 0x03 /* security 2 KEX set echo, but S2 encapsulated */, response, 12); // options to not route and discover

                                                                                            // step 27: the included node will send a network key verify using the network key and SPAN

                                                                                            // RECEIVED IT!

                                                                                            if (Serial::CmdFunction(response))
                                                                                            {
                                                                                                Serial::RemoveCrcAndCallback(response);

                                                                                                pos = Serial::CommandIndex(response);

                                                                                                if (securityEncap.Decode(response, pos))
                                                                                                {
                                                                                                    _out.printInfo("Security 2, received security S2 encapsulated packet, should be a network key verify, verifying...");

                                                                                                    // first, check it: must have an extension!
                                                                                                    if (securityEncap.isExtension())
                                                                                                    {
                                                                                                        if (1 == securityEncap.extensions.size()) // and just a single one
                                                                                                        {
                                                                                                            if (securityEncap.extensions[0].getType() == 0x1 && securityEncap.extensions[0].isCritical()) // and only this type, SPAN extension, containing sender's entropy input byte
                                                                                                            {
                                                                                                                // is should have a SEI in it!!!!
                                                                                                                _out.printInfo("Security 2: SEI: " + BaseLib::HelperFunctions::getHexString(securityEncap.extensions[0].extension));

                                                                                                                // step 28: verify if the decryption of the above works correctly

                                                                                                                std::unique_lock<std::mutex> lock(SPANmutex);
                                                                                                                std::vector<uint8_t> KeyCCM;

                                                                                                                switch(keyLevel)
                                                                                                                {
                                                                                                                case 0:
                                                                                                                    SPANEntries[nodeId] = std::make_shared<ZWAVECommands::SPANEntry>(securityEncap.extensions[0].extension /* sender entropy */, keyREI /* receiver entropy */, S0LegacyNetworkKey.PersonalizationString);
                                                                                                                    KeyCCM = S0LegacyNetworkKey.KeyCCM;
                                                                                                                    SPANEntries[nodeId]->securityKey = ZWAVECommands::SPANEntry::S0;
                                                                                                                    break;
                                                                                                                case 1:
                                                                                                                    SPANEntries[nodeId] = std::make_shared<ZWAVECommands::SPANEntry>(securityEncap.extensions[0].extension /* sender entropy */, keyREI /* receiver entropy */, S21NetworkKey.PersonalizationString);
                                                                                                                    KeyCCM = S21NetworkKey.KeyCCM;
                                                                                                                    SPANEntries[nodeId]->securityKey = ZWAVECommands::SPANEntry::Unauthenticated;
                                                                                                                    break;
                                                                                                                case 2:
                                                                                                                    SPANEntries[nodeId] = std::make_shared<ZWAVECommands::SPANEntry>(securityEncap.extensions[0].extension /* sender entropy */, keyREI /* receiver entropy */, S22NetworkKey.PersonalizationString);
                                                                                                                    KeyCCM = S22NetworkKey.KeyCCM;
                                                                                                                    SPANEntries[nodeId]->securityKey = ZWAVECommands::SPANEntry::Authenticated;
                                                                                                                    break;
                                                                                                                case 3:
                                                                                                                default:
                                                                                                                    SPANEntries[nodeId] = std::make_shared<ZWAVECommands::SPANEntry>(securityEncap.extensions[0].extension /* sender entropy */, keyREI /* receiver entropy */, S23NetworkKey.PersonalizationString);
                                                                                                                    KeyCCM = S23NetworkKey.KeyCCM;
                                                                                                                    SPANEntries[nodeId]->securityKey = ZWAVECommands::SPANEntry::AccessControl;
                                                                                                                    break;
                                                                                                                }
                                                                                                                SPANEntries[nodeId]->sequenceNo = securityEncap.seqNum;

                                                                                                                // "Verification of an assigned key (including S0) MUST always use the newly exchanged key to encrypt the S2 verification message."
                                                                                                                if (Decrypt(nodeId, securityEncap, SPANEntries[nodeId]->nonces, KeyCCM))
                                                                                                                {
                                                                                                                    lock.unlock();

                                                                                                                    //m_container->serialImplementation.sendAck();

                                                                                                                    _out.printInfo("Security 2, received security S2 encapsulated packet, decrypted and authenticated");

                                                                                                                    ZWAVECommands::Security2NetworkKeyVerify keyVerify;
                                                                                                                    if (keyVerify.Decode(securityEncap.CCMCypherText, 0))
                                                                                                                    {
                                                                                                                        _out.printInfo("Security 2, received security S2 encapsulated packet, it is a 'key verify'");

                                                                                                                        // step 29: send Security 2 Transfer End with 'key verified' set
                                                                                                                        ZWAVECommands::Security2TransferEnd keyTransferEndCmd;
                                                                                                                        keyTransferEndCmd.setKeyVerified();

                                                                                                                        ZWAVECommands::Security2Encapsulation securityEncapKeyTransferEndSend;
                                                                                                                        securityEncapKeyTransferEndSend.nodeID = nodeId;
                                                                                                                        securityEncapKeyTransferEndSend.homeID = m_container->_homeId;
                                                                                                                        securityEncapKeyTransferEndSend.keyCCM = ecdh.TempKeyCCM;
                                                                                                                        securityEncapKeyTransferEndSend.properties = 0;
                                                                                                                        securityEncapKeyTransferEndSend.CCMCypherText = keyTransferEndCmd.GetEncoded();
                                                                                                                        securityEncapKeyTransferEndSend.seqNum = getNextSequenceNumber();

                                                                                                                        securityEncapKeyTransferEndSend.nonce = nonces.NextNonce();

                                                                                                                        _out.printInfo("Security 2 sending Key Transfer End: "  + BaseLib::HelperFunctions::getHexString(securityEncapKeyTransferEndSend.CCMCypherText));

                                                                                                                        packet = securityEncapKeyTransferEndSend.GetEncoded();
                                                                                                                        _out.printInfo("Security 2: Encrypted S2 encap packet to send: " + BaseLib::HelperFunctions::getHexString(packet));

                                                                                                                        response.clear();

                                                                                                                        // TODO: might be fooled by a duplicate, do something about it!!!
                                                                                                                        // maybe implement a function to allow re-entering in wait?
                                                                                                                        m_container->sendCmdPacketWaitResponse(nodeId, m_container->getNextCallbackId(), packet, securityEncapKeyTransferEndSend.GetClass(), 0xff /*0x03*/ /* security 2 KEX report echo, but S2 encapsulated */, response, 12); // options to not route and discover

                                                                                                                        // if I do something wrong I get a kex fail
                                                                                                                        // why do I get here a nonce report? Usually this means that the sent packet couldn't be decrypted
                                                                                                                        // but if I encrypt it above with the wrong key and nonce (for the current permanent key) I get back a kex fail, that means that if it cannot decrypt it sends kex fail, not nonce report

                                                                                                                        // probably it tries to estabilish a 'fresh' nonce generator for the next step
                                                                                                                        // but that is not in the specification
                                                                                                                        // I should handle it as a special case here, see what it wants in such a case, but still handle the flow as specified in the doc, too

                                                                                                                        // the problem with a nonce report sent like that is: "This command MUST NOT be issued unless it is done in response to the S2 Nonce Get or the S2 Message Encapsulation Command."
                                                                                                                        // so I cannot send back a nonce report!

                                                                                                                        // Apparently this is the cause: "The SPAN value MUST be updated after each Security Class key exchange." Should I send in the encap above the extension with the entropy?


                                                                                                                        if (Serial::CmdFunction(response))
                                                                                                                        {
                                                                                                                            std::vector<uint8_t> responsecopy(response);
                                                                                                                            Serial::RemoveCrcAndCallback(responsecopy);

                                                                                                                            pos = Serial::CommandIndex(responsecopy);

                                                                                                                            if (nonceReport.Decode(responsecopy, pos) && nonceReport.isSPANoutofSync())
                                                                                                                            {
                                                                                                                                _out.printInfo("Security 2 sending Key Transfer End, received back a nonce report");

                                                                                                                                const std::vector<uint8_t> SEI(nonceReport.ReceiversEntropyInput.begin(), nonceReport.ReceiversEntropyInput.end());
                                                                                                                                {
                                                                                                                                    std::lock_guard<std::mutex> lockprng(PRNGmutex);
                                                                                                                                    REI = prng.getRandom();
                                                                                                                                }

                                                                                                                                nonces.Reset(REI /* sender entropy */, SEI /* receiver entropy */, ecdh.TempPersonalizationString);

                                                                                                                                securityEncapKeyTransferEndSend.seqNum = getNextSequenceNumber();
                                                                                                                                securityEncapKeyTransferEndSend.nonce = nonces.NextNonce();
                                                                                                                                securityEncapKeyTransferEndSend.setExtension(true);

                                                                                                                                ZWAVECommands::Security2Encapsulation::Extension extension;
                                                                                                                                extension.properties = 1; // sets type
                                                                                                                                extension.setCritical();
                                                                                                                                extension.extension = REI;

                                                                                                                                securityEncapKeyTransferEndSend.extensions.push_back(extension);

                                                                                                                                packet = securityEncapKeyTransferEndSend.GetEncoded();

                                                                                                                                response.clear();

                                                                                                                                // TODO: might be fooled by a duplicate, do something about it!!!
                                                                                                                                // maybe implement a function to allow re-entering in wait?
                                                                                                                                m_container->sendCmdPacketWaitResponse(nodeId, m_container->getNextCallbackId(), packet, securityEncapKeyTransferEndSend.GetClass(), 0xff, response, 12);
                                                                                                                            }
                                                                                                                        }

                                                                                                                        // mark the granted key as granted
                                                                                                                        switch(keyLevel)
                                                                                                                        {
                                                                                                                        case 0:
                                                                                                                            S0LegacyGranted = true;
                                                                                                                            break;
                                                                                                                        case 1:
                                                                                                                            S20Granted = true;
                                                                                                                            break;
                                                                                                                        case 2:
                                                                                                                            S21Granted = true;
                                                                                                                            break;
                                                                                                                        case 3:
                                                                                                                        default:
                                                                                                                            S22Granted = true;
                                                                                                                            break;
                                                                                                                        }

                                                                                                                        continue;
                                                                                                                    }
                                                                                                                    else
                                                                                                                    {
                                                                                                                        _out.printDebug("Security 2, received security S2 encapsulated packet, decrypted and authenticated but it's not a key verify");
                                                                                                                        CancelS2KEXSecure(nodeId, 0x09 /*KEX_FAIL_KEY_VERIFY*/, nonces, ecdh.TempKeyCCM);
                                                                                                                        return false;
                                                                                                                    }
                                                                                                                }
                                                                                                                else
                                                                                                                {
                                                                                                                    //m_container->serialImplementation.sendNack();
                                                                                                                    //m_container->serialImplementation.sendAck();
                                                                                                                    _out.printDebug("Security 2: Network key verify: Couldn't decrypt/authenticate the security encapsulation");
                                                                                                                    CancelS2KEXSecure(nodeId, 0x09 /*KEX_FAIL_KEY_VERIFY*/, nonces, ecdh.TempKeyCCM);
                                                                                                                    return false; // for now, after completing all the above steps, just let the loop run
                                                                                                                }
                                                                                                            }
                                                                                                            else
                                                                                                            {
                                                                                                                _out.printDebug("Security 2: Network key verify: Unexpected extension type in security encapsulation");
                                                                                                                CancelS2KEXSecure(nodeId, 0x09 /*KEX_FAIL_KEY_VERIFY*/, nonces, ecdh.TempKeyCCM);
                                                                                                                return false;
                                                                                                            }
                                                                                                        }
                                                                                                        else
                                                                                                        {
                                                                                                            _out.printDebug("Security 2: Network key verify: Expected a SPAN extension in security encapsulation");
                                                                                                            CancelS2KEXSecure(nodeId, 0x09 /*KEX_FAIL_KEY_VERIFY*/, nonces, ecdh.TempKeyCCM);
                                                                                                            return false;
                                                                                                        }
                                                                                                    }
                                                                                                    else
                                                                                                    {
                                                                                                        _out.printDebug("Security 2: Network key verify: Encapsulation does not have an extension");
                                                                                                        CancelS2KEXSecure(nodeId, 0x09 /*KEX_FAIL_KEY_VERIFY*/, nonces, ecdh.TempKeyCCM);
                                                                                                        return false;
                                                                                                    }
                                                                                                }
                                                                                                else
                                                                                                {
                                                                                                    _out.printDebug("Security 2 network key: Expected S2 encrypted network key verify, received something else");
                                                                                                    CancelS2KEXSecure(nodeId, 0x09 /*KEX_FAIL_KEY_VERIFY*/, nonces, ecdh.TempKeyCCM);
                                                                                                    return false;
                                                                                                }
                                                                                            }
                                                                                            else
                                                                                            {
                                                                                                _out.printDebug("Security 2 network key: Expected S2 encrypted network key verify, received unknown packet or timeout");
                                                                                                CancelS2KEXSecure(nodeId, 0x09 /*KEX_FAIL_KEY_VERIFY*/, nonces, ecdh.TempKeyCCM);
                                                                                                return false;
                                                                                            }
                                                                                        }
                                                                                        else
                                                                                        {
                                                                                            _out.printDebug("Security 2 network key sent: Expected nonce get, received something else");
                                                                                            CancelS2KEX(nodeId); // CHECK: Should I cancel encrypted?
                                                                                            return false;
                                                                                        }
                                                                                    }
                                                                                    else
                                                                                    {
                                                                                        _out.printDebug("Security 2 network key sent: Expected nonce get, received unknown packet or timeout");
                                                                                        CancelS2KEX(nodeId); // CHECK: Should I cancel encrypted?
                                                                                        return false;
                                                                                    }
                                                                                }
                                                                                else
                                                                                {
                                                                                    // step 21: cancel bootstrapping if a key is requested that was not granted
                                                                                    _out.printDebug("Security 2 network key get: Requested a key that was not granted");
                                                                                    // cancel
                                                                                    CancelS2KEXSecure(nodeId, 0x08 /*KEX_FAIL_KEY_GET*/, nonces, ecdh.TempKeyCCM);
                                                                                    return false;
                                                                                }
                                                                            }
                                                                            else if (transferEndCmd.Decode(securityEncap.CCMCypherText, 0))
                                                                            {
                                                                                if (transferEndCmd.isKeyRequestComplete() && !transferEndCmd.isKeyVerified())
                                                                                {
                                                                                    // END LOOP
                                                                                    // step 30: send Security 2 Transfer End with 'key request complete' set
                                                                                    // if this arrives before handling all keys, consider the bootstrapping failed

                                                                                    transferEnded = true;
                                                                                    _out.printInfo("Security 2, received transfer end, key request complete");

                                                                                    // check if all keys were granted, but basically here we're done
                                                                                    bool grantedAllKeys = true;
                                                                                    if (kexSet.S0LegacySet() && !S0LegacyGranted)
                                                                                    {
                                                                                        grantedAllKeys = false;
                                                                                    }
                                                                                    else if (kexSet.S20Set() && !S20Granted)
                                                                                    {
                                                                                        grantedAllKeys = false;
                                                                                    }
                                                                                    else if (kexSet.S21Set() && !S21Granted)
                                                                                    {
                                                                                        grantedAllKeys = false;
                                                                                    }
                                                                                    else if (kexSet.S22Set() && !S22Granted)
                                                                                    {
                                                                                        grantedAllKeys = false;
                                                                                    }

                                                                                    if (!grantedAllKeys)
                                                                                    {
                                                                                        CancelS2KEX(nodeId);

                                                                                        _out.printDebug("Security 2: Received a 'transfer end' to complete key requests, but not all granted keys were completed");

                                                                                        return false;
                                                                                    }

                                                                                    maxLevelGranted = ZWAVECommands::SPANEntry::SecurityKeyTypeToLevel(highestKeyGranted);

                                                                                    // get rid of the span, we'll get a new one
                                                                                    // event if the latest key exchanged was the highest level security key granted, apparently the span won't be valid after this, so better get rid of it
                                                                                    std::unique_lock<std::mutex> lock(SPANmutex);
                                                                                    if (SPANEntries.find(nodeId) != SPANEntries.end())
                                                                                    {
                                                                                        _out.printInfo("Security 2 network key exchange: Invalidating SPAN entry");
                                                                                        SPANEntries.erase(nodeId);
                                                                                        lock.unlock();

                                                                                        AddNewSpanEntry(nodeId);
                                                                                    }


                                                                                    // TODO: save some information about what happened here, granted keys and so on
                                                                                    // start to interrogate the node for the S0 (if granted) and S2 things, supported classes and so on...

                                                                                    return true;
                                                                                }
                                                                                else
                                                                                {
                                                                                    _out.printDebug("Security 2: Included node sent a transfer end without 'Key Request Complete'");
                                                                                    CancelS2KEX(nodeId); // CHECK: Should I cancel encrypted?
                                                                                    return false;
                                                                                }
                                                                            }
                                                                            else
                                                                            {
                                                                                _out.printDebug("Security 2 KEX report echo sent: Could not decode Security 2 Network Key Get request");
                                                                                CancelS2KEX(nodeId); // CHECK: Should I cancel encrypted?
                                                                                return false;
                                                                            }
                                                                        }
                                                                        else
                                                                        {
                                                                            //m_container->serialImplementation.sendNack();
                                                                            //m_container->serialImplementation.sendAck();
                                                                            _out.printDebug("Security 2 KEX report echo sent: Could not decrypt the response");
                                                                            CancelS2KEXSecure(nodeId, 0x05 /*KEX_FAIL_DECRYPT*/, nonces, ecdh.TempKeyCCM);
                                                                            return false;
                                                                        }
                                                                    }
                                                                    else
                                                                    {
                                                                        _out.printDebug("Security 2 KEX report echo sent: Could not decode the response");
                                                                        CancelS2KEX(nodeId); // CHECK: Should I cancel encrypted?
                                                                        return false;
                                                                    }
                                                                }
                                                                else
                                                                {
                                                                    _out.printDebug("Security 2 KEX report echo sent: No expected response received");
                                                                    CancelS2KEX(nodeId); // CHECK: Should I cancel encrypted?
                                                                    return false;
                                                                }
                                                            } // loop for the keys
                                                        }
                                                        else
                                                        {
                                                            _out.printDebug("Security 2 nonce report sent: No KEX set echo received, code 1");
                                                        }

                                                    }
                                                    else
                                                    {
                                                        //m_container->serialImplementation.sendNack();
                                                        //m_container->serialImplementation.sendAck();

                                                        if (securityEncap.authFailed)
                                                            _out.printDebug("Security 2: Security encapsulation failed to authenticate");
                                                        else
                                                            _out.printDebug("Security 2: Security encapsulation failed to decrypt");

                                                        CancelS2KEX(nodeId, 0x05 /*KEX_FAIL_DECRYPT*/);

                                                        return false;
                                                    }
                                                }
                                                else
                                                {
                                                    _out.printDebug("Security 2: Unexpected extension type in security encapsulation");
                                                }
                                            }
                                            else
                                            {
                                                _out.printDebug("Security 2: Expected a SPAN extension in security encapsulation");
                                            }
                                        }
                                        else
                                        {
                                            _out.printDebug("Security 2: Encapsulation does not have an extension");
                                        }
                                    }
                                    else
                                    {
                                        _out.printDebug("Security 2 nonce report sent: No KEX set echo encrypted received, code 1");
                                    }
                                }
                                else
                                {
                                    _out.printDebug("Security 2 nonce report sent: No KEX set echo encrypted received, code 2");
                                }
                            }
                            else
                            {
                                _out.printDebug("Security 2 public key report set: No nonce get received, code 1");
                            }
                        }
                        else
                        {
                            _out.printDebug("Security 2 public key report set: No nonce get received, code 2");
                        }
                    }
                    else
                    {
                        _out.printDebug("Security 2 KEX Set: No public key received, code 1");
                    }
                }
                else
                {
                    _out.printDebug("Security 2 KEX Set: No public key received, code 2");
                }
            }
            else
            {
                _out.printDebug("Security 2 KEX Report: couldn't decode");
            }
        }
        else
        {
            _out.printDebug("Security 2 KEX: Unexpected response for KEX Get");
        }

        CancelS2KEX(nodeId);
    }
    catch(const std::exception& ex)
    {
        _out.printEx(__FILE__, __LINE__, __PRETTY_FUNCTION__, ex.what());
    }

    return false;
}

}

