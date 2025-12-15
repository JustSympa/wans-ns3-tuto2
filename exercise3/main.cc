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
#include "ns3/flow-monitor-module.h"
#include "ns3/traffic-control-module.h"
#include "simple-ipsec.h"
#include "ip-acl.h"

using namespace ns3;

NS_LOG_COMPONENT_DEFINE("TwoNodesWithRouter");

// Promiscuous packet capture
void SniffPacket(Ptr<const Packet> packet) {
    uint8_t buffer[2048];
    packet->CopyData(buffer, packet->GetSize());
    std::cout << "[ATTACKER] Payload: " << std::string((char*)buffer) << "\n";
}

int
main(int argc, char* argv[])
{
    // Enable logging
    LogComponentEnable("UdpEchoClientApplication", LOG_LEVEL_INFO);
    LogComponentEnable("UdpEchoServerApplication", LOG_LEVEL_INFO);

    bool is_ipsec = false;
    bool is_eave = false;
    bool is_ddos = false;
    bool is_ratel = false;
    bool is_acl = false;
    bool is_loadb = false;

    CommandLine cmd;
    cmd.AddValue("ipsec", "Enable IPsec VPN Implementation", is_ipsec);
    cmd.AddValue("eavesdroping", "Enable IPsec Eavesdropping Attack Simulation", is_eave);
    cmd.AddValue("ddos", "Enable DDoS Attack Simulation", is_ddos);
    cmd.AddValue("rate-limiter", "Enable Rate limiting", is_ratel);
    cmd.AddValue("acl", "Enable Access Control Lists", is_acl);
    cmd.AddValue("load-balancing", "Enable Load balancing", is_loadb);
    cmd.Parse(argc, argv);

    // Create three nodes: n0 (HQ), n1 (BR), n2 (DC)
    NodeContainer nodes, attackers;
    nodes.Create(3);
    if(is_ddos) attackers.Create(10);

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
    NetDeviceContainer* link3Attackers = 0;
    if(is_ddos){
        link3Attackers = new NetDeviceContainer[10];
        for(uint32_t i = 0; i < 10; i++) link3Attackers[i] = p2p.Install(attackers.Get(i), n1);
    }

    // Install mobility model to keep nodes at fixed positions
    MobilityHelper mobility;
    mobility.SetMobilityModel("ns3::ConstantPositionMobilityModel");
    mobility.Install(nodes);
    if(is_ddos) mobility.Install(attackers);

    // Set the positions for each node
    n0->GetObject<MobilityModel>()->SetPosition(Vector(5.0, 15.0, 0.0));
    n1->GetObject<MobilityModel>()->SetPosition(Vector(10.0, 2.0, 0.0));
    n2->GetObject<MobilityModel>()->SetPosition(Vector(15.0, 15.0, 0.0));
    if(is_ddos)
    for(u_int32_t i = 0; i < 10; i++)
    attackers.Get(i)->GetObject<MobilityModel>()->SetPosition(Vector(0.0, i * 1.0, 0.0));

    // Install Internet stack on all nodes
    InternetStackHelper stack;
    stack.Install(nodes);
    if(is_ddos) stack.Install(attackers);

    // Configure priority queue on router interface
    TrafficControlHelper* tch = 0;
    QueueDiscContainer* qdiscs = 0;
    if(is_ratel) {
        tch = new TrafficControlHelper();
        tch->SetRootQueueDisc("ns3::TbfQueueDisc",
                     "Rate", DataRateValue(DataRate("1Mbps")),
                     "Burst", UintegerValue(10000));
        tch->Install(link2Devices);
        if(is_ddos) for(u_int32_t i = 0; i < 10; i++)
        qdiscs = new QueueDiscContainer(tch->Install(link3Attackers[i]));
    }

    // Assign IP addresses to Network 1 (10.1.1.0/24)
    Ipv4AddressHelper address;
    address.SetBase("10.1.1.0", "255.255.255.0");
    Ipv4InterfaceContainer interfaces1 = address.Assign(link1Devices);

    // Assign IP addresses to Network 2 (10.1.2.0/24)
    address.SetBase("10.1.2.0", "255.255.255.0");
    Ipv4InterfaceContainer interfaces2 = address.Assign(link2Devices);

    Ipv4InterfaceContainer* attackers_interfaces = 0;
    if(is_ddos){
        attackers_interfaces = new Ipv4InterfaceContainer[10];
        for (u_int32_t i = 0; i < 10; i++) {
            std::ostringstream subnet;
            subnet << "10.1." << i + 3 << ".0";
            address.SetBase(subnet.str().c_str(), "255.255.255.0");
            attackers_interfaces[i] = address.Assign(link3Attackers[i]);
        }
    }

    SimpleIpsec* ipsec_helper;
    if(is_ipsec) {
        ipsec_helper = new SimpleIpsec();
        ipsec_helper->SetOverhead(50);
        ipsec_helper->SetDelay(MicroSeconds(100));
        
        ipsec_helper->AddSA(interfaces1.GetAddress(0), interfaces1.GetAddress(1), 1001);
        ipsec_helper->AddSA(interfaces1.GetAddress(1), interfaces1.GetAddress(0), 1002);
        
        ipsec_helper->AddSA(interfaces2.GetAddress(0), interfaces2.GetAddress(1), 2001);
        ipsec_helper->AddSA(interfaces2.GetAddress(1), interfaces2.GetAddress(0), 2002);
    }

    // *** Configure Static Routing ***

    // Enable IP forwarding on the router (n1)
    n1->GetObject<Ipv4>()->SetAttribute("IpForward", BooleanValue(true));
    Ipv4GlobalRoutingHelper::PopulateRoutingTables();

    Ptr<IpAclFilter> acl;
    if(is_acl && is_ddos) {
        if(!tch) {
            tch = new TrafficControlHelper();
            tch->SetRootQueueDisc("ns3::FifoQueueDisc");
            qdiscs = new QueueDiscContainer(tch->Install(link2Devices));
        }

        // Install queue disc on router's interface
        acl = CreateObject<IpAclFilter>();
        for(u_int32_t i = 0; i < 10; i++) acl->DenySource(attackers_interfaces[i].GetAddress(0));
        qdiscs->Get(0)->AddPacketFilter(acl);
    }

    std::cout << "\n=== Network Configuration ===\n";
    std::cout << "Node 0 (Client): " << interfaces1.GetAddress(0) << " (Network 1)\n";
    if(is_ddos)
    std::cout << "Node * (Attack): 10.1.*.1 (Network *)\n";
    std::cout << "Node 1 (Router) Interface 1: " << interfaces1.GetAddress(1) << " (Network 1)\n";
    std::cout << "Node 1 (Router) Interface 2: " << interfaces2.GetAddress(0) << " (Network 2)\n";
    std::cout << "Node 2 (Server): " << interfaces2.GetAddress(1) << " (Network 2)\n";
    std::cout << "=============================\n\n";


    // Create UDP Echo Server on n2 (10.1.2.2)
    uint16_t port = 9;
    UdpEchoServerHelper echoServer(port);
    ApplicationContainer serverApps = echoServer.Install(n2);
    serverApps.Start(Seconds(1.0));
    serverApps.Stop(Seconds(10.0));

    // Create UDP Echo Client on n0 targeting n2's IP address
    UdpEchoClientHelper echoClient(interfaces2.GetAddress(1), port); // Server's IP on Network 2
    echoClient.SetAttribute("MaxPackets", UintegerValue(10));
    echoClient.SetAttribute("Interval", TimeValue(Seconds(1.0)));
    echoClient.SetAttribute("PacketSize", UintegerValue(1024));

    ApplicationContainer clientApps = echoClient.Install(n0);
    clientApps.Start(Seconds(2.0));
    clientApps.Stop(Seconds(10.0));

    if(is_ddos) for (uint32_t i = 0; i < 10; i++) {
        UdpEchoClientHelper flood(interfaces2.GetAddress(1), port); // Server's IP on Network 2
        flood.SetAttribute("MaxPackets", UintegerValue(10));
        flood.SetAttribute("Interval", TimeValue(Seconds(1.0)));
        flood.SetAttribute("PacketSize", UintegerValue(1024));
        flood.Install(attackers.Get(i)).Start(Seconds(5.0));
    }

    // FlowMonitor for comprehensive statistics
    FlowMonitorHelper flowmon;
    Ptr<FlowMonitor> monitor = flowmon.InstallAll();

    // *** NetAnim Configuration ***
    AnimationInterface anim("output/exercise3/anim.xml");

    // Node positions are already set via MobilityModel above
    // NetAnim will automatically use the mobility model positions

    // Set node descriptions
    anim.UpdateNodeDescription(n0, "HQ\n10.1.1.1");
    anim.UpdateNodeDescription(n1, "BR\n10.1.1.2 | 10.1.2.1");
    anim.UpdateNodeDescription(n2, "DC\n10.1.2.2");
    if(is_ddos) for (uint32_t i = 0; i < 10; i++)
    anim.UpdateNodeDescription(attackers.Get(i), "Attacker");


    // Set node colors
    anim.UpdateNodeColor(n0, 0, 255, 0);   // Green for HQ
    anim.UpdateNodeColor(n1, 255, 255, 0); // Yellow for BR
    anim.UpdateNodeColor(n2, 0, 0, 255);   // Blue for DC
    if(is_ddos) for (uint32_t i = 0; i < 10; i++)
    anim.UpdateNodeColor(attackers.Get(i), 250, 0, 0);

    if(is_eave){
        n0->TraceConnectWithoutContext("PhyRxEnd", MakeCallback(&SniffPacket));
        p2p.EnablePcap("output/exercise3/eavesprod", link1Devices.Get(0), true);
    }

    // Enable PCAP tracing on all devices for Wireshark analysis
    p2p.EnablePcapAll("output/exercise3/packets");

    // Run simulation
    Simulator::Stop(Seconds(10.0));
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
        
        std::cout << "Port " << t.destinationPort << "):\n"
                << "  Avg Latency: " << avgDelay * 1000 << " ms\n"
                << "  Jitter: " << jitter * 1000 << " ms\n"
                << "  Packet Loss: " << lossRate << "%\n";
    }

    std::cout << "\n=== Simulation Complete ===\n";
    std::cout << "Animation trace saved to: output/exercise3/anim.xml\n";
    std::cout << "PCAP traces saved to: output/exercise3/packets-*.pcap\n";
    std::cout << "Open the XML file with NetAnim to visualize the simulation.\n";

    return 0;
}