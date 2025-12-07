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

using namespace ns3;

NS_LOG_COMPONENT_DEFINE("TwoNodesWithRouter");

int
main(int argc, char* argv[])
{
    // Enable logging
    LogComponentEnable("UdpEchoClientApplication", LOG_LEVEL_INFO);
    LogComponentEnable("UdpEchoServerApplication", LOG_LEVEL_INFO);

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
    NodeContainer link1Nodes(n0, n1);
    NetDeviceContainer link1Devices = p2p.Install(link1Nodes);

    // Link 2: BR <-> DC (Network 2)
    NodeContainer link2Nodes(n1, n2);
    NetDeviceContainer link2Devices = p2p.Install(link2Nodes);

    // Link 2: DC <-> HQ (Network 2)
    NodeContainer link3Nodes(n2, n0);
    NetDeviceContainer link3Devices = p2p.Install(link3Nodes);

    // Install mobility model to keep nodes at fixed positions
    MobilityHelper mobility;
    mobility.SetMobilityModel("ns3::ConstantPositionMobilityModel");
    mobility.Install(nodes);

    // Set the positions for each node
    Ptr<MobilityModel> mob0 = n0->GetObject<MobilityModel>();
    Ptr<MobilityModel> mob1 = n1->GetObject<MobilityModel>();
    Ptr<MobilityModel> mob2 = n2->GetObject<MobilityModel>();

    // Triangle layout: HQ at top, BR and DC at bottom corners
    mob0->SetPosition(Vector(10.0, 2.0, 0.0));  // HQ top-center
    mob1->SetPosition(Vector(5.0, 15.0, 0.0));  // BR bottom-left
    mob2->SetPosition(Vector(15.0, 15.0, 0.0)); // DC bottom-right

    // Install Internet stack on all nodes
    InternetStackHelper stack;
    stack.Install(nodes);

    // Assign IP addresses to Network 1 (10.1.1.0/24)
    Ipv4AddressHelper address1;
    address1.SetBase("10.1.1.0", "255.255.255.0");
    Ipv4InterfaceContainer interfaces1 = address1.Assign(link1Devices);
    // HQ = 10.1.1.1
    // BR = 10.1.1.2

    // Assign IP addresses to Network 2 (10.1.2.0/24)
    Ipv4AddressHelper address2;
    address2.SetBase("10.1.2.0", "255.255.255.0");
    Ipv4InterfaceContainer interfaces2 = address2.Assign(link2Devices);
    // BR = 10.1.2.1
    // DC = 10.1.2.2

    // Assign IP addresses to Network 3 (10.1.3.0/24)
    Ipv4AddressHelper address3;
    address3.SetBase("10.1.3.0", "255.255.255.0");
    Ipv4InterfaceContainer interfaces3 = address3.Assign(link3Devices);
    // DC = 10.1.3.1
    // HQ = 10.1.3.2

    // *** Configure Static Routing ***

    // Enable IP forwarding
    n0->GetObject<Ipv4>()->SetAttribute("IpForward", BooleanValue(true));
    n1->GetObject<Ipv4>()->SetAttribute("IpForward", BooleanValue(true));
    n2->GetObject<Ipv4>()->SetAttribute("IpForward", BooleanValue(true));

    // Get static routing protocol helper
    Ipv4StaticRoutingHelper staticRoutingHelper;

    // Configure routing on HQ
    Ptr<Ipv4StaticRouting> staticRoutingN0 = staticRoutingHelper.GetStaticRouting(n0->GetObject<Ipv4>());
    // Direct Link to DC
    staticRoutingN0->AddNetworkRouteTo(
        Ipv4Address("10.1.3.0"), Ipv4Mask("255.255.255.0"), Ipv4Address("10.1.3.1"), 1, 1
    );
    // Backup Link to DC
    staticRoutingN0->AddNetworkRouteTo(
        Ipv4Address("10.1.3.0"), Ipv4Mask("255.255.255.0"), Ipv4Address("10.1.1.2"), 1, 10
    );
    // Direct Link to BR
    staticRoutingN0->AddNetworkRouteTo(
        Ipv4Address("10.1.1.0"), Ipv4Mask("255.255.255.0"), Ipv4Address("10.1.1.2"), 1, 1
    );
    // Backup link to BR
    staticRoutingN0->AddNetworkRouteTo(
        Ipv4Address("10.1.1.0"), Ipv4Mask("255.255.255.0"), Ipv4Address("10.1.3.1"), 1, 10
    );

    // Configure routing on BR
    Ptr<Ipv4StaticRouting> staticRoutingN1 = staticRoutingHelper.GetStaticRouting(n1->GetObject<Ipv4>());
    // Direct Link to DC
    staticRoutingN1->AddNetworkRouteTo(
        Ipv4Address("10.1.2.0"), Ipv4Mask("255.255.255.0"), Ipv4Address("10.1.2.2"), 1, 1
    );
    // Backup Link to DC
    staticRoutingN1->AddNetworkRouteTo(
        Ipv4Address("10.1.2.0"), Ipv4Mask("255.255.255.0"), Ipv4Address("10.1.1.1"), 1, 10
    );
    // Direct Link to HQ
    staticRoutingN1->AddNetworkRouteTo(
        Ipv4Address("10.1.1.0"), Ipv4Mask("255.255.255.0"), Ipv4Address("10.1.1.1"), 1, 1
    );
    // Backup link to HQ
    staticRoutingN1->AddNetworkRouteTo(
        Ipv4Address("10.1.1.0"), Ipv4Mask("255.255.255.0"), Ipv4Address("10.1.2.2"), 1, 10
    );

    // Configure routing on DC
    Ptr<Ipv4StaticRouting> staticRoutingN2 = staticRoutingHelper.GetStaticRouting(n2->GetObject<Ipv4>());
    // Direct Link to HQ
    staticRoutingN2->AddNetworkRouteTo(
        Ipv4Address("10.1.3.0"), Ipv4Mask("255.255.255.0"), Ipv4Address("10.1.3.2"), 1, 1
    );
    // Backup Link to HQ
    staticRoutingN2->AddNetworkRouteTo(
        Ipv4Address("10.1.3.0"), Ipv4Mask("255.255.255.0"), Ipv4Address("10.1.2.1"), 1, 10
    );
    // Direct Link to BR
    staticRoutingN2->AddNetworkRouteTo(
        Ipv4Address("10.1.2.0"), Ipv4Mask("255.255.255.0"), Ipv4Address("10.1.2.1"), 1, 1
    );
    // Backup link to BR
    staticRoutingN2->AddNetworkRouteTo(
        Ipv4Address("10.1.2.0"), Ipv4Mask("255.255.255.0"), Ipv4Address("10.1.3.2"), 1, 10
    );

    // Print routing tables for verification
    Ptr<OutputStreamWrapper> routingStream =
        Create<OutputStreamWrapper>("output/exercise1.routes", std::ios::out);
    staticRoutingHelper.PrintRoutingTableAllAt(Seconds(1.0), routingStream);

    std::cout << "\n=== Network Configuration ===\n";
    std::cout << "Node 0 (HQ) Interface 1: " << interfaces1.GetAddress(0) << " (Network 1)\n";
    std::cout << "Node 0 (HQ) Interface 2: " << interfaces3.GetAddress(1) << " (Network 3)\n";
    std::cout << "Node 1 (BR) Interface 1: " << interfaces1.GetAddress(1) << " (Network 1)\n";
    std::cout << "Node 1 (BR) Interface 2: " << interfaces2.GetAddress(0) << " (Network 2)\n";
    std::cout << "Node 2 (DC) Interface 1: " << interfaces2.GetAddress(1) << " (Network 2)\n";
    std::cout << "Node 2 (DC) Interface 2: " << interfaces3.GetAddress(0) << " (Network 3)\n";
    std::cout << "=============================\n\n";

    // Create UDP Echo Server on n2 (10.1.2.2)
    uint16_t port = 9;
    UdpEchoServerHelper echoServer(port);
    ApplicationContainer serverApps = echoServer.Install(n2);
    serverApps.Start(Seconds(1.0));
    serverApps.Stop(Seconds(10.0));

    // Create UDP Echo Client on n0 targeting n2's IP address
    UdpEchoClientHelper echoClient(interfaces3.GetAddress(0), port); // Server's IP on Network 2
    echoClient.SetAttribute("MaxPackets", UintegerValue(3));
    echoClient.SetAttribute("Interval", TimeValue(Seconds(1.0)));
    echoClient.SetAttribute("PacketSize", UintegerValue(1024));

    ApplicationContainer clientApps = echoClient.Install(n0);
    clientApps.Start(Seconds(2.0));
    clientApps.Stop(Seconds(10.0));

    // Schedule Link failure
    Simulator::Schedule(Seconds(4.0), &Ipv4::SetDown, n0->GetObject<Ipv4>(), 2);
    Simulator::Schedule(Seconds(8.0), &Ipv4::SetDown, n2->GetObject<Ipv4>(), 2);

    // *** NetAnim Configuration ***
    AnimationInterface anim("output/exercise1.anim.xml");

    // Node positions are already set via MobilityModel above
    // NetAnim will automatically use the mobility model positions

    // Set node descriptions
    anim.UpdateNodeDescription(n0, "HQ\n10.1.1.1 | 10.1.3.2");
    anim.UpdateNodeDescription(n1, "BR\n10.1.1.2 | 10.1.2.1");
    anim.UpdateNodeDescription(n2, "DC\n10.1.2.2 | 10.1.3.1");

    // Set node colors
    anim.UpdateNodeColor(n0, 0, 255, 0);   // Green for HQ
    anim.UpdateNodeColor(n1, 255, 255, 0); // Yellow for BR
    anim.UpdateNodeColor(n2, 0, 0, 255);   // Blue for DC

    // Enable PCAP tracing on all devices for Wireshark analysis
    p2p.EnablePcapAll("output/exercise1");

    // Run simulation
    Simulator::Stop(Seconds(14.0));
    Simulator::Run();
    Simulator::Destroy();

    std::cout << "\n=== Simulation Complete ===\n";
    std::cout << "Animation trace saved to: scratch/router-static-routing.xml\n";
    std::cout << "Routing tables saved to: scratch/router-static-routing.routes\n";
    std::cout << "PCAP traces saved to: scratch/router-static-routing-*.pcap\n";
    std::cout << "Open the XML file with NetAnim to visualize the simulation.\n";

    return 0;
}
