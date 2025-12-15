
#include "ns3/applications-module.h"
#include "ns3/core-module.h"
#include "ns3/internet-module.h"
#include "ns3/mobility-module.h"
#include "ns3/netanim-module.h"
#include "ns3/network-module.h"
#include "ns3/olsr-helper.h"
#include "ns3/point-to-point-module.h"
#include "ns3/flow-monitor-module.h"

using namespace ns3;

NS_LOG_COMPONENT_DEFINE("TriangularWAN");

int
main(int argc, char* argv[])
{
    bool is_olsr = false;
    bool is_ospf = false;
    bool is_pcap = false;
    bool is_flow = false;

    // Enable logging
    LogComponentEnable("UdpEchoClientApplication", LOG_LEVEL_INFO);
    LogComponentEnable("UdpEchoServerApplication", LOG_LEVEL_INFO);

    CommandLine cmd;
    cmd.AddValue("olsr", "Enable dynamic routing with OLSR", is_olsr);
    cmd.AddValue("ospf", "Enable dynamic routing close to OSPF", is_ospf);
    cmd.AddValue("pcap", "Enable PCAP tracing on all devices for Wireshark analysis", is_pcap);
    cmd.AddValue("flow", "Save Packet Flow on external file", is_flow);
    cmd.Parse(argc, argv);

    // Create three nodes: n0 (HQ), n1 (BR), n2 (DC)
    NodeContainer nodes;
    nodes.Create(3);

    Ptr<Node> n0 = nodes.Get(0); // Head Quarter
    Ptr<Node> n1 = nodes.Get(1); // Branch
    Ptr<Node> n2 = nodes.Get(2); // Data Center

    // Create point-to-point links
    PointToPointHelper p2p;
    p2p.SetDeviceAttribute("DataRate", StringValue("5Mbps"));
    p2p.SetChannelAttribute("Delay", StringValue("2ms"));

    // Link 1: HQ <-> BR (Network 1)
    NetDeviceContainer link1Devices = p2p.Install(n0, n1);

    // Link 2: HQ <-> DC (Network 2)
    NetDeviceContainer link2Devices = p2p.Install(n0, n2);

    // Link 2: BR <-> DC (Network 2)
    NetDeviceContainer link3Devices = p2p.Install(n1, n2);

    // Install mobility model to keep nodes at fixed positions
    MobilityHelper mobility;
    mobility.SetMobilityModel("ns3::ConstantPositionMobilityModel");
    mobility.Install(nodes);

    // Set the positions for each node
    Ptr<MobilityModel> mob0 = n0->GetObject<MobilityModel>();
    Ptr<MobilityModel> mob1 = n1->GetObject<MobilityModel>();
    Ptr<MobilityModel> mob2 = n2->GetObject<MobilityModel>();

    // Triangle layout: HQ at top, BR and DC at bottom corners
    mob0->SetPosition(Vector(10.0, 2.0, 0.0));  // top-center
    mob1->SetPosition(Vector(5.0, 15.0, 0.0));  // bottom-left
    mob2->SetPosition(Vector(15.0, 15.0, 0.0)); // bottom-right

    // Install Internet stack on all nodes
    InternetStackHelper stack;
    stack.Install(nodes);

    // Assign IP addresses to Network 1 (10.1.1.0/24)
    Ipv4AddressHelper address1;
    address1.SetBase("10.1.1.0", "255.255.255.0");
    Ipv4InterfaceContainer interfaces1 = address1.Assign(link1Devices);
    // HQ = 10.1.1.1    BR = 10.1.1.2

    // Assign IP addresses to Network 2 (10.1.2.0/24)
    Ipv4AddressHelper address2;
    address2.SetBase("10.1.2.0", "255.255.255.0");
    Ipv4InterfaceContainer interfaces2 = address2.Assign(link2Devices);
    // HQ = 10.1.2.1    DC = 10.1.2.2

    // Assign IP addresses to Network 3 (10.1.3.0/24)
    Ipv4AddressHelper address3;
    address3.SetBase("10.1.3.0", "255.255.255.0");
    Ipv4InterfaceContainer interfaces3 = address3.Assign(link3Devices);
    // BR = 10.1.3.1    DC = 10.1.3.2

    // *** Configure Routing ***

    // Enable IP forwarding
    for(u_int32_t i = 0; i < 3; i++) nodes.Get(i)->GetObject<Ipv4>()->SetAttribute("IpForward", BooleanValue(true));

    if(is_olsr) {
        InternetStackHelper stack;
        OlsrHelper olsr;
        stack.SetRoutingHelper(olsr);
        stack.Install(nodes);

        // Print routing tables for verification
        Ptr<OutputStreamWrapper> routingStream =
            Create<OutputStreamWrapper>("output/exercise1/olsr.routes", std::ios::out);
        olsr.PrintRoutingTableAllAt(Seconds(1.0), routingStream);
    }
    else if(is_ospf) {
        Ipv4GlobalRoutingHelper::PopulateRoutingTables();
        Ptr<OutputStreamWrapper> routingStream =
            Create<OutputStreamWrapper>("output/exercise1/ospf.routes", std::ios::out);
        Ipv4GlobalRoutingHelper::PrintRoutingTableAllAt(Seconds(1.0), routingStream);
    }
    else {
        // Get static routing protocol helper
        Ipv4StaticRoutingHelper staticRoutingHelper;

        // Configure routing on HQ
        Ptr<Ipv4StaticRouting> staticRoutingN0 = staticRoutingHelper.GetStaticRouting(n0->GetObject<Ipv4>());
        Ptr<Ipv4StaticRouting> staticRoutingN1 = staticRoutingHelper.GetStaticRouting(n1->GetObject<Ipv4>());
        Ptr<Ipv4StaticRouting> staticRoutingN2 = staticRoutingHelper.GetStaticRouting(n2->GetObject<Ipv4>());
        // HQ: Primary direct to DC (metric 1), backup via Branch (metric 10)
        staticRoutingN0->AddNetworkRouteTo(Ipv4Address("10.1.2.0"), Ipv4Mask("255.255.255.0"), Ipv4Address("10.1.2.2"), 2, 1);
        staticRoutingN0->AddNetworkRouteTo(Ipv4Address("10.1.2.0"), Ipv4Mask("255.255.255.0"), Ipv4Address("10.1.1.2"), 1, 10);
        staticRoutingN0->AddNetworkRouteTo(Ipv4Address("10.1.3.0"), Ipv4Mask("255.255.255.0"), Ipv4Address("10.1.1.2"), 1, 1);
        // Branch: Forward between HQ and DC
        staticRoutingN1->AddNetworkRouteTo(Ipv4Address("10.1.3.0"), Ipv4Mask("255.255.255.0"), Ipv4Address("10.1.3.2"), 2, 1);
        staticRoutingN1->AddNetworkRouteTo(Ipv4Address("10.1.3.0"), Ipv4Mask("255.255.255.0"), Ipv4Address("10.1.1.1"), 1, 10);
        staticRoutingN1->AddNetworkRouteTo(Ipv4Address("10.1.2.0"), Ipv4Mask("255.255.255.0"), Ipv4Address("10.1.1.1"), 1, 1);
        // DC: Primary direct to HQ (metric 1), backup via Branch (metric 10)
        staticRoutingN2->AddNetworkRouteTo(Ipv4Address("10.1.1.0"), Ipv4Mask("255.255.255.0"), Ipv4Address("10.1.2.1"), 1, 1);
        staticRoutingN2->AddNetworkRouteTo(Ipv4Address("10.1.1.0"), Ipv4Mask("255.255.255.0"), Ipv4Address("10.1.3.1"), 2, 10);
        staticRoutingN2->AddNetworkRouteTo(Ipv4Address("10.1.1.0"), Ipv4Mask("255.255.255.0"), Ipv4Address("10.1.2.1"), 1, 1);

        // Print routing tables for verification
        Ptr<OutputStreamWrapper> routingStream =
            Create<OutputStreamWrapper>("output/exercise1/static.routes", std::ios::out);
        staticRoutingHelper.PrintRoutingTableAllAt(Seconds(1.0), routingStream);
    }

    std::cout << "\n=== Network Configuration ===\n";
    std::cout << "Node 0 (HQ) Interface 1: " << interfaces1.GetAddress(0) << " (Network 1)\n";
    std::cout << "Node 0 (HQ) Interface 2: " << interfaces2.GetAddress(0) << " (Network 3)\n";
    std::cout << "Node 1 (BR) Interface 1: " << interfaces1.GetAddress(1) << " (Network 1)\n";
    std::cout << "Node 1 (BR) Interface 2: " << interfaces3.GetAddress(0) << " (Network 2)\n";
    std::cout << "Node 2 (DC) Interface 1: " << interfaces2.GetAddress(1) << " (Network 2)\n";
    std::cout << "Node 2 (DC) Interface 2: " << interfaces3.GetAddress(1) << " (Network 3)\n";
    std::cout << "=============================\n\n";

    p2p.EnablePcap("branch-traffic", nodes.Get(1)->GetDevice(0), true);
    p2p.EnablePcap("branch-traffic", nodes.Get(1)->GetDevice(1), true);
    FlowMonitorHelper flowmon;
    Ptr<FlowMonitor> monitor = flowmon.InstallAll();

    // Create UDP Echo Server on n2 (10.1.2.2)
    uint16_t port = 9;
    UdpEchoServerHelper echoServer(port);
    ApplicationContainer serverApps = echoServer.Install(n2);
    serverApps.Start(Seconds(1.0));
    serverApps.Stop(Seconds(10.0));

    // Create UDP Echo Client on n0 targeting n2's IP address
    UdpEchoClientHelper echoClient(interfaces2.GetAddress(1), port); // Server's IP on Network 2
    echoClient.SetAttribute("MaxPackets", UintegerValue(8));
    echoClient.SetAttribute("Interval", TimeValue(Seconds(1.0)));
    echoClient.SetAttribute("PacketSize", UintegerValue(1024));

    ApplicationContainer clientApps = echoClient.Install(n0);
    clientApps.Start(Seconds(2.0));
    clientApps.Stop(Seconds(10.0));

    // Schedule Link failure
    Simulator::Schedule(Seconds(4.0), &Ipv4::SetDown, n0->GetObject<Ipv4>(), 2);
    Simulator::Schedule(Seconds(8.0), &Ipv4::SetUp, n0->GetObject<Ipv4>(), 2);

    // *** NetAnim Configuration ***
    AnimationInterface anim("output/exercise1/anim.xml");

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
    if(is_pcap) p2p.EnablePcapAll("output/exercise1/packets");

    // Run simulation
    Simulator::Stop(Seconds(14.0));
    Simulator::Run();
    Simulator::Destroy();

    // After simulation
    monitor->CheckForLostPackets();
    Ptr<Ipv4FlowClassifier> classifier = DynamicCast<Ipv4FlowClassifier>(flowmon.GetClassifier());

    for (auto& flow : monitor->GetFlowStats()) {
        double avgDelay = flow.second.delaySum.GetSeconds() / flow.second.rxPackets;
        std::cout << "Avg Delay: " << avgDelay * 1000 << " ms\n"
                << "Packets: " << flow.second.rxPackets << " received\n";
    }
    if(is_flow) monitor->SerializeToXmlFile("output/exercise1/flow.xml", true, false);

    std::cout << "\n=== Simulation Complete ===\n";
    std::cout << "Animation trace saved to: output/exercise1/anim.xml\n";
    std::cout << "Routing tables saved to: output/exercise1/*.routes\n";
    if(is_pcap) std::cout << "PCAP traces saved to: output/exercise1/packets-*.pcap\n";
    std::cout << "Open the XML file with NetAnim to visualize the simulation.\n";

    return 0;
}
