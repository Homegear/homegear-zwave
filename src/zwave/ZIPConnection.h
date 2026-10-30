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

#ifndef ZIPCONNECTION_H
#define ZIPCONNECTION_H

#include <cstdint>

#include "../../config.h"

#ifdef HAS_ZIP

#include <mutex>
#include <condition_variable>
#include <sys/types.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>

#include "SSLHelper.h"

#define DTLS_PORT 41230

#define MAX_BUF_CMD 2048


/**
 * Transmission status code
 */
typedef enum
{
    TRANSMIT_OK,      //!< Transmission was successful
    TRANSMIT_NOT_OK,  //!< Transmission was rejected by far end.

    /**
      The Z/IP service did not respond to the request, possibly an
      error on the IP layer. Or the Z/IP service is currently unavailable
     */
    TRANSMIT_TIMEOUT,
    QUEUE_FULL,
    WAIT_REPORT_TIMEOUT
} TransmissionStatusCode;


class ZIPRecvNotified
{
public:
    virtual void Recv(uint32_t addr, uint8_t epid, std::vector<uint8_t>& data, int offset) = 0;
};

class ZIPTransmitNotified
{
public:
    virtual void Done(uint32_t addr, uint8_t epid, TransmissionStatusCode status) = 0;
};

class ZIPConnection;


typedef void (*transfer_func_t)(ZIPConnection* connection, uint8_t* data, uint16_t datalen);
typedef void (*send_func_t)(ZIPConnection* connection, const uint8_t* data, uint16_t datalen);

/**
 * Types of tranmission speeds
 */
typedef enum
{
    SPEED_96,
    SPEED_40,
    SPEED_100,
    SPEED_200
} transmission_speed_t;

/**
 * IMA data which is returned by zconnection_get_ima_data
 */
struct ima_data
{
    uint8_t last_working_route[4];  //!< List of repeaters used in the last
    //transmission
    transmission_speed_t speed;     //!< Transmission speed using in the last
    //transmission
    uint8_t route_changed;          //!< Boolean indicating if a route change was
    //detected.
    uint16_t tramission_time;  //!< Transmission time of the transmission in ms
};

class ZIPClient;
class ZIPServer;

class ZIPConnection
{
private:
    ZIPConnection(const ZIPConnection&) = delete;
    ZIPConnection& operator=(const ZIPConnection&) = delete;

public:
    ZIPConnection();
    virtual ~ZIPConnection();

    SSLHelper sslHelper;

    union
    {
        struct sockaddr_storage ss;
        struct sockaddr_in6 s6;
        struct sockaddr_in s4;
    } local_addr, remote_addr;

    typedef enum
    {
        STATE_IDLE,
        STATE_TRANSMISSION_IN_PROGRESS,
    }  StateType;

    bool is_client;

    std::atomic_bool is_running;

    ZIPRecvNotified* notificationsObserver;
    ZIPTransmitNotified* transmissionObserver;



    void RecvRAW(std::vector<uint8_t>& data);

    void SendCommandNoParam(uint8_t cmdClass, uint8_t cmd, uint8_t epid = 0, bool waitResponse = false, bool keepAwake = false);
    void SendCommandOneParam(uint8_t cmdClass, uint8_t cmd, uint8_t param, uint8_t epid = 0, bool waitResponse = false, bool keepAwake = false);
    void SendCommandParams(uint8_t cmdClass, uint8_t cmd, const std::vector<uint8_t>& params, uint8_t epid = 0, bool waitResponse = false, bool keepAwake = false);


    uint8_t GetUniqueSeqNo();

    bool SendAsync(const uint8_t* data, uint16_t datalen, uint8_t epid = 0, bool waitResponse = false, bool keepAwake = false, bool response = false);

    TransmissionStatusCode WaitForTransmission();
    void* GetImaData();
    uint16_t GetExpectedDelay();
    void SetEndpoint(uint8_t endpoint);
    void *GetConnection();

    uint8_t GetRecvEndpoint() const { return recv_endpoint; }

    void Cleanup();

    TransmissionStatusCode WaitForHandshake()
    {
        WaitFor(handshakeMutex, handshakeFlag, condHandshake);

        return lastStatus;
    }

    bool isBusy() const
    {
        return StateType::STATE_TRANSMISSION_IN_PROGRESS == state;
    }

    void ForceConnectionIdle()
    {
        state = StateType::STATE_IDLE;
    }

    static void WaitFor(std::mutex& m, bool& flag, std::condition_variable& cv);
    static void Signal(std::mutex& m, bool& flag, std::condition_variable& cv);

protected:
    bool handle_socket_error();

    void ConnectionHandle();

    void Timer100ms();

    void SendKeepalive();
    void SendACK(uint8_t recv_seq, uint8_t start_end, uint8_t dest_en);

    void TransmitDone(TransmissionStatusCode status);
    void Send(const uint8_t* data, uint16_t datalen);
    void Recv(std::vector<uint8_t>& data, int offset);

    void StartWaitThread();
    void StopWaitThread(bool markAsNonWaiting = true);
    void WaitThreadFunc();

    std::thread waitThread;

    send_func_t send;


    std::atomic<StateType> state;

    uint8_t local_endpoint;  /// Local endpoint of the frame being sent or received
    uint8_t remote_endpoint;  /// Remote endpoint of the frame being sent or received

    uint8_t recv_endpoint;

    std::atomic<uint16_t> timeout;

    struct ima_data ima;

    std::mutex connMutex;

    std::mutex sendDoneMutex;
    bool sendDoneFlag;
    std::condition_variable condSendDone;

    std::mutex handshakeMutex;
    bool handshakeFlag;
    std::condition_variable condHandshake;


    uint8_t encapsulation1;  /// Encapsulation format of the frame being sent or received
    uint8_t encapsulation2;  /// Encapsulation format of the frame being sent or received

    uint32_t expected_delay;  /// Expected delay of the frame which has just been
    /// sent.

    int fd;

    std::atomic<uint8_t> seq;
    std::atomic<uint8_t> uniq_seqno;

    std::atomic_int max_timeouts;


    std::atomic<TransmissionStatusCode> lastStatus;

public:
    std::atomic_bool m_waitForResponse;

private:
    std::atomic<uint8_t> m_waitClass;
    std::atomic<uint8_t> m_waitCmd;

    std::atomic_bool waiting;
    std::atomic_bool m_keepAwake;

    friend class ZIPClient;
    friend class ZIPServer;
    friend class SSLHelper;
};

#endif // ZIPCONNECTION_H

#endif

