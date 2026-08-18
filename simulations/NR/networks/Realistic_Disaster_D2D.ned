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
import inet.common.scenario.ScenarioManager;
import inet.environment.common.PhysicalEnvironment;
import inet.visualizer.canvas.integrated.IntegratedCanvasVisualizer;

network Realistic_Disaster_D2D
{
    parameters:
        bool hasVisualizer = default(false);
        bool hasScenarioManager = default(false);
        bool hasEnvironment = default(false);
        @display("bgb=600,400");
        
        int numUeCell = default(0);
        int numUeD2DTx = default(0);
        int numUeD2DRx = default(0);
        int numBgCells = default(0);
        int num_N1 = default(3);
        int num_N2 = default(3);
        
        int num_N3 = default(2);
        int num_N4 = default(5);
        int num_N5 = default(1);

        
        int numAmc = default(1)
        @display("i=block/network2;bgb=2000,2000;bgi=background/pisa,s");
       // @statistic[cqi_sender](title="Number of received Packets"; unit="cqi"; source= "cqi_sender"; record=sum,mean,vector);
        

    submodules:
        visualizer: IntegratedCanvasVisualizer if hasVisualizer {
            parameters:
                @display("p=-100,100");
        }
        
        environment: PhysicalEnvironment if hasEnvironment {
            parameters:
                @display("p=-100,200");
        }
        scenarioManager: ScenarioManager if hasScenarioManager {
            parameters:
                @display("p=-100,300;is=s");
        }
        
        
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
        // 4 Groups for N1 level 
        ue_N1_G1[num_N1]: NRUe {
            @display("p=2500,0");
        }
        ue_N1_G2[num_N1]: NRUe {
             @display("p=2500,0");
        }
       ue_N1_G3[num_N1]: NRUe {
           @display("p=849.696,1194.3839");
        }
        ue_N1_G4[num_N1]: NRUe {
             @display("p=2500,0");
        }
        // 3 Groups for N2 level (3 UE) 
        ue_N2_G1[num_N2]: NRUe {
            @display("p=2500,0");
        }
        ue_N2_G2[num_N2]: NRUe {
             @display("p=2500,0");
        }
       ue_N2_G3[num_N2]: NRUe {
           @display("p=849.696,1194.3839");
       }
       // 3 Groups for N3 level (2 UE) 
        ue_N3_G1[num_N3]: NRUe {
            @display("p=2500,0");
        }
        ue_N3_G2[num_N3]: NRUe {
             @display("p=2500,0");
        }
       ue_N3_G3[num_N3]: NRUe {
           @display("p=849.696,1194.3839");
       }
          // 5 UE for N4_G1
        ue_N4_G1[num_N4]: NRUe {
            @display("p=2500,0");
        }
        
        // 1 UE for N5
        ue_N5_G1[num_N5]: NRUe {
            @display("p=2500,0");
        }
  
       
       
    connections:
        server.pppg++ <--> Eth10G <--> router.pppg++;
        router.pppg++ <--> Eth10G <--> upf.filterGate;
        upf.pppg++ <--> Eth10G <--> iUpf.pppg++;
        iUpf.pppg++ <--> Eth10G <--> gnb.ppp;
}
