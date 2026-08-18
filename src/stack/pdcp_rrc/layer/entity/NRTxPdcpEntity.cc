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

#include "stack/pdcp_rrc/layer/entity/NRTxPdcpEntity.h"

Define_Module(NRTxPdcpEntity);

NRTxPdcpEntity::NRTxPdcpEntity()
{
}

void NRTxPdcpEntity::initialize()
{
    LteTxPdcpEntity::initialize();
}

// This Function is Called when Sending Packet from Upper Layer in D2D Loosely Coupled Method

void NRTxPdcpEntity::deliverPdcpPdu(Packet* pkt)
{
  //  binder_ = getBinder();


 //   auto lteInfo_D2D = pkt->getTagForUpdate<FlowControlInfo>();


  //  if ((getNodeTypeById(pdcp_->nodeId_) == UE) && (binder_->bLooselyD2D_) && NOW > 0.5 )
  //  {
   //std::cout<<NOW << " Loosely -NRTxPdcpEntity::deliverPdcpPdu Sending From  "<<  pdcp_->getNrNodeId() << endl;

   //std::cout << NOW << "  SENDING PACKET (initially) from : "<<lteInfo->getD2dTxPeerId() << " To : " <<  lteInfo->getD2dRxPeerId() << endl;

  // std::vector<MacNodeId> to_send_nodes= binder_->get_next_Hops(pdcp_->getNrNodeId());

 //  for (int i = 0; i<to_send_nodes.size(); i++)
 //  {
 //      std::cout << "Liste des voisins :" << to_send_nodes[i] << endl;
  //     lteInfo_D2D->setDstAddr(binder_->getIPv4Address(to_send_nodes[i]).getInt());
 //      lteInfo_D2D->setDestId(to_send_nodes[i]);
 //      lteInfo_D2D->setD2dRxPeerId(to_send_nodes[i]);
  //     int lcid_ = lteInfo_D2D->getLcid();
   //    //lteInfo_D2D->setLcid(lcid_++);
    //   std::cout << "Sending D2D Packet to " << to_send_nodes[i] << endl;

       //MacNodeId dest_node = to_send_nodes[i];
      // std::cout <<"lteInfo_D2D->getDstAddr()" << lteInfo_D2D->getDstAddr()<< endl;
      // std::cout <<"lteInfo->getDstAddr()" << lteInfo->getDstAddr()<< endl;
      // LteTxPdcpEntity::deliverPdcpPdu(pkt);
     //  pdcp_->forwardDataToTargetNode(pkt, to_send_nodes[i]);
       //pdcp_->for
   //}
   // }
 //   {
    auto lteInfo = pkt->getTag<FlowControlInfo>();
    if (getNodeTypeById(pdcp_->nodeId_) == UE)
    {
        EV << NOW << " NRTxPdcpEntity::deliverPdcpPdu - LCID[" << lteInfo->getLcid() << "] - send packet to lower layer" << endl;
        LteTxPdcpEntity::deliverPdcpPdu(pkt);
     }
    else   // ENODEB
    {
        if (!pdcp_->isDualConnectivityEnabled())
        {
            MacNodeId destId = lteInfo->getDestId();
            if (getNodeTypeById(destId) != UE)
                throw cRuntimeError("NRTxPdcpEntity::deliverPdcpPdu - the destination is not a UE but Dual Connectivity is not enabled.");

            EV << NOW << " NRTxPdcpEntity::deliverPdcpPdu - LCID[" << lteInfo->getLcid() << "] - the destination is a UE. Send packet to lower layer" << endl;
            LteTxPdcpEntity::deliverPdcpPdu(pkt);
        }
        else
        {
            MacNodeId destId = lteInfo->getDestId();
            bool useNR = lteInfo->getUseNR();
            if (!useNR)
            {
                if(getNodeTypeById(destId) != UE)
                    throw cRuntimeError("NRTxPdcpEntity::deliverPdcpPdu - the destination is a UE under the control of a secondary node, but the packet has not been marked as NR packet.");;

                EV << NOW << " NRTxPdcpEntity::deliverPdcpPdu - LCID[" << lteInfo->getLcid() << "] useNR[" << useNR << "] - the destination is a UE. Send packet to lower layer." << endl;
                LteTxPdcpEntity::deliverPdcpPdu(pkt);
            }
            else  // useNR
            {
                if(getNodeTypeById(destId) == UE)
                    throw cRuntimeError("NRTxPdcpEntity::deliverPdcpPdu - the packet has been marked as NR packet, but destination is not the secondary node");

                EV << NOW << " NRTxPdcpEntity::deliverPdcpPdu - LCID[" << lteInfo->getLcid() << "] - the destination is under the control of a secondary node" << endl;
                pdcp_->forwardDataToTargetNode(pkt, destId);
            }
        }
    }
}


void NRTxPdcpEntity::setIds(inet::Ptr<FlowControlInfo> lteInfo)
{
    binder_ = getBinder();
    if (lteInfo->getUseNR() && getNodeTypeById(pdcp_->getNodeId()) != ENODEB && getNodeTypeById(pdcp_->getNodeId()) != GNODEB)
        lteInfo->setSourceId(pdcp_->getNrNodeId());
    else
        lteInfo->setSourceId(pdcp_->getNodeId());

    if (lteInfo->getMulticastGroupId() > 0)   // destId is meaningless for multicast D2D (we use the id of the source for statistic purposes at lower levels)
           lteInfo->setDestId(pdcp_->getNodeId());
        else
        lteInfo->setDestId(pdcp_->getDestId(lteInfo));

}

NRTxPdcpEntity::~NRTxPdcpEntity()
{
}
