#ifndef IP_BASED_ACL_H
#define IP_BASED_ACL_H

// #include "ns3/core.h"
// #include "ns3/network-module.h"
// #include "ns3/internet-module.h"
// #include "ns3/point-to-point-module.h"
// #include "ns3/applications-module.h"
// #include "ns3/traffic-control-module.h"

namespace ns3{

NS_LOG_COMPONENT_DEFINE("AclExample");

// ============================================
// CUSTOM ACL FILTER CLASS
// ============================================
class IpAclFilter : public Ipv4PacketFilter
{
public:
    static TypeId GetTypeId(void)
    {
        static TypeId tid = TypeId("ns3::IpAclFilter")
            .SetParent<Ipv4PacketFilter>()
            .SetGroupName("TrafficControl")
            .AddConstructor<IpAclFilter>();
        return tid;
    }

    IpAclFilter() {}
    virtual ~IpAclFilter() {}

    // Add ACL rules
    void DenySource(Ipv4Address ip)
    {
        m_deniedSources.push_back(ip);
    }

    void DenyDestination(Ipv4Address ip)
    {
        m_deniedDestinations.push_back(ip);
    }

    void AllowOnlySource(Ipv4Address ip)
    {
        m_allowedSources.push_back(ip);
    }

    void DenyPort(uint16_t port)
    {
        m_deniedPorts.push_back(port);
    }

private:
    // Main classification logic
    virtual int32_t DoClassify(Ptr<QueueDiscItem> item) const
    {
        Ptr<Ipv4QueueDiscItem> ipItem = DynamicCast<Ipv4QueueDiscItem>(item);
        
        if (!ipItem)
        {
            return PacketFilter::PF_NO_MATCH;
        }

        Ipv4Header header = ipItem->GetHeader();
        Ipv4Address srcAddr = header.GetSource();
        Ipv4Address dstAddr = header.GetDestination();
        uint8_t protocol = header.GetProtocol();

        // Whitelist check (if configured)
        if (!m_allowedSources.empty())
        {
            bool found = false;
            for (const auto& ip : m_allowedSources)
            {
                if (srcAddr == ip)
                {
                    found = true;
                    break;
                }
            }
            if (!found)
            {
                NS_LOG_INFO("ACL DROP: Source " << srcAddr << " not in whitelist");
                return -1;  // Drop packet
            }
        }

        // Deny source check
        for (const auto& ip : m_deniedSources)
        {
            if (srcAddr == ip)
            {
                NS_LOG_INFO("ACL DROP: Denied source " << srcAddr);
                return -1;  // Drop packet
            }
        }

        // Deny destination check
        for (const auto& ip : m_deniedDestinations)
        {
            if (dstAddr == ip)
            {
                NS_LOG_INFO("ACL DROP: Denied destination " << dstAddr);
                return -1;  // Drop packet
            }
        }

        // Port-based filtering (TCP/UDP only)
        if (protocol == 6 || protocol == 17)  // TCP or UDP
        {
            Ptr<Packet> pkt = ipItem->GetPacket()->Copy();
            
            uint16_t dstPort = 0;
            if (protocol == 17)  // UDP
            {
                UdpHeader udpHdr;
                pkt->PeekHeader(udpHdr);
                dstPort = udpHdr.GetDestinationPort();
            }
            else  // TCP
            {
                TcpHeader tcpHdr;
                pkt->PeekHeader(tcpHdr);
                dstPort = tcpHdr.GetDestinationPort();
            }

            for (const auto& port : m_deniedPorts)
            {
                if (dstPort == port)
                {
                    NS_LOG_INFO("ACL DROP: Denied port " << dstPort);
                    return -1;  // Drop packet
                }
            }
        }

        // Packet allowed
        return 0;
    }

    virtual bool CheckProtocol(Ptr<QueueDiscItem> item) const
    {
        return DynamicCast<Ipv4QueueDiscItem>(item) != nullptr;
    }

    std::vector<Ipv4Address> m_deniedSources;
    std::vector<Ipv4Address> m_deniedDestinations;
    std::vector<Ipv4Address> m_allowedSources;
    std::vector<uint16_t> m_deniedPorts;
};

NS_OBJECT_ENSURE_REGISTERED(IpAclFilter);
}
#endif