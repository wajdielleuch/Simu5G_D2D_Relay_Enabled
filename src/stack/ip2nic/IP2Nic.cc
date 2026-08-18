//
//                  Simu5G
//
// Authors: Giovanni Nardini, Giovanni Stea, Antonio Virdis (University of Pisa)
//
// This file is part of a software released under the license included in file
// "license.pdf". Please read LICENSE and README files before using it.
// The above files and the present reference are part of the software itself,
// and cannot be removed from it.
//

#include <iostream>
#include <cstdlib>
using std::cerr;
using std::endl;
#include <fstream>
#include <sstream>
using std::ofstream;

#include <iostream>
#include <inet/common/ModuleAccess.h>
#include <inet/common/IInterfaceRegistrationListener.h>
#include <inet/common/socket/SocketTag_m.h>

#include <inet/transportlayer/tcp_common/TcpHeader.h>
#include <inet/transportlayer/udp/Udp.h>
#include <inet/transportlayer/udp/UdpHeader_m.h>
#include <inet/transportlayer/common/L4Tools.h>

#include <inet/networklayer/common/NetworkInterface.h>
#include <inet/networklayer/ipv4/Ipv4InterfaceData.h>
#include <inet/networklayer/ipv4/Ipv4Route.h>
#include <inet/networklayer/ipv4/IIpv4RoutingTable.h>
#include <inet/networklayer/common/L3Tools.h>
#include <inet/networklayer/ipv4/Ipv4Header_m.h>

#include <inet/linklayer/common/InterfaceTag_m.h>

#include "stack/ip2nic/IP2Nic.h"

#include "apps/cbr/CbrPacket_m.h"

#include "stack/mac/layer/LteMacBase.h"
#include "common/binder/Binder.h"
#include "common/cellInfo/CellInfo.h"


using namespace std;
using namespace inet;
using namespace omnetpp ;

Define_Module(IP2Nic);

void IP2Nic::initialize(int stage)
{
    if (stage == inet::INITSTAGE_LOCAL)
    {

         outdata.open("Final_Received_cqi.csv");
         //Clean the file first since we are using append
         if( !outdata ) { // file couldn't be opened
           cerr << "Error: file could not be opened" << endl;
           exit(1);
           }
         outdata <<"";
         outdata.close();

         outdata.open("Final_Received_cqi.csv",std::ios_base::app);
         if( !outdata ) { // file couldn't be opened
             cerr << "Error: file could not be opened" << endl;
             exit(1);
            }

        nbr_received_Packets_ = registerSignal("nbr_received_Packets");
        nbr_received_Packets_by_relay_ = registerSignal("nbr_received_Packets_by_relay");
        nbr_sent_Packets_ = registerSignal("nbr_sent_Packets");
        nbr_sent_Packets_by_relay_ = registerSignal("nbr_sent_Packets_by_relay");

        size_received_Packets_ = registerSignal("size_received_Packets");
        size_received_Packets_by_relay_ = registerSignal("size_received_Packets_by_relay");
        size_sent_Packets_ = registerSignal("size_sent_Packets");
        size_sent_Packets_by_relay_ = registerSignal("size_sent_Packets_by_relay");

        stackGateOut_ = gate("stackNic$o");
        ipGateOut_ = gate("upperLayerOut");

        setNodeType(par("nodeType").stdstringValue());

        hoManager_ = nullptr;

        ueHold_ = false;

        binder_ = getBinder();

        dualConnectivityEnabled_ = getAncestorPar("dualConnectivityEnabled").boolValue();
        if (dualConnectivityEnabled_)
            sbTable_ = new SplitBearersTable();

        if (nodeType_ == ENODEB || nodeType_ == GNODEB)
        {
            // TODO not so elegant
            cModule *bs = getParentModule()->getParentModule();
            MacNodeId masterId = getAncestorPar("masterId");
            MacNodeId cellId = binder_->registerNode(bs, nodeType_,masterId);
            nodeId_ = cellId;
            nrNodeId_ = 0;
        }
    }
    else if (stage == INITSTAGE_PHYSICAL_ENVIRONMENT) {
        if(nodeType_ == ENODEB || nodeType_ == GNODEB) {
            registerInterface();
        } else if (nodeType_ == UE) {
            cModule *ue = getParentModule()->getParentModule();

            masterId_ = ue->par("masterId");
            nodeId_ = binder_->registerNode(ue, nodeType_, masterId_);

            if (ue->hasPar("nrMasterId") && (int)ue->par("nrMasterId") != 0)   // register also the NR MacNodeId
            {
                nrMasterId_ = ue->par("nrMasterId");
                nrNodeId_ = binder_->registerNode(ue, nodeType_,nrMasterId_, true);
            }
            else
                nrNodeId_ = 0;

            registerInterface();
        } else {
            throw cRuntimeError("unhandled node type: %i", nodeType_);
        }
    }
    else if (stage == inet::INITSTAGE_STATIC_ROUTING) {
        if (nodeType_ == UE) {
            // TODO: shift to routing stage
            // if the UE has been created dynamically, we need to manually add a default route having our cellular interface as output interface
            // otherwise we are not able to reach devices outside the cellular network
            if (NOW > 0) {
                /**
                 * TODO:might need a bit more care, if interface has changed, the query might, too
                 */
                IIpv4RoutingTable *irt = getModuleFromPar<IIpv4RoutingTable>(
                        par("routingTableModule"), this);
                Ipv4Route * defaultRoute = new Ipv4Route();
                defaultRoute->setDestination(
                        Ipv4Address(inet::Ipv4Address::UNSPECIFIED_ADDRESS));
                defaultRoute->setNetmask(
                        Ipv4Address(inet::Ipv4Address::UNSPECIFIED_ADDRESS));

                defaultRoute->setInterface(networkIf);

                irt->addRoute(defaultRoute);

                // workaround for nodes using the HostAutoConfigurator:
                // Since the HostAutoConfigurator calls setBroadcast(true) for all
                // interfaces in setupNetworking called in INITSTAGE_NETWORK_CONFIGURATION
                // we must reset it to false since the cellular NIC does not support broadcasts
                // at the moment
                networkIf->setBroadcast(false);
            }
        }
    } else if (stage == inet::INITSTAGE_TRANSPORT_LAYER) {
        registerMulticastGroups();
    }
}

void IP2Nic::handleMessage(cMessage *msg)
{
  // std::cout << NOW << "   ------------------> RECEPTION BY  " << nrNodeId_ << endl;

    if( nodeType_ == UE || nodeType_ == ENODEB || nodeType_ == GNODEB)
    {
        // message from transport: send to stack
        if (msg->getArrivalGate()->isName("upperLayerIn"))
        {
            auto ipDatagram = check_and_cast<Packet *>(msg);
            EV << "LteIp: message from transport: send to stack" << endl;
         //   std::cout << "LteIp: message from transport: send to stack" << endl;

            fromIpUe(ipDatagram);
        }
        else if(msg->getArrivalGate()->isName("stackNic$i"))
        {
            // ====================================================================================================================
            //=====================================================================================================================
            //               Loosely coupled Ue_RELAY Function Implemented here at Packet Reception
            //=====================================================================================================================
            //=====================================================================================================================

            // check if Loosely coupled is ON and NOW > 0.5

           // std::cout  <<  " AT " << NOW << " ------------------> 2  - FROM IP2NIC  Packet Received By " << UE  << endl;

            if ( (binder_->bLooselyD2D_) && (NOW > 0.3) && (nodeType_== UE ) || ((nodeType_ != UE)  && (binder_->bLooselyD2D_with_gnb_ )&& (NOW > 0.5)))

            {
                auto pkt = check_and_cast<Packet *>(msg);

                auto ipHeader = pkt->peekAtFront<Ipv4Header>();
                auto srcAddr  = ipHeader->getSrcAddress();
                auto destAddr = ipHeader->getDestAddress();

              //  stringstream strValue;
              //  strValue << pkt->getName();
             //   unsigned int intValue;
              //  strValue >> intValue;


           //     std::cout <<  " FINAL DESTINATION FROM getName : " << destAddr << endl;

             //   auto destAddr = binder_->getIPv4Address(intValue);

               auto Mac_Node_destAddr = binder_->getNrMacNodeId(destAddr);


                if ((destAddr == binder_->getIPv4Address(nrNodeId_)) && !binder_->bD2DMulticast_ ) //|| (destAddr == server_addr_)) // This is the  Final Destination
                {
                  //  std::cout << " Relay_step 01 " << endl;
                    //std::cout << "FINAL Receiver  : " << nrNodeId_ << "Arrived to Final Destination UE according to IPV4_Dest_Add" << endl;

                    EV << "LteIp: message from stack: send to transport" << endl;
                   //  std::cout <<" AT  ------->" << NOW << " -------> PKT RECEIVED BY : " << nrNodeId_ << "With IP " <<destAddr << " as Final Destination FROM last neighbor : " << binder_->getNrMacNodeId(srcAddr) << " New : " << pkt->addTagIfAbsent<FlowControlInfo>()->getSourceId() <<endl;
                   // auto pkt = check_and_cast<Packet *>(msg);

                  //  emit(nbr_received_Packets_by_relay_, nbr_received_Packets_by_relay_sum++);
                    emit(nbr_received_Packets_, nbr_received_Packets_sum++);
                    size_received_Packets_sum+=pkt->getBitLength();
                    emit(size_received_Packets_, size_received_Packets_sum);

                    // DISPLAY PACKET BEFORE SENDING


                    display_Packet( pkt);

                //    outdata << NOW <<  " ;   Received by " << nrNodeId_ << endl;

                    pkt->removeTagIfPresent<SocketInd>();
                    removeAllSimu5GTags(pkt);
                    pkt->setName("CBR");
                    toIpUe(pkt);
                    //delete pkt;
                }
                else // not Final Destination yet ..This is a Relay..OR Using Multicast Mode
                {
                 outdata <<  " AT " << NOW << ";" << " RCV by Relay " << nrNodeId_ ;
                // std::cout << " Reveived by Relay : " << nrNodeId_ << "From : " << pkt->addTagIfAbsent<FlowControlInfo>()->getSourceId() << endl;
                 MacNodeId srcId_ = binder_->getMacNodeId(srcAddr);

                 MacNodeId dest_addr_ = Mac_Node_destAddr;
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

                 // Many destinations
                    // Two Strategies :
                    // (1) Unicast : check D2DMulticast : should be set to False
                    // (2) Broadcast : check D2DMulticast : should be set to True
                   // to_send_nodes  will be defined consequentely

                  std::vector<MacNodeId> to_send_nodes;

                 if (! binder_->bD2DMulticast_)
                 { //std::cout << "Without bD2DMulticast_  MODE  EXECUTED BY Relay " << nrNodeId_ << "Destination is " <<  Mac_Node_destAddr << endl;
                   //std::cout<< "Best Next Hop Proposed is : " << binder_->get_Best_Next(nrNodeId_, Mac_Node_destAddr) ;

                  if (binder_->get_Best_Next(nrNodeId_, Mac_Node_destAddr) != 1313)
                    to_send_nodes.push_back(binder_->get_Best_Next(nrNodeId_, Mac_Node_destAddr));

                 }
                 if ( binder_->bD2DMulticast_)             // Implement Multicast ALGO HERE

                 {

                     to_send_nodes = binder_->get_next_Hops(nrNodeId_);

                 std::vector<Packet*> packet_Vector;

                 for (int i = 0; i<to_send_nodes.size(); i++)
                  { // handle every nextHop
                     packet_Vector.push_back(pkt->dup());

                  if ( pkt->addTagIfAbsent<FlowControlInfo>()->getSourceId() != to_send_nodes[i])
                  {

                  packet_Vector[i]->getTagForUpdate<FlowControlInfo>()->setDstAddr(binder_->getIPv4Address(to_send_nodes[i]).getInt());
                  packet_Vector[i]->getTagForUpdate<FlowControlInfo>()->setSrcAddr(binder_->getIPv4Address(nrNodeId_).getInt());
                  packet_Vector[i]->getTagForUpdate<FlowControlInfo>()->setD2dRxPeerId(to_send_nodes[i]);
                  packet_Vector[i]->getTagForUpdate<FlowControlInfo>()->setDestId(to_send_nodes[i]);
                  packet_Vector[i]->getTagForUpdate<FlowControlInfo>()->setD2dTxPeerId(srcId_);
                  packet_Vector[i]->getTagForUpdate<FlowControlInfo>()->setSourceId(nrNodeId_);


                  // Update Ip Header
                  auto ipHeader = packet_Vector[i]->removeAtFront<Ipv4Header>();

                  ipHeader->setDestAddress(inet::Ipv4Address(binder_->getIPv4Address(to_send_nodes[i])));
                  ipHeader->setSrcAddress(inet::Ipv4Address(binder_->getIPv4Address(nrNodeId_)));
                 // ipHeader->setSrcAddress(binder_->getIPv4Address(srcId_));

                  packet_Vector[i]->insertAtFront(ipHeader);

                  // DISPLAY PAcKET Before Sending

                  display_Packet( packet_Vector[i]);


                 // std::cout << " --> Relay " << nrNodeId_ <<  "sending D2D Packet Copy to next Hop : " << to_send_nodes[i] << endl;

                  // add CQI value before sending
                  int cqi;
                  if (to_send_nodes[i] == 0)
                     cqi = binder_->d2D_CQI_Map_[nrNodeId_][1];
                   else if (nrNodeId_ == 0)
                     cqi = binder_->d2D_CQI_Map_[0][to_send_nodes[i]];
                     else
                        cqi = binder_->d2D_CQI_Map_[nrNodeId_][to_send_nodes[i]];


                  // std::cout << "Relay Sending Packet from " << nrNodeId_ << "   To  :   " << to_send_nodes[i] << "  With CQI : " << cqi <<  endl;

                   outdata << "MultiCast Relay Sending Packet from " << nrNodeId_ << "   To  :   " << to_send_nodes[i] << "  With CQI : " << cqi <<  endl;

                  string name(packet_Vector[i]->getName());

                 // char *intStr = itoa(itoa(nrNodeId_));

                  stringstream ss;
                  ss << nrNodeId_;
                  string str1 = ss.str();

                //  string _nrNodeId__ = string();

                  string str = name + " ; " + " from : " + str1 + " with : " + std::to_string(cqi) ;
                  char* cqi_ = (char*) str.c_str();

                 // packet_Vector[i]->setName(cqi_);

                  emit(nbr_sent_Packets_by_relay_, nbr_sent_Packets_by_relay_sum++);
                  size_sent_Packets_by_relay_sum+=pkt->getBitLength();
                  emit(size_sent_Packets_by_relay_, size_sent_Packets_by_relay_sum);


                  binder_->next_Tx[nrNodeId_] = to_send_nodes[i];

                  send(packet_Vector[i],stackGateOut_);
                  }
                  }

 // TAKE A COPY FOR ME BEFORE Leaving
                 pkt->removeTagIfPresent<SocketInd>();
                 removeAllSimu5GTags(pkt);
                 pkt->setName("CBR");
                 toIpUe(pkt);
                // delete pkt;
// END MULTICAST ALGO
                 }
                 else // Unicast ALGO
                 {
                 if (dest_addr_ == 0)
                     dest_addr_ = 1;

                 emit(nbr_received_Packets_by_relay_, nbr_received_Packets_by_relay_sum++);
                 size_received_Packets_by_relay_sum+=pkt->getBitLength();
                 emit(size_received_Packets_by_relay_, size_received_Packets_by_relay_sum);
                 if ( !Check_if_exist(to_send_nodes,dest_addr_))
                 {
                     std::vector<Packet*> packet_Vector;

                     for (int i = 0; i<to_send_nodes.size(); i++)
                      { // handle every nextHop
                         packet_Vector.push_back(pkt->dup());

                      if ( pkt->addTagIfAbsent<FlowControlInfo>()->getSourceId() != to_send_nodes[i])
                      {

                      packet_Vector[i]->getTagForUpdate<FlowControlInfo>()->setDstAddr(binder_->getIPv4Address(to_send_nodes[i]).getInt());
                      packet_Vector[i]->getTagForUpdate<FlowControlInfo>()->setSrcAddr(binder_->getIPv4Address(nrNodeId_).getInt());
                      packet_Vector[i]->getTagForUpdate<FlowControlInfo>()->setD2dRxPeerId(to_send_nodes[i]);
                      packet_Vector[i]->getTagForUpdate<FlowControlInfo>()->setDestId(to_send_nodes[i]);
                      packet_Vector[i]->getTagForUpdate<FlowControlInfo>()->setD2dTxPeerId(srcId_);
                      packet_Vector[i]->getTagForUpdate<FlowControlInfo>()->setSourceId(nrNodeId_);


                      // Update Ip Header
                      auto ipHeader = packet_Vector[i]->removeAtFront<Ipv4Header>();

                      ipHeader->setDestAddress(inet::Ipv4Address(binder_->getIPv4Address(to_send_nodes[i])));
                      ipHeader->setSrcAddress(inet::Ipv4Address(binder_->getIPv4Address(nrNodeId_)));
                     // ipHeader->setSrcAddress(binder_->getIPv4Address(srcId_));

                      packet_Vector[i]->insertAtFront(ipHeader);

                      // DISPLAY PAcKET Before Sending

                      display_Packet( packet_Vector[i]);


                     // std::cout << " --> Relay " << nrNodeId_ <<  "sending D2D Packet Copy to next Hop : " << to_send_nodes[i] << endl;

                      // add CQI value before sending
                      int cqi;
                      if (to_send_nodes[i] == 0)
                         cqi = binder_->d2D_CQI_Map_[nrNodeId_][1];
                       else if (nrNodeId_ == 0)
                         cqi = binder_->d2D_CQI_Map_[0][to_send_nodes[i]];
                         else
                            cqi = binder_->d2D_CQI_Map_[nrNodeId_][to_send_nodes[i]];


                      // std::cout << "Relay Sending Packet from " << nrNodeId_ << "   To  :   " << to_send_nodes[i] << "  With CQI : " << cqi <<  endl;

                       outdata << "Relay Sending Packet from " << nrNodeId_ << "   To  :   " << to_send_nodes[i] << "  With CQI : " << cqi <<  endl;

                      string name(packet_Vector[i]->getName());

                     // char *intStr = itoa(itoa(nrNodeId_));

                      stringstream ss;
                      ss << nrNodeId_;
                      string str1 = ss.str();

                    //  string _nrNodeId__ = string();

                      string str = name + " ; " + " from : " + str1 + " with : " + std::to_string(cqi) ;
                      char* cqi_ = (char*) str.c_str();

                     // packet_Vector[i]->setName(cqi_);

                      emit(nbr_sent_Packets_by_relay_, nbr_sent_Packets_by_relay_sum++);
                      size_sent_Packets_by_relay_sum+=pkt->getBitLength();
                      emit(size_sent_Packets_by_relay_, size_sent_Packets_by_relay_sum);


                      binder_->next_Tx[nrNodeId_] = to_send_nodes[i];

                      send(packet_Vector[i],stackGateOut_);
                      }
                      }
                     delete pkt;
                 }
                 else
                     {// The destination is on the nexthop

                     emit(nbr_sent_Packets_by_relay_, nbr_sent_Packets_by_relay_sum++);
                     size_sent_Packets_by_relay_sum+=pkt->getBitLength();
                     emit(size_sent_Packets_by_relay_, size_sent_Packets_by_relay_sum);

                     pkt->getTagForUpdate<FlowControlInfo>()->setDstAddr(binder_->getIPv4Address(Mac_Node_destAddr).getInt());
                     pkt->getTagForUpdate<FlowControlInfo>()->setSrcAddr(binder_->getIPv4Address(nrNodeId_).getInt());
                     pkt->getTagForUpdate<FlowControlInfo>()->setD2dRxPeerId(Mac_Node_destAddr);
                     pkt->getTagForUpdate<FlowControlInfo>()->setDestId(Mac_Node_destAddr);
                     pkt->getTagForUpdate<FlowControlInfo>()->setD2dTxPeerId(nrNodeId_);
                     pkt->getTagForUpdate<FlowControlInfo>()->setSourceId(nrNodeId_);

                     // Update Ip Header
                     auto ipHeader = pkt->removeAtFront<Ipv4Header>();

                     ipHeader->setDestAddress(inet::Ipv4Address(binder_->getIPv4Address(Mac_Node_destAddr)));

                     ipHeader->setSrcAddress(inet::Ipv4Address(binder_->getIPv4Address(nrNodeId_)));

                     pkt->insertAtFront(ipHeader);

                     // DISPLAY PAcKET Before Sending

                     display_Packet(pkt);

                     printControlInfo(pkt);

                     // add CQI value before sending
                     int cqi;
                     if (dest_addr_ == 0)
                         cqi = binder_->d2D_CQI_Map_[nrNodeId_][1];
                     else if (nrNodeId_ == 0)
                         cqi = binder_->d2D_CQI_Map_[1][dest_addr_];
                     else
                     cqi = binder_->d2D_CQI_Map_[nrNodeId_][dest_addr_];

                    // std::cout << "the LAST Relay  : Sending Packet from " << nrNodeId_ << "   To  :   " << dest_addr_ << "  With CQI : " << cqi <<  endl;
                     outdata << "Relay Sending Packet from " << nrNodeId_ << "   To  :   " << dest_addr_ << "  With CQI : " << cqi <<  endl;
                     string name(pkt->getName());
                     string str = name + ";" + std::to_string(cqi);
                     char* cqi_ = (char*) str.c_str();
                   //  pkt->setName(cqi_);

                     binder_->next_Tx[nrNodeId_] = dest_addr_;
                     // since the last node will not have a next and computeTxParams in amcD2D require this
                     binder_->next_Tx[dest_addr_] = nrNodeId_;
                     send(pkt,stackGateOut_);
                    // delete pkt;
                      }
                 } // end Unicast Mode

                 }
                 }
     // Not D2D LMode
            else
            {
                EV << "LteIp: message from stack: send to transport" << endl;
                //std::cout << "LteIp: message from stack: send to transport" << endl;
                auto pkt = check_and_cast<Packet *>(msg);
                if (NOW > 0.3)
                {emit(nbr_received_Packets_, nbr_received_Packets_sum++);
                size_received_Packets_sum+=pkt->getBitLength();
                emit(size_received_Packets_, size_received_Packets_sum);
                }
                pkt->removeTagIfPresent<SocketInd>();
                removeAllSimu5GTags(pkt);
                toIpUe(pkt);
             }
        }
        else
        {
            // error: drop message
            EV << "IP2Nic (UE): Wrong gate " << msg->getArrivalGate()->getName() << endl;
            delete msg;
        }
    }
   // std::cout << NOW << "   ------------------> END HANDLING BY  " << nrNodeId_ << endl;
}

void IP2Nic::setNodeType(std::string s)
{
    nodeType_ = aToNodeType(s);
    EV << "Node type: " << s << " -> " << nodeType_ << endl;
}

void IP2Nic::fromIpUe(Packet * datagram)
{
    EV << "IP2Nic::fromIpUe - message from IP layer: send to stack: "  << datagram->str() << std::endl;
 //   std::cout << "IP2Nic::fromIpUe - message from IP layer: send to stack: "  << datagram->str() << std::endl;

    // Remove control info from IP datagram
    datagram->removeTagIfPresent<SocketInd>();
    removeAllSimu5GTags(datagram);

    // Remove InterfaceReq Tag (we already are on an interface now)
    datagram->removeTagIfPresent<InterfaceReq>();

    if (ueHold_)
    {
        // hold packets until handover is complete
        ueHoldFromIp_.push_back(datagram);
    }
    else
    {
        if (masterId_ == 0 && nrMasterId_ == 0)  // UE is detached
        {
            EV << "IP2Nic::fromIpUe - UE is not attached to any serving node. Delete packet." << endl;
            delete datagram;
        }
        else
            toStackUe(datagram);
    }
}

void IP2Nic::toStackUe(Packet * pkt)
{
 // Note : Check if dest is the same than nextHop
    binder_ = getBinder();
    auto ipHeader = pkt->peekAtFront<Ipv4Header>();


    auto srcAddr  = ipHeader->getSrcAddress();
    auto destAddr = ipHeader->getDestAddress();
    short int tos = ipHeader->getTypeOfService();
    int headerSize = ipHeader->getHeaderLength().get();
    int transportProtocol = ipHeader->getProtocolId();

    // TODO Add support to IPv6 (=> see L3Tools.cc of INET)

    // inspect packet depending on the transport protocol type
    // TODO: needs refactoring (redundant code, see toStackBs())
    if (transportProtocol == IP_PROT_TCP) {
        auto tcpHeader = pkt->peekDataAt<tcp::TcpHeader>(ipHeader->getChunkLength());
        headerSize += B(tcpHeader->getHeaderLength()).get();
    }
    else if (transportProtocol == IP_PROT_UDP) {
        headerSize += inet::UDP_HEADER_LENGTH.get();
    }
    else {
        EV_ERROR << "Unknown transport protocol id." << endl;
    }
    pkt->addTagIfAbsent<FlowControlInfo>()->setSrcAddr(srcAddr.getInt());
    pkt->addTagIfAbsent<FlowControlInfo>()->setDstAddr(destAddr.getInt());
    pkt->addTagIfAbsent<FlowControlInfo>()->setHeaderSize(headerSize);
    //pkt->addTagIfAbsent<FlowControlInfo>()->setTypeOfService(99);
    //printControlInfo(pkt);

    // mark packet for using NR
    if (!markPacket(pkt->getTagForUpdate<FlowControlInfo>()))
     {
     EV << "IP2Nic::toStackUe - UE is not attached to any serving node. Delete packet." << endl;
     delete pkt;
     }
    else
    {

        // Check if Loosely D2D is enabled before sending the  Packet.
        // if loosely coupled D2D is activated, we should check nexthot of the Source node and decide
        // how to send the message. Redirecting the Packet is easy, we have just to change the destId

    // ===========================================================================   SENDER ALOGO      =================================================================================================================================================
    // =================================================================================================================================================================================================================================================
    // SENDER ALOGO : Added for Loosely Coupled for sent Packets
    // This Modify destAddr field by adding next Hop for all possible
    // ====================================================================================================================================================================
    // ====================================================================================================================================================================
        if (( nodeType_== UE) && (binder_->bLooselyD2D_) && (NOW > 0.3) )
            {
               // Modify destAddr to next Hop
                MacNodeId srcId_ = binder_->getNrMacNodeId(srcAddr);
                MacNodeId destId_ = binder_->getNrMacNodeId(destAddr);

                if (destId_ == 0)
                    destId_ = 1;

                ///////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
                std::vector<MacNodeId> to_send_nodes{};

                auto Mac_Node_destAddr = binder_->getNrMacNodeId(destAddr);
                if (! binder_->bD2DMulticast_)
                {

                // std::cout << endl << endl <<  "=============================================" << NOW << "       NEW PACKET TO SEND ============================================= "<< endl ;

                // std::cout << "In SENDER : Without bD2DMulticast_  MODE  EXECUTED BY  " << nrNodeId_ << "Destination is " <<  Mac_Node_destAddr << endl;
                // std::cout<< "Best Next Hop Proposed is : " << binder_->get_Best_Next(nrNodeId_, destId_) ;

                 if ((binder_->get_Best_Next(nrNodeId_, destId_) != 1313))
                  to_send_nodes.push_back(binder_->get_Best_Next(srcId_, destId_));
                }
                else
                 to_send_nodes = binder_->get_next_Hops(srcId_);

                //check if Dest_id is on the next_Hop
              ///  std::cout <<"SENDER : the Final destination is --> " << destId_ <<endl;

                if (! binder_->bD2DMulticast_)
                { // We Handle the Unicast Mode
                if ( !Check_if_exist(to_send_nodes,destId_))
                {   // the Dest_ID is not directly connected to the Sender, we send Pkt throw relays
                   // std::cout << "SENDER : Sending Packet from original sender Throw Relays " << endl;
                    std::vector<Packet*> packet_Vector;
                 for (int i = 0; i<to_send_nodes.size(); i++)
                  {
                    // creates as much Packets as number of next hops
                    packet_Vector.push_back(pkt->dup());

                     //Packet* pkt_ = check_and_cast<Packet *>(msg);
                     // Wajdi New Add

                    string str_ = std::to_string(destId_);
                    char* Final_Id = (char*) str_.c_str();
                    packet_Vector[i]->setName(Final_Id);

                    packet_Vector[i]->getTagForUpdate<FlowControlInfo>()->setDstAddr(binder_->getIPv4Address(to_send_nodes[i]).getInt());
                    packet_Vector[i]->getTagForUpdate<FlowControlInfo>()->setSrcAddr(binder_->getIPv4Address(srcId_).getInt());
                    packet_Vector[i]->getTagForUpdate<FlowControlInfo>()->setD2dRxPeerId(to_send_nodes[i]);
                    packet_Vector[i]->getTagForUpdate<FlowControlInfo>()->setDestId(to_send_nodes[i]);

                    packet_Vector[i]->getTagForUpdate<FlowControlInfo>()->setD2dTxPeerId(srcId_);
                    packet_Vector[i]->getTagForUpdate<FlowControlInfo>()->setSourceId(srcId_);

                    auto ipHeader = packet_Vector[i]->removeAtFront<Ipv4Header>();

                    ipHeader->setDestAddress(inet::Ipv4Address(binder_->getIPv4Address(to_send_nodes[i])));
                    ipHeader->setSrcAddress(binder_->getIPv4Address(srcId_));

                    packet_Vector[i]->insertAtFront(ipHeader);



                    // DISPLAY PAcKET Before Sending

                    display_Packet( packet_Vector[i]);

                   // printControlInfo(packet_Vector[i]);
                    emit (nbr_sent_Packets_, nbr_sent_Packets_sum++);
                    size_sent_Packets_sum += packet_Vector[i]->getBitLength();
                    emit (size_sent_Packets_, size_sent_Packets_sum);

                    // add CQI value before sending
                    int cqi;
                     if (to_send_nodes[i] == 0)
                       cqi = binder_->d2D_CQI_Map_[nrNodeId_][1];
                     else if (nrNodeId_ == 0)
                       cqi = binder_->d2D_CQI_Map_[1][to_send_nodes[i]];
                     else
                       cqi = binder_->d2D_CQI_Map_[nrNodeId_][to_send_nodes[i]];

                   // std::cout << "SENDER : transfer copy of Packet to Relay : " << to_send_nodes[i] <<  endl ;
                   // std::cout << "SENDER : Sending Packet from " << packet_Vector[i]->addTagIfAbsent<FlowControlInfo>()->getSourceId()<< " To : " << packet_Vector[i]->addTagIfAbsent<FlowControlInfo>()->getDestId() << "  With CQI : " << cqi <<  endl;


                    string str = std::to_string(cqi);
                    char* cqi_ = (char*) str.c_str();
                  //  pkt->setName(cqi_);
                    //** Send each datagram to lte stack or LteIp peer **

                   // outdata <<  "  --> AT " << NOW << ";" << " SENDER via relay " << nrNodeId_ << "  " ;

                    //std::cout << endl << endl <<  "=============================================" << NOW << "       SENDER : PACKET just SENT FROM IP2NIC ============================================= "<< endl ;
                    binder_->next_Tx[nrNodeId_] = to_send_nodes[i];
                    send(packet_Vector[i],stackGateOut_);
                   }

               //  delete pkt;
                packet_Vector.clear();
                to_send_nodes.clear();
                }
                else
                {// The destination is on the nexthop...
                  //  std::cout << " SENDER : Destination is on NextHop from Source Sender " << endl;
                    emit (nbr_sent_Packets_, nbr_sent_Packets_sum++);
                    size_sent_Packets_sum += pkt->getBitLength();
                    emit (size_sent_Packets_, size_sent_Packets_sum);

                    // add CQI value before sending
                    int cqi;
                    if (destId_ == 0)
                      cqi = binder_->d2D_CQI_Map_[nrNodeId_][1];
                    else if (nrNodeId_ == 0)
                      cqi = binder_->d2D_CQI_Map_[1][destId_];
                    else
                        cqi = binder_->d2D_CQI_Map_[nrNodeId_][destId_];

                  // std::cout << " SENDER : Final Destination directly connected to original sender - Packet from " << nrNodeId_ << " To : " << destId_ << "With CQI : " << cqi <<  endl;
                   string str = std::to_string(cqi);
                   char* cqi_ = (char*) str.c_str();
                 //  pkt->setName(cqi_);*

                   string str_ = std::to_string(destId_);
                   char* Final_Id = (char*) str_.c_str();
                   pkt->setName(Final_Id);

                   printControlInfo(pkt);
                   outdata <<  " AT " << NOW << ";" << " SENDER Direct to final " << nrNodeId_ << "  " ;

                   // DISPLAY PAcKET Before Sending

                   display_Packet(pkt);
                   binder_->next_Tx[nrNodeId_] = destId_;
                   send(pkt,stackGateOut_);
                }
                }
                else
                {   // NOW we Handle the Multicast Mode


                                      std::vector<Packet*> packet_Vector;
                                     for (int i = 0; i<to_send_nodes.size(); i++)
                                      {
                                        // creates as much Packets as number of next hops
                                        packet_Vector.push_back(pkt->dup());

                                         //Packet* pkt_ = check_and_cast<Packet *>(msg);
                                         // Wajdi New Add

                                        string str_ = std::to_string(destId_);
                                        char* Final_Id = (char*) str_.c_str();
                                      // WAJJJ packet_Vector[i]->setName(Final_Id);

                                        packet_Vector[i]->getTagForUpdate<FlowControlInfo>()->setDstAddr(binder_->getIPv4Address(to_send_nodes[i]).getInt());
                                        packet_Vector[i]->getTagForUpdate<FlowControlInfo>()->setSrcAddr(binder_->getIPv4Address(srcId_).getInt());
                                        packet_Vector[i]->getTagForUpdate<FlowControlInfo>()->setD2dRxPeerId(to_send_nodes[i]);
                                        packet_Vector[i]->getTagForUpdate<FlowControlInfo>()->setDestId(to_send_nodes[i]);

                                        packet_Vector[i]->getTagForUpdate<FlowControlInfo>()->setD2dTxPeerId(srcId_);
                                        packet_Vector[i]->getTagForUpdate<FlowControlInfo>()->setSourceId(srcId_);

                                        auto ipHeader = packet_Vector[i]->removeAtFront<Ipv4Header>();

                                        ipHeader->setDestAddress(inet::Ipv4Address(binder_->getIPv4Address(to_send_nodes[i])));
                                        ipHeader->setSrcAddress(binder_->getIPv4Address(srcId_));

                                        packet_Vector[i]->insertAtFront(ipHeader);

                                        // DISPLAY PAcKET Before Sending

                                        display_Packet( packet_Vector[i]);

                                       // printControlInfo(packet_Vector[i]);
                                        emit (nbr_sent_Packets_, nbr_sent_Packets_sum++);
                                        size_sent_Packets_sum += packet_Vector[i]->getBitLength();
                                        emit (size_sent_Packets_, size_sent_Packets_sum);

                                        // add CQI value before sending
                                        int cqi;
                                         if (to_send_nodes[i] == 0)
                                           cqi = binder_->d2D_CQI_Map_[nrNodeId_][1];
                                         else if (nrNodeId_ == 0)
                                           cqi = binder_->d2D_CQI_Map_[1][to_send_nodes[i]];
                                         else
                                           cqi = binder_->d2D_CQI_Map_[nrNodeId_][to_send_nodes[i]];

                                       // std::cout << "SENDER : transfer copy of Packet to Relay : " << to_send_nodes[i] <<  endl ;
                                       // std::cout << "SENDER : Sending Packet from " << packet_Vector[i]->addTagIfAbsent<FlowControlInfo>()->getSourceId()<< " To : " << packet_Vector[i]->addTagIfAbsent<FlowControlInfo>()->getDestId() << "  With CQI : " << cqi <<  endl;


                                        string str = std::to_string(cqi);
                                        char* cqi_ = (char*) str.c_str();
                                      //  pkt->setName(cqi_);
                                        //** Send each datagram to lte stack or LteIp peer **

                                       // outdata <<  "  --> AT " << NOW << ";" << " SENDER via relay " << nrNodeId_ << "  " ;

                                        //std::cout << endl << endl <<  "=============================================" << NOW << "       SENDER : PACKET just SENT FROM IP2NIC ============================================= "<< endl ;
                                        binder_->next_Tx[nrNodeId_] = to_send_nodes[i];
                                        send(packet_Vector[i],stackGateOut_);
                                       }

                                   //  delete pkt;
                                    packet_Vector.clear();
                                    to_send_nodes.clear();
                                    }



            } // end Loosely Algo




        else
    // the Loosely coupled D2D is not activated, we handle normally the packet
    //** Send datagram to lte stack or LteIp peer **
    {
      if (NOW > 0.3)
       {emit (nbr_sent_Packets_, nbr_sent_Packets_sum++);
        size_sent_Packets_sum += pkt->getBitLength();
        emit (size_sent_Packets_, size_sent_Packets_sum);
       }
    printControlInfo(pkt);
    send(pkt,stackGateOut_);
    }
}
}

void IP2Nic::prepareForIpv4(Packet *datagram, const Protocol *protocol){
    // add DispatchProtocolRequest so that the packet is handled by the specified protocol
    datagram->addTagIfAbsent<DispatchProtocolReq>()->setProtocol(protocol);
    datagram->addTagIfAbsent<PacketProtocolTag>()->setProtocol(protocol);
    // add Interface-Indication to indicate which interface this packet was received from
    datagram->addTagIfAbsent<InterfaceInd>()->setInterfaceId(networkIf->getInterfaceId());
}

void IP2Nic::toIpUe(Packet *pkt)
{
    auto ipHeader = pkt->peekAtFront<Ipv4Header>();
    auto networkProtocolInd = pkt->addTagIfAbsent<NetworkProtocolInd>();
    networkProtocolInd->setProtocol(&Protocol::ipv4);
    networkProtocolInd->setNetworkProtocolHeader(ipHeader);
    prepareForIpv4(pkt);


    EV << "IP2Nic::toIpUe - message from stack: send to IP layer" << endl;
   // std::cout << "IP2Nic::toIpUe - message from stack: send to IP layer" << endl;
    send(pkt,ipGateOut_);
}

void IP2Nic::fromIpBs(Packet * pkt)
{
    EV << "IP2Nic::fromIpBs - message from IP layer: send to stack" << endl;
    // Remove control info from IP datagram
    pkt->removeTagIfPresent<SocketInd>();
    removeAllSimu5GTags(pkt);

    // Remove InterfaceReq Tag (we already are on an interface now)
    pkt->removeTagIfPresent<InterfaceReq>();

    // TODO Add support to Ipv6
    auto ipHeader = pkt->peekAtFront<Ipv4Header>();
    const Ipv4Address& destAddr = ipHeader->getDestAddress();

    // handle "forwarding" of packets during handover
    MacNodeId destId = binder_->getMacNodeId(destAddr);
    if (hoForwarding_.find(destId) != hoForwarding_.end())
    {
        // data packet must be forwarded (via X2) to another eNB
        MacNodeId targetEnb = hoForwarding_.at(destId);
        sendTunneledPacketOnHandover(pkt, targetEnb);
        return;
    }

    // handle incoming packets destined to UEs that is completing handover
    if (hoHolding_.find(destId) != hoHolding_.end())
    {
        // hold packets until handover is complete
        if (hoFromIp_.find(destId) == hoFromIp_.end())
        {
            IpDatagramQueue queue;
            hoFromIp_[destId] = queue;
        }

        hoFromIp_[destId].push_back(pkt);
        return;
    }

    toStackBs(pkt);
}

void IP2Nic::toIpBs(Packet* pkt)
{
    auto ipHeader = pkt->peekAtFront<Ipv4Header>();
    auto networkProtocolInd = pkt->addTagIfAbsent<NetworkProtocolInd>();
    networkProtocolInd->setProtocol(&Protocol::ipv4);
    networkProtocolInd->setNetworkProtocolHeader(ipHeader);
    prepareForIpv4(pkt, &LteProtocol::ipv4uu);
    EV << "IP2Nic::toIpBs - message from stack: send to IP layer" << endl;
    send(pkt,ipGateOut_);
}

void IP2Nic::toStackBs(Packet* pkt)
{
    EV << "IP2Nic::toStackBs - packet is forwarded to stack" << endl;
    auto ipHeader = pkt->peekAtFront<Ipv4Header>();
    int transportProtocol = ipHeader->getProtocolId();
    auto srcAddr  = ipHeader->getSrcAddress();
    auto destAddr = ipHeader->getDestAddress();
    short int tos = ipHeader->getTypeOfService();
    int headerSize = ipHeader->getHeaderLength().get();

    switch(transportProtocol)
    {
        case IP_PROT_TCP: {
            auto tcpHeader = pkt->peekDataAt<tcp::TcpHeader>(ipHeader->getChunkLength());
            headerSize += B(tcpHeader->getHeaderLength()).get();
            break;
        }
        case IP_PROT_UDP: {
            headerSize += inet::UDP_HEADER_LENGTH.get();
            break;
        }
        default: {
            EV_ERROR << "Unknown transport protocol id." << endl;
        }
    }

    // prepare flow info for NIC
    pkt->addTagIfAbsent<FlowControlInfo>()->setSrcAddr(srcAddr.getInt());
    pkt->addTagIfAbsent<FlowControlInfo>()->setDstAddr(destAddr.getInt());
    pkt->addTagIfAbsent<FlowControlInfo>()->setTypeOfService(tos);
    pkt->addTagIfAbsent<FlowControlInfo>()->setHeaderSize(headerSize);

    // mark packet for using NR
    if (!markPacket(pkt->getTagForUpdate<FlowControlInfo>()))
    {
        EV << "IP2Nic::toStackBs - UE is not attached to any serving node. Delete packet." << endl;
        delete pkt;
    }
    else
    {
        printControlInfo(pkt);
        send(pkt,stackGateOut_);
    }
}


void IP2Nic::printControlInfo(Packet* pkt)
{
    EV << "Src IP : " << Ipv4Address(pkt->getTag<FlowControlInfo>()->getSrcAddr()) << endl;
    EV << "Dst IP : " << Ipv4Address(pkt->getTag<FlowControlInfo>()->getDstAddr()) << endl;
    EV << "ToS : " << pkt->getTag<FlowControlInfo>()->getTypeOfService() << endl;
    EV << "Seq Num  : " << pkt->getTag<FlowControlInfo>()->getSequenceNumber() << endl;
    EV << "Header Size : " << pkt->getTag<FlowControlInfo>()->getHeaderSize() << endl;
}

void IP2Nic::registerInterface()
{
    IInterfaceTable *ift = getModuleFromPar<IInterfaceTable>(par("interfaceTableModule"), this);
    if (!ift)
        return;

    networkIf = getContainingNicModule(this);
    networkIf->setInterfaceName(par("interfaceName").stdstringValue().c_str());
    // TODO configure MTE size from NED
    networkIf->setMtu(1500);
    //disable broadcast (not supported in cellularNic), enable multicast
    networkIf->setBroadcast(false);
    networkIf->setMulticast(true);
    networkIf->setLoopback(false);
    
    // generate a link-layer address to be used as interface token for IPv6
    InterfaceToken token(0, getSimulation()->getUniqueNumber(), 64);
    networkIf->setInterfaceToken(token);

    // capabilities
    networkIf->setMulticast(true);
    networkIf->setPointToPoint(true);
}

void IP2Nic::registerMulticastGroups()
{
    // get all the multicast addresses where the node is enrolled
    NetworkInterface* iface;
    IInterfaceTable *ift = getModuleFromPar<IInterfaceTable>(par("interfaceTableModule"), this);
    if (!ift)
        return;
    iface = ift->findInterfaceByName(par("interfaceName").stdstringValue().c_str());
    unsigned int numOfAddresses = iface->getProtocolData<Ipv4InterfaceData>()->getNumOfJoinedMulticastGroups();

    for (unsigned int i=0; i<numOfAddresses; ++i)
    {
        Ipv4Address addr = iface->getProtocolData<Ipv4InterfaceData>()->getJoinedMulticastGroup(i);
        // get the group id and add it to the binder
        uint32_t address = addr.getInt();
        uint32_t mask = ~((uint32_t)255 << 24);      // 00000000 11111111 11111111 11111111
        uint32_t groupId = address & mask;
        binder_->registerMulticastGroup(nodeId_, groupId);
        // register also the NR stack, if any
        if (nrNodeId_ > 0)
            binder_->registerMulticastGroup(nrNodeId_, groupId);
    }
}

bool IP2Nic::markPacket(inet::Ptr<FlowControlInfo> ci)
{
    // In the current version, the Ip2Nic module of the master eNB (the UE) selects which path
    // to follow based on the Type of Service (TOS) field:
    // - use master eNB if tos < 10
    // - use secondary gNB if 10 <= tos < 20
    // - use split bearer if tos >= 20
    //
    // To change the policy, change the implementation of the Ip2Nic::markPacket() function
    //
    // TODO use a better policy
    // TODO make it configurable from INI or XML?

    if (nodeType_ == ENODEB || nodeType_ == GNODEB)
    {
        MacNodeId ueId = binder_->getMacNodeId((Ipv4Address)ci->getDstAddr());
        MacNodeId nrUeId = binder_->getNrMacNodeId((Ipv4Address)ci->getDstAddr());
        bool ueLteStack = (binder_->getNextHop(ueId) > 0) ? true:false;
        bool ueNrStack = (binder_->getNextHop(nrUeId) > 0) ? true:false;

        if (dualConnectivityEnabled_ && ueLteStack && ueNrStack && ci->getTypeOfService() >= 20)  // use split bearer TODO fix threshold
        {
            // even packets go through the LTE eNodeB
            // odd packets go through the gNodeB

            int sentPackets;
            if ((sentPackets = sbTable_->find_entry(ci->getSrcAddr(), ci->getDstAddr(), ci->getTypeOfService()) ) < 0)
                sentPackets = sbTable_->create_entry(ci->getSrcAddr(), ci->getDstAddr(), ci->getTypeOfService());

            if (sentPackets % 2 == 0)
                ci->setUseNR(false);
            else
                ci->setUseNR(true);
        }
        else
        {
            if (ueLteStack && ueNrStack)
            {
                if (ci->getTypeOfService() >= 10)   // use secondary cell group bearer TODO fix threshold
                    ci->setUseNR(true);
                else                             // use master cell group bearer
                    ci->setUseNR(false);
            }
            else if (ueLteStack)
                ci->setUseNR(false);
            else if (ueNrStack)
                ci->setUseNR(true);
            else
                return false;
        }
    }

    if (nodeType_ == UE)
    {
        bool ueLteStack = (binder_->getNextHop(nodeId_) > 0) ? true:false;
        bool ueNrStack = (binder_->getNextHop(nrNodeId_) > 0) ? true:false;
        if (dualConnectivityEnabled_ && ueLteStack && ueNrStack && ci->getTypeOfService() >= 20)  // use split bearer TODO fix threshold
        {
            int sentPackets;
            if ((sentPackets = sbTable_->find_entry(ci->getSrcAddr(), ci->getDstAddr(), ci->getTypeOfService()) ) < 0)
                sentPackets = sbTable_->create_entry(ci->getSrcAddr(), ci->getDstAddr(), ci->getTypeOfService());

            if (sentPackets % 2 == 0)
                ci->setUseNR(false);
            else
                ci->setUseNR(true);
        }
        else
        {
            if (masterId_ == 0 && nrMasterId_ != 0)
                ci->setUseNR(true);
            else if (masterId_ != 0 && nrMasterId_ == 0)
                ci->setUseNR(false);
            else
            {
                // both != 0
                if (ci->getTypeOfService() >= 10)   // use secondary cell group bearer TODO fix threshold
                    ci->setUseNR(true);
                else                                  // use master cell group bearer
                    ci->setUseNR(false);
            }
        }
    }
    return true;
}

void IP2Nic::triggerHandoverSource(MacNodeId ueId, MacNodeId targetEnb)
{
    EV << NOW << " IP2Nic::triggerHandoverSource - start tunneling of packets destined to " << ueId << " towards eNB " << targetEnb << endl;

    hoForwarding_[ueId] = targetEnb;

    if (hoManager_ == nullptr)
        hoManager_ = check_and_cast<LteHandoverManager*>(getParentModule()->getSubmodule("handoverManager"));

    if (targetEnb != 0)
        hoManager_->sendHandoverCommand(ueId, targetEnb, true);
}

void IP2Nic::triggerHandoverTarget(MacNodeId ueId, MacNodeId sourceEnb)
{
    EV << NOW << " IP2Nic::triggerHandoverTarget - start holding packets destined to " << ueId << endl;

    // reception of handover command from X2
    hoHolding_.insert(ueId);
}

void IP2Nic::sendTunneledPacketOnHandover(Packet* datagram, MacNodeId targetEnb)
{
    EV << "IP2Nic::sendTunneledPacketOnHandover - destination is handing over to eNB " << targetEnb << ". Forward packet via X2." << endl;
    if (hoManager_ == nullptr)
        hoManager_ = check_and_cast<LteHandoverManager*>(getParentModule()->getSubmodule("handoverManager"));
    hoManager_->forwardDataToTargetEnb(datagram, targetEnb);
}

void IP2Nic::receiveTunneledPacketOnHandover(Packet* datagram, MacNodeId sourceEnb)
{
    EV << "IP2lte::receiveTunneledPacketOnHandover - received packet via X2 from " << sourceEnb << endl;
    const auto& hdr = datagram->peekAtFront<Ipv4Header>();
    const Ipv4Address& destAddr = hdr->getDestAddress();
    MacNodeId destId = binder_->getMacNodeId(destAddr);
    if (hoFromX2_.find(destId) == hoFromX2_.end())
    {
        IpDatagramQueue queue;
        hoFromX2_[destId] = queue;
    }

    hoFromX2_[destId].push_back(datagram);
}

void IP2Nic::signalHandoverCompleteSource(MacNodeId ueId, MacNodeId targetEnb)
{
    EV << NOW << " IP2Nic::signalHandoverCompleteSource - handover of UE " << ueId << " to eNB " << targetEnb << " completed!" << endl;
    hoForwarding_.erase(ueId);
}

void IP2Nic::signalHandoverCompleteTarget(MacNodeId ueId, MacNodeId sourceEnb)
{
    Enter_Method("signalHandoverCompleteTarget");

    // signal the event to the source eNB
    if (hoManager_ == nullptr)
        hoManager_ = check_and_cast<LteHandoverManager*>(getParentModule()->getSubmodule("handoverManager"));
    hoManager_->sendHandoverCommand(ueId, sourceEnb, false);

    // send down buffered packets in the following order:
    // 1) packets received from X2
    // 2) packets received from IP

    if (hoFromX2_.find(ueId) != hoFromX2_.end())
    {
        IpDatagramQueue& queue = hoFromX2_[ueId];
        while (!queue.empty())
        {
            Packet* pkt = queue.front();
            queue.pop_front();

            // send pkt down
            take(pkt);
            pkt->trim();
            toStackBs(pkt);
        }
    }

    if (hoFromIp_.find(ueId) != hoFromIp_.end())
    {
        IpDatagramQueue& queue = hoFromIp_[ueId];
        while (!queue.empty())
        {
            Packet* pkt = queue.front();
            queue.pop_front();

            // send pkt down
            take(pkt);
            toStackBs(pkt);
        }
    }

    hoHolding_.erase(ueId);

}

void IP2Nic::triggerHandoverUe(MacNodeId newMasterId, bool isNr)
{
    EV << NOW << " IP2Nic::triggerHandoverUe - start holding packets" << endl;

    if (newMasterId!=0)
    {
        ueHold_ = true;
        if (isNr)
            nrMasterId_ = newMasterId;
        else
            masterId_ = newMasterId;
    }
    else
    {
        if (isNr)
            nrMasterId_ = 0;
        else
            masterId_ = 0;
    }
}


void IP2Nic::signalHandoverCompleteUe(bool isNr)
{
    Enter_Method("signalHandoverCompleteUe");

    if ( (!isNr && masterId_ != 0) || (isNr && nrMasterId_ != 0))
    {
        // send held packets
        while (!ueHoldFromIp_.empty())
        {
            auto pkt = ueHoldFromIp_.front();
            ueHoldFromIp_.pop_front();

            // send pkt down
            take(pkt);
            toStackUe(pkt);
        }
        ueHold_ = false;
    }

}

IP2Nic::~IP2Nic()
{
    std::map<MacNodeId, IpDatagramQueue>::iterator it;
    for (it = hoFromX2_.begin(); it != hoFromX2_.end(); ++it)
    {
        while (!it->second.empty())
        {
            Packet* pkt = it->second.front();
            it->second.pop_front();
            delete pkt;
        }
    }

    for (it = hoFromIp_.begin(); it != hoFromIp_.end(); ++it)
    {
        while (!it->second.empty())
        {
            Packet* pkt = it->second.front();
            it->second.pop_front();
            delete pkt;
        }
    }

    if (dualConnectivityEnabled_)
        delete sbTable_;
}

void IP2Nic::finish()
{
    if (getSimulation()->getSimulationStage() != CTX_FINISH)
    {
        // do this only at deletion of the module during the simulation
        binder_->unregisterNode(nodeId_);
        binder_->unregisterNode(nrNodeId_);
    }
}
bool IP2Nic::Check_if_exist(std::vector<MacNodeId> vector, MacNodeId nodeId_)
{
    for (int i = 0 ; i < vector.size() ; i++)
            if (vector[i] == nodeId_)
            {
                return true;
            }
        return false;
}


void IP2Nic::display_Packet(inet::Packet* pkt)
{
   /**

std::cout<< "Details of the FlowControl  packet  Before Sending by   : " << nrNodeId_  << endl ;
std::cout<< "src IP Addr " << pkt->addTagIfAbsent<FlowControlInfo>()->getSrcAddr() << endl ;
std::cout<< "src Addr ID " << pkt->addTagIfAbsent<FlowControlInfo>()->getSourceId()  << endl ;
std::cout<< "Dest IP Addr " << pkt->addTagIfAbsent<FlowControlInfo>()->getDstAddr() << endl ;
std::cout<< "Dest Addr ID " << pkt->addTagIfAbsent<FlowControlInfo>()->getDestId()<< endl ;

std::cout<< "Details of the IP  packet  packet Before Sending by   : " << nrNodeId_  << endl ;
std::cout<< "Src IP Addr " <<  pkt->peekAtFront<Ipv4Header>()->getSrcAddress()<< endl ;
std::cout<< "Src IP Addr L3 " <<  pkt->peekAtFront<Ipv4Header>()->getSourceAddress() << endl ;

std::cout<< "Dest IP Addr " <<  pkt->peekAtFront<Ipv4Header>()->getDestAddress() << endl ;
std::cout<< "Dest IP Addr L3 " <<  pkt->peekAtFront<Ipv4Header>()->getDestinationAddress() << endl ;
**/

}
