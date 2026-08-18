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
package simu5g.simulations.NR.networks;

import inet.networklayer.configurator.ipv4.Ipv4NetworkConfigurator;
import inet.networklayer.ipv4.RoutingTableRecorder;
import inet.node.ethernet.Eth10G;
import inet.node.inet.Router;
import inet.node.inet.StandardHost;
import simu5g.common.binder.Binder;
import simu5g.common.carrierAggregation.CarrierAggregation;
import simu5g.nodes.Upf;
import simu5g.nodes.NR.gNodeB;
import simu5g.nodes.NR.NRUe;
import simu5g.nodes.backgroundCell.BackgroundCell;
import simu5g.world.radio.LteChannelControl;

network Disaster_D2D
{
    parameters:
        int numUeCell = default(0);
        int numUeD2DTx = default(0);
        int numUeD2DRx = default(0);
        int numBgCells = default(0);
        int numAmc = default(1);
        int nodeb_height_ = default(0);
        int building_height_ = default(0);
      
        
        @display("i=block/network2;bgb=2000,2000;bgi=background/pisa,s");
       // @statistic[cqi_sender](title="Number of received Packets"; unit="cqi"; source= "cqi_sender"; record=sum,mean,vector);
        

    submodules:
        
        channelControl: LteChannelControl {
            @display("p=132.26399,40.079998;is=vs");
        }
        routingRecorder: RoutingTableRecorder {
            @display("p=136.272,252.504;is=s");
        }
        configurator: Ipv4NetworkConfigurator {
            @display("p=136.272,72.144");
        }
        binder: Binder {
            @display("p=104.208,252.504;is=s");
        }
        carrierAggregation: CarrierAggregation {
            @display("p=104.208,456.912;is=s");
        }
        server: StandardHost {
            @display("p=328.656,72.144;is=n;i=device/server");
        }
        router: Router {
            @display("p=557.112,68.136;i=device/smallrouter");
        }
        upf: Upf {
            @display("p=897.792,72.144");
        }
        iUpf: Upf {
            @display("p=1186.3679,40.079998;is=s");
        }
        gnb: gNodeB {
            @display("p=1058.1119,713.42395;is=l;i=,,6");
        }
        bgCell[numBgCells]: BackgroundCell {
            @display("p=1755.5039,581.16");
        }
        ueCell[numUeCell]: NRUe {
            @display("p=849.696,1194.3839");
        }
        ueD2DTx[numUeD2DTx]: NRUe {
            @display("p=460.91998,857.712");
        }
        ueD2DRx[numUeD2DRx]: NRUe {
            @display("p=1438.872,933.86395");
        }
    connections:
        server.pppg++ <--> Eth10G <--> router.pppg++;
        router.pppg++ <--> Eth10G <--> upf.filterGate;
        upf.pppg++ <--> Eth10G <--> iUpf.pppg++;
        iUpf.pppg++ <--> Eth10G <--> gnb.ppp;
}
