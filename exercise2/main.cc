/*
 * Two nodes separated by a router with static routing
 *
 * Network Topology:
 *
 *   Network 1 (10.1.1.0/24)          Network 2 (10.1.2.0/24)
 *
 *   n0 -------------------- n1 (Router) -------------------- n2
 *      point-to-point                    point-to-point
 *      5Mbps, 2ms                        5Mbps, 2ms
 *
 * - n0 is on network 10.1.1.0/24 (IP: 10.1.1.1)
 * - n1 is the router with two interfaces:
 *     - Interface 1: 10.1.1.2 (connected to n0)
 *     - Interface 2: 10.1.2.1 (connected to n2)
 * - n2 is on network 10.1.2.0/24 (IP: 10.1.2.2)
 * - Static routes configured on n0 and n2 to reach each other through n1
 */

#include "ns3/applications-module.h"
#include "ns3/core-module.h"
#include "ns3/internet-module.h"
#include "ns3/mobility-module.h"
#include "ns3/netanim-module.h"
#include "ns3/network-module.h"
#include "ns3/point-to-point-module.h"
#include "ns3/olsr-module.h"
#include "ns3/traffic-control-module.h"
#include "ns3/flow-monitor-module.h"

using namespace ns3;

NS_LOG_COMPONENT_DEFINE("TwoNodesWithRouter");

int
main(int argc, char* argv[])
{
    // Enable logging
    // LogComponentEnable("UdpSocketFactory", LOG_LEVEL_INFO);
    // LogComponentEnable("TcpSocketFactory", LOG_LEVEL_INFO);
    LogComponentEnable("PrioQueueDisc", LOG_LEVEL_INFO);

    bool is_congestion = false;
    CommandLine cmd;
    cmd.AddValue("con", "Enable Congestion Scenario Testing", is_congestion);
    cmd.Parse(argc, argv);

    // Create three nodes: n0 (client), n1 (router), n2 (server)
    NodeContainer nodes;
    nodes.Create(3);

    Ptr<Node> n0 = nodes.Get(0); // Client
    Ptr<Node> n1 = nodes.Get(1); // Router
    Ptr<Node> n2 = nodes.Get(2); // Server

    // Create point-to-point links
    PointToPointHelper p2p;
    p2p.SetDeviceAttribute("DataRate", StringValue("5Mbps"));
    p2p.SetChannelAttribute("Delay", StringValue("2ms"));

    // Link 1: n0 <-> n1 (Network 1)
    NetDeviceContainer link1Devices = p2p.Install(n0, n1);

    // Link 2: n1 <-> n2 (Network 2)
    NetDeviceContainer link2Devices = p2p.Install(n1, n2);

    // Install mobility model to keep nodes at fixed positions
    MobilityHelper mobility;
    mobility.SetMobilityModel("ns3::ConstantPositionMobilityModel");
    mobility.Install(nodes);

    // Set the positions for each node
    n0->GetObject<MobilityModel>()->SetPosition(Vector(5.0, 15.0, 0.0));
    n1->GetObject<MobilityModel>()->SetPosition(Vector(10.0, 2.0, 0.0));
    n2->GetObject<MobilityModel>()->SetPosition(Vector(15.0, 15.0, 0.0));

    // Install Internet stack on all nodes
    InternetStackHelper stack;
    stack.Install(nodes);

    // Configure priority queue on router interface
    TrafficControlHelper tch;
    tch.SetRootQueueDisc("ns3::PfifoFastQueueDisc", "MaxSize", StringValue("100p"));
    QueueDiscContainer qdiscs = tch.Install(link2Devices);

    // Assign IP addresses to Network 1 (10.1.1.0/24)
    Ipv4AddressHelper address;
    address.SetBase("10.1.1.0", "255.255.255.0");
    Ipv4InterfaceContainer interfaces1 = address.Assign(link1Devices);
    // n0 = 10.1.1.1    n1 = 10.1.1.2 (n1's first interface)

    // Assign IP addresses to Network 2 (10.1.2.0/24)
    address.SetBase("10.1.2.0", "255.255.255.0");
    Ipv4InterfaceContainer interfaces2 = address.Assign(link2Devices);
    // n2 = 10.1.2.2    n1 = 10.1.2.1 (n1's second interface)

    // *** Configure Static Routing ***

    // Enable IP forwarding on the router (n1)
    n1->GetObject<Ipv4>()->SetAttribute("IpForward", BooleanValue(true));

    // Get static routing protocol helper
    Ipv4StaticRoutingHelper staticRoutingHelper;
    staticRoutingHelper.GetStaticRouting(n0->GetObject<Ipv4>())->AddNetworkRouteTo(Ipv4Address("10.1.2.0"), Ipv4Mask("255.255.255.0"), Ipv4Address("10.1.1.2"), 1);
    staticRoutingHelper.GetStaticRouting(n2->GetObject<Ipv4>())->AddNetworkRouteTo(Ipv4Address("10.1.1.0"), Ipv4Mask("255.255.255.0"), Ipv4Address("10.1.2.1"), 1);

    std::cout << "\n=== Network Configuration ===\n";
    std::cout << "Node 0 (Client): " << interfaces1.GetAddress(0) << " (Network 1)\n";
    std::cout << "Node 1 (Router) Interface 1: " << interfaces1.GetAddress(1) << " (Network 1)\n";
    std::cout << "Node 1 (Router) Interface 2: " << interfaces2.GetAddress(0) << " (Network 2)\n";
    std::cout << "Node 2 (Server): " << interfaces2.GetAddress(1) << " (Network 2)\n";
    std::cout << "=============================\n\n";

    // Setting Up Applications

    OnOffHelper voip("ns3::UdpSocketFactory", InetSocketAddress(interfaces2.GetAddress(1), 5000));
    voip.SetAttribute("PacketSize", UintegerValue(160));
    voip.SetAttribute("DataRate", StringValue("64kbps"));
    voip.SetAttribute("OnTime", StringValue("ns3::ConstantRandomVariable[Constant=1.0]"));
    voip.SetAttribute("OffTime", StringValue("ns3::ConstantRandomVariable[Constant=0.0]"));
    Ptr<Socket> voipSocket = Socket::CreateSocket(nodes.Get(0), UdpSocketFactory::GetTypeId());
    voipSocket->SetIpTos(0xb8); //High Priority
    ApplicationContainer voipApp = voip.Install(nodes.Get(0));
    voipApp.Start(Seconds(1.0));
    voipApp.Stop(Seconds(10.0));

    BulkSendHelper ftp("ns3::TcpSocketFactory", InetSocketAddress(interfaces2.GetAddress(1), 9));
    ftp.SetAttribute("MaxBytes", UintegerValue(10000000));
    ftp.SetAttribute("SendSize", UintegerValue(1500));
    Ptr<Socket> ftpSocket = Socket::CreateSocket(nodes.Get(0), TcpSocketFactory::GetTypeId());
    ftpSocket->SetIpTos(0x00);  // Low Priority
    ApplicationContainer ftpApp = ftp.Install(nodes.Get(0));
    ftpApp.Start(Seconds(2.0));

    PacketSinkHelper udp_recv("ns3::UdpSocketFactory", InetSocketAddress(interfaces2.GetAddress(1), 5000));
    ApplicationContainer udp_recv_app = udp_recv.Install(n2);
    udp_recv_app.Start(Seconds(0.0));
    udp_recv_app.Stop(Seconds(10.0));

    PacketSinkHelper tcp_recv("ns3::TcpSocketFactory", InetSocketAddress(interfaces2.GetAddress(1), 9));
    ApplicationContainer tcp_recv_app = tcp_recv.Install(n2);
    tcp_recv_app.Start(Seconds(0.0));
    tcp_recv_app.Stop(Seconds(10.0));


    // Oversubscribe 5Mbps link with multiple flows
    if(is_congestion) for (int i = 0; i < 5; i++) {
        BulkSendHelper bulk("ns3::TcpSocketFactory", InetSocketAddress(interfaces2.GetAddress(1), 9000 + i));
        bulk.SetAttribute("MaxBytes", UintegerValue(5000000));
        ApplicationContainer bulkApp = bulk.Install(n0);
        bulkApp.Start(Seconds(3.0 + i * 0.5));  // Stagger starts

        PacketSinkHelper _tcp_recv("ns3::TcpSocketFactory", InetSocketAddress(interfaces2.GetAddress(1), 9000 + i));
        ApplicationContainer _tcp_recv_app = _tcp_recv.Install(n2);
        _tcp_recv_app.Start(Seconds(0.0));
        _tcp_recv_app.Stop(Seconds(10.0));
    }

    // FlowMonitor for comprehensive statistics
    FlowMonitorHelper flowmon;
    Ptr<FlowMonitor> monitor = flowmon.InstallAll();

    // *** NetAnim Configuration ***
    AnimationInterface anim("output/exercise2/anim.xml");

    // Node positions are already set via MobilityModel above
    // NetAnim will automatically use the mobility model positions

    // Set node descriptions
    anim.UpdateNodeDescription(n0, "HQ\n10.1.1.1 | 10.1.2.1");
    anim.UpdateNodeDescription(n1, "BR\n10.1.1.2 | 10.1.3.1");
    anim.UpdateNodeDescription(n2, "DC\n10.1.2.2 | 10.1.3.2");

    // Set node colors
    anim.UpdateNodeColor(n0, 0, 255, 0);   // Green for HQ
    anim.UpdateNodeColor(n1, 255, 255, 0); // Yellow for BR
    anim.UpdateNodeColor(n2, 0, 0, 255);   // Blue for DC

    // Enable PCAP tracing on all devices for Wireshark analysis
    p2p.EnablePcapAll("output/exercise2/packets");

    // Run simulation
    Simulator::Stop(Seconds(14.0));
    Simulator::Run();
    Simulator::Destroy();

    // After simulation
    monitor->CheckForLostPackets();
    Ptr<Ipv4FlowClassifier> classifier = DynamicCast<Ipv4FlowClassifier>(flowmon.GetClassifier());

    for (auto& flow : monitor->GetFlowStats()) {
        Ipv4FlowClassifier::FiveTuple t = classifier->FindFlow(flow.first);
        
        // Calculate metrics
        double avgDelay = flow.second.delaySum.GetSeconds() / flow.second.rxPackets;
        double jitter = flow.second.jitterSum.GetSeconds() / (flow.second.rxPackets - 1);
        double lossRate = (flow.second.txPackets - flow.second.rxPackets) * 100.0 / 
                        flow.second.txPackets;
        
        std::cout << "Port " << t.destinationPort << " (Class " 
                << (t.destinationPort == 5000 ? "1-VoIP" : "2-FTP") << "):\n"
                << "  Avg Latency: " << avgDelay * 1000 << " ms\n"
                << "  Jitter: " << jitter * 1000 << " ms\n"
                << "  Packet Loss: " << lossRate << "%\n";
    }
    monitor->SerializeToXmlFile("output/exercise2/flow.xml", true, false);

    std::cout << "\n=== Simulation Complete ===\n";
    std::cout << "Animation trace saved to: output/exercise2/anim.xml\n";
    std::cout << "PCAP traces saved to: output/exercise2/packets-*.pcap\n";
    std::cout << "Open the XML file with NetAnim to visualize the simulation.\n";

    return 0;
}
