#include "simple-ipsec.h"
#include <sstream>
#include <iostream>

namespace ns3 {

// ===== IpsecTag Implementation =====

NS_OBJECT_ENSURE_REGISTERED(IpsecTag);

TypeId
IpsecTag::GetTypeId()
{
    static TypeId tid = TypeId("ns3::IpsecTag")
        .SetParent<Tag>()
        .AddConstructor<IpsecTag>();
    return tid;
}

// ===== SimpleIpsec Implementation =====

SimpleIpsec::SimpleIpsec()
    : m_overhead(50),  // 50 bytes ESP overhead (realistic)
      m_delay(MicroSeconds(100))  // 100μs crypto processing
{
}

void
SimpleIpsec::AddSA(Ipv4Address src, Ipv4Address dst, uint32_t spi)
{
    SA sa;
    sa.src = src;
    sa.dst = dst;
    sa.spi = spi;
    sa.seqNum = 0;
    
    std::string key = MakeKey(src, dst);
    m_saMap[key] = sa;
    
    std::cout << "[IPsec] SA created: " << src << " -> " << dst 
              << " | SPI=" << spi << std::endl;
}

bool
SimpleIpsec::ShouldEncrypt(Ipv4Address src, Ipv4Address dst) const
{
    std::string key = MakeKey(src, dst);
    return m_saMap.find(key) != m_saMap.end();
}

Ptr<Packet>
SimpleIpsec::Encrypt(Ptr<Packet> packet, Ipv4Address src, Ipv4Address dst)
{
    std::string key = MakeKey(src, dst);
    auto it = m_saMap.find(key);
    
    if (it == m_saMap.end()) {
        // No SA - return original packet
        return packet;
    }
    
    // Get SA and increment sequence number
    SA& sa = it->second;
    sa.seqNum++;
    
    // Create encrypted packet copy
    Ptr<Packet> encPkt = packet->Copy();
    
    // Add IPsec tag
    IpsecTag tag;
    tag.SetEncrypted(true);
    tag.SetSPI(sa.spi);
    encPkt->AddPacketTag(tag);
    
    // Add ESP overhead (simulates ESP header + trailer + auth tag)
    uint8_t* overhead = new uint8_t[m_overhead];
    for (uint32_t i = 0; i < m_overhead; i++) {
        overhead[i] = 0xAB;  // Dummy encrypted data
    }
    Ptr<Packet> overheadPkt = Create<Packet>(overhead, m_overhead);
    encPkt->AddAtEnd(overheadPkt);
    delete[] overhead;
    
    std::cout << "[IPsec-TX] Encrypted: " << src << "->" << dst 
              << " | SPI=" << sa.spi << " | Seq=" << sa.seqNum
              << " | Size: " << packet->GetSize() << "->" << encPkt->GetSize() 
              << " bytes" << std::endl;
    
    return encPkt;
}

bool
SimpleIpsec::IsEncrypted(Ptr<const Packet> packet) const
{
    IpsecTag tag;
    Ptr<Packet> pkt = packet->Copy();
    if (pkt->PeekPacketTag(tag)) {
        return tag.IsEncrypted();
    }
    return false;
}

std::string
SimpleIpsec::MakeKey(Ipv4Address src, Ipv4Address dst) const
{
    std::ostringstream oss;
    oss << src << "-" << dst;
    return oss.str();
}

} // namespace ns3