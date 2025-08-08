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


package simu5g.stack.phy;

//
// Base LtePhy module of PHY Layer
//
simple LtePhyBase like LtePhy
{
    parameters:
        @display("i=block/wrxtx");
        double ueTxPower @unit(dBm) = default(26dBm);
        double eNodeBTxPower @unit(dBm) = default(46dBm);
        double microTxPower @unit(dBm) = default(30dBm);
        string txDirection = default("OMNI");
        double txAngle @unit(deg) = default(0deg);

        bool dynamicCellAssociation = default(false);

        // switch for handover messages handling on UEs
        bool enableHandover = default(false);
        double handoverLatency @unit(s) = default(0.05s);

        // TODO move to LtePhyUeD2D module
        // Wajdi New 
        bool enableMulticastD2DRangeCheck = default(false); // old false
        double multicastD2DRange @unit(m) = default(2000m); // olf 3000 m old 1000m
        
        //# CQI statistics
        @signal[average_CqiDl];
        @statistic[average_CqiDl](title="Average Cqi reported in DL"; unit=""; source="average_CqiDl"; record=sum,vector);
        @signal[average_CqiUl];
        @statistic[average_CqiUl](title="Average Cqi reported in UL"; unit=""; source="average_CqiUl"; record=sum,vector);
        
        

    gates:
        input upperGateIn;       // from upper layer
        output upperGateOut;    // to upper layer
        input radioIn;           // gate to receive message via sendDirect
}

