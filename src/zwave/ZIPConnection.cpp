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

#include "ZIPConnection.h"

#ifdef HAS_ZIP

#include "../GD.h"
#include "Cmd.h"

#include "ZIPServer.h"

#include <errno.h>
#include <stdio.h>
#include <unistd.h>

#include <vector>

#define BUFFER_SIZE (1 << 16)


#define ZIP_PACKET_FLAGS0_ACK_REQ 0x80
#define ZIP_PACKET_FLAGS0_ACK_RES 0x40
#define ZIP_PACKET_FLAGS0_NACK_RES 0x20

#define ZIP_PACKET_FLAGS0_WAIT_RES 0x10
#define ZIP_PACKET_FLAGS0_NACK_QF 0x08
#define ZIP_PACKET_FLAGS0_NACK_OE 0x04

#define ZIP_PACKET_FLAGS1_HDR_EXT_INCL 0x80
#define ZIP_PACKET_FLAGS1_ZW_CMD_INCL 0x40
#define ZIP_PACKET_FLAGS1_MORE_INFORMATION 0x20
#define ZIP_PACKET_FLAGS1_SECURE_ORIGIN 0x10

#define ZIP_OPTION_EXPECTED_DELAY 1
#define ZIP_OPTION_MAINTENANCE_GET 2
#define ZIP_OPTION_MAINTENANCE_REPORT 3

#define ENCAPSULATION_FORMAT_INFO 4

#define IMA_OPTION_RC 0
#define IMA_OPTION_TT 1
#define IMA_OPTION_LWR 2

#define COMMAND_CLASS_ZIP 0x23
#define COMMAND_ZIP_PACKET 0x02

struct zip_hdr
{
    uint8_t cmdClass;
    uint8_t cmd;
    uint8_t flags0;
    uint8_t flags1;
    uint8_t seq;
    uint8_t start_end;
    uint8_t dest_end;
} __attribute__((packed));


ZIPConnection::ZIPConnection()
    : is_client(true), is_running(false),
      notificationsObserver(nullptr), transmissionObserver(nullptr),
      send(nullptr), state(STATE_IDLE), local_endpoint(0), remote_endpoint(0), recv_endpoint(0),
      timeout(0), sendDoneFlag(false), handshakeFlag(false),
      encapsulation1(0), encapsulation2(0), expected_delay(0), fd(0), seq(0), uniq_seqno(0), max_timeouts(300),
      lastStatus(TRANSMIT_TIMEOUT), m_waitForResponse(false), m_waitClass(0), m_waitCmd(0), waiting(false), m_keepAwake(false)
{
    //ctor
    memset(&local_addr, 0, sizeof(local_addr));

    local_addr.s4.sin_addr.s_addr = INADDR_ANY;
    local_addr.s4.sin_family = AF_INET;

    memset(&remote_addr, 0, sizeof(remote_addr));
}

ZIPConnection::~ZIPConnection()
{
    notificationsObserver = nullptr;
    transmissionObserver = nullptr;

    Cleanup();
}



void ZIPConnection::TransmitDone(TransmissionStatusCode status)
{
    if(ZWave::GD::bl->debugLevel >= 4) ZWave::GD::out.printInfo("ZIPConnection: Transmission done");
    lastStatus = status;
    Signal(sendDoneMutex, sendDoneFlag, condSendDone);

    if (transmissionObserver) transmissionObserver->Done(remote_addr.s4.sin_addr.s_addr, GetRecvEndpoint(), status);
}


void ZIPConnection::Send(const uint8_t* data, uint16_t datalen)
{
    if (send) send(this, data, datalen);
}

void ZIPConnection::Recv(std::vector<uint8_t>& data, int offset)
{
    if (data.size() <= (unsigned int)offset)
    {
        if(ZWave::GD::bl->debugLevel >= 4) ZWave::GD::out.printInfo("ZIPConnection: Empty packet received. Ignoring...");
        return;
    }
    else if (0 == data[offset])
    {
        // should I consider it as a notification from a node?
        if(ZWave::GD::bl->debugLevel >= 4) ZWave::GD::out.printInfo("ZIPConnection: NOOP packet received. Ignoring...");
        return;
    }


    if (data.size() >= (unsigned int)(offset + 2))
    {
        ZWAVECommands::MultiCmd multiCmd;
        ZWAVECommands::Crc16Encap crcEncapCmd;

        const uint8_t theclass = data[offset];
        const uint8_t thecmd = data[offset + 1];

        if (multiCmd.GetClass() == theclass && multiCmd.GetCmd() == thecmd)
        {
            if (multiCmd.Decode(data, offset))
            {
                if(ZWave::GD::bl->debugLevel >= 4) ZWave::GD::out.printInfo("ZIPConnection: Received multi-cmd packet, using decoder, it will look like receiving several separated commands...");

                std::vector<std::vector<uint8_t>>& packets = multiCmd.GetPackets();

                for (auto& packet : packets)
                {
                    int pos = 0;
                    Recv(packet, pos);
                }

                return;
            }
        }
        else if (crcEncapCmd.GetClass() == theclass && crcEncapCmd.GetCmd() == thecmd)
        {
            if (crcEncapCmd.Decode(data, offset))
            {
                if(ZWave::GD::bl->debugLevel >= 4) ZWave::GD::out.printInfo("ZIPConnection: Received CRC encapsulated packet, using decoder, it will look like receiving a regular packet...");

                std::vector<uint8_t>& packet = crcEncapCmd.GetEncCmdPacket();

                int pos = 0;
                Recv(packet, pos);

                return;
            }
        }
    }

    if (notificationsObserver) notificationsObserver->Recv(remote_addr.s4.sin_addr.s_addr, GetRecvEndpoint(), data, offset);
}



bool ZIPConnection::handle_socket_error()
{
    switch (errno)
    {
    case EINTR:
        /* Interrupted system call.
         * Just ignore.
         */
        ZWave::GD::out.printWarning(std::string("ZIPConnection: Interrupted system call! ") + (is_client ? "Client" : "Listener"));
        return true;
    case EBADF:
        /* Invalid socket.
         * Must close connection.
         */
        ZWave::GD::out.printCritical(std::string("ZIPConnection: Invalid socket! ") + (is_client ? "Client" : "Listener"));
        return false;
#ifdef EHOSTDOWN
    case EHOSTDOWN:
        /* Host is down.
         * Just ignore, might be an attacker
         * sending fake ICMP messages.
         */
        ZWave::GD::out.printWarning(std::string("Host is down!") + (is_client ? "Client" : "Listener"));
        return true;
#endif
#ifdef ECONNRESET
    case ECONNRESET:
        /* Connection reset by peer.
         * Just ignore, might be an attacker
         * sending fake ICMP messages.
         */
        ZWave::GD::out.printWarning(std::string("Connection reset by peer!") + (is_client ? "Client" : "Listener"));
        return true;
#endif
    case ENOMEM:
        /* Out of memory.
         * Must close connection.
         */
        ZWave::GD::out.printCritical(std::string("ZIPConnection: Out of memory! ") + (is_client ? "Client" : "Listener"));
        return false;
    case EACCES:
        /* Permission denied.
         * Just ignore, we might be blocked
         * by some firewall policy. Try again
         * and hope for the best.
         */
        ZWave::GD::out.printWarning(std::string("ZIPConnection: Permission denied! ") + (is_client ? "Client" : "Listener"));
        return true;
    case EAGAIN:
        return true;
    default:
        /* Something unexpected happened */
        ZWave::GD::out.printError(std::string("ZIPConnection: Unexpected error! errno = ") + std::to_string(errno) + " " + (is_client ? "Client" : "Listener"));
        return false;
    }

    return false;
}

void ZIPConnection::Cleanup()
{
    is_running = false;

    Signal(handshakeMutex, handshakeFlag, condHandshake);

    StopWaitThread();

    if (isBusy())
    {
        TransmitDone(TRANSMIT_NOT_OK);
        if (!is_client) ForceConnectionIdle();
    }

    {
        std::lock_guard<std::mutex> mutex_lock(connMutex);

        sslHelper.CleanSSL();

        if (fd)
        {
            close(fd);
            fd = 0;

            if(ZWave::GD::bl->debugLevel >= 4) ZWave::GD::out.printInfo(std::string("ZIPConnection: Thread ") + std::to_string(SSLHelper::ThreadIdFunction()) + ": done, connection closed.");

            ERR_remove_thread_state(NULL);
        }

        if (sslHelper.self_pipe[1]) close(sslHelper.self_pipe[1]);
        sslHelper.self_pipe[1] = 0;
        if (sslHelper.self_pipe[0]) close(sslHelper.self_pipe[0]);
        sslHelper.self_pipe[0] = 0;
    }

    if (!is_client)
    {
        is_client = true;
        delete this;
    }
}


void ZIPConnection::ConnectionHandle()
{
    ssize_t len;
    std::vector<uint8_t> buf;
    char addrbuf[INET6_ADDRSTRLEN];

    buf.resize(BUFFER_SIZE);

    int reading = 0, ret;
    const int on = 1, off = 0;
    timeval timeout;
    int num_timeouts = 0;
    max_timeouts = 300;


    if (-1 == pipe(sslHelper.self_pipe))
    {
        ZWave::GD::out.printDebug("ZIPConnection: SSL: pipe failed");
    }
    /*
    else
    {
        int flags = fcntl(sslHelper.self_pipe[1], F_GETFL);
        flags |= O_NONBLOCK;
        if (fcntl(sslHelper.self_pipe[1], F_SETFL, flags))
        {
            ZWave::GD::out.printDebug("ZIPConnection: SSL: pipe set flags failed");
        }
    }
    */

    if (remote_addr.ss.ss_family != local_addr.ss.ss_family)
    {
        ZWave::GD::out.printCritical("ZIPConnection: Local and remote address families are different");

        Cleanup();
        return;
    }

    fd = socket(remote_addr.ss.ss_family == AF_INET ? PF_INET : PF_INET6, SOCK_DGRAM, 0);
    if (fd < 0)
    {
        ZWave::GD::out.printCritical(std::string("ZIPConnection: socket creation error:") + std::strerror(errno));

        Cleanup();
        return;
    }

    if (!is_client)
    {
        setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, (const void *)&on, (socklen_t)sizeof(on));
#ifdef SO_REUSEPORT
        setsockopt(fd, SOL_SOCKET, SO_REUSEPORT, (const void *)&on, (socklen_t)sizeof(on));
#endif
    }

//  if (verbose) {
    if (local_addr.ss.ss_family == AF_INET)
    {
        if(ZWave::GD::bl->debugLevel >= 4)  ZWave::GD::out.printInfo(std::string("ZIPConnection: Connecting to ") + inet_ntop(AF_INET, &remote_addr.s4.sin_addr, addrbuf, INET6_ADDRSTRLEN));
    }
    else
    {
        if(ZWave::GD::bl->debugLevel >= 4) ZWave::GD::out.printInfo(std::string("ZIPConnection: Connecting to ") + inet_ntop(AF_INET6, &remote_addr.s6.sin6_addr, addrbuf, INET6_ADDRSTRLEN));
    }
//  }

    switch (remote_addr.ss.ss_family)
    {
    case AF_INET:
        if (bind(fd, (const sockaddr *)&local_addr, sizeof(sockaddr_in)) < 0)
        {
            ZWave::GD::out.printCritical(std::string("ZIPConnection: bind error:") + std::strerror(errno));
        }
        if (connect(fd, (sockaddr *)&remote_addr, sizeof(sockaddr_in)) < 0)
        {
            ZWave::GD::out.printCritical(std::string("ZIPConnection: connect error:") + std::strerror(errno));
        }
        break;
    case AF_INET6:
        setsockopt(fd, IPPROTO_IPV6, IPV6_V6ONLY, (char *)&off, sizeof(off));
        if (bind(fd, (const sockaddr *)&local_addr, sizeof(sockaddr_in6)) < 0)
        {
            ZWave::GD::out.printCritical(std::string("ZIPConnection: bind error:") + std::strerror(errno));
        }
        if (connect(fd, (sockaddr *)&remote_addr, sizeof(sockaddr_in6)) < 0)
        {
            ZWave::GD::out.printCritical(std::string("ZIPConnection: connect error:") + std::strerror(errno));
        }
        break;
    default:
        Cleanup();
        return;
    }

    sslHelper.SetConnection(this);

    /* Set new fd and set BIO to connected */

    int retry_count = 0;

    do
    {
        if (is_client)
        {
            ret = sslHelper.Handshake(fd, &remote_addr.ss);
        }
        else
        {
            ret = sslHelper.Accept(fd, &remote_addr.ss);
        }
        /* Finish handshake */

        if (ret < 0)
        {
            if (++retry_count > 5)
            {
                ZWave::GD::out.printCritical(std::string("ZIPConnection: connect error:") + (is_client ? " SSL_do_handshake: " : " SSL_accept: ") + std::strerror(errno) + " " + ERR_error_string(ERR_get_error(), (char*)buf.data()));

                Cleanup();
                return;
            }
            else std::this_thread::sleep_for(std::chrono::milliseconds(100));
        }
        else break;
    }
    while(true);

    /* Set and activate timeouts */

    timeout.tv_sec = 0;

    if (is_client) timeout.tv_usec = 100 * 1000;  // 100 ms
    else timeout.tv_usec = 30 * 1000; // reduced to 30 ms, the listener appears to behave better !!???!!!

    sslHelper.SetTimeout(&timeout);

    //if (verbose) {
    if (remote_addr.ss.ss_family == AF_INET)
    {
        if(ZWave::GD::bl->debugLevel >= 4) ZWave::GD::out.printInfo(std::string("ZIPConnection: Thread ") + std::to_string(SSLHelper::ThreadIdFunction()) + " " + inet_ntop(AF_INET, &remote_addr.s4.sin_addr, addrbuf, INET6_ADDRSTRLEN) + ":" + std::to_string(ntohs(remote_addr.s4.sin_port)));
    }
    else
    {
        if(ZWave::GD::bl->debugLevel >= 4) ZWave::GD::out.printInfo(std::string("ZIPConnection: Thread ") + std::to_string(SSLHelper::ThreadIdFunction()) + " " + inet_ntop(AF_INET6, &remote_addr.s6.sin6_addr, addrbuf, INET6_ADDRSTRLEN) + ":" + std::to_string(ntohs(remote_addr.s6.sin6_port)));
    }
//  }

    /*
        if (veryverbose && SSL_get_peer_certificate(ssl))
        {
            printf("------------------------------------------------------------\n");
            X509_NAME_print_ex_fp(stdout, X509_get_subject_name(SSL_get_peer_certificate(ssl)), 1, XN_FLAG_MULTILINE);
            printf("\n\n Cipher: %s", SSL_CIPHER_get_name(SSL_get_current_cipher(ssl)));
            printf("\n------------------------------------------------------------\n\n");
        }
    */
    if (!sslHelper.IsInitFinished())
    {
        ZWave::GD::out.printCritical("ZIPConnection: SSL: initialization did not finish");
        Cleanup();
        return;
    }

    is_running = true;

    if (!is_client && notificationsObserver)
    {
        ZIPServer *server = (ZIPServer*)notificationsObserver;

        std::lock_guard<std::mutex> lk(server->clientsMutex);
        ++server->clientsNum;
    }

    Signal(handshakeMutex, handshakeFlag, condHandshake);

    while (!(sslHelper.GetShutdown() & SSL_RECEIVED_SHUTDOWN) && num_timeouts < max_timeouts && is_running)
    {
        reading = 1;
        while (reading)
        {
            len = sslHelper.Read(buf.data(), buf.size());

            switch (sslHelper.GetError(len))
            {
            case SSL_ERROR_NONE:
                buf.resize(len);
                RecvRAW(buf);
                buf.resize(BUFFER_SIZE);

                //if (verbose) {
                if(ZWave::GD::bl->debugLevel >= 4) ZWave::GD::out.printInfo(std::string("ZIPConnection: SSL: Thread ") + std::to_string(SSLHelper::ThreadIdFunction()) + " read " + std::to_string(len) + " bytes. " + (is_client ? "Client" : "Listener"));
                //}
                reading = 0;
                num_timeouts = 0;
                break;
            case SSL_ERROR_WANT_READ:
                /* Handle socket timeouts */
                if (sslHelper.IsTimeout())
                {
                    // Wait up to 100 mseconds for incoming data before retrying.
                    int err = sslHelper.WaitForIncoming(fd, 100);

                    if (!is_running || 0 == max_timeouts)
                    {
                        Cleanup();
                        return;
                    }

                    // Check if more data is available for reading.
                    if (err > 0) continue;
                    else if (err == 0)
                    {
                        // 'Ping' the 'server' with a keep-alive message after ~30
                        // seconds of inactivity.
                        ++num_timeouts;
                        if (is_client && num_timeouts > 300)
                        {
                            SendKeepalive();
                            num_timeouts = 0;
                        }
                        Timer100ms();
                        reading = 0;
                    }
                    else
                    {
                        ZWave::GD::out.printError(std::string("ZIPConnection: Error in 'select' while reading: ") + std::to_string(errno) + " " + (is_client ? "Client" : "Listener"));
                        Cleanup();
                        return;
                    }
                }

                /* Just try again */
                break;
            case SSL_ERROR_ZERO_RETURN:
                reading = 0;
                break;
            case SSL_ERROR_SYSCALL:
                if (!handle_socket_error())
                {
                    ZWave::GD::out.printError(std::string("ZIPConnection: SSL: Socket read error. ") + (is_client ? "Client" : "Listener"));
                    int code = ERR_get_error();
                    if (0 == code) ZWave::GD::out.printError(std::string("ZIPConnection: SSL: Socket read error possibly because the socket was closed. ") + (is_client ? "Client" : "Listener"));
                    else ZWave::GD::out.printError(std::string("ZIPConnection: SSL: Socket read error: ") + ERR_error_string(code, (char*)buf.data()) + " code: " + std::to_string(sslHelper.GetError(len)) + " " + (is_client ? "Client" : "Listener"));

                    Cleanup();
                    return;
                }
                reading = 0;
                break;
            case SSL_ERROR_SSL:
                ZWave::GD::out.printError(std::string("ZIPConnection: SSL: read error: ") + ERR_error_string(ERR_get_error(), (char*)buf.data()) + " code: " + std::to_string(sslHelper.GetError(len)) + " " + (is_client ? "Client" : "Listener"));
                Cleanup();
                return;
            default:
                ZWave::GD::out.printError(std::string("ZIPConnection: Unexpected error while reading! ") + (is_client ? "Client" : "Listener"));
                Cleanup();
                return;
            }

            // check if server signaled to exit
            if (!is_client && notificationsObserver)
            {
                if (((ZIPServer*)notificationsObserver)->stopThread)
                {
                    is_running = false;
                    break;
                }
            }
        }
    }

    if (!is_client && notificationsObserver)
    {
        ZIPServer *server = (ZIPServer*)notificationsObserver;

        bool notify = false;

        std::unique_lock<std::mutex> lk(server->clientsMutex);
        if (--server->clientsNum <= 0) notify = true;
        lk.unlock();

        if (notify) server->condClients.notify_all();
    }

    Cleanup();
}


void ZIPConnection::RecvRAW(std::vector<uint8_t>& data)
{
    if (0 == data.size())
    {
        if(ZWave::GD::bl->debugLevel >= 4) ZWave::GD::out.printInfo("ZIPConnection: Received zero length packet!");
        return;
    }

    const zip_hdr* hdr = (const zip_hdr*)data.data();

    if (data.size() < sizeof(zip_hdr) || hdr->cmdClass != COMMAND_CLASS_ZIP || hdr->cmd != COMMAND_ZIP_PACKET)
    {
        if(ZWave::GD::bl->debugLevel >= 4)
        {
            ZWave::GD::out.printInfo(std::string("ZIPConnection: Received non-ZIP Packet ") + (hdr->cmdClass == COMMAND_CLASS_ZIP ? " but from ZIP class, " : "") + "length: " + std::to_string(data.size()) + " bytes:");
            ZWave::GD::out.printBinary(data);
        }
        return;
    }

    int offset = 7;

    TransmissionStatusCode curTransmissionState = TRANSMIT_NOT_OK;
    bool transmitted = false;
    bool nackwait = false;

    {
        std::lock_guard<std::mutex> mutex_lock(connMutex);

        recv_endpoint = hdr->start_end;

        if (hdr->flags0 & ZIP_PACKET_FLAGS0_ACK_REQ) SendACK(hdr->seq, hdr->dest_end, hdr->start_end);

        encapsulation1 = 0;
        encapsulation2 = 0;
        expected_delay = 0;

        if (hdr->flags1 & ZIP_PACKET_FLAGS1_HDR_EXT_INCL)
        {
            uint16_t exth_end = data[offset] + offset;
            ++offset;

            while (offset < exth_end)
            {
                int ext_type = data[offset++];
                int ext_len = data[offset++];

                switch (ext_type & 0x7f)
                {
                case ENCAPSULATION_FORMAT_INFO:
                    if (2 == ext_len)
                    {
                        encapsulation1 = data[offset];
                        encapsulation2 = data[offset + 1];
                    }
                    break;
                case ZIP_OPTION_EXPECTED_DELAY:
                    if (3 == ext_len) expected_delay = (data[offset] << 16) | (data[offset + 1] << 8) | data[offset + 2];
                    break;
                case ZIP_OPTION_MAINTENANCE_GET:
                    break;
                case ZIP_OPTION_MAINTENANCE_REPORT:
                {
                    uint8_t ima_off = offset;
                    while (ima_off < offset + ext_len)
                    {
                        uint8_t otype = data[ima_off];
                        uint8_t olen = data[ima_off + 1];

                        switch (otype)
                        {
                        case IMA_OPTION_RC:
                            if (olen >= 1) ima.route_changed = data[ima_off + 2];
                            break;
                        case IMA_OPTION_TT:
                            if (olen >= 2) ima.tramission_time = (data[ima_off + 2] << 8) | (data[ima_off + 2]);
                            break;
                        case IMA_OPTION_LWR:
                            if (olen >= 5)
                            {
                                memcpy(ima.last_working_route, &data[ima_off + 2], 4);
                                ima.speed = (transmission_speed_t)data[ima_off + 6];
                            }
                        default:
                            break;
                        }

                        ima_off += 2 + olen;
                    }
                }
                break;
                default:
                    if (ext_type & 0x80)
                    {
                        ZWave::GD::out.printError("ZIPConnection: package dropped because of unsupported option");
                        return; ///?????
                    }
                }

                offset += ext_len;
            }
        }

        if (isBusy() && hdr->seq == seq)
        {
            if (hdr->flags0 & ZIP_PACKET_FLAGS0_ACK_RES)
            {
                curTransmissionState = TRANSMIT_OK;
                transmitted = true;

                if (m_waitForResponse) StartWaitThread();
            }
            else if ((hdr->flags0 & (ZIP_PACKET_FLAGS0_WAIT_RES | ZIP_PACKET_FLAGS0_NACK_RES)) == (ZIP_PACKET_FLAGS0_WAIT_RES | ZIP_PACKET_FLAGS0_NACK_RES))
            {
                curTransmissionState = QUEUE_FULL; // maybe don't rely on the gateway queue, it might be buggy

                // maybe look into the 'expected delay'

                transmitted = true;
                nackwait = true;
            }
            else
            {
                // consider everything else as a rejection
                transmitted = true;
                if (hdr->flags0 & ZIP_PACKET_FLAGS0_NACK_QF) curTransmissionState = QUEUE_FULL; // this state is special to stop trying to resend the rejected packet
            }

        }
    } // end lock


    if ((hdr->flags1 & ZIP_PACKET_FLAGS1_ZW_CMD_INCL) && (data.size() - offset > 0))
    {
        Recv(data, offset);

        if (!is_client) max_timeouts = 0;

        if (m_waitForResponse && data.size() - offset >= 2 && data[offset] == m_waitClass && data[offset + 1] == m_waitCmd)
        {
            StopWaitThread();

            if(ZWave::GD::bl->debugLevel >= 4) ZWave::GD::out.printInfo("ZIPConnection: received expected response packet...");
            TransmitDone(TRANSMIT_OK);
            if (!is_client) ForceConnectionIdle();
            transmitted = false;
        }
    }
    else
    {
        std::string strflags;

        if (hdr->flags0 & ZIP_PACKET_FLAGS0_ACK_RES) strflags = " ACK";
        if (hdr->flags0 & ZIP_PACKET_FLAGS0_ACK_REQ) strflags += " ACKREQ";
        if (hdr->flags0 & ZIP_PACKET_FLAGS0_NACK_RES) strflags += " NACK";
        if (hdr->flags0 & ZIP_PACKET_FLAGS0_WAIT_RES) strflags += " WAIT";
        if (hdr->flags0 & ZIP_PACKET_FLAGS0_NACK_QF) strflags += " NACKQF";
        if (hdr->flags0 & ZIP_PACKET_FLAGS0_NACK_OE) strflags += " NACKOE";

        if(ZWave::GD::bl->debugLevel >= 4)
        {
            ZWave::GD::out.printInfo(std::string("ZIPConnection: Received non-command ZIP Packet") + strflags + ", length: " + std::to_string(data.size()) + " bytes:");
            ZWave::GD::out.printBinary(data);
        }
    }

    if (nackwait) return; // wait for either an ACK of NACK

    if (transmitted)
    {
        if (!m_waitForResponse || TRANSMIT_OK != curTransmissionState)
        {
            StopWaitThread();

            TransmitDone(curTransmissionState);
        }

        if (!is_client) ForceConnectionIdle();
    }
}

void ZIPConnection::StartWaitThread()
{
    // start a waiting thread
    if (!waiting) // do not start another one if already running one
    {
        timeout = 600;
        waiting = true;
        waitThread = std::thread(&ZIPConnection::WaitThreadFunc, this);
    }
}

void ZIPConnection::StopWaitThread(bool markAsNonWaiting)
{
    if (markAsNonWaiting) m_waitForResponse = false;
    if (waitThread.joinable())
    {
        try
        {
            waitThread.join();
        }
        catch(...)
        {
        }
    }
}


void ZIPConnection::WaitThreadFunc()
{
    int cnt = 0;
    do
    {
        std::this_thread::yield();
        std::this_thread::sleep_for(std::chrono::milliseconds(100));

        //std::unique_lock<std::mutex> mutex_lock(connMutex);
        ++cnt;
        if (cnt >= 50 && m_waitForResponse)
        {
            m_waitForResponse = false;

            //mutex_lock.unlock();

            TransmitDone(WAIT_REPORT_TIMEOUT);
            if (!is_client) ForceConnectionIdle();
            break;
        }
    }
    while(is_running && m_waitForResponse);

    waiting = false;
}


bool ZIPConnection::SendAsync(const uint8_t* data, uint16_t datalen, uint8_t epid, bool waitResponse, bool keepAwake, bool response)
{
    if (isBusy()) return false;

    if(ZWave::GD::bl->debugLevel >= 4) ZWave::GD::out.printInfo("ZIPConnection: sending packet async...");

    uint8_t buf[MAX_BUF_CMD];
    unsigned int offset = sizeof(zip_hdr);
    zip_hdr* hdr = (zip_hdr*)buf;

    std::lock_guard<std::mutex> lck(connMutex);

    SetEndpoint(epid);

    m_keepAwake = keepAwake;

    ++seq;
    state = STATE_TRANSMISSION_IN_PROGRESS; // set it again just in case something happened that set it back idle just before locking
    timeout = 30;

    StopWaitThread(false);

    if (waitResponse && datalen >= 2)
    {
        m_waitForResponse = true;
        m_waitClass = data[0];

        m_waitCmd = ZWAVEXml::ZWAVECmdClasses::ExpectedCmdResponse(data[0], data[1]);
    }
    else
    {
        m_waitForResponse = false;
        m_waitClass = 0;
        m_waitCmd = 0;
    }

    hdr->cmdClass = COMMAND_CLASS_ZIP;
    hdr->cmd = COMMAND_ZIP_PACKET;
    hdr->seq = seq;
    hdr->flags0 = ZIP_PACKET_FLAGS0_ACK_REQ;
    hdr->flags1 = ZIP_PACKET_FLAGS1_ZW_CMD_INCL | ZIP_PACKET_FLAGS1_HDR_EXT_INCL | ZIP_PACKET_FLAGS1_SECURE_ORIGIN;

    if (keepAwake) hdr->flags1 |= ZIP_PACKET_FLAGS1_MORE_INFORMATION;

    hdr->dest_end = remote_endpoint;
    hdr->start_end = local_endpoint;

    recv_endpoint = 0;

    buf[offset++] = 3;
    buf[offset++] = ZIP_OPTION_MAINTENANCE_GET;
    buf[offset++] = 0;

    if (response)
    {
        buf[sizeof(zip_hdr)] += 4;
        buf[offset++] = ZIP_PACKET_FLAGS0_ACK_REQ | ENCAPSULATION_FORMAT_INFO;
        buf[offset++] = 2;
        buf[offset++] = encapsulation1;
        buf[offset++] = encapsulation2;
    }

    if (offset + datalen > sizeof(buf))
    {
        TransmitDone(TRANSMIT_NOT_OK);
        if (!is_client) ForceConnectionIdle();
        return false;
    }

    memcpy(buf + offset, data, datalen);

    {
        std::lock_guard<std::mutex> lk(sendDoneMutex);
        sendDoneFlag = false;
    }

    Send(buf, offset + datalen);

    return true;
}


void ZIPConnection::SendKeepalive()
{
    // this is a ZIP NOP packet, typically it gets an ACK back
    //uint8_t keepalive[] = {COMMAND_CLASS_ZIP, COMMAND_ZIP_PACKET, ZIP_PACKET_FLAGS0_ACK_REQ, 0x40, ++seq, 0, 0, 0};

    // the NOP commands might end in the queue, so avoid sending them, send simple ACK requests
    uint8_t keepalive[] = {COMMAND_CLASS_ZIP, COMMAND_ZIP_PACKET, ZIP_PACKET_FLAGS0_ACK_REQ };

    if(ZWave::GD::bl->debugLevel >= 4) ZWave::GD::out.printInfo("ZIPConnection: sending keep alive packet...");

    Send(keepalive, sizeof(keepalive));
}

void ZIPConnection::SendACK(uint8_t recv_seq, uint8_t start_end, uint8_t dest_end)
{
    zip_hdr ack_pkt;

    ack_pkt.cmdClass = COMMAND_CLASS_ZIP;
    ack_pkt.cmd = COMMAND_ZIP_PACKET;
    ack_pkt.flags0 = ZIP_PACKET_FLAGS0_ACK_RES;

    ack_pkt.flags1 = 0;
    if (m_keepAwake) ack_pkt.flags1 |= ZIP_PACKET_FLAGS1_MORE_INFORMATION;

    ack_pkt.start_end = start_end;
    ack_pkt.dest_end = dest_end;
    ack_pkt.seq = recv_seq;

    if(ZWave::GD::bl->debugLevel >= 4) ZWave::GD::out.printInfo("ZIPConnection: Sending ACK response...");

    Send((uint8_t*)&ack_pkt, sizeof(zip_hdr));
}

void ZIPConnection::Timer100ms()
{
    if (isBusy())
    {
        --timeout;

        if (0 == timeout)
        {
            if (!is_client) ForceConnectionIdle();
            TransmitDone(TRANSMIT_TIMEOUT);
        }
    }
}

TransmissionStatusCode ZIPConnection::WaitForTransmission()
{
    if (isBusy())
    {
        WaitFor(sendDoneMutex, sendDoneFlag, condSendDone);

        ForceConnectionIdle();
    }

    return lastStatus;
}

void* ZIPConnection::GetImaData()
{
    return (void*)&ima;
}

uint16_t ZIPConnection::GetExpectedDelay()
{
    return expected_delay;
}

void ZIPConnection::SetEndpoint(uint8_t endpoint)
{
    remote_endpoint = endpoint;
}


void *ZIPConnection::GetConnection()
{
    return (void*)this;
}

void ZIPConnection::WaitFor(std::mutex& m, bool& flag, std::condition_variable& cv)
{
    std::unique_lock<std::mutex> lk(m);
    cv.wait(lk, [&flag] { return flag; });
    flag = false;
}

void ZIPConnection::Signal(std::mutex& m, bool& flag, std::condition_variable& cv)
{
    std::unique_lock<std::mutex> lk(m);
    flag = true;
    lk.unlock();
    cv.notify_all();
}


uint8_t ZIPConnection::GetUniqueSeqNo()
{
    return uniq_seqno++;
}


void ZIPConnection::SendCommandNoParam(uint8_t cmdClass, uint8_t cmd, uint8_t epid, bool waitResponse, bool keepAwake)
{
    int idx = 0;
    uint8_t buf[2];

    buf[idx++] = cmdClass;
    buf[idx++] = cmd;

    SendAsync(buf, idx, epid, waitResponse, keepAwake);
}

void ZIPConnection::SendCommandOneParam(uint8_t cmdClass, uint8_t cmd, uint8_t param, uint8_t epid, bool waitResponse, bool keepAwake)
{
    int idx = 0;
    uint8_t buf[3];

    buf[idx++] = cmdClass;
    buf[idx++] = cmd;
    buf[idx++] = param;

    SendAsync(buf, idx, epid, waitResponse, keepAwake);
}

void ZIPConnection::SendCommandParams(uint8_t cmdClass, uint8_t cmd, const std::vector<uint8_t>& params, uint8_t epid, bool waitResponse, bool keepAwake)
{
    std::vector<uint8_t> buf;
    buf.resize(2 + params.size());

    auto idx = buf.begin();
    *idx++ = cmdClass;
    *idx++ = cmd;

    std::copy(params.begin(), params.end(), idx);

    SendAsync(buf.data(), buf.size(), epid, waitResponse, keepAwake);
}

#endif // HAS_ZIP


