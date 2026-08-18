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

#ifndef LTE_D2DMODESELECTIONLOOSELYCOUPLED_H_
#define LTE_D2DMODESELECTIONLOOSELYCOUPLED_H_

#include "stack/d2dModeSelection/D2DModeSelectionBase.h"
#include <omnetpp.h>
using namespace omnetpp;
//
// D2DModeSelectionLooselyCoupled
//
// OLD : For each D2D-capable flow, select the mode having the best CQI
// New, Implement Direct D2D communication using Relay in  Loosely coupled Approach

//
class D2DModeSelectionLooselyCoupled_to_infra : public D2DModeSelectionBase
{

protected:

    // run the mode selection algorithm
    virtual void doModeSelection();
    const int UNLIMITED_DISTANCE = -1;


public:
    D2DModeSelectionLooselyCoupled_to_infra() {}
    virtual ~D2DModeSelectionLooselyCoupled_to_infra() {}

    virtual void initialize(int stage);
    virtual void doModeSwitchAtHandover(MacNodeId nodeId, bool handoverCompleted);
    void Set_out_of_range(D2D_Map* d2D_CQI_Map__, D2D_Map* d2D_Dist_Map__);
    void Generate_Init_D2D_Neighbor_Map();
    bool Check_if_exist(std::vector<MacNodeId> vector, MacNodeId nodeId_);
    std::vector<MacNodeId> Get_Neighbors(MacNodeId nodeId_);
    void Display_Vector(std::vector<MacNodeId> vector);
    void Erase_Neighbor_Map();
    void Erase_Group_Map();
    void Generate_Connected_Groups();
    void Display_Connected_Groups();
    void Add_node_in_Group_Map(MacNodeId macNodeId);
    bool Check_if_Directly_Connected(MacNodeId macNodeId1, MacNodeId macNodeId2);
    bool Check_if_Connected(MacNodeId macNodeId1, MacNodeId macNodeId2);
    bool Generate_Final_D2D_Neighbor_Map();
};

#endif /* LTE_D2DModeSelectionLooselyCoupled_to_infra_H_ */
