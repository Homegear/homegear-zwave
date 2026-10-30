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

#include "ZWAVEServices.h"

#include <homegear-base/BaseLib.h>
#include "../GD.h"

#include "../ZWave.h"

#include <ifaddrs.h>
#include <net/if.h>

ZWAVEServices::ZWAVEServices()
    : is_running(false), zwaveFamily(NULL)
#ifdef HAS_ZIP
    , simple_poll(NULL), client(NULL)
#endif
{
}


ZWAVEServices::~ZWAVEServices()
{
#ifdef HAS_ZIP
    Stop();
#endif // HAS_ZIP

    std::lock_guard<std::mutex> lock(servicesMutex);
    addrServices.clear();
}

bool ZWAVEServices::IsWakeupService(uint32_t addr, uint8_t epid)
{
    std::lock_guard<std::mutex> lock(servicesMutex);

    return IsWakeupServiceNonlock(addr, epid);
}

bool ZWAVEServices::IsWakeupServiceNonlock(uint32_t addr, uint8_t epid)
{
    auto servit = addrServices.find(std::make_pair(addr, epid));

    if (servit == addrServices.end()) return true; // assume it is, cannot hurt much

    return servit->second->IsWakeupDevice();
}


void ZWAVEServices::SetVersionForClass(uint32_t addr, uint8_t cls, uint8_t version, uint8_t epid)
{
    std::lock_guard<std::mutex> lock(servicesMutex);
    auto servit = addrServices.find(std::make_pair(addr, epid));
    if (servit != addrServices.end())
        servit->second->SetVersionForClass(cls, version);
}

#ifdef HAS_ZIP

void ZWAVEServices::clientCallbackStatic(AvahiClient *client, AvahiClientState state, void *userData)
{
    assert(client);
    assert(userData);

    ZWAVEServices* services = (ZWAVEServices*)userData;

    services->clientCallback(client, state);
}


void ZWAVEServices::browseCallbackStatic(AvahiServiceBrowser *browser, AvahiIfIndex interface, AvahiProtocol protocol, AvahiBrowserEvent event,
        const char *name, const char *type, const char *domain,
        AvahiLookupResultFlags flags, void *userData)
{
    assert(browser);
    assert(userData);

    ZWAVEServices* services = (ZWAVEServices*)userData;
    services->browseCallback(browser, interface, protocol, event, name, type, domain, flags);
}

void ZWAVEServices::resolveCallbackStatic(AvahiServiceResolver *r,
        AVAHI_GCC_UNUSED AvahiIfIndex interface,
        AVAHI_GCC_UNUSED AvahiProtocol protocol,
        AvahiResolverEvent event, const char *name,
        const char *type, const char *domain,
        const char *host_name, const AvahiAddress *address,
        uint16_t port, AvahiStringList *txt,
        AvahiLookupResultFlags flags,
        void *userData)
{
    assert(r);
    assert(userData);


    /* Called whenever a service has been resolved successfully or timed out */
    switch (event)
    {
    case AVAHI_RESOLVER_FAILURE:
        break;
    case AVAHI_RESOLVER_FOUND:
    {
        AvahiStringList *t;
        ZWAVEServices *services = (ZWAVEServices*)userData;

        struct sockaddr_in in;
        struct sockaddr_in6 in6;
        struct sockaddr_storage *inetData = NULL;

        if (address)
        {
            if (AVAHI_PROTO_INET == address->proto)
            {
#ifdef HAVE_SIN_LEN
                in.sin_len = sizeof(struct sockaddr_in);
#endif
                in.sin_family = AF_INET;
                in.sin_port = (4123 == port ? DTLS_PORT : port); // fix a bug in the reference implementation of the gatewaw
                memcpy(&in.sin_addr, &address->data, sizeof(struct in_addr));
                inetData = (struct sockaddr_storage *)&in;
            }
            else if (AVAHI_PROTO_INET6 == address->proto)
            {
#ifdef HAVE_SIN6_LEN
                in6.sin6_len = sizeof(struct sockaddr_in6);
#endif // HAVE_SIN6_LEN
                in6.sin6_family = AF_INET6;
                in6.sin6_port = (4123 == port ? DTLS_PORT : port); // fix a bug in the reference implementation of the gatewaw
                in6.sin6_flowinfo = 0;
                memcpy(&in6.sin6_addr, &address->data, sizeof(struct in6_addr));
                inetData = (struct sockaddr_storage *)&in6;
            }
            else ZWave::GD::out.printCritical("AVAHI: Received unknown protocol type.");
        }


        std::list<std::vector<uint8_t>> values;

        for (t = txt; t; t = t->next)
        {
            if (!t->size) continue;

            std::vector<uint8_t> val;

            val.resize(t->size);
            std::copy(t->text, t->text + t->size, val.begin());

            values.push_back(std::move(val));
        }

        std::lock_guard<std::mutex> lock(services->servicesMutex);

        auto serviceit = services->services.find(name);
        if (serviceit != services->services.end())
        {
            ZWAVEService* service = &serviceit->second;
            service->UpdateInfo(host_name, values, inetData);

            if (address && AVAHI_PROTO_INET == address->proto) services->addrServices[std::make_pair(in.sin_addr.s_addr,service->GetEndPointID())] = service;

            if (services->zwaveFamily)
            {
                if (MODE_FLAGS_DELETED & service->flags) services->zwaveFamily->deletePeer(service);
                else services->zwaveFamily->updatePeer(service);
            }
        }
    }
    }

    avahi_service_resolver_free(r);
}


void ZWAVEServices::Stop()
{
    if (simple_poll) avahi_simple_poll_quit(simple_poll);
    if (m_Thread.joinable()) m_Thread.join();
}

void ZWAVEServices::Browse(const char* if_addr)
{
    if (is_running) return;

    bool ipv4;

    int index = GetInterfaceIndex(if_addr, ipv4);

    m_Thread = std::thread([this, ipv4, index]()
    {
        mDNSBrowse(ipv4, index);
    });
}

void ZWAVEServices::mDNSBrowse(bool ipv4, int index)
{
    AvahiServiceBrowser *sb = NULL;

    simple_poll = avahi_simple_poll_new();
    if (!simple_poll)
    {
        ZWave::GD::out.printCritical("AVAHI: Failed to create the simple poll.");
        return;
    }

    int error = 0;

    client = avahi_client_new(avahi_simple_poll_get(simple_poll), (AvahiClientFlags)0, clientCallbackStatic, (void*)this, &error);
    if (!client)
    {
        avahi_simple_poll_free(simple_poll);
        ZWave::GD::out.printCritical(std::string("AVAHI: Failed to create the client, error code: ") + std::to_string(error));
        return;
    }


    sb = avahi_service_browser_new(client, index, ipv4 ? AVAHI_PROTO_INET : AVAHI_PROTO_INET6, "_z-wave._udp", NULL, (AvahiLookupFlags)0, browseCallbackStatic, (void*)this);
    if (!sb)
    {
        avahi_client_free(client);
        client = NULL;
        avahi_simple_poll_quit(simple_poll);

        ZWave::GD::out.printCritical("AVAHI: Failed to create the service browser.");
        return;
    }

    if(ZWave::GD::bl->debugLevel >= 4) ZWave::GD::out.printInfo("AVAHI: starting loop...");

    is_running = true;
    avahi_simple_poll_loop(simple_poll);

    if (sb) avahi_service_browser_free(sb);

    avahi_client_free(client);
    avahi_simple_poll_free(simple_poll);
    simple_poll = NULL;
    client = NULL;
    is_running = false;
}


void ZWAVEServices::clientCallback(AvahiClient *client, AvahiClientState state)
{
    if (AVAHI_CLIENT_FAILURE == state)
    {
        ZWave::GD::out.printError(std::string("AVAHI: Server connection failure: ") + avahi_strerror(avahi_client_errno(client)));
        avahi_simple_poll_quit(simple_poll);
        simple_poll = NULL;
    }
}

void ZWAVEServices::browseCallback(AvahiServiceBrowser *browser, AvahiIfIndex interface, AvahiProtocol protocol, AvahiBrowserEvent event,
                                   const char *name, const char *type, const char *domain,
                                   AvahiLookupResultFlags flags)
{
    switch (event)
    {
    case AVAHI_BROWSER_FAILURE:
        ZWave::GD::out.printError(std::string("AVAHI Browser: ") + avahi_strerror(avahi_client_errno(avahi_service_browser_get_client(browser))));
        avahi_simple_poll_quit(simple_poll);
        simple_poll = NULL;
        break;
    case AVAHI_BROWSER_NEW:
    {
        AddService(name);

        if (!avahi_service_resolver_new(client, interface, protocol, name, type, domain, /*AVAHI_PROTO_UNSPEC*/ protocol, (AvahiLookupFlags)0, resolveCallbackStatic, this))
            ZWave::GD::out.printError(std::string("AVAHI Browser: Failed to resolve service: \"") + name + "\" Error: " + avahi_strerror(avahi_client_errno(client)));
    }
    break;
    case AVAHI_BROWSER_REMOVE:
        RemoveService(name);
        break;
    case AVAHI_BROWSER_ALL_FOR_NOW:
    case AVAHI_BROWSER_CACHE_EXHAUSTED:
        if (ZWave::GD::bl->debugLevel >= 4) ZWave::GD::out.printInfo(std::string("AVAHI Browser: ") + (event == AVAHI_BROWSER_CACHE_EXHAUSTED ? "cache exhausted" : "all for now"));
        if (AVAHI_BROWSER_ALL_FOR_NOW == event)
        {
            std::lock_guard<std::mutex> lock(servicesMutex);
            if (zwaveFamily) zwaveFamily->refreshPeers(this);
            else ZWave::GD::out.printWarning("AVAHI Browser: ZWAVE family not set");
        }
        break;
    }
}


int ZWAVEServices::GetInterfaceIndex(const char *addr, bool& ipv4)
{
    ipv4 = true;

    struct ifaddrs *ifap = NULL;
    if (getifaddrs(&ifap) < 0 || !ifap)
    {
        ZWave::GD::out.printWarning("AVAHI Browser: Could not retrieve interface index, set to zero");

        if (ifap) freeifaddrs(ifap);

        return 0;
    }


    sa_family_t family;
    struct sockaddr_in6 s6;
    struct sockaddr_in s4;

    if (inet_pton(AF_INET, addr, &s4.sin_addr) == 1)
    {
        family = AF_INET;
        ipv4 = true;
    }
    else if (inet_pton(AF_INET6, addr, &s6.sin6_addr) == 1)
    {
        family = AF_INET6;
        ipv4 = false;
    }
    else
    {
        ZWave::GD::out.printWarning("AVAHI Browser: Could not retrieve interface index, set to zero");

        if (ifap) freeifaddrs(ifap);

        return 0;
    }

    int ret = 0;

    for (struct ifaddrs *p = ifap; p; p = p->ifa_next)
    {
        if (!p->ifa_addr || !p->ifa_name || p->ifa_addr->sa_family != family) continue;

        if (AF_INET == family)
        {
            struct sockaddr_in *sa = (struct sockaddr_in *) p->ifa_addr;
            if (memcmp(&sa->sin_addr, &s4.sin_addr, sizeof(struct in_addr)) == 0)
            {
                ret = if_nametoindex(p->ifa_name);
                break;
            }
        }
        else
        {
            struct sockaddr_in6 *sa = (struct sockaddr_in6 *) p->ifa_addr;
            if (memcmp(&sa->sin6_addr, &s6.sin6_addr, sizeof(struct in6_addr)) == 0)
            {
                ret = if_nametoindex(p->ifa_name);
                break;
            }
        }

    }

    freeifaddrs(ifap);

    return ret;
}

#endif

void ZWAVEServices::AddService(const char* name)
{
    ZWAVEService service;
    service.name = name;

    std::lock_guard<std::mutex> lock(servicesMutex);

    if (services.find(service.name) == services.end())
        services.insert(std::pair<std::string, ZWAVEService>(service.name, service));
}

void ZWAVEServices::RemoveService(const char* name)
{
    std::lock_guard<std::mutex> lock(servicesMutex);

    auto it = services.find(name);
    if (it != services.end())
    {
        if (zwaveFamily) zwaveFamily->deletePeer(&it->second);
        else ZWave::GD::out.printWarning("AVAHI Browser: ZWAVE family not set");

        addrServices.erase(std::make_pair(it->second.addr.sin_addr.s_addr, it->second.GetEndPointID()));

        services.erase(it);
    }
}


