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

#ifndef ZIPSERVER_H
#define ZIPSERVER_H

#include <cstdint>

#include "../../config.h"

#ifdef HAS_ZIP

#include "ZIPConnection.h"

#include <atomic>
#include <thread>
#include <mutex>
#include <vector>
#include <string>

namespace ZWAVEXml
{
class ZWAVECmdClasses;
}

namespace ZWave
{
class IZWaveIPInterface;
}


class ZIPServer : public ZIPRecvNotified
{
private:
    ZIPServer(const ZIPServer&) = delete;
    ZIPServer& operator=(const ZIPServer&) = delete;

public:
    ZIPServer();
    virtual ~ZIPServer();

    bool Start(const char* address, int port, const unsigned char* psk, int psk_len);
    void Stop();

    ZWave::IZWaveIPInterface *interface;
private:
    virtual void Recv(uint32_t addr, uint8_t epid, std::vector<uint8_t>& data, int offset) override;

    void WaitForClientThreads();

    std::atomic_bool stopThread;
    std::thread Thread;

    std::string address;
    std::vector<unsigned char> psk;
    int port;

    std::mutex clientsMutex;
    int clientsNum;
    std::condition_variable condClients;

    friend class ZIPConnection;
};

#endif // ZIPSERVER_H

#endif
