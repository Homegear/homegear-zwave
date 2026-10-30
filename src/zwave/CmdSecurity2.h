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

#ifndef CMD_SECURITY2_H
#define CMD_SECURITY2_H

#include <cstdint>

#include "Cmd.h"

namespace ZWAVECommands
{

// security 2 commands - there are a lot of them and the documentation is bad :(

// the classes are described in "Z-Wave Transport-Encapsulation Command Class Specification"


// Inclusion:

// Inclusion Step 1: Create a shared secret between including Node and included Node
// calculate a shared secret based on an Authenticated Elliptic Curve Diffie Hellman key exchange => ECDH Shared Secret

// Inclusion Step 2: Derive shared symmetric key for key exchange

// Inclusion Step 3: Exchange permanent Network Keys

// ******************************************************************************
// MESSAGE ENCAPSULATION COMMANDS


// Singlecast Message Encapsulation
// uses an authenticated encryption scheme conforming to AES128-CCM
// Nonces are initially exchanged between the two nodes and then mixed into a Mixed Entropy Input. This is used to generate a new nonce

class Security2NonceGet : public Cmd
{
public:
    Security2NonceGet() : Cmd(0x9F, 0x01), seqNum(0) {}

    virtual bool IsGet() const override
    {
        return true;
    }

    virtual std::vector<uint8_t> GetEncoded(unsigned int reserveAdvance = 0) const override;
    virtual bool Decode(const std::vector<uint8_t>& packet, unsigned int pos = 0) override;

    uint8_t seqNum; // used to detect duplicates
};

class Security2NonceReport : public Cmd
{
public:
    Security2NonceReport() : Cmd(0x9F, 0x02), seqNum(0), properties(0)
    {
    }

    virtual bool IsReport() const override
    {
        return true;
    }

    virtual std::vector<uint8_t> GetEncoded(unsigned int reserveAdvance = 0) const override;
    virtual bool Decode(const std::vector<uint8_t>& packet, unsigned int pos = 0) override;

    bool isSPANoutofSync() const { return properties & 0x1; } // if 1, REI must be included, if 0, it must not be included
    void setSPANoutofSync(bool val)
    {
        if (val) properties |= 0x1;
        else properties &= 0x2;
    }

    // those are for multicast
    bool isMPANoutofSync() const { return properties & 0x2; }
    void setMPANoutofSync(bool val)
    {
        if (val) properties |= 0x2;
        else properties &= 0x1;
    }

    uint8_t seqNum;
    uint8_t properties;
    std::array<uint8_t, 16> ReceiversEntropyInput;
};

class Security2Encapsulation : public Cmd
{
public:
    Security2Encapsulation() : Cmd(0x9F, 0x03), seqNum(1), properties(0), msgLen(0), authFailed(false), nodeID(0), homeID(0) {}

    virtual std::vector<uint8_t> GetEncoded(unsigned int reserveAdvance = 0) const override;
    virtual bool Decode(const std::vector<uint8_t>& packet, unsigned int pos = 0) override;

    class Extension
    {
    public:
        Extension() : properties(0) {}

        uint8_t getType() const { return properties & 0x3f; }

        bool isCritical() const { return properties & 0x40; }
        bool isMoreToFollow() const { return properties & 0x80; }

        void setCritical() { properties |= 0x40; }
        void setMoreToFollow() { properties |= 0x80; }

        int size() const { return extension.size() + 2; }

        uint8_t properties;
        std::vector<uint8_t> extension;
    };

    bool isExtension() const { return properties & 0x1; }
    void setExtension(bool val)
    {
        if (val) properties |= 0x1;
        else properties &= 0x2;
    }

    bool isEncryptedExtension() const { return properties & 0x2; }
    void setEncryptedExtension(bool val)
    {
        if (val) properties |= 0x2;
        else properties &= 0x1;
    }

    void FillExtensionData();

    bool Decrypt(const std::vector<uint8_t>& keyCCM, const std::vector<uint8_t>& nonce, const std::vector<uint8_t>& aad);

    static std::vector<uint8_t> GetAuthenticationTag(const std::vector<uint8_t>& keyCCM, const std::vector<uint8_t>& nonce, const std::vector<uint8_t>& aad, const std::vector<uint8_t>& toencrypt);

    uint8_t seqNum; // used for duplication detection
    uint8_t properties;

    std::vector<Extension> extensions;
    std::vector<uint8_t> extensionData; // needed for AAD
    uint16_t msgLen; //needed for AAD

    std::vector<uint8_t> encrypted;

    std::vector<Extension> encryptedExtensions;
    std::vector<uint8_t> CCMCypherText; // contains an optional command, plus CCM control data CCM authentication tag

    bool authFailed;
    // for encryption only
    uint8_t nodeID;
    uint32_t homeID;
    std::vector<uint8_t> keyCCM;
    std::vector<uint8_t> nonce;
};



// ***********************************************************************************************************
// KEY EXCHANGE COMMANDS


// This command is used by an including node to query the joining node for supported KEX Schemes and ECDH profiles as well as which network keys the joining node intends to request

class Security2KEXGet : public Cmd
{
public:
    Security2KEXGet() : Cmd(0x9F, 0x04) {}

    virtual bool IsGet() const override
    {
        return true;
    }
};

// 1. This command is used by a joining node to advertise the network keys which it intends to request from the including node. The including node subsequently grants keys which may be exchanged once a temporary secure channel has been established
// 2. After establishment of the temporary secure channel, the including node uses this command to confirm the set of keys that the joining node intends to request

class Security2KEXReport : public Cmd
{
public:
    Security2KEXReport() : Cmd(0x9F, 0x05), properties(0), KEXschemes(0x2), ECDHprofiles(0x1), keys(0) {}

    virtual bool IsReport() const override
    {
        return true;
    }

    virtual std::vector<uint8_t> GetEncoded(unsigned int reserveAdvance = 0) const override;
    virtual bool Decode(const std::vector<uint8_t>& packet, unsigned int pos = 0) override;

    // If this flag is set to ‘1’, the fields of this command MUST be a copy of the KEX Report received prior to the establishment of the temporary secure channel
    //the purpose of echoing only, reserved set bits and the reserved field MUST NOT be ignored or set to zero, but MUST be echoed back as received
    bool isEcho() const { return properties & 0x1; }
    void setEcho() { properties |= 0x1; }

    // CSA = client side authentication
    // If this flag is set, the joining node is requesting the use of CSA
    // This flag MUST be set to 0 if none of the S2 Authenticated and S2 Access Control Security Classes are requested
    // This flag MUST be set to 0 if the sending node has a DSK label printed on itself
    // This flag MUST be set to 1 by a node only if it has been OTA firmware upgraded to support S2 and requests S2 Authenticated or S2 Access Control Security Class
    bool isRequestCSA() const { return properties & 0x2; }
    void setRequestCSA() { properties |= 0x2; }

    bool S0LegacyRequested() const { return keys & 0x80; }
    bool S20Requested() const { return keys & 0x1; }
    bool S21Requested() const { return keys & 0x2; }
    bool S22Requested() const { return keys & 0x4; }

    uint8_t properties;
    uint8_t KEXschemes;
    uint8_t ECDHprofiles;
    uint8_t keys;
};

// 1. During initial key exchange this command is used by an including node to grant network keys to a joining node. The joining node subsequently requests the granted keys once a temporary secure channel has been established
// The including node MUST send the command non-securely
// 2. After establishment of the temporary secure channel, the joining node issues this command to the including node to securely state its intention to request the keys that were granted previously
// The joining node MUST send the command securely via the temporary secure channel, i.e. encapsulated using the TempKeyCCM and TempPersonalizationString

class Security2KEXSet : public Cmd
{
public:
    Security2KEXSet() : Cmd(0x9F, 0x06), properties(0), KEXscheme(0x2), ECDHprofile(0x1), keys(0) {}

    virtual bool IsSet() const override
    {
        return true;
    }

    virtual std::vector<uint8_t> GetEncoded(unsigned int reserveAdvance = 0) const override;
    virtual bool Decode(const std::vector<uint8_t>& packet, unsigned int pos = 0) override;

    bool isEcho() const { return properties & 0x1; }
    void setEcho() { properties |= 0x1; }

    bool isRequestCSA() const { return properties & 0x2; }
    void setRequestCSA() { properties |= 0x2; }

    bool S0LegacySet() const { return keys & 0x80; }
    bool S20Set() const { return keys & 0x1; }
    bool S21Set() const { return keys & 0x2; }
    bool S22Set() const { return keys & 0x4; }

    uint8_t properties;
    uint8_t KEXscheme;
    uint8_t ECDHprofile;
    uint8_t keys;
};

class Security2KEXFail : public Cmd
{
public:
    Security2KEXFail() : Cmd(0x9F, 0x07), failType(0) {}

    virtual std::vector<uint8_t> GetEncoded(unsigned int reserveAdvance = 0) const override;
    virtual bool Decode(const std::vector<uint8_t>& packet, unsigned int pos = 0) override;

    uint8_t failType;
};

class Security2PublicKeyReport : public Cmd
{
public:
    Security2PublicKeyReport() : Cmd(0x9F, 0x08), properties(0) {}

    virtual bool IsReport() const override
    {
        return true;
    }

    virtual std::vector<uint8_t> GetEncoded(unsigned int reserveAdvance = 0) const override;
    virtual bool Decode(const std::vector<uint8_t>& packet, unsigned int pos = 0) override;

    bool isIncludingNode() const { return properties & 0x1; }
    void setIncludingNode(bool val = true) { if (val) properties = 1; else properties = 1; }

    uint8_t properties;

    //Device Specific ECDH Public Key of the sending node
    // The public key MUST be unique for each node. The length of this field is determined by the chosen ECDH profile

    // If Controller-Side Authentication is used, the DSK bytes 1..2 MUST be obfuscated with zeros (0x00) by the joining node
    // If Client-Side Authentication (CSA) is used, the DSK bytes 1..4 MUST be obfuscated with zeros (0x00) by the including node.

    // If no authentication is used (S2 Unauthenticated and/or S0 classes are granted only), both joining and including nodes ECDH Public Keys MUST be transmitted in their integrality
    std::vector<uint8_t> ECDHPublicKey;
};


class Security2NetworkKeyGet : public Cmd
{
public:
    Security2NetworkKeyGet() : Cmd(0x9F, 0x09), requestedKey(0) {}

    virtual bool IsGet() const override
    {
        return true;
    }

    virtual std::vector<uint8_t> GetEncoded(unsigned int reserveAdvance = 0) const override;
    virtual bool Decode(const std::vector<uint8_t>& packet, unsigned int pos = 0) override;

    bool S0LegacyRequested() const { return requestedKey & 0x80; }
    bool S20Requested() const { return requestedKey & 0x1; }
    bool S21Requested() const { return requestedKey & 0x2; }
    bool S22Requested() const { return requestedKey & 0x4; }

    // Only one key MUST be requested at a time, i.e. only 1 bit MUST be set to ‘1’
    uint8_t requestedKey;
};


class Security2NetworkKeyReport : public Cmd
{
public:
    Security2NetworkKeyReport() : Cmd(0x9F, 0x0A), grantedKey(0) {}

    virtual bool IsReport() const override
    {
        return true;
    }

    virtual std::vector<uint8_t> GetEncoded(unsigned int reserveAdvance = 0) const override;
    virtual bool Decode(const std::vector<uint8_t>& packet, unsigned int pos = 0) override;

    // Only one key MUST be requested at a time, i.e. only 1 bit MUST be set to ‘1’
    uint8_t grantedKey;
    std::array<uint8_t, 16> key;
};

//This command is used by a joining node to verify a newly exchanged key with the including node
//This command MUST be sent security encapsulated using the Key that was just exchanged and MUST be encrypted using the derived KeyCCM and PersonalizationString
//The Security 2 Transfer End Command MUST be returned in response to this command unless it is to be ignored

class Security2NetworkKeyVerify : public Cmd
{
public:
    Security2NetworkKeyVerify() : Cmd(0x9F, 0x0B) {}

    virtual bool IsGet() const override
    {
        return true;
    }
};

// The joining node MUST NOT consider the actual key exchange to be complete until a Security 2 Transfer End command has been received from the including node

class Security2TransferEnd : public Cmd
{
public:
    Security2TransferEnd() : Cmd(0x9F, 0x0C), properties(0) {}

    virtual bool IsReport() const override
    {
        return true;
    }

    bool isKeyVerified() const { return properties & 0x2; }
    void setKeyVerified() { properties |= 0x2; }

    bool isKeyRequestComplete() const { return properties & 0x1; }
    void setKeyRequestComplete() { properties |= 0x1; }

    virtual std::vector<uint8_t> GetEncoded(unsigned int reserveAdvance = 0) const override;
    virtual bool Decode(const std::vector<uint8_t>& packet, unsigned int pos = 0) override;

    uint8_t properties;
};

//*********************************************************************************************
// SECURITY DISCOVERY COMMANDS

class Security2CommandsSupportedGet : public Cmd
{
public:
    Security2CommandsSupportedGet() : Cmd(0x9F, 0x0D) {}

    virtual bool IsGet() const override
    {
        return true;
    }
};

// This command is used to advertise the commands that a joining node supports via secure communication. Security 2 encryption MUST be used when transmitting this command
// Transport Service segmentation MUST be used if the command is longer than the available payload length of a single Z-Wave MAC frame

// The Security 0 and Security 2 Command Class MUST NOT be advertised in this command The Transport Service Command Class MUST NOT be advertised in this command

// A sending node MAY terminate the list of supported command classes with the COMMAND_CLASS_MARK command class identifier
// A receiving node MUST stop parsing the list of supported command classes if it detects the COMMAND_CLASS_MARK command class identifier

class Security2CommandsSupportedReport : public Cmd
{
public:
    Security2CommandsSupportedReport() : Cmd(0x9F, 0x0E) {}

    virtual bool IsReport() const override
    {
        return true;
    }

    virtual std::vector<uint8_t> GetEncoded(unsigned int reserveAdvance = 0) const override;
    virtual bool Decode(const std::vector<uint8_t>& packet, unsigned int pos = 0) override;

    std::vector<uint8_t> commands;
};


//*********************************************************************************************
// TRANSPORT COMMANDS

// A node supporting the Transport Service Command Class, version 2
// MUST always advertise this Command Class in its NIF, regardless of the inclusion status and security bootstrapping outcome
// MUST NOT advertise this Command Class in its S0/S2 Supported Command Class list or in the Multi Channel End Point capabilities

// Z-Wave does not offer much documentation about this, just describes how they should be used, briefly
// that is, a normal sequence, sequences with failures...
// they refer to: "ITU-T Recommendation G.9959 (01/2015), Short range narrow-band digital radiocommunication transceivers – PHY, MAC, SAR and LLC layer specifications." for the details
// commands fields are indeed described there

// The transport service MUST be used only if the payload does not fit in the Z-Wave MAC frame size


// this sends the first segment, initiating a transport session
// each time a segment is received, a timer is initiated
// if that timer times out, a SegmentRequest(datagram offset) is sent with the position of the first byte missing, from the receiving node

class TransportFirstSegment : public Cmd
{
public:
    // 0xC0 in the xml file, 0x18 in specs (the same if shifted 3 places to the left)
    TransportFirstSegment() : Cmd(0x55, 0xC0), properties1(0) , datagramSize2(0), properties2(0) {}

    virtual std::vector<uint8_t> GetEncoded(unsigned int reserveAdvance = 0) const override;
    virtual bool Decode(const std::vector<uint8_t>& packet, unsigned int pos = 0) override;

    uint8_t getDatagramSize1() const { return properties1 & 0x07; }

    uint16_t getDatagramSize() const
    {
         uint16_t res = getDatagramSize1();
         res <<= 8;
         res |= datagramSize2;

         return res;
    }

    void setDatagramSize(uint16_t sz)
    {
        datagramSize2 = uint8_t(sz & 0xff);
        properties1 = uint8_t(sz >> 8);
    }

    bool getExt() const { return properties2 & 0x08; }
    void setExt() { properties2 |= 0x08; }

    uint8_t getSessionID() const { return (properties2 & 0xF0) >> 4; }
    void setSessionID(uint8_t id) { properties2 &= 0xf; properties2 |= id << 4; }

    uint8_t properties1;
    uint8_t datagramSize2;
    uint8_t properties2;

    std::vector<uint8_t> headerExtension;
    std::vector<uint8_t> payload;

    //uint16_t frameCheckSeq; // computed and checked on the fly
};


// the session is initiated by the TransportFirstSegment packet, the other segments are sent with this packet

class TransportSubsequentSegment : public Cmd
{
public:
    // 0xE0 in xml file, 0x1C in specs (the same if shifted 3 places to the left)
    TransportSubsequentSegment() : Cmd(0x55, 0xE0), properties1(0), datagramSize2(0), properties2(0), datagramOffset2(0) {}

    virtual std::vector<uint8_t> GetEncoded(unsigned int reserveAdvance = 0) const override;
    virtual bool Decode(const std::vector<uint8_t>& packet, unsigned int pos = 0) override;

    uint8_t getDatagramSize1() const { return properties1 & 0x07; }
    uint16_t getDatagramSize() const
    {
         uint16_t res = getDatagramSize1();
         res <<= 8;
         res |= datagramSize2;

         return res;
    }

    void setDatagramSize(uint16_t sz)
    {
        datagramSize2 = uint8_t(sz & 0xff);
        properties1 = uint8_t(sz >> 8);
    }

    bool getExt() const { return properties2 & 0x08; }
    void setExt() { properties2 |= 0x08; }

    uint8_t getSessionID() const { return (properties2 & 0xF0) >> 4; }
    void setSessionID(uint8_t id) { properties2 &= 0xf; properties2 |= id << 4; }

    uint8_t getDatagramOffset1() const { return properties2 & 0x07; }
    void setDatagramOffset1(uint8_t off) { properties2 &= 0xf8; properties2 |= off & 0x07; }

    uint16_t getDatagramOffset() const
    {
        uint16_t res = getDatagramOffset1();
        res <<= 8;
        res |= datagramOffset2;

        return res;
    }

    void setDatagramOffset(uint16_t off)
    {
        setDatagramOffset1(off >> 8);
        datagramOffset2 = off & 0xff;
    }

    uint8_t properties1;
    uint8_t datagramSize2;
    uint8_t properties2;
    uint8_t datagramOffset2;

    std::vector<uint8_t> headerExtension;
    std::vector<uint8_t> payload;
    //uint16_t checksum; // computed and checked on the fly
};


// this is sent by the receiving node after all segments are received

class TransportSegmentComplete : public Cmd
{
public:
    // 0xE8 in xml file, 0x1D in specs (the same if this is shifted with 3)
    TransportSegmentComplete() : Cmd(0x55, 0xE8), properties(0) {}

    virtual std::vector<uint8_t> GetEncoded(unsigned int reserveAdvance = 0) const override;
    virtual bool Decode(const std::vector<uint8_t>& packet, unsigned int pos = 0) override;

    uint8_t getSessionID() const { return (properties & 0xF0) >> 4; }
    void setSessionID(uint8_t id) { properties &= 0xf; properties |= id << 4; }

    uint8_t properties;
};


// this is sent by the receiving node if the timeout fires
// to request the first missing segment
// or if a segment is missing after receiving a segment

class TransportSegmentRequest : public Cmd
{
public:
    // 0xC8 in xml file, 0x19 in specs (the same if shifted 3 places to the left)
    TransportSegmentRequest() : Cmd(0x55, 0xC8), properties(0), datagramOffset2(0) {}

    virtual std::vector<uint8_t> GetEncoded(unsigned int reserveAdvance = 0) const override;
    virtual bool Decode(const std::vector<uint8_t>& packet, unsigned int pos = 0) override;

    uint8_t getSessionID() const { return (properties & 0xF0) >> 4; }
    void setSessionID(uint8_t id) { properties &= 0xf; properties |= id << 4; }

    uint8_t getDatagramOffset1() const { return properties & 0x07; }
    void setDatagramOffset1(uint8_t off) { properties &= 0xf8; properties |= off & 0x07; }

    uint16_t getDatagramOffset() const
    {
        uint16_t res = getDatagramOffset1();
        res <<= 8;
        res |= datagramOffset2;

        return res;
    }

    void setDatagramOffset(uint16_t off)
    {
        setDatagramOffset1(off >> 8);
        datagramOffset2 = off & 0xff;
    }

    uint8_t properties;
    uint8_t datagramOffset2;
};

// used to indicate that a segment is missing on the receiving end, for example if the first segment is not received
// SegmentWait(Pending segments=0) is sent if the first 'seen' packet is a TransportSubsequentSegment (that it, the session is not initiated on the receiving end)
// apparently in such a case the transmission should be restarted

class TransportSegmentWait : public Cmd
{
public:
    // 0xF0 in xml file, 0x1E in specs (the same if shifted 3 places to the left)
    TransportSegmentWait() : Cmd(0x55, 0xF0), pendingFragments(0) {}

    virtual std::vector<uint8_t> GetEncoded(unsigned int reserveAdvance = 0) const override;
    virtual bool Decode(const std::vector<uint8_t>& packet, unsigned int pos = 0) override;

    uint8_t pendingFragments;
};




//*********************************************************************************************
// SUPERVISION COMMANDS

// The Supervision Command Class SHOULD be used for S2 delivery acknowledgement. Only the intended receiver can respond correctly to a Supervision Get command.
// An application SHOULD use the Supervision Command Class for delivery acknowledgement of Security 2 Encapsulated commands
// The S2 Transport Layer MUST NOT provide retransmission if the security layer discards a message due to SPAN synchronization failure or failed authentication

class SupervisionGet : public Cmd
{
public:
    SupervisionGet() : Cmd(0x6C, 0x01), properties(0), encapLen(0) {}

    virtual bool IsGet() const override
    {
        return true;
    }

    virtual std::vector<uint8_t> GetEncoded(unsigned int reserveAdvance = 0) const override;
    virtual bool Decode(const std::vector<uint8_t>& packet, unsigned int pos = 0) override;

    // 0 = only return a report now, 1 = return a report now and more later if needed
    bool getStatusUpdates() const { return properties & 0x80; }
    void setStatusUpdates() { properties |= 0x80; }

    // A sending node MUST increment this field each time a new unique Supervision Get Command is issued
    // A receiving node MUST ignore duplicate singlecast commands having the same Session ID
    uint8_t getSessionID() const { return properties & 0x3F; }
    void setSessionID(uint8_t id) { properties |= id & 0x3F; }

    uint8_t properties;
    uint8_t encapLen;
    std::vector<uint8_t> encapCommand;
};


class SupervisionReport : public Cmd
{
public:
    SupervisionReport() : Cmd(0x6C, 0x02), properties(0), status(0xff), duration(0) {}

    virtual bool IsReport() const override
    {
        return true;
    }

    virtual std::vector<uint8_t> GetEncoded(unsigned int reserveAdvance = 0) const override;
    virtual bool Decode(const std::vector<uint8_t>& packet, unsigned int pos = 0) override;

    // This field is used to advertise if more Supervision Reports follow for the actual Session ID
    // 0 - the last report, 1 - more will follow
    bool getMoreStatusUpdates() const { return properties & 0x80; }
    void setMoreStatusUpdates() { properties |= 0x80; }

    // A sending node MUST increment this field each time a new unique Supervision Get Command is issued
    // A receiving node MUST ignore duplicate singlecast commands having the same Session ID
    uint8_t getSessionID() const { return properties & 0x3F; }
    void setSessionID(uint8_t id) { properties |= id & 0x3F; }

    uint8_t properties;
    uint8_t status; // 0 - no support, 1 - working, 2 - fail, 0xff - success
    uint8_t duration;
};



//*********************************************************************************************
// HELPER CLASSES
//*********************************************************************************************

// AES-128 CTR_DRBG - deterministic random bits generator based on AES bloc cipher
// Requirements: no derivation function, no reseeding counter, personalization string 0x00 32 times, output len 16 bytes

// the detailed documentation is in: NIST Special Publication 800-90A, Revision 1
// Recommendation for Random Number Generation Using Deterministic Random Bit Generators

// See: 10.2 DRBG Mechanism Based on Block Ciphers,
// 10.2.1 CTR_DRBG
// 10.2.1.2 The Update Function (CTR_DRBG_Update)
// 10.2.1.3 Instantiation of CTR_DRBG
// 10.2.1.3.1 Instantiation When a Derivation Function is Not Used
// 10.2.1.5 Generating Pseudorandom Bits Using CTR_DRBG
// 10.2.1.5.1 Generating Pseudorandom Bits When a Derivation Function is Not Used

class PRNG
{
protected:
    std::array<uint8_t, 32> m_seed;

    std::vector<uint8_t> K; // key - updated each time a predetermined number of output block bits are generated
    std::vector<uint8_t> V; // value - updated each time another 128 bits of output are produced

    std::mutex m; // might be called from different threads, better protect the access

    void IncrementV();
    void CTR_DRBG_Update(bool useSeed = true); // will change K & V - he documentation says it might have additional input, but I don't think that's used in S2
public:
    PRNG() : K(16, 0), V(16, 0) {} // don't use it uninitialized!
    PRNG(const std::array<uint8_t, 32>& seed, const std::vector<uint8_t>& pstring = std::vector<uint8_t>()); // seedlen = outlen + keylen

    void ReInit(const std::array<uint8_t, 32>& seed, const std::vector<uint8_t>& pstring = std::vector<uint8_t>());
    void ReSeed(const std::array<uint8_t, 32>& seed, const std::vector<uint8_t>& pstring = std::vector<uint8_t>());


    std::vector<uint8_t> getRandom(uint8_t blocks = 1); // returns 16 bytes, the documentation says it might have additional input, but I don't think that's used in S2
};


// All CKDF functions are based on AES128-CMAC

class AESCMAC
{
public:
    static std::vector<uint8_t> CMAC(const std::vector<uint8_t>& ConstantPRK, const std::vector<uint8_t>& input);
};


// Elliptic Curve Diffie Hellman

// needs more tests
// I simulated a key exchange between two such objects by passing each other the public key
// and I got a common shared secret

// the public key for an added device is a dsk that is typically written on the back of the device
// The first 2 bytes of the public key of the joining node are obfuscated when requesting access to the “S2 Access Control” or “S2 Authenticated” class
// except for a joining node requesting to join only the S2 Unauthenticated Class, such node sends the full dsk
// those two bytes must be provided by the user when he requests node addition (maybe along with some other bytes to be checked against dsk?)
// those two bytes from the user are used to replace the ones received from the added node
// note: the dsk text is in decimal, must be converted to hexadecimal from the user input digits, the pin is underlined in the dsk key from the back of the device

// the ones called KeyCCM are used for encryption, the personalization strings are used for seeding the nonce pnrg

class ECDH
{
private:
    std::vector<uint8_t> privateKey;

    static bool DiffieHellman(const std::vector<uint8_t>& privatek, const std::vector<uint8_t>& publick, std::vector<uint8_t>& sharedk);

    std::vector<uint8_t> CKDF_TempExtract(bool swapKeys);
public:

    std::vector<uint8_t> publicKey;
    std::vector<uint8_t> otherPublicKey; //public key for the other node

    // those are for temporary Authentication, Encryption and Nonce
    // All Permanent Network Key Exchanges are carried out using the temporary symmetric keys
    std::vector<uint8_t> TempKeyCCM;
    std::vector<uint8_t> TempPersonalizationString; // used for seeding pnrg?

    ECDH();

    // for tests, pass a private key (for which there is a known result) in pk, it won't be generated with pnrg
    // TODO: after testing, take the pk parameter out

    // INFO: both key pair generation and shared secret calculations work
    // I checked them with test vectors from referred documentation
    bool GenerateKeyPair(PRNG& prng/*, const std::vector<uint8_t>& pk = std::vector<uint8_t>()*/);
    std::vector<uint8_t> calculateSharedSecret(); // for now, until I test it

    void CKDF_TempExpand(bool swapKeys = false);
};

class PermanentNetworkKey
{
protected:
    std::vector<uint8_t> PNK;

    void CKDF_NetworkKeyExpand();
public:
    PermanentNetworkKey() : PNK(16, 0) {} // don't forget to reset it
    explicit PermanentNetworkKey(const std::vector<uint8_t>& pnk);

    void Reset(const std::vector<uint8_t>& pnk);
    void Reset(const std::array<uint8_t, 16>& pnk);

    // Permanent CCM Keys
    std::vector<uint8_t> KeyCCM;
    std::vector<uint8_t> PersonalizationString;// used for seeding pnrg?
};

// for S0 each time an encrypted packet must be sent, a new nonce must be available (or obtained by requesting it) from the other node
// in S2 pre-agreed nonces are used, that is a node obtains a pre-agreed nonce and uses it to generate nonces out of it
// this means less communication between nodes but also is susceptible to interception & jamming the receiver & delaying - the nonce does not expire, as in the S0 case

// EI = entropy input


class S2Nonces
{
protected:
    PRNG pnrg;

    std::vector<uint8_t> CKDF_MEI_Extract(const std::vector<uint8_t>& senderEI, const std::vector<uint8_t>& receiverEI);
    std::vector<uint8_t> CKDF_MEI_Expand(const std::vector<uint8_t>& NoncePRK);
public:
    S2Nonces() {} // don't forget to reset it
    S2Nonces(const std::vector<uint8_t>& senderEI, const std::vector<uint8_t>& receiverEI, const std::vector<uint8_t>& pstring = std::vector<uint8_t>());

    void Reset(const std::vector<uint8_t>& senderEI, const std::vector<uint8_t>& receiverEI, const std::vector<uint8_t>& pstring = std::vector<uint8_t>());
    std::vector<uint8_t> NextNonce();
};

class SPANEntry
{
public:
    typedef enum
    {
        ECDHTempKey = 0,
        AccessControl,
        Authenticated,
        Unauthenticated,
        S0
    } SecurityKeyType;


    static uint8_t SecurityKeyTypeToLevel(SecurityKeyType type)
    {
        switch(type)
        {
        case Unauthenticated:
            return 1;
        case Authenticated:
            return 2;
        case AccessControl:
            return 3;
        case S0:
        default:
            return 0;
        }

        return 0;
    }

    static SecurityKeyType SecurityLevelToKeyType(uint8_t level)
    {
        switch(level)
        {
        case 1:
            return Unauthenticated;
        case 2:
            return Authenticated;
        case 3:
            return AccessControl;
        case 0:
        default:
            return S0;
        }

        return S0;
    }

    typedef enum
    {
        Free = 0,
        ReceiverEI,
        SPAN
    } NonceType;

    SPANEntry() : sequenceNo(0), securityKey(ECDHTempKey), nonceType(Free), REIfromOther(false), queryingSecurity(false) {}

    SPANEntry(const std::vector<uint8_t>& senderEI, const std::vector<uint8_t>& receiverEI, const std::vector<uint8_t>& pstring = std::vector<uint8_t>())
    : sequenceNo(0), securityKey(ECDHTempKey), nonceType(SPAN), REIfromOther(false), queryingSecurity(false), nonces(senderEI, receiverEI, pstring)
    {
    }

    uint8_t sequenceNo;

    SecurityKeyType securityKey; // 0 = ECDH Temporary Key, 1 = S2.2: Access Control, 2 = S2.1: Authenticated, 3 = S2.0: Unauthenticated, 4 = S0
    NonceType nonceType; // 0 - Table entry is not in use. 1 - Receiver’s Entropy Input (Locally generated), 3 Span state

    std::vector<uint8_t> REI;
    bool REIfromOther;

    bool queryingSecurity;

    S2Nonces nonces;
};


class AAD
{
public:
    AAD() : sender(0), dest(1), homeId(0), msgLen(0), seqNo(0), properties(0) {}

    void setValues(uint32_t homeID, uint8_t sender, const Security2Encapsulation& secEncap);
    std::vector<uint8_t> getAAD() const;

    uint8_t sender;
    uint8_t dest;
    uint32_t homeId;
    uint16_t msgLen;
    // get the following from the security 2 encap:
    uint8_t seqNo;
    uint8_t properties;
    std::vector<uint8_t> extensionData;
};

}


#endif
