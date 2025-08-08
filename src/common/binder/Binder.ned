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


package simu5g.common.binder;

//
// Binder module
//
// It is used to store any information related to
// the network that needs to be accessed via method calls, e.g.
// for control-plane functionalities.
// There must be one (and one only) instance of the module in the network
//
simple Binder
{
    parameters:
        int blerShift = default(0);
        double maxDataRatePerRb @unit("Mbps") = default(1.16Mbps);
        bool printTrafficGeneratorConfig = default(true);
        bool LooselyD2D = default(false);
        bool DirectD2D = default(false);
        bool LooselyD2D_with_gnb = default(false);
        bool D2DMulticast = default(false);
        int sender_id = default(0);
        int receiver_id = default(0);
        
       // @signal[cqi_sender];
   	//	@statistic[cqi_sender](title="Number of received Packets"; unit="cqi"; source="cqi_sender"; record=sum,mean,vector);
   
        @signal[D2D_Distance];
   	 	@statistic[D2D_Distance](title="Distance between Sender Receiver in D2D"; unit="meter"; source="D2D_Distance"; record=sum,mean,vector);
	
	    @signal[D2D_Distance_per_100];
   	 	@statistic[D2D_Distance_per_100](title="Distance between Sender Receiver in D2D ( Divided by 100)"; unit="meter"; source="D2D_Distance_per_100"; record=sum,mean,vector);

		@signal[D2D_CQI];
   	 	@statistic[D2D_CQI](title="CQI between Sender Receiver in D2D"; unit="cqi"; source="D2D_CQI"; record=sum,mean,vector);
        
        @display("i=block/cogwheel");
}
