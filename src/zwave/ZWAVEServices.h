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

#ifndef ZWAVESERVICES_H
#define ZWAVESERVICES_H

#include <cstdint>

#include "../../config.h"
#include "ZWAVEService.h"

#ifdef HAS_ZIP

#include <avahi-client/client.h>
#include <avahi-client/lookup.h>
#include <avahi-common/simple-watch.h>
#include <avahi-common/malloc.h>
#include <avahi-common/error.h>
#include <avahi-common/strlst.h>

#endif

#include <map>
#include <thread>
#include <mutex>
#include <atomic>

namespace ZWave
{
class ZWave;
}

class ZWAVEServices
{
private:
    ZWAVEServices(const ZWAVEServices&) = delete;
    ZWAVEServices& operator=(const ZWAVEServices&) = delete;

public:
    ZWAVEServices();
    virtual ~ZWAVEServices();

    std::atomic_bool is_running;

    ZWave::ZWave *zwaveFamily;

    std::map<std::string, ZWAVEService> services;

#ifdef HAS_ZIP
    void Browse(const char* addr);

    void Stop();
#endif

    bool IsWakeupService(uint32_t addr, uint8_t epid = 0);
    bool IsWakeupServiceNonlock(uint32_t addr, uint8_t epid = 0);
    void SetVersionForClass(uint32_t addr, uint8_t cls, uint8_t version, uint8_t epid = 0);

    uint32_t GetNodeID(uint32_t addr, uint8_t epid)
    {
        std::lock_guard<std::mutex> lock(servicesMutex);
        auto servit = addrServices.find(std::make_pair(addr, epid));

        if (servit != addrServices.end())
            return servit->second->GetNodeID();

        return 0;
    }

protected:
    std::map<std::pair<uint32_t, uint8_t>, ZWAVEService*> addrServices;

#ifdef HAS_ZIP

    static void clientCallbackStatic(AvahiClient *client, AvahiClientState state, void *userData);
    static void browseCallbackStatic(AvahiServiceBrowser *browser, AvahiIfIndex interface, AvahiProtocol protocol, AvahiBrowserEvent event,
                                     const char *name, const char *type, const char *domain,
                                     AvahiLookupResultFlags flags, void *userData);
    static void resolveCallbackStatic(AvahiServiceResolver *r,
                                      AVAHI_GCC_UNUSED AvahiIfIndex interface,
                                      AVAHI_GCC_UNUSED AvahiProtocol protocol,
                                      AvahiResolverEvent event, const char *name,
                                      const char *type, const char *domain,
                                      const char *host_name, const AvahiAddress *address,
                                      uint16_t port, AvahiStringList *txt,
                                      AvahiLookupResultFlags flags,
                                      void *userData);

    void clientCallback(AvahiClient *client, AvahiClientState state);
    void browseCallback(AvahiServiceBrowser *browser, AvahiIfIndex interface, AvahiProtocol protocol, AvahiBrowserEvent event,
                        const char *name, const char *type, const char *domain,
                        AvahiLookupResultFlags flags);



    void mDNSBrowse(bool ipv4, int index);

    static int GetInterfaceIndex(const char *addr, bool& ipv4);

    AvahiSimplePoll *simple_poll;
    AvahiClient *client;

#endif

    void AddService(const char* name);
    void RemoveService(const char* name);



    std::mutex servicesMutex; //use this to protect access to services
    std::thread m_Thread;
};

#endif // ZWAVESERVICES_H
