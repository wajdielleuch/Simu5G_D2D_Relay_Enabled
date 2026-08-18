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

#include "stack/d2dModeSelection/d2dModeSelectionLooselyCoupled/D2DModeSelectionLooselyCoupled.h"

Define_Module(D2DModeSelectionLooselyCoupled);

using namespace omnetpp;
using namespace inet;

void D2DModeSelectionLooselyCoupled::initialize(int stage)
{
    D2DModeSelectionBase::initialize(stage);
 //if (stage == 10)
    if (false)
 {
    std::cout << "STEP 01 ->get_D2DUesMap();" << endl;
     binder_->generateD2D_DistanceMap();
     std::cout << "STEP 02  displayD2D_DistanceMap();" << endl;
    binder_->displayD2D_DistanceMap();
    std::cout << "STEP 03   binder_->create_D2D_Neighbor_Map()"<< endl;
   // binder_->create_D2D_Neighbor_Map();
    Generate_Init_D2D_Neighbor_Map();
    std::cout << "STEP 04   binder_->displayD2D_Neighbor_Map()"<< endl;
    binder_->displayD2D_Neighbor_Map();
    std::cout << "STEP 05   Binder::get_next_Hops(MacNodeId macNodeId)"<< endl;

    //std::vector<MacNodeId> var1 = binder_->get_next_Hops(2049);
    }
}

void D2DModeSelectionLooselyCoupled::doModeSelection()
{
    double primaryCarrierFrequency = mac_->getCellInfo()->getCarriers()->front();

   // std::cout << " Actual FREQ IS : " << primaryCarrierFrequency << endl ;

    std::map<MacNodeId, std::map<MacNodeId, LteD2DMode> >::iterator it = peeringModeMap_->begin();

std::cout << endl;
std::cout << "--> Time :" << NOW << endl;
    for (; it != peeringModeMap_->end(); ++it)
    {
        MacNodeId srcId = it->first;

        std::map<MacNodeId, LteD2DMode>::iterator jt = it->second.begin();
        for (; jt != it->second.end(); ++jt)
        {
            MacNodeId dstId = jt->first;   // since the D2D CQI is the same for all D2D connections,
            jt->second = DM ;                               // the mode will be the same for all destinations

            // skip UEs that are performing handover
            if (binder_->hasUeHandoverTriggered(dstId) || binder_->hasUeHandoverTriggered(srcId))
                continue;

            LteD2DMode oldMode = jt->second;

            // Compute the achievable bits on a single RB for UL direction
            // Note that this operation takes into account the CQI returned by the AMC Pilot (by default, it
            // is the minimum CQI over all RBs)
            //unsigned int bitsUl = mac_->getAmc()->computeBitsOnNRbs(srcId, 0, 0, 1, UL, primaryCarrierFrequency);
           // unsigned int bitsD2D = mac_->getAmc()->computeBitsOnNRbs(srcId, 0, 0, 1, D2D, primaryCarrierFrequency);
            //UserTxParams& UserTX ;
            int cqi = (int)mac_->getAmc()->computeTxParamsD2D(srcId, dstId, primaryCarrierFrequency);

          //  std::cout << "cqi from   " << srcId << "   to   " << dstId << "  =  " << cqi << endl;
            binder_->d2D_CQI_Map_[srcId][dstId] = cqi;

             //computeTxParams

           // EV << NOW << " D2DModeSelectionLooselyCoupled::doModeSelection - bitsUl[" << bitsUl << "] bitsD2D[" << bitsD2D << "]" << endl;
          //  std::cout << NOW << " D2DModeSelectionLooselyCoupled::doModeSelection - bitsUl[" << bitsUl << "] bitsD2D[" << bitsD2D << "]" << endl;

            // compare the bits in the two modes and select the best one
            // LteD2DMode newMode = (bitsUl > bitsD2D) ? IM : DM;
            LteD2DMode newMode = DM ;
        }
    }
    //Erase_Group_Map();
    binder_->generateD2D_DistanceMap();
    binder_->displayD2D_DistanceMap();
    binder_->displayD2D_CQIMap();
    Set_out_of_range(d2D_CQI_Map__, d2D_Dist_Map__);
  //  binder_->displayD2D_DistanceMap();
    Generate_Init_D2D_Neighbor_Map();
  //  binder_->displayD2D_Neighbor_Map();
 //   std::cout<< "Generate_Connected_Groups();" << endl;
    Generate_Connected_Groups();
 //   Display_Connected_Groups();
    int i =0 ;
 //   std::cout<< "Generate_Final_D2D_Neighbor_Map()" << endl;
    while (Generate_Final_D2D_Neighbor_Map())
    {
       // std::cout<< ";  Final_D2D STEP " << i++ << endl ;
    }
    //std::cout<< endl;
    Display_Connected_Groups();
    binder_->displayD2D_Neighbor_Map();


}

void D2DModeSelectionLooselyCoupled::doModeSwitchAtHandover(MacNodeId nodeId, bool handoverCompleted)
{
    // with this MS algorithm, connections of nodeId will return to DM after handover only
    // if the algorithm triggers the switch at the next period. Thus, it is not necessary to
    // force the switch here.
    if (handoverCompleted)
        return;

    D2DModeSelectionBase::doModeSwitchAtHandover(nodeId, handoverCompleted);
}
void D2DModeSelectionLooselyCoupled::Set_out_of_range(D2D_Map* d2D_CQI_Map__, D2D_Map* d2D_Dist_Map__)
{
      D2D_Map::iterator it = d2D_CQI_Map__->begin();
      std::map<MacNodeId, int>::iterator it2 ;
      while (it != d2D_CQI_Map__->end())
      {
        it2 = it->second.begin();
        while (it2 != it->second.end())
         {
          if (it2->second ==0)  // Get the best CQI
           {
           int kaka = (*d2D_Dist_Map__)[it->first][it2->first];
              std::cout << "CQI = 0 Detected" <<   endl;
              (*d2D_Dist_Map__)[it->first][it2->first] = -1 ;
              (*d2D_Dist_Map__)[it2->first][it->first] = -1 ;
           }
         ++it2;
         }
        ++it;
      }
}
void D2DModeSelectionLooselyCoupled::Generate_Init_D2D_Neighbor_Map()
  {
std::cout << " ---------------------    GENERATE INITIAL D2D Neighbor ------------------------------" << endl;
    D2D_Map::iterator it = (binder_->d2D_CQI_Map_).begin();
    std::map<MacNodeId, int>::iterator it2 ;
    std::map<MacNodeId, int>::iterator best ;

    bool found ;
    // Erase old valuers of d2D_Neighbor_Map

    Erase_Neighbor_Map();
// std::cout

    while (it != (binder_->d2D_CQI_Map_).end())
               {
                 it2 = it->second.begin();
                   best = it->second.begin();
                   found = false;

                   if (best->second != 0)
                        found = true;

                   while (it2 != it->second.end())
                   {
                       std::cout << "  APERCU au Début de l'itération, compare : " << it->first << " et " << it2->first << "(" <<it2->second << ")" <<  endl;
                       if (((it2->second >= best->second) && (it2->second != 0)) || ((it2->second < best->second) && (best->second == 0) ))
                       {
                          std::cout << " Je compare ici it2->second : " << it2->second << " s'il est inférieur à best->second " << best->second << endl;
                          if ((*d2D_Dist_Map__)[it->first][it2->first] <= (*d2D_Dist_Map__)[it->first][ best->first])
                          {
                            std::cout << "--> NEW FOUND best voisin  " << best->first <<"  je vérifie si new Distance voisin " << (*d2D_Dist_Map__)[it->first][it2->first] << " est inf à :"  << (*d2D_Dist_Map__)[it->first][ best->first] <<  endl;
                            best = it2;
                            found = true;
                            //std::cout << "-->  " << endl;
                          }
                          }
                   ++it2;
                   }
                   if (found)
                   {
                       std::cout << "---------->   Meilleur Voisin de " << it->first << "est : " << best->first << endl << endl;

                 //  std::cout << "the best neighbors of " << it->first  << " is : " << best->first << endl;
                  // std::cout << "Check if " << best->first << " existe dans : " ;
                   Display_Vector((binder_->d2D_Neighbor_Map_)[it->first]);
                 //  std::cout << " The result is : " << Check_if_exist((binder_->d2D_Neighbor_Map_)[it->first], (best->first)) << endl;

                    if (Check_if_exist((binder_->d2D_Neighbor_Map_)[it->first],best->first) == false)
                        (binder_->d2D_Neighbor_Map_)[it->first].push_back(best->first);

                    if (Check_if_exist((binder_->d2D_Neighbor_Map_)[best->first],it->first) == false)
                        (binder_->d2D_Neighbor_Map_)[best->first].push_back(it->first);
                   }
                   ++it;
               }
    // Display Neighbors
//    std::cout << " DISPLAY NEXT HOPS" << endl;
 //   std::cout << endl;
    //D2D_Map::iterator it = d2D_Dist_Map__->begin();
    //for (int i; i < (binder_->d2D_Neighbor_Map_).size(); i++)
        for(const auto& elem2 : (binder_->d2D_Neighbor_Map_))
    {
        binder_->get_next_Hops(elem2.first);
   //     std::cout << endl;
    }
    //    std::cout << endl;


  }
bool D2DModeSelectionLooselyCoupled::Check_if_exist(std::vector<MacNodeId> vector, MacNodeId nodeId_)
{
    for (int i = 0 ; i < vector.size() ; i++)
            if (vector[i] == nodeId_)
            {
                return true;
            }
        return false;
}

std::vector<MacNodeId> D2DModeSelectionLooselyCoupled::Get_Neighbors(MacNodeId nodeId_)
{
    std::vector<MacNodeId> result = {};
    D2D_Neighbor_Map::iterator it = (binder_->d2D_Neighbor_Map_).find(nodeId_);
    if (it == (binder_->d2D_Neighbor_Map_).end())
       return result;
    else
        return (binder_->d2D_Neighbor_Map_)[nodeId_];
}

void D2DModeSelectionLooselyCoupled::Display_Vector(std::vector<MacNodeId> vector)
{  std::cout << "Le vecteur contient : ";
    for (int i = 0 ; i < vector.size() ; i++)
    {
        std::cout << vector[i] << " ; " ;
    }
        std::cout << endl;
}
void D2DModeSelectionLooselyCoupled::Erase_Neighbor_Map()
{
    //for(auto&  elem2 : map)
    D2D_Neighbor_Map::iterator it = (binder_->d2D_Neighbor_Map_).begin();
   // if (map.begin() != map.end())
    while (it != (binder_->d2D_Neighbor_Map_).end())
    {
     // Display_Vector(it->second) ;
      (binder_->d2D_Neighbor_Map_)[it->first].clear();
      it++;
    }
}
void D2DModeSelectionLooselyCoupled::Erase_Group_Map()
{
    //for(auto&  elem2 : map)
    D2D_Groups_Map::iterator it = (binder_->d2D_Groups_Map_).begin();
    D2D_Groups_Map::iterator it_end = (binder_->d2D_Groups_Map_).end();
   // if (map.begin() != map.end())
    (binder_->d2D_Groups_Map_).erase(it,it_end );
//    while (it != (binder_->d2D_Groups_Map_).end())
//    {
//      (binder_->d2D_Groups_Map_)[it->first].clear();
//      (binder_->d2D_Groups_Map_)[it->first].;
//
//       it++;
//    }
}
void D2DModeSelectionLooselyCoupled::Generate_Connected_Groups()
{   Erase_Group_Map();
   // std::cout<< " --------- > ENTRING  VOID : Generate_Connected_Groups" <<endl;
  //  std::cout<< "BEFORE ERASING" <<endl;
  //  Display_Connected_Groups();
   // Erase_Group_Map();
  //  std::cout<< "AFTER ERASING" <<endl;
  //  Display_Connected_Groups();

    //typedef std::map<MacNodeId, std::vector<MacNodeId>> D2D_Neighbor_Map;
    //typedef std::vector<std::vector<MacNodeId>> D2D_Groups_Map ;
    std::vector<MacNodeId> vector_;
    D2D_Neighbor_Map::iterator it = (binder_->d2D_Neighbor_Map_).begin();
    while (it != (binder_->d2D_Neighbor_Map_).end())
       {
        vector_= (binder_->d2D_Neighbor_Map_)[it->first];
       // for (int i = 0 ; i < vector_.size() ; i++)
        //    {
           // Add_node_in_Group_Map(vector_[i]);
        Add_node_in_Group_Map(it->first);
        //std::cout<< "ADDING NEW NODE  " << it->first <<endl;
          //  Display_Connected_Groups();
       //     }
           it++;
       }
}

void D2DModeSelectionLooselyCoupled::Display_Connected_Groups()
{   std::vector<MacNodeId> vector_;
    D2D_Groups_Map::iterator it = (binder_->d2D_Groups_Map_).begin();
     // if (map.begin() != map.end())
    std::cout<< " ======================================================"<<endl;
    std::cout<< " ============= Display d2D_Groups_Map ================="<<endl;
    std::cout<< " ======================================================" <<endl;
    while (it != (binder_->d2D_Groups_Map_).end())
      { vector_= (binder_->d2D_Groups_Map_)[it->first];
      std::cout<< " Vector  " <<  it->first << "  : ";
          for (int i = 0 ; i < vector_.size() ; i++)
               {
               std::cout << vector_[i] << " ; ";
               }
          std::cout << endl;
                    it++;
      }

}

void D2DModeSelectionLooselyCoupled::Add_node_in_Group_Map(MacNodeId macNodeId)
{
D2D_Groups_Map::iterator it = (binder_->d2D_Groups_Map_).begin();
D2D_Groups_Map D2D_Groups_Map_;
std::vector<MacNodeId> vector_;
int index =0;
bool find_connected = false ;
while (it != (binder_->d2D_Groups_Map_).end())
   {
    vector_= (binder_->d2D_Groups_Map_)[it->first]; //  get
    for (int i = 0 ; i < vector_.size() ; i++)
       if (Check_if_Connected(vector_[i], macNodeId))
       { find_connected = true;
      // std::cout << "Message returned from check connected " <<endl;
      // std::cout << vector_[i] << "  and " << macNodeId << " are connected " << endl;
       (binder_->d2D_Groups_Map_)[it->first].push_back(macNodeId);
       return;
       }
    //for ended
    if (find_connected)
    {// add macNodeId in the group
    //    (binder_->d2D_Groups_Map_)[it->first].push_back(macNodeId);
    }

   it++;
   index++;
   }
if (!find_connected)
{
    (binder_->d2D_Groups_Map_)[index].push_back(macNodeId);
}

}

bool D2DModeSelectionLooselyCoupled::Check_if_Directly_Connected(MacNodeId macNodeId1, MacNodeId macNodeId2)
{
std::vector<MacNodeId> vector_;
D2D_Neighbor_Map::iterator it = (binder_->d2D_Neighbor_Map_).begin();
while (it != (binder_->d2D_Neighbor_Map_).end())
   {
    if (it->first == macNodeId1)
    {// found
    vector_= (binder_->d2D_Neighbor_Map_)[it->first];
    for (int i = 0 ; i < vector_.size() ; i++)
        if (vector_[i] == macNodeId2)
         return true ;
     }
   it++;
   }
return false;

}
bool D2DModeSelectionLooselyCoupled::Check_if_Connected(MacNodeId macNodeId1, MacNodeId macNodeId2)
{
std::vector<MacNodeId> vector_ = Get_Neighbors(macNodeId1);

D2D_Neighbor_Map::iterator it = (binder_->d2D_Neighbor_Map_).begin();

while (it != (binder_->d2D_Neighbor_Map_).end())
   {
    for (int i = 0 ; i < vector_.size() ; i++)
    {
     std::vector<MacNodeId> Jvector_ = Get_Neighbors(vector_[i]);
     for (int j = 0 ; j < Jvector_.size() ; j++)
         if (!Check_if_exist(vector_, Jvector_[j]))
             vector_.push_back(Jvector_[j]);
    }
   it++;
   }
if (Check_if_exist(vector_, macNodeId2))
return true;

return false;

}
bool D2DModeSelectionLooselyCoupled::Generate_Final_D2D_Neighbor_Map()
{
    // (binder_->d2D_Neighbor_Map_) should be analyzed to find is additional links could be added between group members
      // based on  d2D_CQI_Map_
       Generate_Connected_Groups();
       D2D_Groups_Map::iterator it = (binder_->d2D_Groups_Map_).begin();
       D2D_Groups_Map::iterator it_next = (binder_->d2D_Groups_Map_).begin();
       MacNodeId node1;
       MacNodeId node2;

       D2D_Groups_Map D2D_Groups_Map_;
       std::vector<MacNodeId> vector1;
       std::vector<MacNodeId> vector2;
       int best_distance = UNLIMITED_DISTANCE;


       while (it != (binder_->d2D_Groups_Map_).end())
          {
           it_next++;
           if (it_next != (binder_->d2D_Groups_Map_).end())
           {  // we handle it and it_next vectors
               vector1 = (binder_->d2D_Groups_Map_)[it->first];
               vector2 = (binder_->d2D_Groups_Map_)[it_next->first];
               for (int i = 0 ; i < vector1.size() ; i++)
                 for (int j = 0 ; j < vector2.size() ; j++)
                  if (((binder_->d2D_CQI_Map_)[vector1[i]][vector2[j]] != 0) && ((binder_->d2D_CQI_Map_)[vector1[i]][vector2[j]] >= best_distance))
                  {
                  node1 = vector1[i];
                  node2 = vector2[j];
                  best_distance = (binder_->d2D_CQI_Map_)[node1][node2];
                  }
            }
           it++;
           }
       if (best_distance != UNLIMITED_DISTANCE)
           {// create new Link
           (binder_->d2D_Neighbor_Map_)[node1].push_back(node2);
           (binder_->d2D_Neighbor_Map_)[node2].push_back(node1);

           Generate_Connected_Groups();

           return true;
           }
       return false;
}








