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

#include "CmdSecurity2.h"

//#include "../GD.h"

#include <algorithm>

namespace ZWAVECommands
{

// ******************************************************************************************************************************
// Security 2


// ******************************************************************************
// MESSAGE ENCAPSULATION COMMANDS

std::vector<uint8_t> Security2NonceGet::GetEncoded(unsigned int reserveAdvance) const
{
    if (reserveAdvance < 1)
        reserveAdvance = 1;

    std::vector<uint8_t> res = Cmd::GetEncoded(reserveAdvance);

    res[2] = seqNum;

    return res;
}

bool Security2NonceGet::Decode(const std::vector<uint8_t>& packet, unsigned int pos)
{
    if (packet.size() < pos + 3)
        return false;

    if (!Cmd::Decode(packet, pos))
        return false;

    seqNum = packet[pos + 2];

    return true;
}


std::vector<uint8_t> Security2NonceReport::GetEncoded(unsigned int reserveAdvance) const
{
    // 2 - cls & cmd, 2 - seq num & properties + 16 rei
    if (reserveAdvance < 18 && isSPANoutofSync())
        reserveAdvance = 18;
    else if (reserveAdvance < 2 && !isSPANoutofSync())
        reserveAdvance = 2;

    std::vector<uint8_t> res = Cmd::GetEncoded(reserveAdvance);

    res[2] = seqNum;
    res[3] = properties;

    if (isSPANoutofSync())
        std::copy(ReceiversEntropyInput.begin(), ReceiversEntropyInput.end(), res.begin() + 4);

    return res;
}

bool Security2NonceReport::Decode(const std::vector<uint8_t>& packet, unsigned int pos)
{
    if (packet.size() < pos + 4)
        return false;

    if (!Cmd::Decode(packet, pos))
        return false;

    seqNum = packet[pos + 2];
    properties = packet[pos + 3];

    if (isSPANoutofSync())
    {
        if (packet.size() < pos + 20)
            return false;

        std::copy(packet.begin() + pos + 4, packet.begin() + pos + 20, ReceiversEntropyInput.begin());
    }

    return true;
}


void Security2Encapsulation::FillExtensionData()
{
    int extlen = 0;
    for (const Extension& ext : extensions)
        extlen += ext.size();

    extensionData.resize(extlen);

    if (isExtension())
    {
        int index = 0;

        for (const Extension& ext : extensions)
        {
            extensionData[index++] = ext.size();
            extensionData[index++] = ext.properties;
            std::copy(ext.extension.begin(), ext.extension.end(), extensionData.begin() + index);
            index += ext.size() - 2;
        }
    }
}


std::vector<uint8_t> Security2Encapsulation::GetEncoded(unsigned int reserveAdvance) const
{
    int extlen = 0;
    for (const Extension& ext : extensions)
        extlen += ext.size();
    for (const Extension& ext : encryptedExtensions)
        extlen += ext.size();

    if (reserveAdvance < 2 + extlen + CCMCypherText.size() + 8) // 8 for auth tag length
        reserveAdvance = 2 + extlen + CCMCypherText.size() + 8;

    std::vector<uint8_t> res = Cmd::GetEncoded(reserveAdvance);

    res[2] = seqNum;
    res[3] = properties;

    int index = 4;

    if (isExtension())
    {
        for (const Extension& ext : extensions)
        {
            res[index++] = ext.size();
            res[index++] = ext.properties;
            std::copy(ext.extension.begin(), ext.extension.end(), res.begin() + index);
            index += ext.size() - 2;
        }
    }

    // from encryptStart up to the end must be encrypted

    // prepare an object for that, 'this' is read only
    Security2Encapsulation secenc;

    secenc.seqNum = seqNum;
    secenc.properties = properties;
    secenc.extensionData.resize(index - 4);
    std::copy(res.begin() + 4, res.begin() + index, secenc.extensionData.begin());

    const int encryptStart = index;

    if (isEncryptedExtension())
    {
        for (const Extension& ext : encryptedExtensions)
        {
            res[index++] = ext.size();
            res[index++] = ext.properties;
            std::copy(ext.extension.begin(), ext.extension.end(), res.begin() + index);
            index += ext.size() - 2;
        }
    }

    std::copy(CCMCypherText.begin(), CCMCypherText.end(), res.begin() + index);

    // now start encoding
    secenc.msgLen = res.size();

    AAD aadObj;
    aadObj.setValues(homeID, nodeID, secenc);
    std::swap(aadObj.sender, aadObj.dest);

    const std::vector<uint8_t> aad = aadObj.getAAD();
    std::vector<uint8_t> toencrypt(res.begin() + encryptStart, res.begin() + index + CCMCypherText.size());

    //ZWave::GD::out.printInfo("Security 2: S2 encap will encrypt: " + BaseLib::HelperFunctions::getHexString(toencrypt));

    const std::vector<uint8_t> tag = GetAuthenticationTag(keyCCM, nonce, aad, toencrypt);

    {
        std::vector<uint8_t> IV(16);
        std::copy(nonce.begin(), nonce.end(), IV.begin() + 1);
        IV[0] = 1; // flags - just L' = 1

        // counter
        IV[14] = 0x0;
        IV[15] = 0x00;

        BaseLib::Security::Gcrypt gcrypt(GCRY_CIPHER_AES, GCRY_CIPHER_MODE_CTR, 0);
        gcrypt.setKey(keyCCM);
        gcrypt.setCounter(IV);

        std::vector<uint8_t> encTag;
        gcrypt.encrypt(encTag, tag);
        encTag.resize(8);

        IV[15] = 0x01;
        gcrypt.setCounter(IV);
        gcrypt.encrypt(toencrypt.data(), toencrypt.size(), toencrypt.data(), toencrypt.size());
        std::copy(toencrypt.begin(), toencrypt.end(), res.begin() + encryptStart);
        std::copy(encTag.begin(), encTag.end(), res.begin() + index + CCMCypherText.size());
    }

    return res;
}

bool Security2Encapsulation::Decode(const std::vector<uint8_t>& packet, unsigned int pos)
{
    if (packet.size() < pos + 4)
        return false;

    if (!Cmd::Decode(packet, pos))
        return false;

    msgLen = packet.size() - pos;

    seqNum = packet[pos + 2];
    properties = packet[pos + 3];

    extensions.clear();
    encryptedExtensions.clear();
    CCMCypherText.clear();

    unsigned int index = pos + 4;

    const int beg = index;

    if (isExtension())
    {
        do
        {
            if (packet.size() < index + 2)
                return false;
            else if (packet.size() < index + packet[index])
                return false;

            extensions.emplace_back();
            const int length = packet[index];
            extensions.back().properties = packet[index + 1];
            extensions.back().extension.resize(length - 2);

            std::copy(packet.begin() + index + 2, packet.begin() + index + length, extensions.back().extension.begin());

            index += length;
        }
        while(extensions.back().isMoreToFollow());
    }

    const int extlen = index - beg;
    if (extlen > 0)
    {
        extensionData.resize(extlen);
        std::copy(packet.begin() + beg, packet.begin() + index, extensionData.begin());
    }
    else
        extensionData.resize(0);

    // TODO: from here up to the end of the packet must be decrypted
    unsigned int sz = packet.size() - index;
    encrypted.resize(sz);
    std::copy(packet.begin() + index, packet.end(), encrypted.begin());

    return true;
}


std::vector<uint8_t> Security2Encapsulation::GetAuthenticationTag(const std::vector<uint8_t>& keyCCM, const std::vector<uint8_t>& nonce, const std::vector<uint8_t>& aad, const std::vector<uint8_t>& toencrypt)
{
    // The first step is to compute the authentication field T.  This is done using CBC-MAC [MAC]
    std::vector<uint8_t> authBlocks(16 + 2);
    authBlocks.reserve(16 + 2 + aad.size() + toencrypt.size() + 30);

    authBlocks[0] = 64 + 8 * (8 - 2) / 2 + 1; // flags
    std::copy(nonce.begin(), nonce.end(), authBlocks.begin() + 1);

    const uint16_t enclen = static_cast<uint16_t>(toencrypt.size());
    const uint16_t aadlen = static_cast<uint16_t>(aad.size());
    authBlocks[14] = (enclen >> 8) & 0xff;
    authBlocks[15] = enclen & 0xff;
    authBlocks[16] = (aadlen >> 8) & 0xff;
    authBlocks[17] = aadlen & 0xff;

    authBlocks.insert(authBlocks.end(), aad.begin(), aad.end());

    int complete = 16 - authBlocks.size() % 16;
    if (complete < 16)
        authBlocks.resize(authBlocks.size() + complete, 0);

    authBlocks.insert(authBlocks.end(), toencrypt.begin(), toencrypt.end());
    complete = 16 - authBlocks.size() % 16;
    if (complete < 16)
        authBlocks.resize(authBlocks.size() + complete, 0);

    //ZWave::GD::out.printInfo("Security 2: Auth blocks: " + BaseLib::HelperFunctions::getHexString(authBlocks));

    std::vector<uint8_t> res(16);

    try
    {
        BaseLib::Security::Gcrypt gcrypt(GCRY_CIPHER_AES, GCRY_CIPHER_MODE_CBC, GCRY_CIPHER_CBC_MAC);
        gcrypt.setKey(keyCCM);
        gcrypt.encrypt(res.data(), res.size(), authBlocks.data(), authBlocks.size());
    }
    catch(...)
    {
        res.resize(0);
        return res;
    }


    // try the ugly method
    // this is the same as above, but I had to try to be sure!
    // this is what's described in RFC3610, it gets the same tag as the above, but for some reason it's not the same as the one from decryption
    // my guess is that the authBlocks are missing something
    /*
    {
        BaseLib::Security::Gcrypt gcrypt(GCRY_CIPHER_AES, GCRY_CIPHER_MODE_ECB, 0);
        gcrypt.setKey(keyCCM);

        gcrypt.encrypt(res.data(), 16, authBlocks.data(), 16);

        for (int i = 1; i < authBlocks.size() / 16; ++i)
        {
            std::vector<uint8_t> X(16);
            for (int v = 0; v < 16; ++v)
                X[v] = res[v] ^ authBlocks[16 * i + v];

            gcrypt.encrypt(res.data(), 16, X.data(), 16);
        }
    }
    */

    //res = AESCMAC::CMAC(keyCCM, authBlocks);

    //ZWave::GD::out.printInfo("Security 2: whole CMAC: " + BaseLib::HelperFunctions::getHexString(res));

    res.resize(8);

    //ZWave::GD::out.printInfo("Security 2: CMAC: " + BaseLib::HelperFunctions::getHexString(res));

    return res;
}



bool Security2Encapsulation::Decrypt(const std::vector<uint8_t>& pkeyCCM, const std::vector<uint8_t>& pnonce, const std::vector<uint8_t>& aad)
{
    if (pnonce.empty() || 13 != pnonce.size() || encrypted.size() < 8)
        return false;

    // decrypt it

    // TODO: Does not work, needs AAD, too also needs to be authenticated, too
    // apparently gcrypt supports it, but I don't know yet how
    try
    {
        // The first choice is M, the size of the authentication field. M = 8 from the documentation
        // The second choice is L, the size of the length field. L = 2 from the documentation

        // needs a key and a nonce, the nonce length is 15 - L = 13

        // M     Number of octets in authentication field  3 bits   Value = (M-2)/2 = 3
        // L     Number of octets in length field          3 bits   Value = L-1 = 1

        // aad = Additional authenticated data, authenticated but not encrypted, not included in the encrypted data

        // try first to decrypt it the 'normal' way, it should work

        // "To encrypt the message data we use Counter (CTR) mode."

        std::vector<uint8_t> out(encrypted.size() - 8); // no need for the tag space
        std::vector<uint8_t> res;
        const std::vector<uint8_t> tag(encrypted.begin() + encrypted.size() - 8, encrypted.end());

        {
            std::vector<uint8_t> IV(16);
            std::copy(pnonce.begin(), pnonce.end(), IV.begin() + 1);
            IV[0] = 1; // flags - just L' = 1

            // counter
            IV[14] = 0x0;
            IV[15] = 0x01; // apparently it starts from one, at least in examples in the RFC

            BaseLib::Security::Gcrypt gcrypt(GCRY_CIPHER_AES, GCRY_CIPHER_MODE_CTR, 0);
            gcrypt.setKey(pkeyCCM);
            gcrypt.setCounter(IV);

            gcrypt.decrypt(out.data(), out.size(), encrypted.data(), encrypted.size() - 8);

            //ZWave::GD::out.printInfo("Security 2: Decryption: " + BaseLib::HelperFunctions::getHexString(out));

            // INFO: decryption works!
            res = GetAuthenticationTag(pkeyCCM, pnonce, aad, out); // CCM in clear, must be encrypted - this is correct!

            //ZWave::GD::out.printInfo("Security 2: CMAC: " + BaseLib::HelperFunctions::getHexString(res));

            IV[15] = 0;
            gcrypt.setCounter(IV);
            gcrypt.encrypt(res.data(), 16, res.data(), 16);

            //ZWave::GD::out.printInfo("Security 2: Encrypted Res: " + BaseLib::HelperFunctions::getHexString(res));
        }

        //ZWave::GD::out.printInfo("Security 2: Tag: " + BaseLib::HelperFunctions::getHexString(tag));

        if (res == tag)
        {
            // only if it's authenticated
            authFailed = false;
            encrypted = out;
        }
        else
        {
            authFailed = true;
            return false;
        }
    }
    catch(...)
    {
        return false;
    }


    unsigned int index = 0;
    if (isEncryptedExtension())
    {
        do
        {
            if (encrypted.size() < index + 2)
                return false;
            else if (encrypted.size() < index + encrypted[index])
                return false;

            encryptedExtensions.emplace_back();
            const int length = encrypted[index];
            encryptedExtensions.back().properties = encrypted[index + 1];
            encryptedExtensions.back().extension.resize(length - 2);

            std::copy(encrypted.begin() + index + 2, encrypted.begin() + index + length, encryptedExtensions.back().extension.begin());

            index += length;
        }
        while(encryptedExtensions.back().isMoreToFollow());
    }

    const unsigned int sz = encrypted.size() - index;
    CCMCypherText.resize(sz);

    std::copy(encrypted.begin() + index, encrypted.end(), CCMCypherText.begin());

    return true;
}


// ***********************************************************************************************************
// KEY EXCHANGE COMMANDS


std::vector<uint8_t> Security2KEXReport::GetEncoded(unsigned int reserveAdvance) const
{
    if (reserveAdvance < 4)
        reserveAdvance = 4;

    std::vector<uint8_t> res = Cmd::GetEncoded(reserveAdvance);

    res[2] = properties;
    res[3] = KEXschemes;
    res[4] = ECDHprofiles;
    res[5] = keys;

    return res;
}

bool Security2KEXReport::Decode(const std::vector<uint8_t>& packet, unsigned int pos)
{
    if (packet.size() < pos + 6)
        return false;

    if (!Cmd::Decode(packet, pos))
        return false;

    properties = packet[pos + 2];
    KEXschemes = packet[pos + 3];
    ECDHprofiles = packet[pos + 4];
    keys = packet[pos + 5];

    return true;
}


std::vector<uint8_t> Security2KEXSet::GetEncoded(unsigned int reserveAdvance) const
{
    if (reserveAdvance < 4)
        reserveAdvance = 4;

    std::vector<uint8_t> res = Cmd::GetEncoded(reserveAdvance);

    res[2] = properties;
    res[3] = KEXscheme;
    res[4] = ECDHprofile;
    res[5] = keys;

    return res;
}

bool Security2KEXSet::Decode(const std::vector<uint8_t>& packet, unsigned int pos)
{
    if (packet.size() < pos + 6)
        return false;

    if (!Cmd::Decode(packet, pos))
        return false;

    properties = packet[pos + 2];
    KEXscheme = packet[pos + 3];
    ECDHprofile = packet[pos + 4];
    keys = packet[pos + 5];

    return true;
}


std::vector<uint8_t> Security2KEXFail::GetEncoded(unsigned int reserveAdvance) const
{
    if (reserveAdvance < 1)
        reserveAdvance = 1;

    std::vector<uint8_t> res = Cmd::GetEncoded(reserveAdvance);

    res[2] = failType;

    return res;
}

bool Security2KEXFail::Decode(const std::vector<uint8_t>& packet, unsigned int pos)
{
    if (packet.size() < pos + 3)
        return false;

    if (!Cmd::Decode(packet, pos))
        return false;

    failType = packet[pos + 2];

    return true;
}

std::vector<uint8_t> Security2PublicKeyReport::GetEncoded(unsigned int reserveAdvance) const
{
    if (reserveAdvance < 1 + ECDHPublicKey.size())
        reserveAdvance = 1 + ECDHPublicKey.size();

    std::vector<uint8_t> res = Cmd::GetEncoded(reserveAdvance);

    res[2] = properties;

    std::copy(ECDHPublicKey.begin(), ECDHPublicKey.end(), res.begin() + 3);

    return res;
}

bool Security2PublicKeyReport::Decode(const std::vector<uint8_t>& packet, unsigned int pos)
{
    if (packet.size() < pos + 3)
        return false;

    if (!Cmd::Decode(packet, pos))
        return false;

    properties = packet[pos + 2];

    const int len = std::min(static_cast<int>(packet.size() - pos - 3), 32); // 2 for class + cmd and 1 for properties

    ECDHPublicKey.resize(len);
    const unsigned int index = pos + 3;

    std::copy(packet.begin() + index, packet.begin() + index + len, ECDHPublicKey.begin());

    return true;
}

std::vector<uint8_t> Security2NetworkKeyGet::GetEncoded(unsigned int reserveAdvance) const
{
    if (reserveAdvance < 1)
        reserveAdvance = 1;

    std::vector<uint8_t> res = Cmd::GetEncoded(reserveAdvance);

    res[2] = requestedKey;

    return res;
}

bool Security2NetworkKeyGet::Decode(const std::vector<uint8_t>& packet, unsigned int pos)
{
    if (packet.size() < pos + 3)
        return false;

    if (!Cmd::Decode(packet, pos))
        return false;

    requestedKey = packet[pos + 2];

    return true;
}


std::vector<uint8_t> Security2NetworkKeyReport::GetEncoded(unsigned int reserveAdvance) const
{
    if (reserveAdvance < 17)
        reserveAdvance = 17;

    std::vector<uint8_t> res = Cmd::GetEncoded(reserveAdvance);

    res[2] = grantedKey;

    std::copy(key.begin(), key.end(), res.begin() + 3);

    return res;
}

bool Security2NetworkKeyReport::Decode(const std::vector<uint8_t>& packet, unsigned int pos)
{
    if (packet.size() < pos + 19)
        return false;

    if (!Cmd::Decode(packet, pos))
        return false;

    grantedKey = packet[pos + 2];

    std::copy(packet.begin() + pos + 3, packet.begin() + pos + 19, key.begin());

    return true;
}

std::vector<uint8_t> Security2TransferEnd::GetEncoded(unsigned int reserveAdvance) const
{
    if (reserveAdvance < 1)
        reserveAdvance = 1;

    std::vector<uint8_t> res = Cmd::GetEncoded(reserveAdvance);

    res[2] = properties;

    return res;
}

bool Security2TransferEnd::Decode(const std::vector<uint8_t>& packet, unsigned int pos)
{
    if (packet.size() < pos + 3)
        return false;

    if (!Cmd::Decode(packet, pos))
        return false;

    properties = packet[pos + 2];

    return true;
}



//*********************************************************************************************
// SECURITY DISCOVERY COMMANDS

std::vector<uint8_t> Security2CommandsSupportedReport::GetEncoded(unsigned int reserveAdvance) const
{
    if (reserveAdvance < commands.size())
        reserveAdvance = commands.size();

    std::vector<uint8_t> res = Cmd::GetEncoded(reserveAdvance);

    std::copy(commands.begin(), commands.end(), res.begin() + 2);

    return res;
}

bool Security2CommandsSupportedReport::Decode(const std::vector<uint8_t>& packet, unsigned int pos)
{
    if (packet.size() < pos + 2)
        return false;

    if (!Cmd::Decode(packet, pos))
        return false;

    const int len = packet.size() - pos - 2; // 2 for class + cmd
    commands.resize(len);
    const unsigned int index = pos + 2;

    std::copy(packet.begin() + index, packet.end(), commands.begin());

    return true;
}

//*********************************************************************************************
// TRANSPORT COMMANDS

std::vector<uint8_t> TransportFirstSegment::GetEncoded(unsigned int reserveAdvance) const
{
    const uint8_t hlen = uint8_t(headerExtension.size());

    const bool hasExt = getExt();
    // 2 bytes for datagram size and props, one more if extension, 2 bytes for crc
    if (reserveAdvance < (hasExt ? 5 + hlen : 4) + payload.size())
        reserveAdvance = (hasExt ? 5 + hlen : 4) + payload.size();

    std::vector<uint8_t> res = Cmd::GetEncoded(reserveAdvance);

    res[1] |= properties1 & 0x7; // payload in the command byte

    res[2] = datagramSize2;
    res[3] = properties2;

    if (hasExt)
    {
        res[4] = hlen;

        std::copy(headerExtension.begin(), headerExtension.begin() + hlen, res.begin() + 5);
        std::copy(payload.begin(), payload.end(), res.begin() + 5 + hlen);
    }
    else
        std::copy(payload.begin(), payload.end(), res.begin() + 4);

    const int index = (hasExt ? hlen + 5 : 4) + payload.size();

    const uint16_t frameCheckSeq = Crc16Encap::CalcCrc(res, false);
    res[index] = frameCheckSeq >> 8;
    res[index + 1] = frameCheckSeq & 0xff;

    return res;
}

bool TransportFirstSegment::Decode(const std::vector<uint8_t>& packet, unsigned int pos)
{
    if (packet.size() < pos + 6) // 2 = class + cmd, 2 = datagram sz, props, 2 = crc
        return false;

    const uint8_t savePos = pos;
    const uint8_t saveCmdByte = packet[pos + 1];

    // workaround for the const packet
    std::vector<uint8_t> commandClassPack(2);
    commandClassPack[0] = packet[pos];
    commandClassPack[1] = saveCmdByte & 0xF8;

    if (!Cmd::Decode(commandClassPack, 0))
        return false;

    properties1 = saveCmdByte & 0x7;

    datagramSize2 = packet[pos + 2];
    properties2 = packet[pos + 3];

    if (getExt())
    {
        const uint8_t headerExtLen = packet[pos + 4];

        headerExtension.resize(headerExtLen);

        if (packet.size() < pos + 5 + headerExtLen)
            return false;

        std::copy(packet.begin() + pos + 5, packet.begin() + pos + 5 + headerExtLen, headerExtension.begin());

        pos += 5 + headerExtLen;
    }
    else
    {
        headerExtension.resize(0);
        pos += 4;
    }

    if (pos >= packet.size() - 2)
        return false;

    payload.resize(packet.size() - pos - 2);
    std::copy(packet.begin() + pos, packet.begin() + packet.size() - 2, payload.begin());

    uint16_t frameCheckSeq = packet[packet.size() - 2];
    frameCheckSeq <<= 8;
    frameCheckSeq |= packet[packet.size() - 1];

    uint16_t crc16 = 0;
    if (savePos > 0)
    {
        std::vector<uint8_t> pack(packet.begin() + savePos, packet.end());
        crc16 = Crc16Encap::CalcCrc(pack, false);
    }
    else
        crc16 = Crc16Encap::CalcCrc(packet, false);

    if (frameCheckSeq != crc16)
        return false;

    return true;
}


std::vector<uint8_t> TransportSubsequentSegment::GetEncoded(unsigned int reserveAdvance) const
{
    const bool hasExt = getExt();
    const uint8_t hlen = uint8_t(headerExtension.size());

    // 5 from 3 = datagram sz, props, off, 2 = checksum
    if (reserveAdvance < (hasExt ? 6 + hlen : 5) + payload.size())
        reserveAdvance = (hasExt ? 6 + hlen : 5) + payload.size();

    std::vector<uint8_t> res = Cmd::GetEncoded(reserveAdvance);

    res[1] |= properties1 & 0x7;
    res[2] = datagramSize2;
    res[3] = properties2;
    res[4] = datagramOffset2;

    int pos = 5;
    if (hasExt)
    {
        res[pos] = hlen;
        std::copy(headerExtension.begin(), headerExtension.end(), res.begin() + pos + 1);
        pos += hlen + 1;
    }

    std::copy(payload.begin(), payload.end(), res.begin() + pos);
    pos += payload.size();

    const uint16_t checksum = Crc16Encap::CalcCrc(res, false);
    res[pos] = checksum >> 8;
    res[pos + 1] = checksum & 0xff;

    return res;
}

bool TransportSubsequentSegment::Decode(const std::vector<uint8_t>& packet, unsigned int pos)
{
    if (packet.size() < pos + 7)
        return false;

    const uint8_t savePos = pos;
    const uint8_t saveCmdByte = packet[pos + 1];

    // workaround for the const packet
    std::vector<uint8_t> commandClassPack(2);
    commandClassPack[0] = packet[pos];
    commandClassPack[1] = saveCmdByte & 0xF8;

    if (!Cmd::Decode(commandClassPack, 0))
        return false;

    properties1 = saveCmdByte & 0x7;

    datagramSize2 = packet[pos + 2];
    properties2 = packet[pos + 3];
    datagramOffset2 = packet[pos + 4];

    if (getExt())
    {
        const uint8_t sz = packet[pos + 5];

        if (sz > packet.size() - 8)
            return false;

        headerExtension.resize(sz);
        std::copy(packet.begin() + 6, packet.begin() + 6 + sz, headerExtension.begin());

        pos += 6 + sz;
    }
    else
    {
        headerExtension.resize(0);
        pos += 5;
    }

    int sizeLeft = packet.size() - pos - 2;
    if (sizeLeft <= 0)
        return false;

    payload.resize(sizeLeft);
    std::copy(packet.begin() + pos, packet.begin() + packet.size() - 2, payload.begin());

    uint16_t checksum = packet[packet.size() - 2];
    checksum <<= 8;
    checksum |= packet[packet.size() - 1];

    uint16_t crc16 = 0;
    if (savePos > 0)
    {
        std::vector<uint8_t> pack(packet.begin() + savePos, packet.end());
        crc16 = Crc16Encap::CalcCrc(pack, false);
    }
    else
        crc16 = Crc16Encap::CalcCrc(packet, false);

    if (checksum != crc16)
        return false;

    return true;
}



std::vector<uint8_t> TransportSegmentComplete::GetEncoded(unsigned int reserveAdvance) const
{
    if (reserveAdvance < 1)
        reserveAdvance = 1;

    std::vector<uint8_t> res = Cmd::GetEncoded(reserveAdvance);

    res[2] = properties;

    return res;
}

bool TransportSegmentComplete::Decode(const std::vector<uint8_t>& packet, unsigned int pos)
{
    if (packet.size() < pos + 3)
        return false;

    // workaround for the const packet
    std::vector<uint8_t> commandClassPack(2);
    commandClassPack[0] = packet[pos];
    commandClassPack[1] = packet[pos + 1] & 0xF8;

    if (!Cmd::Decode(commandClassPack, 0))
        return false;

    properties = packet[pos + 2];

    return true;
}


std::vector<uint8_t> TransportSegmentRequest::GetEncoded(unsigned int reserveAdvance) const
{
    if (reserveAdvance < 2)
        reserveAdvance = 2;

    std::vector<uint8_t> res = Cmd::GetEncoded(reserveAdvance);

    res[2] = properties;
    res[3] = datagramOffset2;

    return res;
}

bool TransportSegmentRequest::Decode(const std::vector<uint8_t>& packet, unsigned int pos)
{
    if (packet.size() < pos + 4)
        return false;

    // workaround for the const packet
    std::vector<uint8_t> commandClassPack(2);
    commandClassPack[0] = packet[pos];
    commandClassPack[1] = packet[pos + 1] & 0xF8;

    if (!Cmd::Decode(commandClassPack, 0))
        return false;

    properties = packet[pos + 2];
    datagramOffset2 = packet[pos + 3];

    return true;
}


std::vector<uint8_t> TransportSegmentWait::GetEncoded(unsigned int reserveAdvance) const
{
    if (reserveAdvance < 1)
        reserveAdvance = 1;

    std::vector<uint8_t> res = Cmd::GetEncoded(reserveAdvance);

    res[2] = pendingFragments;

    return res;
}

bool TransportSegmentWait::Decode(const std::vector<uint8_t>& packet, unsigned int pos)
{
    if (packet.size() < pos + 3)
        return false;

    // workaround for the const packet
    std::vector<uint8_t> commandClassPack(2);
    commandClassPack[0] = packet[pos];
    commandClassPack[1] = packet[pos + 1] & 0xF8;

    if (!Cmd::Decode(commandClassPack, 0))
        return false;

    pendingFragments = packet[pos + 2];

    return true;
}




//*********************************************************************************************
// SUPERVISION COMMANDS

std::vector<uint8_t> SupervisionGet::GetEncoded(unsigned int reserveAdvance) const
{
    const unsigned int len = std::min(encapLen, uint8_t(encapCommand.size()));

    if (reserveAdvance < 2 + len)
        reserveAdvance = 2 + len;

    std::vector<uint8_t> res = Cmd::GetEncoded(reserveAdvance);

    res[2] = properties;
    res[3] = len;

    std::copy(encapCommand.begin(), encapCommand.begin() + len, res.begin() + 4);

    return res;
}

bool SupervisionGet::Decode(const std::vector<uint8_t>& packet, unsigned int pos)
{
    if (packet.size() < pos + 4)
        return false;

    if (!Cmd::Decode(packet, pos))
        return false;

    properties = packet[pos + 2];
    encapLen = packet[pos + 3];

    const uint8_t len = packet.size() - pos - 4; // 2 for class + cmd, 2 for fields

    const bool res = len == encapLen;

    encapLen = std::min(len, encapLen);

    encapCommand.resize(encapLen);
    const unsigned int index = pos + 4;

    std::copy(packet.begin() + index, packet.end(), encapCommand.begin());

    return res;
}

std::vector<uint8_t> SupervisionReport::GetEncoded(unsigned int reserveAdvance) const
{
    if (reserveAdvance < 3)
        reserveAdvance = 3;

    std::vector<uint8_t> res = Cmd::GetEncoded(reserveAdvance);

    res[2] = properties;
    res[3] = status;
    res[4] = duration;

    return res;
}

bool SupervisionReport::Decode(const std::vector<uint8_t>& packet, unsigned int pos)
{
    if (packet.size() < pos + 5)
        return false;

    if (!Cmd::Decode(packet, pos))
        return false;

    properties = packet[pos + 2];
    status = packet[pos + 3];
    duration = packet[pos + 4];

    return true;
}

//*********************************************************************************************
// HELPER CLASSES
//*********************************************************************************************

// this is correct, according to some test vectors
PRNG::PRNG(const std::array<uint8_t, 32>& seed, const std::vector<uint8_t>& pstring)
    : m_seed(seed), K(16, 0), V(16, 0)
{
    // if there is a personalization string, use it
    if (pstring.size())
    {
        int len = std::min(static_cast<int>(pstring.size()), 32);
        for (int i = 0; i < len; ++i)
            m_seed[i] ^= pstring[i];
    }

    CTR_DRBG_Update();
}


void PRNG::ReInit(const std::array<uint8_t, 32>& seed, const std::vector<uint8_t>& pstring)
{
    m_seed = seed;
    if (pstring.size())
    {
        int len = std::min(static_cast<int>(pstring.size()), 32);
        for (int i = 0; i < len; ++i)
            m_seed[i] ^= pstring[i];
    }

    std::fill(K.begin(), K.end(), 0);
    std::fill(V.begin(), V.end(), 0);

    CTR_DRBG_Update();
}

// this is correct, according to some test vectors
void PRNG::IncrementV()
{
    for (int i = 15; i >= 0; --i)
    {
        if (0xff == V[i])
            V[i] = 0;
        else
        {
            ++V[i];
            break;
        }
    }
}

// this is correct, according to some test vectors
void PRNG::ReSeed(const std::array<uint8_t, 32>& seed, const std::vector<uint8_t>& pstring)
{
    m_seed = seed;
    if (pstring.size())
    {
        int len = std::min(static_cast<int>(pstring.size()), 32);
        for (int i = 0; i < len; ++i)
            m_seed[i] ^= pstring[i];
    }

    CTR_DRBG_Update();
}


// this is correct, according to some test vectors
void PRNG::CTR_DRBG_Update(bool useSeed)
{
    std::vector<uint8_t> outK(16);
    std::vector<uint8_t> outV(16);

    IncrementV();

    BaseLib::Security::Gcrypt gcrypt(GCRY_CIPHER_AES, GCRY_CIPHER_MODE_ECB, 0);

    gcrypt.setKey(K);
    gcrypt.encrypt(outK.data(), 16, V.data(), V.size());

    if (useSeed)
    {
        for (int i = 0; i < 16; ++i)
            outK[i] ^= m_seed[i];
    }

    IncrementV();
    gcrypt.encrypt(outV.data(), 16, V.data(), V.size());

    if (useSeed)
    {
        for (int i = 0; i < 16; ++i)
            outV[i] ^= m_seed[16 + i];
    }

    K.swap(outK);
    V.swap(outV);
}

// this is correct according to some test vectors
std::vector<uint8_t> PRNG::getRandom(uint8_t blocks)
{
    std::vector<uint8_t> rnd;

    std::lock_guard<std::mutex> lock(m);

    {
        BaseLib::Security::Gcrypt gcrypt(GCRY_CIPHER_AES, GCRY_CIPHER_MODE_ECB, 0);
        gcrypt.setKey(K);
        do
        {
            IncrementV();

            std::vector<uint8_t> r(16);
            gcrypt.encrypt(r.data(), 16, V.data(), V.size());

            rnd.insert(rnd.end(), r.begin(), r.end());
        }
        while (rnd.size() < blocks * 16);
    }

    CTR_DRBG_Update(false);

    return rnd;
}


//The Cipher based Message Authentication Code (CMAC) is an essential part of the Key
//Derivation functions and used to mix Nonce contributions for SPAN synchronization.

// must encode multiple of 16 bytes input
// if not, complete with 0x80 followed by as many zero as needed

// INFO: tested against test vectors from referred documentation
// TODO: maybe replace with the one from the base lib from the Mac class?
std::vector<uint8_t> AESCMAC::CMAC(const std::vector<uint8_t>& ConstantPRK, const std::vector<uint8_t>& input)
{
    std::vector<uint8_t> cmac;

    /*
    gcry_mac_hd_t handle = 0;
    gcry_error_t err = gcry_mac_open(&handle, GCRY_MAC_CMAC_AES, 0, NULL);
    if (0 == err)
    {
        err = gcry_mac_setkey(handle, ConstantPRK.data(), ConstantPRK.size());
        if (0 == err)
        {
            err = gcry_mac_write(handle, input.data(), input.size());

            if (0 == err)
            {
                cmac.resize(16);
                size_t buflen = 16;
                err = gcry_mac_read(handle, cmac.data(), &buflen);
                if (err || buflen != 16)
                    cmac.resize(0);
            }
        }
        gcry_mac_close(handle);
    }
    */

    const std::vector<uint8_t> emptyIV;

    try
    {
        BaseLib::Security::Mac::cmac(ConstantPRK, emptyIV, input, cmac);
    }
    catch(...)
    {
        return emptyIV;
    }

    return cmac;
}


ECDH::ECDH()
    : privateKey(32), publicKey(32), otherPublicKey(32)
{
}

bool ECDH::DiffieHellman(const std::vector<uint8_t>& privatek, const std::vector<uint8_t>& publick, std::vector<uint8_t>& sharedk)
{
    if (privatek.size() != 32 || publick.size() != 32)
        return false;

    sharedk.resize(32);

    gpg_error_t err;
    uint8_t buffer[32];
    size_t buflen = 32;

    gcry_sexp_t s_pk = NULL;
    gcry_mpi_t mpi_k = NULL;
    gcry_sexp_t s_data = NULL;
    gcry_sexp_t s_result = NULL;
    gcry_sexp_t s_tmp = NULL;
    unsigned char *res = NULL;
    size_t res_len;

    std::copy(privatek.begin(), privatek.end(), buffer);
    std::reverse(buffer, buffer + buflen);

    if ((err = gcry_mpi_scan (&mpi_k, GCRYMPI_FMT_USG, buffer, buflen, NULL)))
    {
        gcry_mpi_release (mpi_k);

        return false;
    }

    if ((err = gcry_sexp_build (&s_data, NULL, "%m", mpi_k)))
    {
        gcry_mpi_release (mpi_k);
        gcry_sexp_release (s_data);

        return false;
    }

    buflen = 32;
    std::copy(publick.begin(), publick.end(), buffer);

    /*
    * The procedure of decodeUCoordinate will be done internally
    * by _gcry_ecc_mont_decodepoint.  So, we just put the little-endian
    * binary to build S-exp.
    *
    * We could add the prefix 0x40, but libgcrypt also supports
    * format with no prefix.  So, it is OK not to put the prefix.
    */
    if ((err = gcry_sexp_build (&s_pk, NULL,
                                "(public-key"
                                " (ecc"
                                "  (curve \"Curve25519\")"
                                "  (flags djb-tweak)"
                                "  (q%b)))", (int)buflen, buffer)))
    {
        gcry_mpi_release (mpi_k);
        gcry_sexp_release (s_data);
        gcry_sexp_release (s_pk);

        return false;
    }

    if ((err = gcry_pk_encrypt (&s_result, s_data, s_pk)))
    {
        gcry_mpi_release (mpi_k);
        gcry_sexp_release (s_data);
        gcry_sexp_release (s_pk);
        gcry_sexp_release (s_result);

        return false;
    }

    s_tmp = gcry_sexp_find_token (s_result, "s", 0);
    if (!s_tmp || !(res = (unsigned char*)gcry_sexp_nth_buffer (s_tmp, 1, &res_len)))
    {
        gcry_mpi_release (mpi_k);
        gcry_sexp_release (s_data);
        gcry_sexp_release (s_pk);
        gcry_sexp_release (s_result);
        gcry_sexp_release (s_tmp);

        return false;
    }
    else
    {
        /* To skip the prefix 0x40, for-loop start with i=1 */
        for (unsigned int i = 1; i < res_len && i <= 32; ++i)
            sharedk[i - 1] = res[i];
    }

    gcry_mpi_release (mpi_k);
    gcry_sexp_release (s_result);
    gcry_sexp_release (s_data);
    gcry_sexp_release (s_pk);
    gcry_sexp_release (s_tmp);
    gcry_free(res);

    return true;
}


bool ECDH::GenerateKeyPair(PRNG& prng/*, const std::vector<uint8_t>& pk*/)
{
    std::vector<uint8_t> k;

/*
    if (pk.size() == 32)
        k = pk;
    else
*/
    {
        /*
        k = prng.getRandom();
        k.reserve(32);
        std::vector<uint8_t> r2 = prng.getRandom();

        k.insert(k.end(), r2.begin(), r2.end());
        */
        // just ask for two blocks, now it's possible
        k = prng.getRandom(2);
    }

    assert (k.size() == 32);

    if (k.size() < 32)
        return false;

    k[0] &= 248;
    k[31] &= 127;
    k[31] |= 64;

    privateKey = k;

    std::vector<uint8_t> basepoint(32, 0);
    basepoint[0] = 9;

    // now generate the public key from k and basepoint
    return DiffieHellman(k, basepoint, publicKey);
}


std::vector<uint8_t> ECDH::calculateSharedSecret()
{
    std::vector<uint8_t> s;

    DiffieHellman(privateKey, otherPublicKey, s);

    return s;
}

std::vector<uint8_t> ECDH::CKDF_TempExtract(bool swapKeys)
{
    assert(publicKey.size() == 32 && otherPublicKey.size() == 32);

    const std::vector<uint8_t> ConstantPRK(16, 0x33); // Constant PRK = 0x33 repeated 16 times

    // use AES-CMAC for PRK generation
    std::vector<uint8_t> input = calculateSharedSecret(); // ECDH Shared Secret is the output of the ECDH key exchange - Checked correctness
    assert(input.size() == 32);

    input.reserve(96);

    // Public Keys of Nodes A and B

    if (swapKeys)
    {
        //ECDH Shared Secret | KeyPub_B | KeyPub_A
        input.insert(input.end(), otherPublicKey.begin(), otherPublicKey.end());
        input.insert(input.end(), publicKey.begin(), publicKey.end());
    }
    else
    {
        //ECDH Shared Secret | KeyPub_A | KeyPub_B
        input.insert(input.end(), publicKey.begin(), publicKey.end());
        input.insert(input.end(), otherPublicKey.begin(), otherPublicKey.end());
    }

    assert(input.size() == 96);

    // PRK = CMAC(Constant PRK , ECDH Shared Secret | KeyPub_A | KeyPub_B )
    return AESCMAC::CMAC(ConstantPRK, input);
}

void ECDH::CKDF_TempExpand(bool swapKeys)
{
    std::vector<uint8_t> ConstantTE(16, 0x88); // Constant TE = 0x88 repeated 15 times

    const std::vector<uint8_t> PRK = CKDF_TempExtract(swapKeys);

    assert(PRK.size() == 16);

    // T1 = CMAC(PRK, KeyPub_A | KeyPub_B | Constant TE | 0x01)
    ConstantTE[15] = 0x01; // Constant TE | 0x01

    const std::vector<uint8_t> T1 = AESCMAC::CMAC(PRK, ConstantTE); // T1 = CMAC(PRK, Constant TE | 0x01)

    // T2 = CMAC(PRK, T1 | Constant TE | 0x02)
    ConstantTE[15] = 0x02; // Constant TE | 0x02
    std::vector<uint8_t> input = T1;
    input.insert(input.end(), ConstantTE.begin(), ConstantTE.end()); // T1 | Constant TE | 0x02

    const std::vector<uint8_t> T2 = AESCMAC::CMAC(PRK, input); // T2 = CMAC(PRK, T1 | Constant TE | 0x02)

    // T3 = CMAC(PRK, T2 | Constant TE | 0x03)
    ConstantTE[15] = 0x03; // Constant TE | 0x03
    input = T2;
    input.insert(input.end(), ConstantTE.begin(), ConstantTE.end()); //T2 | Constant TE | 0x03
    const std::vector<uint8_t> T3 = AESCMAC::CMAC(PRK, input);

    // TempKeyCCM = T1. Temporary CCM Key, combined Encryption and Authentication Key.
    // TempPersonalizationString = T2 | T3

    TempKeyCCM = T1;
    TempPersonalizationString = T2;
    TempPersonalizationString.insert(TempPersonalizationString.end(), T3.begin(), T3.end());
}


PermanentNetworkKey::PermanentNetworkKey(const std::vector<uint8_t>& pnk)
    : PNK(16, 0)
{
    Reset(pnk);
}

void PermanentNetworkKey::Reset(const std::vector<uint8_t>& pnk)
{
    int len = std::min(static_cast<int>(pnk.size()), 16);
    for (int i = 0; i < len; ++i)
        PNK[i] = pnk[i];

    CKDF_NetworkKeyExpand();
}

void PermanentNetworkKey::Reset(const std::array<uint8_t, 16>& pnk)
{
    for (int i = 0; i < 16; ++i)
        PNK[i] = pnk[i];

    CKDF_NetworkKeyExpand();
}



void PermanentNetworkKey::CKDF_NetworkKeyExpand()
{
    std::vector<uint8_t> ConstantNK(16, 0x55);

    ConstantNK[15] = 0x1;
    const std::vector<uint8_t> T1 = AESCMAC::CMAC(PNK, ConstantNK);

    ConstantNK[15] = 0x02;
    std::vector<uint8_t> input = T1;
    input.insert(input.end(), ConstantNK.begin(), ConstantNK.end());
    const std::vector<uint8_t> T2 = AESCMAC::CMAC(PNK, input);

    ConstantNK[15] = 0x03;
    input = T2;
    input.insert(input.end(), ConstantNK.begin(), ConstantNK.end());
    const std::vector<uint8_t> T3 = AESCMAC::CMAC(PNK, input);

    // T4 is not needed, it's from MPAN - multicast pre-agreed nonce - and we don't use that
    KeyCCM = T1;
    PersonalizationString = T2;
    PersonalizationString.insert(PersonalizationString.end(), T3.begin(), T3.end());
}



S2Nonces::S2Nonces(const std::vector<uint8_t>& senderEI, const std::vector<uint8_t>& receiverEI, const std::vector<uint8_t>& pstring)
{
    Reset(senderEI, receiverEI, pstring);
}

void S2Nonces::Reset(const std::vector<uint8_t>& senderEI, const std::vector<uint8_t>& receiverEI, const std::vector<uint8_t>& pstring)
{
    assert(senderEI.size() == 16 && receiverEI.size() == 16);

    const std::vector<uint8_t> NoncePRK = CKDF_MEI_Extract(senderEI, receiverEI); // nonce private key

    const std::vector<uint8_t> MEI = CKDF_MEI_Expand(NoncePRK); // mixed entropy

    assert(MEI.size() == 32);

    std::array<uint8_t, 32> seed;
    std::copy(MEI.begin(), MEI.end(), seed.begin());

    pnrg.ReInit(seed, pstring);
}

std::vector<uint8_t> S2Nonces::CKDF_MEI_Extract(const std::vector<uint8_t>& senderEI, const std::vector<uint8_t>& receiverEI)
{
    assert(senderEI.size() == 16 && receiverEI.size() == 16);
    // ConstNonce = 0x26 repeated 16 times
    const std::vector<uint8_t> ConstNonce(16, 0x26);

    std::vector<uint8_t> input = senderEI;
    input.insert(input.end(), receiverEI.begin(), receiverEI.end());

    // NoncePRK = CMAC(ConstNonce, SenderEI | ReceiverEI)
    return AESCMAC::CMAC(ConstNonce, input);
}

std::vector<uint8_t> S2Nonces::CKDF_MEI_Expand(const std::vector<uint8_t>& NoncePRK)
{
    std::vector<uint8_t> T(16, 0x88); // this is now = ConstEntropyInput | 0x88
    T[15] = 0x0; // this is T0 now = ConstEntropyInput | 0x0
    // ConstEntropyInput = 0x88 repeated 15 times
    T.resize(32, 0x88);
    T[31] = 0x1; // now it's T0 | ConstEntropyInput | 0x01

    std::vector<uint8_t> T1 = AESCMAC::CMAC(NoncePRK, T); // T1 = CMAC(NoncePRK, T0 | ConstEntropyInput | 0x01)

    T = T1;
    T.resize(32, 0x88);
    T[31] = 0x2; // this is now = T1 | ConstEntropyInput | 0x02
    const std::vector<uint8_t> T2 = AESCMAC::CMAC(NoncePRK, T); // T2 = CMAC(NoncePRK, T1 | ConstEntropyInput | 0x02)

    T1.insert(T1.end(), T2.begin(), T2.end()); // MEI = T1 | T2

    return T1; // MEI
}

std::vector<uint8_t> S2Nonces::NextNonce()
{
    std::vector<uint8_t> nonce = pnrg.getRandom();

    assert(nonce.size() == 16);

    nonce.resize(13); // 13, 2 is length for a total of 15

    return nonce;
}


void AAD::setValues(uint32_t homeID, uint8_t senderNode, const Security2Encapsulation& secEncap)
{
    sender = senderNode;
    homeId = homeID;

    seqNo = secEncap.seqNum;
    properties = secEncap.properties;
    extensionData = secEncap.extensionData;
    msgLen = secEncap.msgLen;
}

std::vector<uint8_t> AAD::getAAD() const
{
    std::vector<uint8_t> res(10 + extensionData.size());

    res[0] = sender;
    res[1] = dest;
    res[2] = (homeId >> 24) & 0xff;
    res[3] = (homeId >> 16) & 0xff;
    res[4] = (homeId >> 8) & 0xff;
    res[5] = homeId & 0xff;
    res[6] = (msgLen >> 8) & 0xff;
    res[7] = msgLen & 0xff;
    res[8] = seqNo;
    res[9] = properties;

    std::copy(extensionData.begin(), extensionData.end(), res.begin() + 10);

    return res;
}


}

