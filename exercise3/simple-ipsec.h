#ifndef SIMPLE_IPSEC_H
#define SIMPLE_IPSEC_H

#include "ns3/ipv4-address.h"
#include "ns3/packet.h"
#include "ns3/ptr.h"
#include "ns3/nstime.h"
#include <map>
#include <string>

namespace ns3 {

// Simple tag to mark encrypted packets
class IpsecTag : public Tag
{
public:
    static TypeId GetTypeId();
    
    void SetEncrypted(bool enc) { m_encrypted = enc; }
    bool IsEncrypted() const { return m_encrypted; }
    
    void SetSPI(uint32_t spi) { m_spi = spi; }
    uint32_t GetSPI() const { return m_spi; }
    
    // Tag interface
    TypeId GetInstanceTypeId() const override { return GetTypeId(); }
    uint32_t GetSerializedSize() const override { return 5; }
    void Serialize(TagBuffer i) const override {
        i.WriteU8(m_encrypted ? 1 : 0);
        i.WriteU32(m_spi);
    }
    void Deserialize(TagBuffer i) override {
        m_encrypted = (i.ReadU8() == 1);
        m_spi = i.ReadU32();
    }
    void Print(std::ostream& os) const override {
        os << "IPsec[" << (m_encrypted ? "Encrypted" : "Plain") << ",SPI=" << m_spi << "]";
    }
    
private:
    bool m_encrypted = false;
    uint32_t m_spi = 0;
};

// Simple IPsec manager - no inheritance, just plain class
class SimpleIpsec
{
public:
    SimpleIpsec();
    
    // Add Security Association
    void AddSA(Ipv4Address src, Ipv4Address dst, uint32_t spi);
    
    // Check if packet should be encrypted
    bool ShouldEncrypt(Ipv4Address src, Ipv4Address dst) const;
    
    // Encrypt a packet (adds tag and overhead)
    Ptr<Packet> Encrypt(Ptr<Packet> packet, Ipv4Address src, Ipv4Address dst);
    
    // Check if packet is encrypted
    bool IsEncrypted(Ptr<const Packet> packet) const;
    
    // Get encryption overhead in bytes
    uint32_t GetOverhead() const { return m_overhead; }
    
    // Get encryption delay
    Time GetDelay() const { return m_delay; }
    
    void SetOverhead(uint32_t bytes) { m_overhead = bytes; }
    void SetDelay(Time delay) { m_delay = delay; }
    
private:
    struct SA {
        Ipv4Address src;
        Ipv4Address dst;
        uint32_t spi;
        uint32_t seqNum;
    };
    
    std::string MakeKey(Ipv4Address src, Ipv4Address dst) const;
    
    std::map<std::string, SA> m_saMap;
    uint32_t m_overhead;  // ESP overhead in bytes
    Time m_delay;         // Encryption processing delay
};

} // namespace ns3

#endif