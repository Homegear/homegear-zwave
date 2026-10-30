#ifndef CMDADMIN_H
#define CMDADMIN_H

#include <cstdint>

#include "Cmd.h"

namespace ZWAVECommands
{

class NetworkManagementInclusionNodeAddStatus : public Cmd
{
public:
    NetworkManagementInclusionNodeAddStatus()
        : Cmd(0x34, 0x02), seqNo(0), status(0x01), reserved(0), nodeId(0), nodeInfoLen(0),
          Properties1(0), Properties2(0), basicDeviceClass(0), genericDeviceClass(0), specificDeviceClass(0)
    {
    }

    virtual bool IsReport() const
    {
        return true;
    }

    virtual std::vector<uint8_t> GetEncoded(unsigned int reserveAdvance = 0) const;
    virtual bool Decode(const std::vector<uint8_t>& packet, unsigned int pos = 0);

    bool IsDone() const
    {
        return status & 0x01;
    }
    bool NonSecure() const
    {
        return 0x03 == status;
    }
    bool IsFailed() const
    {
        return 0x02 == status;
    }

    uint8_t GetCapability() const
    {
        return 0x7f & Properties1;
    }
    bool IsListening() const
    {
        return 0x80 & Properties1;
    }

    uint8_t GetSecurity() const
    {
        return  0x7f & Properties2;
    }


    uint8_t seqNo;
    uint8_t status; // 1 - done, 2 - failed, 3 - security failed
    uint8_t reserved;
    uint8_t nodeId;
    uint8_t nodeInfoLen;

    uint8_t Properties1;
    uint8_t Properties2;

    uint8_t basicDeviceClass;
    uint8_t genericDeviceClass;
    uint8_t specificDeviceClass;

    std::vector<uint8_t> commandClasses;
};


class NetworkManagementInclusionNodeAdd : public Cmd
{
public:
    NetworkManagementInclusionNodeAdd()
        : Cmd(0x34, 0x01), seqNo(0), mode(0x01), txOptions(0x02)
        {
        }

    virtual std::vector<uint8_t> GetEncoded(unsigned int reserveAdvance = 0) const;
    virtual bool Decode(const std::vector<uint8_t>& packet, unsigned int pos = 0);

    void SetAddAny() { mode = 0x01; }
    void SetAddStop() { mode = 0x05; }

    uint8_t seqNo;
    uint8_t mode; // 0x1 - ANY, 0x05 STOP
    uint8_t txOptions; // 0 - normal power, no options, 0x20 - option explore, 0x02 - option low power, 0x01 - ACK, 0x04 auto route, 0x10 no route, 0x40 - no retransmit, 0x80 high power
};

class NetworkManagementInclusionNodeRemove : public Cmd
{
public:
    NetworkManagementInclusionNodeRemove()
        : Cmd(0x34, 0x03), seqNo(0), mode(0x01)
        {
        }

    virtual std::vector<uint8_t> GetEncoded(unsigned int reserveAdvance = 0) const;
    virtual bool Decode(const std::vector<uint8_t>& packet, unsigned int pos = 0);

    void SetRemoveAny() { mode = 0x01; }
    void SetRemoveStop() { mode = 0x05; }

    uint8_t seqNo;
    uint8_t mode; // 0x1 - ANY, 0x05 STOP
};

class NetworkManagementInclusionNodeRemoveStatus : public Cmd
{
public:
    NetworkManagementInclusionNodeRemoveStatus()
        : Cmd(0x34, 0x04), seqNo(0), status(0x06), nodeId(0)
        {
        }

    virtual std::vector<uint8_t> GetEncoded(unsigned int reserveAdvance = 0) const;
    virtual bool Decode(const std::vector<uint8_t>& packet, unsigned int pos = 0);

    void SetRemoveStatusFailed() { status = 0x07; }
    void SetRemoveDone() { status = 0x06; }

    bool IsRemoveStatusFailed() const { return 0x07 == status; }
    bool IsRemoveStatusDone() const { return 0x06 == status; }

    uint8_t seqNo;
    uint8_t status; // 0x1 - ANY, 0x05 STOP
    uint8_t nodeId;
};


class NetworkManagementInclusionFailedNodeRemove : public Cmd
{
public:
    NetworkManagementInclusionFailedNodeRemove()
        : Cmd(0x34, 0x07), seqNo(0), nodeId(0x0)
        {
        }

    virtual std::vector<uint8_t> GetEncoded(unsigned int reserveAdvance = 0) const;
    virtual bool Decode(const std::vector<uint8_t>& packet, unsigned int pos = 0);

    uint8_t seqNo;
    uint8_t nodeId;
};

class NetworkManagementInclusionFailedNodeRemoveStatus : public Cmd
{
public:
    NetworkManagementInclusionFailedNodeRemoveStatus()
        : Cmd(0x34, 0x08), seqNo(0), status(0x2), nodeId(0x0)
        {
        }

    virtual std::vector<uint8_t> GetEncoded(unsigned int reserveAdvance = 0) const;
    virtual bool Decode(const std::vector<uint8_t>& packet, unsigned int pos = 0);

    void SetDone() { status = 0x01; }
    void SetNotFound() { status = 0; }
    void SetFail() { status = 0x02; }

    bool IsDone() const { return 0x01 == status; }
    bool IsNotFound() const { return 0 == status; }
    bool IsFailed() const { return 0x02 == status; }

    uint8_t seqNo;
    uint8_t status;
    uint8_t nodeId;
};

class NetworkManagementInclusionFailedNodeReplace : public Cmd
{
public:
    NetworkManagementInclusionFailedNodeReplace()
        : Cmd(0x34, 0x09), seqNo(0), nodeId(0), txOptions(0x02), mode(0x01)
        {
        }

    virtual std::vector<uint8_t> GetEncoded(unsigned int reserveAdvance = 0) const;
    virtual bool Decode(const std::vector<uint8_t>& packet, unsigned int pos = 0);

    void SetStart() { mode = 0x01; }
    void SetStop() { mode = 0x05; }

    uint8_t seqNo;
    uint8_t nodeId;
    uint8_t txOptions; // 0 - normal power, no options, 0x20 - option explore, 0x02 - option low power, 0x01 - ACK, 0x04 auto route, 0x10 no route, 0x40 - no retransmit, 0x80 high power
    uint8_t mode; // 0x1 - ANY, 0x05 STOP
};


class NetworkManagementInclusionFailedNodeReplaceStatus : public Cmd
{
public:
    NetworkManagementInclusionFailedNodeReplaceStatus()
        : Cmd(0x34, 0x0A), seqNo(0), status(0x05), nodeId(0x0)
        {
        }

    virtual std::vector<uint8_t> GetEncoded(unsigned int reserveAdvance = 0) const;
    virtual bool Decode(const std::vector<uint8_t>& packet, unsigned int pos = 0);

    void SetDone() { status = 0x04; }
    void SetSecurityFailt() { status = 0x09; }
    void SetFail() { status = 0x05; }

    bool IsDone() const { return 0x04 == status; }
    bool IsSecurityFail() const { return 0x09 == status; }
    bool IsFailed() const { return 0x05 == status; }

    uint8_t seqNo;
    uint8_t status;
    uint8_t nodeId;
};

// NOTE: A controller must support Inclusion Controller Command Class if supporting S2!!!!
// the class is described in 'Zwave network-protocol command class specification' document
// I will implement this without testing after having S2 working
// the problem is that I couldn't find an inclusion controller that is available to test with
// another problem is that inclusion and exclusion are not controllable, they are initiated by the inclusion controller and cannot be rejected
// so it can be done without a 'pon' in homegear :(

class InclusionControllerInitiate : public Cmd
{
public:
    InclusionControllerInitiate() : Cmd(0x74, 0x01), nodeId(0), stepId(1)
    {
    }

    virtual std::vector<uint8_t> GetEncoded(unsigned int reserveAdvance = 0) const;
    virtual bool Decode(const std::vector<uint8_t>& packet, unsigned int pos = 0);

    uint8_t nodeId;
    uint8_t stepId; // 0x1 - proxy inclusion, 0x2 - S0 inclusion
};

class InclusionControllerComplete : public Cmd
{
public:
    InclusionControllerComplete() : Cmd(0x74, 0x02), stepId(1), status(1)
    {
    }

    virtual std::vector<uint8_t> GetEncoded(unsigned int reserveAdvance = 0) const;
    virtual bool Decode(const std::vector<uint8_t>& packet, unsigned int pos = 0);

    uint8_t stepId; // 0x1 - proxy inclusion, 0x2 - S0 inclusion
    uint8_t status; // 0x1 - ok, 0x2 - user rejected, 0x3 failed, 0x4 not supported
};

class TimeDateGet : public Cmd
{
public:
    TimeDateGet() : Cmd(0x8A, 0x03)
    {
    }

    virtual bool IsGet() const override
    {
        return true;
    }
};


class TimeTimeGet : public Cmd
{
public:
    TimeTimeGet() : Cmd(0x8A, 0x01)
    {
    }

    virtual bool IsGet() const override
    {
        return true;
    }
};

class TimeOffsetGet : public Cmd
{
public:
    TimeOffsetGet() : Cmd(0x8A, 0x06)
    {
    }

    virtual bool IsGet() const override
    {
        return true;
    }
};



class TimeDateReport : public Cmd
{
public:
    TimeDateReport() : Cmd(0x8A, 0x04), year(0), month(0), day(0)
    {
    }

    virtual bool IsReport() const override
    {
        return true;
    }

    virtual std::vector<uint8_t> GetEncoded(unsigned int reserveAdvance = 0) const;
    virtual bool Decode(const std::vector<uint8_t>& packet, unsigned int pos = 0);

    unsigned short int year;
    uint8_t month;
    uint8_t day;
};

class TimeTimeReport : public Cmd
{
public:
    TimeTimeReport() : Cmd(0x8A, 0x02), hour(0), minute(0), second(0)
    {
    }

    virtual bool IsReport() const override
    {
        return true;
    }

    virtual std::vector<uint8_t> GetEncoded(unsigned int reserveAdvance = 0) const;
    virtual bool Decode(const std::vector<uint8_t>& packet, unsigned int pos = 0);

    uint8_t hour;
    uint8_t minute;
    uint8_t second;
};


class TimeOffsetReport : public Cmd
{
public:
    TimeOffsetReport() : Cmd(0x8A, 0x07), hourTZO(0), minuteTZO(0), minuteOffsetDST(0),
    monthStartDST(0), dayStartDST(0), hourStartDST(0),
    monthEndDST(0), dayEndDST(0), hourEndDST(0)
    {
    }

    virtual bool IsReport() const override
    {
        return true;
    }

    virtual std::vector<uint8_t> GetEncoded(unsigned int reserveAdvance = 0) const;
    virtual bool Decode(const std::vector<uint8_t>& packet, unsigned int pos = 0);

    int8_t hourTZO;
    uint8_t minuteTZO;

    int8_t minuteOffsetDST;

    uint8_t monthStartDST;
    uint8_t dayStartDST;
    uint8_t hourStartDST;

    uint8_t monthEndDST;
    uint8_t dayEndDST;
    uint8_t hourEndDST;
};

}

#endif
