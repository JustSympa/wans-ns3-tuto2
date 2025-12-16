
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

NS_LOG_COMPONENT_DEFINE("MultiHopWAN");

void PrimaryPathTrace(Ptr<const Packet> packet) {
    std::cout << "t=" << Simulator::Now().GetSeconds() 
              << "s: Packet on PRIMARY path, size=" << packet->GetSize() << "\n";
}

void BackupPathTrace(Ptr<const Packet> packet) {
    std::cout << "t=" << Simulator::Now().GetSeconds() 
              << "s: Packet REROUTED to BACKUP path\n";
}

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

    // Create three nodes: A (DC), B (DR), C (BR)
    NodeContainer nodes;
    nodes.Create(3);

    Ptr<Node> A = nodes.Get(0); // Data Center
    Ptr<Node> B = nodes.Get(1); // Disaster Recovery
    Ptr<Node> C = nodes.Get(2); // Branch

    // Links Configuration
    PointToPointHelper p2p;
    p2p.SetDeviceAttribute("DataRate", StringValue("5Mbps"));
    p2p.SetChannelAttribute("Delay", StringValue("2ms"));

    NetDeviceContainer link1Devices = p2p.Install(C, A);
    NetDeviceContainer link2Devices = p2p.Install(A, B);
    NetDeviceContainer link3Devices = p2p.Install(A, B);

    // IP
    InternetStackHelper internet;
    internet.Install(nodes);

    // Assign IP addresses
    Ipv4AddressHelper ipv4;
    ipv4.SetBase("10.1.1.0", "255.255.255.0");
    Ipv4InterfaceContainer interfaceCA = ipv4.Assign(link1Devices);
    ipv4.SetBase("10.1.2.0", "255.255.255.0");
    Ipv4InterfaceContainer interfaceAB = ipv4.Assign(link2Devices);
    ipv4.SetBase("10.1.3.0", "255.255.255.0");
    Ipv4InterfaceContainer interfaceABB = ipv4.Assign(link3Devices);

    // Routing
    for(u_int32_t i = 0; i < 3; i++) nodes.Get(i)->GetObject<Ipv4>()->SetAttribute("IpForward", BooleanValue(true));
    
    if(is_olsr) {
        InternetStackHelper stack;
        OlsrHelper olsr;
        stack.SetRoutingHelper(olsr);
        stack.Install(nodes);

        // Print routing tables for verification
        Ptr<OutputStreamWrapper> routingStream =
            Create<OutputStreamWrapper>("output/exercise4/olsr.routes", std::ios::out);
        olsr.PrintRoutingTableAllAt(Seconds(1.0), routingStream);
    }
    else if(is_ospf) {
        Ipv4GlobalRoutingHelper::PopulateRoutingTables();
        Ptr<OutputStreamWrapper> routingStream =
            Create<OutputStreamWrapper>("output/exercise4/ospf.routes", std::ios::out);
        Ipv4GlobalRoutingHelper::PrintRoutingTableAllAt(Seconds(1.0), routingStream);
    }
    else {
        // Get static routing protocol helper
        Ipv4StaticRoutingHelper staticRoutingHelper;
        staticRoutingHelper.GetStaticRouting(A->GetObject<Ipv4>())->AddNetworkRouteTo(Ipv4Address("10.1.2.0"), Ipv4Mask("255.255.255.0"), Ipv4Address("10.1.2.2"), 2, 1);
        staticRoutingHelper.GetStaticRouting(A->GetObject<Ipv4>())->AddNetworkRouteTo(Ipv4Address("10.1.2.0"), Ipv4Mask("255.255.255.0"), Ipv4Address("10.1.3.2"), 3, 10);
        staticRoutingHelper.GetStaticRouting(A->GetObject<Ipv4>())->AddNetworkRouteTo(Ipv4Address("10.1.1.0"), Ipv4Mask("255.255.255.0"), Ipv4Address("10.1.1.1"), 1);
        staticRoutingHelper.GetStaticRouting(B->GetObject<Ipv4>())->AddNetworkRouteTo(Ipv4Address("10.1.2.0"), Ipv4Mask("255.255.255.0"), Ipv4Address("10.1.2.1"), 1);
        staticRoutingHelper.GetStaticRouting(B->GetObject<Ipv4>())->AddNetworkRouteTo(Ipv4Address("10.1.2.0"), Ipv4Mask("255.255.255.0"), Ipv4Address("10.1.3.1"), 2, 10);
        staticRoutingHelper.GetStaticRouting(B->GetObject<Ipv4>())->AddNetworkRouteTo(Ipv4Address("10.1.1.0"), Ipv4Mask("255.255.255.0"), Ipv4Address("10.1.2.1"), 1);
        staticRoutingHelper.GetStaticRouting(C->GetObject<Ipv4>())->AddNetworkRouteTo(Ipv4Address("10.1.1.0"), Ipv4Mask("255.255.255.0"), Ipv4Address("10.1.1.2"), 1);
        staticRoutingHelper.GetStaticRouting(C->GetObject<Ipv4>())->AddNetworkRouteTo(Ipv4Address("10.1.2.0"), Ipv4Mask("255.255.255.0"), Ipv4Address("10.1.1.2"), 1);

        // Print routing tables for verification
        Ptr<OutputStreamWrapper> routingStream =
            Create<OutputStreamWrapper>("output/exercise4/static.routes", std::ios::out);
        staticRoutingHelper.PrintRoutingTableAllAt(Seconds(1.0), routingStream);
    }
    
    if(!(is_olsr || is_ospf)) {
        std::cout << "\n=== Network Configuration ===\n";
        std::cout << "DC-A Interface 1: " << interfaceCA.GetAddress(1) << " (Network 1)\n";
        std::cout << "DC-A Interface 2: " << interfaceAB.GetAddress(0) << " (Network 2)\n";
        std::cout << "DC-A Interface 3: " << interfaceABB.GetAddress(0) << " (Network 3)\n";
        std::cout << "DR-B Interface 1: " << interfaceAB.GetAddress(1) << " (Network 2)\n";
        std::cout << "DR-B Interface 2: " << interfaceABB.GetAddress(1) << " (Network 3)\n";
        std::cout << "BR-C Interface 1: " << interfaceCA.GetAddress(0) << " (Network 1)\n";
        std::cout << "=============================\n\n";
    }

    // Mobility
    MobilityHelper mobility;
    mobility.SetMobilityModel("ns3::ConstantPositionMobilityModel");
    mobility.Install(nodes);

    A->GetObject<MobilityModel>()->SetPosition(Vector(10.0, 2.0, 0.0));
    B->GetObject<MobilityModel>()->SetPosition(Vector(5.0, 15.0, 0.0));
    C->GetObject<MobilityModel>()->SetPosition(Vector(15.0, 15.0, 0.0));

    // Applications Setup
    uint16_t port = 9;
    UdpEchoServerHelper echoServer(port);
    ApplicationContainer serverApps = echoServer.Install(A);
    serverApps.Start(Seconds(1.0));
    serverApps.Stop(Seconds(10.0));
    
    UdpEchoClientHelper echoClient(interfaceCA.GetAddress(0), port);
    echoClient.SetAttribute("MaxPackets", UintegerValue(8));
    echoClient.SetAttribute("Interval", TimeValue(Seconds(1.0)));
    echoClient.SetAttribute("PacketSize", UintegerValue(1024));
    ApplicationContainer clientApps = echoClient.Install(C);
    clientApps.Start(Seconds(2.0));
    clientApps.Stop(Seconds(10.0));

    FlowMonitorHelper flowmon;
    Ptr<FlowMonitor> monitor = flowmon.InstallAll();

    // Animations
    AnimationInterface anim("output/exercise4/anim.xml");

    anim.UpdateNodeDescription(A, "DC\n10.1.1.2 | 10.1.2.1 | 10.1.3.1");
    anim.UpdateNodeDescription(B, "DR\n10.1.2.2 | 10.1.3.2");
    anim.UpdateNodeDescription(C, "BRANCH\n10.1.1.1");

    // Set node colors
    anim.UpdateNodeColor(A, 0, 255, 0);   // Green for HQ
    anim.UpdateNodeColor(B, 255, 255, 0); // Yellow for BR
    anim.UpdateNodeColor(C, 0, 0, 255);   // Blue for DC

    // Enable PCAP tracing on all devices for Wireshark analysis
    if(is_pcap) {
        p2p.EnablePcapAll("output/exercise4/packets");
        p2p.EnablePcap("output/exercise4/primary-path", link2Devices.Get(0), true);
        p2p.EnablePcap("output/exercise4/backup-path", link3Devices.Get(0), true);
        Config::Connect("/NodeList/1/DeviceList/2/MacTx", MakeCallback(&PrimaryPathTrace));
        Config::Connect("/NodeList/1/DeviceList/3/MacTx", MakeCallback(&BackupPathTrace));
    }

    // Schedule and Run simulation
    Simulator::Schedule(Seconds(5.0), &Ipv4::SetDown, A->GetObject<Ipv4>(), 2);
    Simulator::Schedule(Seconds(8.0), &Ipv4::SetUp, A->GetObject<Ipv4>(), 2);
    Simulator::Schedule(Seconds(5.0), &Ipv4::SetDown, B->GetObject<Ipv4>(), 1);
    Simulator::Schedule(Seconds(8.0), &Ipv4::SetUp, B->GetObject<Ipv4>(), 1);
    Simulator::Stop(Seconds(10.0));
    Simulator::Run();
    Simulator::Destroy();

    monitor->CheckForLostPackets();
    Ptr<Ipv4FlowClassifier> classifier = DynamicCast<Ipv4FlowClassifier>(flowmon.GetClassifier());

    for (auto& flow : monitor->GetFlowStats()) {
        Ipv4FlowClassifier::FiveTuple t = classifier->FindFlow(flow.first);
    
        double avgDelay = flow.second.delaySum.GetSeconds() / flow.second.rxPackets;
        double lossRate = (flow.second.txPackets - flow.second.rxPackets) * 100.0 / 
                        flow.second.txPackets;
        
        std::cout << "\nBanking Transaction Flow Analysis:\n"
                << "  Source: " << t.sourceAddress << " → Dest: " << t.destinationAddress << "\n"
                << "  Packets Sent: " << flow.second.txPackets << "\n"
                << "  Packets Received: " << flow.second.rxPackets << "\n"
                << "  Packet Loss: " << lossRate << "%\n"
                << "  Avg E2E Delay: " << avgDelay * 1000 << " ms\n"
                << "  Jitter: " << (flow.second.jitterSum.GetSeconds() / 
                                    (flow.second.rxPackets - 1)) * 1000 << " ms\n";
    }
    if(is_flow) monitor->SerializeToXmlFile("output/exercise4/flow.xml", true, false);

    std::cout << "\n=== Simulation Complete ===\n";
    std::cout << "Animation trace saved to: output/exercise4/anim.xml\n";
    std::cout << "Routing tables saved to: output/exercise4/*.routes\n";
    if(is_pcap) std::cout << "PCAP traces saved to: output/exercise4/packets-*.pcap\n";
    std::cout << "Open the XML file with NetAnim to visualize the simulation.\n";

    return 0;
}