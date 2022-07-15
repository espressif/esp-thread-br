var OT_BR_WEB_PACKAGE_VERSION = "v1.0.0";
/* -------------------------------------------------------------------- 
                            action
-------------------------------------------------------------------- */
function click_for_more_form_param()
{
    elem = document.getElementById("form-more-param");
    if(elem.style.display == 'block')
    {
        elem.style.display = 'none';
        document.getElementById('form-more-tip').innerHTML = "for more &#x21B5;";
    }
    else
    {
        elem.style.display = 'block';
        document.getElementById('form-more-tip').innerHTML = "for less &#x21B5;";
    }
}

function click_copy_network_info_to_form(arg)
{
    var row = $(arg).parent().parent().find("td");
    if(row.eq(0) == "")
        return;
    var data = 
    {   
        id :row.eq(0).text(),
        network_name:row.eq(1).text(),
        extended_panid:row.eq(2).text(),
        panid:row.eq(3).text(),
        mac_address:row.eq(4).text(),
        channel:row.eq(5).text(),
        dBm:row.eq(6).text(),
        LQI:row.eq(7).text(),
    };

    document.getElementsByName("network_name")[0].value = data.network_name;
    document.getElementsByName("extended_panid")[0].value = data.extended_panid;
    document.getElementsByName("panid")[0].value = data.panid;
    document.getElementsByName("channel")[0].value = data.channel;

    item = document.getElementById("form_tip");
    item.style.color = "blue";
    item.style.display = "block";
    item.innerHTML = "Form update."
}
/* -------------------------------------------------------------------- 
                            discover
-------------------------------------------------------------------- */
$("document").ready(function () {
    $("div ul li a").click(function () {
      $("div ul li a").removeClass("active"); //firstly ,remove all actives
      $(this).addClass("active");             //choose 'li' to add option 'active'
  
      var tabx = $(this).attr('id');
      tabx = tabx.slice(5, 6);
      console.log(tabx);
      var panes = document.querySelectorAll(".tab-pane");
      for (i = 0; i < panes.length; i++) {
        panes[i].className = "tab-pane";
      }
      panes[tabx].className = "tab-pane active";
    });
  });


function fill_avai_thread_network_table(data){
    
    document.getElementById("table_available_networks").innerHTML="<tr><td></td><td></td><td></td><td></td><td></td><td></td><td></td><td></td></tr>";   //clear table
    var rows='';
    var row_id = 1;
    if(data.content.threadNetworks == false)
        return;
    data.content.threadNetworks.forEach(function(keys) {
        rows+='<tr>'
        for(var k in keys){
            rows+='<td>'+keys[k]+'</td>'
        }
        rows+='<td>'
        rows+="<button class=\"btn-submit\" onclick=\"click_copy_network_info_to_form(this)\">FILL<\/button>"
        rows+='</td>'
        rows+='</tr>'
        row_id++;
        
    });
    document.getElementById("table_available_networks").innerHTML=rows;
}
function get_threadScan_httpServer(){

    $.ajax({
        url: '/thread/api/scan',                               
        async:true,                                            
        contentType: 'application/json;charset=utf-8',        
        type:'GET',                                           
        dataType: "json",                                      
        data: "",                            
        success:function (arg) {
            console.log(arg);
            fill_avai_thread_network_table(arg);  
        },
        error:function (arg) {
            console.log(arg)
        }
    })
}
/* -------------------------------------------------------------------- 
                            form
-------------------------------------------------------------------- */
function handle_form_response_message(arg, form_id){
    item = document.getElementById(form_id);
    if(arg.hasOwnProperty("content"))
    {
        if(arg.content.hasOwnProperty("fail")){
            item.style.color = "red";
            item.innerHTML = arg.content.fail;
        }
        else{
            item.style.color = "green";
            item.innerHTML = arg.content.success;
        }
    }
    else{
        item.style.color = "red";
        item.innerHTML = "Try against.";
    }
}


/* convert form's input to json type */
$.fn.serializeJson=function(){  
    var serializeObj={};  
    var array=this.serializeArray();  
    var str=this.serialize();  
    $(array).each(function(){  
        if(serializeObj[this.name]){  
            if($.isArray(serializeObj[this.name])){  
                serializeObj[this.name].push(this.value);  
            }else{  
                serializeObj[this.name]=[serializeObj[this.name],this.value];  
            }  
        }else{  
            serializeObj[this.name]=this.value;   
        }  
    });  
    return serializeObj;  
}

function upload_form_network_param_package(){

    item = document.getElementById("form_tip");
    item.style.color = "green";
    item.style.display = 'block';

    var root = 
    {
        version : OT_BR_WEB_PACKAGE_VERSION,
        content:{
        form: $("#network_form").serializeJson(),
        }
    };                     

    $.ajax({
        url: '/thread/api/form',                              
        async:true,                                             
        contentType: 'application/json;charset=utf-8',         
        type:'POST',                                             
        dataType: "json",                                      
        data: JSON.stringify(root),                                               
        success:function (arg) {
            console.log(arg);
            if(arg != {})
                handle_form_response_message(arg,"form_tip");
        },
        error:function (arg) {
            console.log(arg)
        }
    })
}

/* -------------------------------------------------------------------- 
                            Status
-------------------------------------------------------------------- */
function decode_thread_status_package(package)
{
    if(package.version==OT_BR_WEB_PACKAGE_VERSION)
    {
        document.getElementById("ipv6-link_local_address").innerHTML = package.content.ipv6.link_local_address;
        document.getElementById("ipv6-local_address").innerHTML = package.content.ipv6.local_address;
        document.getElementById("ipv6-mesh_local_address").innerHTML = package.content.ipv6.mesh_local_address;
        document.getElementById("ipv6-mesh_local_prefix").innerHTML = package.content.ipv6.mesh_local_prefix;
        
        document.getElementById("network-name").innerHTML = package.content.network.name;
        document.getElementById("network-panid").innerHTML = package.content.network.panid;
        document.getElementById("network-partition_id").innerHTML = package.content.network.partition_id;
        document.getElementById("network-xpanid").innerHTML = package.content.network.xpanid;

        document.getElementById("openThread-version").innerHTML = package.content.information.version;
        document.getElementById("openThread-version_api").innerHTML = package.content.information.version_api;
        document.getElementById("openThread-PSKc").innerHTML = package.content.information.PSKc;

        document.getElementById("rcp-channel").innerHTML = package.content.rcp.channel;
        document.getElementById("rcp-state").innerHTML = package.content.rcp.state;
        document.getElementById("rcp-EUI64").innerHTML = package.content.rcp.EUI64;
        document.getElementById("rcp-txpower").innerHTML = package.content.rcp.txpower;
        document.getElementById("rcp-version").innerHTML = package.content.rcp.version;
        
        document.getElementById("WPAN-service").innerHTML = package.content.wpan.service;

        document.getElementById("t-ipv6-link_local_address").innerHTML = package.content.ipv6.link_local_address;
        document.getElementById("t-ipv6-local_address").innerHTML = package.content.ipv6.local_address;
        document.getElementById("t-ipv6-mesh_local_address").innerHTML = package.content.ipv6.mesh_local_address;
        document.getElementById("t-ipv6-mesh_local_prefix").innerHTML = package.content.ipv6.mesh_local_prefix;
        
        document.getElementById("t-network-name").innerHTML = package.content.network.name;
        document.getElementById("t-network-panid").innerHTML = package.content.network.panid;
        document.getElementById("t-network-partition_id").innerHTML = package.content.network.partition_id;
        document.getElementById("t-network-xpanid").innerHTML = package.content.network.xpanid;

        document.getElementById("t-openThread-version").innerHTML = package.content.information.version;
        document.getElementById("t-openThread-version_api").innerHTML = package.content.information.version_api;
        document.getElementById("t-openThread-PSKc").innerHTML = package.content.information.PSKc;

        document.getElementById("t-rcp-channel").innerHTML = package.content.rcp.channel;
        document.getElementById("t-rcp-state").innerHTML = package.content.rcp.state;
        document.getElementById("t-rcp-EUI64").innerHTML = package.content.rcp.EUI64;
        document.getElementById("t-rcp-txpower").innerHTML = package.content.rcp.txpower;
        document.getElementById("t-rcp-version").innerHTML = package.content.rcp.version;
        
        document.getElementById("t-WPAN-service").innerHTML = package.content.wpan.service;

    }
    
}
function get_threadStatus_httpServer(){                                 

    $.ajax({
        url: '/thread/api/status',                              
        async:true,                                             
        contentType: 'application/json;charset=utf-8',         
        type:'GET',                                             
        dataType: "json",                                      
        data: "",                                               
        success:function (arg) {
            console.log(arg); 
            decode_thread_status_package(arg);
        },
        error:function (arg) {
            console.log(arg)
        }
    })
}

/* -------------------------------------------------------------------- 
                            Setting
-------------------------------------------------------------------- */
function upload_add_mesh_prefix_package(){    

    item = document.getElementById("setting_tip");
    item.style.color = "green";
    item.style.display = 'block';

    var root = 
    {
        version : OT_BR_WEB_PACKAGE_VERSION,
        content:{
        add_prefix: $("#setting_form").serializeJson(),
        }
    };                     

    // $.ajax({
    //     url: '/thread/api/add_prefix',                              
    //     async:true,                                             
    //     contentType: 'application/json;charset=utf-8',         
    //     type:'POST',                                             
    //     dataType: "json",                                      
    //     data: JSON.stringify(root),                                               
    //     success:function (arg) {
    //         console.log(arg);
    //         if(arg != {})
    //             handle_form_response_message(arg,"setting_form");
    //     },
    //     error:function (arg) {
    //         console.log(arg)
    //     }
    // })
}
function upload_delete_mesh_prefix_package(){    

    item = document.getElementById("setting_tip");
    item.style.color = "green";
    item.style.display = 'block';

    var root = 
    {
        version : OT_BR_WEB_PACKAGE_VERSION,
        content:{
        delete_prefix: $("#setting_form").serializeJson(),
        }
    };                     

    // $.ajax({
    //     url: '/thread/api/delete_prefix',                              
    //     async:true,                                             
    //     contentType: 'application/json;charset=utf-8',         
    //     type:'POST',                                             
    //     dataType: "json",                                      
    //     data: JSON.stringify(root),                                               
    //     success:function (arg) {
    //         console.log(arg);
    //         if(arg != {})
    //             handle_form_response_message(arg,"setting_form");
    //     },
    //     error:function (arg) {
    //         console.log(arg)
    //     }
    // })
}

/* -------------------------------------------------------------------- 
                            commission
-------------------------------------------------------------------- */
function upload_joiner_pskd_package(){    

    item = document.getElementById("commission_tip");
    item.style.color = "green";
    item.style.display = 'block';

    var root = 
    {
        version : OT_BR_WEB_PACKAGE_VERSION,
        content:{
        add_prefix: $("#commission_form").serializeJson(),
        }
    };                     

    // $.ajax({
    //     url: '/thread/api/commission',                              
    //     async:true,                                             
    //     contentType: 'application/json;charset=utf-8',         
    //     type:'POST',                                             
    //     dataType: "json",                                      
    //     data: JSON.stringify(root),                                               
    //     success:function (arg) {
    //         console.log(arg);
    //         if(arg != {})
    //             handle_form_response_message(arg,"commission_form");
    //     },
    //     error:function (arg) {
    //         console.log(arg)
    //     }
    // })
}

/* -------------------------------------------------------------------- 
                            Topology
-------------------------------------------------------------------- */
var input= {
    "version":      "v1.0.0",
    "content":      {
            "topology":     [{
                            "ExtAddress":   "9ed758ac88d6f646",
                            "Rloc16":       56320,
                            "Mode": {
                                    "RxOnWhenIdle": 1,
                                    "DeviceType":   1,
                                    "NetworkData":  1
                            },
                            "Connectivity": {
                                    "ParentPriority":       0,
                                    "LinkQuality3": 0,
                                    "LinkQuality2": 0,
                                    "LinkQuality1": 0,
                                    "LeaderCost":   0,
                                    "IdSequence":   87,
                                    "ActiveRouters":        1,
                                    "SedBufferSize":        1280,
                                    "SedDatagramCount":     1
                            },
                            "Route":        {
                                    "IdSequence":   87,
                                    "RouteData":    [{
                                                    "RouteId":      55,
                                                    "LinkQualityOut":       0,
                                                    "LinkQualityIn":        0,
                                                    "RouteCost":    1
                                            }]
                            },
                            "LeaderData":   {
                                    "PartitionId":  1117633300,
                                    "Weighting":    64,
                                    "DataVersion":  58,
                                    "StableDataVersion":    154,
                                    "LeaderRouterId":       55
                            },
                            "NetworkData":  "08040b0250200b0e8001010d09dc001304b000000e100b1981015d0d14dc00fd0c61000b29d6215606ae29005db098d11f",
                            "IP6AddressList":       ["fd0c:6100:b29:d621:0:ff:fe00:fc11", "fd0c:6100:b29:d621:0:ff:fe00:fc10", "fd0c:6100:b29:d621:0:ff:fe00:fc38", "fd0c:6100:b29:d621:0:ff:fe00:fc00", "fd0c:6100:b29:d621:0:ff:fe00:dc00", "fd0c:6100:b29:d621:5606:ae29:5d:b098", "fe80:0:0:0:9cd7:58ac:88d6:f646"],
                            "MACCounters":  {
                                    "IfInUnknownProtos":    0,
                                    "IfInErrors":   0,
                                    "IfOutErrors":  0,
                                    "IfInUcastPkts":        2,
                                    "IfInBroadcastPkts":    3,
                                    "IfInDiscards": 0,
                                    "IfOutUcastPkts":       5,
                                    "IfOutBroadcastPkts":   16,
                                    "IfOutDiscards":        0
                            },
                            "ChildTable":   [{
                                            "ChildId":      1,
                                            "Timeout":      12,
                                            "Mode": {
                                                    "RxOnWhenIdle": 1,
                                                    "DeviceType":   1,
                                                    "NetworkData":  1
                                            }
                                    }],
                            "ChannelPages": "00"
                    }, {
                            "ExtAddress":   "0a82d3de94a7f7ae",
                            "Rloc16":       56321,
                            "Mode": {
                                    "RxOnWhenIdle": 1,
                                    "DeviceType":   1,
                                    "NetworkData":  1
                            },
                            "Connectivity": {
                                    "ParentPriority":       0,
                                    "LinkQuality3": 1,
                                    "LinkQuality2": 0,
                                    "LinkQuality1": 0,
                                    "LeaderCost":   2,
                                    "IdSequence":   86,
                                    "ActiveRouters":        1,
                                    "SedBufferSize":        1280,
                                    "SedDatagramCount":     1
                            },
                            "Route":        {
                                    "IdSequence":   86,
                                    "RouteData":    [{
                                                    "RouteId":      55,
                                                    "LinkQualityOut":       0,
                                                    "LinkQualityIn":        0,
                                                    "RouteCost":    0
                                            }]
                            },
                            "LeaderData":   {
                                    "PartitionId":  1117633300,
                                    "Weighting":    64,
                                    "DataVersion":  58,
                                    "StableDataVersion":    154,
                                    "LeaderRouterId":       55
                            },
                            "NetworkData":  "08040b0250200b0e8001010d09dc001304b000000e100b1981015d0d14dc00fd0c61000b29d6215606ae29005db098d11f",
                            "IP6AddressList":       ["fd0c:6100:b29:d621:0:ff:fe00:dc01", "fd0c:6100:b29:d621:b46c:81a3:a0ba:56a0", "fe80:0:0:0:882:d3de:94a7:f7ae"],
                            "MACCounters":  {
                                    "IfInUnknownProtos":    0,
                                    "IfInErrors":   0,
                                    "IfOutErrors":  0,
                                    "IfInUcastPkts":        5,
                                    "IfInBroadcastPkts":    2,
                                    "IfInDiscards": 0,
                                    "IfOutUcastPkts":       2,
                                    "IfOutBroadcastPkts":   2,
                                    "IfOutDiscards":        0
                            },
                            "ChannelPages": "00"
                    }],
            "current_node": {
                    "network_name": "OpenThread-a012",
                    "extended_panid":       "dead00beef00cafe",
                    "extended_address":     "9ed758ac88d6f646",
                    "rloc_address": "fd0c:6100:b29:d621:0:ff:fe00:dc00",
                    "leader_data":  {
                            "PartitionId":  1117633300,
                            "Weighting":    64,
                            "DataVersion":  58,
                            "StableDataVersion":    154,
                            "LeaderRouterId":       55
                    },
                    "role": 4,
                    "rloc16":       56320,
                    "num_of_router":        1
            }
    }
}

function get_thread_network_topology()
{
    $.ajax({
        url: '/thread/api/topology_get',                              
        async:true,                                             
        contentType: 'application/json;charset=utf-8',         
        type:'GET',                                             
        dataType: "json",                                      
        data: "",                                               
        success:function (msg) {
            handle_thread_networks_topology_package(msg);
        },
        error:function (msg) {
            console.log(msg)
        }   
    })
}
function click_reload_thread_network_topology()
{
    console.log("Reload Thread Topology.");   
    get_thread_network_topology();
}

function ctrl_thread_network_topology(arg)
{
    handle_thread_networks_topology_package(input);
    // if(arg == "Running" || arg == "Suspend")
    // {
    //     var root = 
    //     {
    //         version : OT_BR_WEB_PACKAGE_VERSION,
    //         content:{
    //         topology: arg,
    //         }
    //     };  

    //     $.ajax({
    //         url: '/thread/api/topology',                              
    //         async:true,                                             
    //         contentType: 'application/json;charset=utf-8',         
    //         type:'POST',                                             
    //         dataType: "json",                                      
    //         data: JSON.stringify(root),                                               
    //         success:function (msg) {
    //             if(arg == "Running")
    //                 handle_thread_networks_topology_package(msg);
    //         },
    //         error:function (msg) {
    //             console.log(msg)
    //         }   
    //     })
    // }
    
}

var topology_timer = null;
function click_build_thread_network_topology(arg)
{
    if(arg.value == "Running"){
        console.log("start to build Thread Topology for 10s.");   
        clearInterval(topology_timer);
        ctrl_thread_network_topology("Running");
        topology_timer = setInterval(ctrl_thread_network_topology,10000,"Running");

        arg.value = "Suspend";
        document.getElementById("btn_topology").innerHTML="Stop Topology";
    }
    else
    {
        console.log("stop to build Thread Topology.");   
        arg.value = "Running";
        document.getElementById("btn_topology").innerHTML="Start Topology";
        ctrl_thread_network_topology("Suspend");
        clearInterval(topology_timer);
    }  
}

function intToHexString(num, len){
    var value;
    value  = num.toString(16);
    
    while( value.length < len ){
        value = '0' + value;
    }
    return value;
}
class Topology_Graph
{
    constructor() {
        this.graph_isReady = false;
        this.graph_info = {
            'nodes':[],
            'links':[]
        };
        this.node_detialInfo = 'Unknown';
        this.router_number = 0;
        this.detailList = {
            'ExtAddress': { 'title': false, 'content': true },
            'Rloc16': { 'title': false, 'content': true },
            'Mode': { 'title': false, 'content': false },
            'Connectivity': { 'title': false, 'content': false },
            'Route': { 'title': false, 'content': false },
            'LeaderData': { 'title': false, 'content': false },
            'NetworkData': { 'title': false, 'content': true },
            'IP6Address List': { 'title': false, 'content': true },
            'MACCounters': { 'title': false, 'content': false },
            'ChildTable': { 'title': false, 'content': false },
            'ChannelPages': { 'title': false, 'content': false }
        };
    }
    update_detail_list() {
        for (var detailInfoKey in this.detailList) {
            this.detailList[detailInfoKey]['title'] = false;
        }
        for (var diagInfoKey in this.nodeDetailInfo) {
            if (diagInfoKey in this.detailList) {
                this.detailList[diagInfoKey]['title'] = true;
            }
    
        }
    }
}

function handle_thread_networks_topology_package(arg)
{
    var nodeMap = {}
    var count, src, dist, rloc, child, rlocOfParent, rlocOfChild, diagOfNode, linkNode, childInfo;
    let topology = new Topology_Graph();
 
    var diag_package = arg["content"]["topology"];
    for (diagOfNode of diag_package){
                    
        diagOfNode['RouteId'] = '0x' + intToHexString(diagOfNode['Rloc16'] >> 10,2);   
        diagOfNode['Rloc16'] = '0x' + intToHexString(diagOfNode['Rloc16'],4);
        
        diagOfNode['LeaderData']['LeaderRouterId'] = '0x' + intToHexString(diagOfNode['LeaderData']['LeaderRouterId'],2);
        for (linkNode of diagOfNode['Route']['RouteData']){
            linkNode['RouteId'] = '0x' + intToHexString(linkNode['RouteId'],2);
        }
    }

    count = 0; 
    var node_info = arg["content"]["current_node"];
    for (diagOfNode of diag_package) {
        if ('ChildTable' in diagOfNode) {
            
            rloc = parseInt(diagOfNode['Rloc16'],16).toString(16); 
            nodeMap[rloc] = count;                                  // give id to every node
            
            if ( diagOfNode['RouteId'] == diagOfNode['LeaderData']['LeaderRouterId']) {
                diagOfNode['Role'] = 'Leader';
            } else {
                diagOfNode['Role'] = 'Router';
            }

            topology.graph_info.nodes.push(diagOfNode);
            
            if (diagOfNode['Rloc16'] === node_info.rloc16) {
                topology.node_detialInfo = diagOfNode
            }
            count = count + 1;
        }
    }
    topology.router_number = count;
    document.getElementById("topology_netwotkname").innerHTML = node_info["network_name"];
    document.getElementById("topology_leader").innerHTML = node_info["leader_data"]["LeaderRouterId"];
    document.getElementById("topology_router_number").innerHTML = count.toString();
    
    src = 0;        //respent current router id, in order.
    for (diagOfNode of diag_package) {
        if ('ChildTable' in diagOfNode) {
            // Link bewtwen routers
            for (linkNode of diagOfNode['Route']['RouteData']) {
                rloc = ( parseInt(linkNode['RouteId'],16) << 10).toString(16); // if diagOfNode has 'ChildTable' member, diagOfNode is router
                if (rloc in nodeMap) {
                    dist = nodeMap[rloc];
                    if (src < dist) {
                        topology.graph_info.links.push({
                            'source': src,
                            'target': dist,
                            'weight': 1,
                            'type': 0,
                            'linkInfo': {
                                'inQuality': linkNode['LinkQualityIn'],
                                'outQuality': linkNode['LinkQualityOut']
                            }
                        });
                    }
                }
            }

            // Link between router and child 
            for (childInfo of diagOfNode['ChildTable']) {
                child = {};
                rlocOfParent = parseInt(diagOfNode['Rloc16'],16).toString(16);
                rlocOfChild = (parseInt(diagOfNode['Rloc16'],16) + childInfo['ChildId']).toString(16);

                src = nodeMap[rlocOfParent];
                
                child['Rloc16'] = '0x' + rlocOfChild;
                child['RouteId'] = diagOfNode['RouteId'];
                nodeMap[rlocOfChild] = count;
                child['Role'] = 'Child';
                topology.graph_info.nodes.push(child);
                topology.graph_info.links.push({
                    'source': src,
                    'target': count,
                    'weight': 1,
                    'type': 1,
                    'linkInfo': {
                        'Timeout': childInfo['Timeout'],
                        'Mode': childInfo['Mode']
                    }

                });
                count = count + 1;
            }
        }
        src = src + 1;
    }

    draw_thread_topology_graph(topology);
}

function draw_thread_topology_graph(arg)
{
    var json, svg, tooltip, force;
    var scale, len;
    var topology = new Topology_Graph();
    topology = arg;
    document.getElementById('tolology_canvas').innerHTML = '';
    scale = topology.graph_info.nodes.length;
    len = 150 * Math.sqrt(scale);
    
    // console.log(len);
    // console.log("nodes:",topology.graph_info.nodes);
    // console.log("links:",topology.graph_info.links);

    // Topology graph
    svg = d3.select('.d3graph').append('svg')
        .attr('preserveAspectRatio', 'xMidYMid meet')
        .attr('viewBox', '0, 0, ' + len.toString(10) + ', ' + (len / (3 / 2)).toString(10))
        .attr("width",1500)
        .attr("height",700);
    // Legend
    svg.append('circle')
        .attr('cx',len-20)
        .attr('cy',10).attr('r', 3)
        .style('fill', "#7e77f8")
        .style('stroke', '#484e46')
        .style('stroke-width', '0.4px');
    
    svg.append('circle')
        .attr("cx",len-20)
        .attr('cy',20)
        .attr('r', 3)
        .style('fill', '#03e2dd')
        .style('stroke', '#484e46')
        .style('stroke-width', '0.4px');
    
    svg.append('circle')
        .attr('cx',len-20)
        .attr('cy',30)
        .attr('r', 3)
        .style('fill', '#aad4b0')
        .style('stroke', '#484e46')
        .style('stroke-width', '0.4px')
        .style('stroke-dasharray','2 1');
   
    svg.append('circle')
        .attr('cx',len-50)
        .attr('cy',10).attr('r', 3)
        .style('fill', '#ffffff')
        .style('stroke', '#f39191')
        .style('stroke-width', '0.4px');
    
    svg.append('text')
        .attr('x', len-15)
        .attr('y', 10)
        .text('Leader')
        .style('font-size', '4px')
        .attr('alignment-baseline','middle');
    
    svg.append('text')
        .attr('x', len-15)
        .attr('y',20 )
        .text('Router')
        .style('font-size', '4px')
        .attr('alignment-baseline','middle');
    
    svg.append('text')
        .attr('x', len-15)
        .attr('y',30 )
        .text('Child')
        .style('font-size', '4px')
        .attr('alignment-baseline','middle');
    
    svg.append('text')
        .attr('x', len-45)
        .attr('y',10 )
        .text('Selected')
        .style('font-size', '4px')
        .attr('alignment-baseline','middle');

    // Tooltip style for each node
    tooltip = d3.select('body')
        .append('div')
        .attr('data-toggle', 'tooltip')
        .style('position', 'absolute')
        .style('z-index', '10')
        .style('font-size', '17px')
        .style('color', '#000000')
        .style('display', 'block')
        .text('a simple tooltip');

    force = d3.forceSimulation()   // var force = d3.forceSimulation()
        .distance(40)
        .size([len, len / (3 / 2)]);

    
    json = topology.graph_info;
   
    force
        .nodes(json.nodes)
        .links(json.links)
        .start();


    var link = svg.selectAll('.link')
        .data(json.links)
        .enter().append('line')
        .attr('class', 'link')
        .style('stroke', '#908484')
        // Dash line for link between child and parent
        .style('stroke-dasharray', function(item) {
            if ('Timeout' in item.linkInfo) return '4 4';
            else return '0 0'
        })
        // Line width representing link quality
        .style('stroke-width', function(item) {
            if ('inQuality' in item.linkInfo)
                return Math.sqrt(item.linkInfo.inQuality/2);
            else return Math.sqrt(0.5)
        })
        // Effect of mouseover on a line
        .on('mouseover', function(item) {
            tip = item.source.Rloc16+"<="+item.weight+"=>"+item.target.Rloc16;
            return tooltip.style('display', 'block')
                .text(tip);
        })
        .on('mousemove', function() {
            return tooltip.style('top', (d3.event.pageY - 10) + 'px')
                .style('left', (d3.event.pageX + 10) + 'px');
        })
        .on('mouseout', function() {
            return tooltip.style('display', 'none');
        });


    var node = svg.selectAll('.node')
        .data(json.nodes)
        .enter().append('g')
        .attr('class', function(item) {
                return item.Role;
        })
        .call(force.drag)
        // Tooltip effect of mouseover on a node 
        .on('mouseover', function(item) {
            return tooltip.style('display', 'block')
                          .text(item.Rloc16 );
        })
        .on('mousemove', function() {
            return tooltip.style('top', (d3.event.pageY - 10) + 'px')
                          .style('left', (d3.event.pageX + 10) + 'px');
        })
        .on('mouseout', function() {
            return tooltip.style('display', 'none');
        });

    d3.selectAll('.Child')
        .append('circle')
        .attr('r', '6')
        .attr('fill', '#aad4b0')
        .style('stroke', '#484e46')
        .style('stroke-dasharray','2 1')
        .style('stroke-width', '0.5px')
        .attr('class', function(item) {
            return item.Rloc16;
        })
        .on('mouseover', function(item) {
            return tooltip.style('display', 'block')
                          .text(item.Rloc16 );
        })
        .on('mousemove', function() {
            return tooltip.style('top', (d3.event.pageY - 10) + 'px')
                          .style('left', (d3.event.pageX + 10) + 'px');
        })
        .on('mouseout', function() {
            return tooltip.style('display', 'none');
        });


    d3.selectAll('.Leader')
        .append('circle')
        .attr('r', '8')
        .attr('fill', '#7e77f8')
        .style('stroke', '#484e46')
        .style('stroke-width', '1px')
        .attr('class', function(item) {
            return 'Stroke';
        })
        // Effect that node will become bigger when mouseover
        .on('mouseover', function(item) {
            d3.select(this)
                .transition()
                .attr('r','9');
            return tooltip.style('display', 'block')
                          .text(item.Rloc16);
        })
        .on('mousemove', function() {
            return tooltip.style('top', (d3.event.pageY - 10) + 'px')
                          .style('left', (d3.event.pageX + 10) + 'px');
        })
        .on('mouseout', function() {
            d3.select(this).transition().attr('r','8');
                return tooltip.style('display', 'none');
        })
        // Effect that node will have a yellow edge when clicked
        .on('click', function(item) {
            d3.selectAll('.Stroke')
                .style('stroke', '#484e46')
                .style('stroke-width', '1px');
            d3.select(this)
                .style('stroke', '#f39191')
                .style('stroke-width', '1px');
            topology.nodeDetailInfo = item;
            topology.update_detail_list();
        });

    d3.selectAll('.Router')
        .append('circle')
        .attr('r', '8')
        .style('stroke', '#484e46')
        .style('stroke-width', '1px')
        .attr('fill', '#03e2dd')
        .attr('class','Stroke')
        .on('mouseover', function(item) {
            d3.select(this)
                .transition()
                .attr('r','8');
            return tooltip.style('display', 'block')
                          .text(item.Rloc16);
        })
        .on('mousemove', function() {
            return tooltip.style('top', (d3.event.pageY - 10) + 'px')
                          .style('left', (d3.event.pageX + 10) + 'px');
        })
        .on('mouseout', function() {
            d3.select(this)
                .transition()
                .attr('r','7');
            return tooltip.style('display', 'none');
        })
        // The same effect as Leader
        .on('click', function(item) {
            d3.selectAll('.Stroke')
                .style('stroke', '#484e46')
                .style('stroke-width', '1px');
            d3.select(this)
                .style('stroke', '#f39191')
                .style('stroke-width', '1px');
            topology.nodeDetailInfo = item;
            topology.update_detail_list();
        });

    force.on('tick', function() {
        link.attr('x1', function(item) { return item.source.x; })
            .attr('y1', function(item) { return item.source.y; })
            .attr('x2', function(item) { return item.target.x; })
            .attr('y2', function(item) { return item.target.y; });
        node.attr('transform', function(item) {
            return 'translate(' + item.x + ',' + item.y + ')';
        });
    });
    
    topology.update_detail_list();
    topology.graph_isReady = true;

}