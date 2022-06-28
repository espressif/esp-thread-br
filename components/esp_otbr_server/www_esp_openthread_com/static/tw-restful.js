var TW_AGREEMENT_VERSION = "v1.0.0";

function btn_join_available_network(arg)
{
    var row = $(arg).parent().parent().find("td");;
    var data = 
    {
        vsersion : "v1.0.0",
        content:{
        threadNetworks: [{
            id :row.eq(0).text(),
            network_name:row.eq(1).text(),
            extended_PANID:row.eq(2).text(),
            PANID:row.eq(3).text(),
            mac_address:row.eq(4).text(),
            channel:row.eq(5).text(),
            dBm:row.eq(6).text(),
            LQI:row.eq(7).text(),
            }],
        }
    };
    $.ajax({
        url: '/thread/api/scan/join',                           //url
        async:true,                                            //异步接收
        contentType: 'application/json;charset=utf-8',         //请求头的数据类型为json
        type:'POST',                                            //get形式
        dataType: "json",                                      //服务器返回的数据类型
        data: JSON.stringify(data),                            //传输的数据
        success:function (arg) {
            console.log(arg);  
        },
        error:function (arg) {
            console.log(arg)
        }
    })
}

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
        rows+="<button class=\"btn-submit\" onclick=\"btn_join_available_network(this)\">JOIN<\/button>"
        rows+='</td>'
        rows+='</tr>'
        row_id++;
        
    });
    document.getElementById("table_available_networks").innerHTML=rows;
}
function get_threadScan_httpServer(){
    // var data = 
    // {
    //     vsersion : "v1.0.0",
    //     content:
    //     {
    //     threadNetworks:[
    //         {
    //             id :"1",
    //             network_name:"openthread-1",
    //             extended_PANID:"0x8998",
    //             PANID:"0x1234",
    //             mac_address:"F58912273A4C0341",
    //             channel:"17",
    //             dBm:"-26",
    //             LQI:"0"
    //         },
    //         {
    //             id :"2",
    //             network_name:"openthread-2",
    //             extended_PANID:"0x8998",
    //             PANID:"0x1234",
    //             mac_address:"F58912273A4C0341",
    //             channel:"17",
    //             dBm:"-26",
    //             LQI:"0"
    //         },
    //         {
    //             id :"3",
    //             network_name:"openthread-3",
    //             extended_PANID:"0x8998",
    //             PANID:"0x1234",
    //             mac_address:"F58912273A4C0341",
    //             channel:"17",
    //             dBm:"-26",
    //             LQI:"0"
    //         },
    //     ]}
    // };
    // fill_avai_thread_network_table(data);  
    $.ajax({
        url: '/thread/api/scan',                               //url
        async:true,                                            //异步接收
        contentType: 'application/json;charset=utf-8',         //请求头的数据类型为json
        type:'GET',                                            //get形式
        dataType: "json",                                      //服务器返回的数据类型
        data: "",                            //传输的数据
        success:function (arg) {
            console.log(arg);
            fill_avai_thread_network_table(arg);  
        },
        error:function (arg) {
            console.log(arg)
        }
    })
}

function decode_thread_status_package(package)
{
    if(package.version==TW_AGREEMENT_VERSION)
    {
        document.getElementById("ipv6-linkLocalAddress").innerHTML = package.content.ipv6.linkLocalAddress;
        document.getElementById("ipv6-localAddress").innerHTML = package.content.ipv6.localAddress;
        document.getElementById("ipv6-meshLocalAddress").innerHTML = package.content.ipv6.meshLocalAddress;
        document.getElementById("ipv6-meshLocalPrefix").innerHTML = package.content.ipv6.meshLocalPrefix;
        
        document.getElementById("network-Name").innerHTML = package.content.network.name;
        document.getElementById("network-PANID").innerHTML = package.content.network.PANID;
        document.getElementById("network-PartitionID").innerHTML = package.content.network.PartitionID;
        document.getElementById("network-XPANID").innerHTML = package.content.network.XPANID;

        document.getElementById("openThread-Version").innerHTML = package.content.ot_info.version;
        document.getElementById("openThread-Version_api").innerHTML = package.content.ot_info.version_api;
        document.getElementById("openThread-PSKc").innerHTML = package.content.ot_info.PSKc;

        document.getElementById("rcp-Channel").innerHTML = package.content.ot_rcp.channel;
        document.getElementById("rcp-State").innerHTML = package.content.ot_rcp.state;
        document.getElementById("rcp-EUI64").innerHTML = package.content.ot_rcp.EUI64;
        document.getElementById("rcp-txPower").innerHTML = package.content.ot_rcp.txPower;
        document.getElementById("rcp-Version").innerHTML = package.content.ot_rcp.version;
        
        document.getElementById("WPAN-Service").innerHTML = package.content.wpan.service;

        document.getElementById("t-ipv6-linkLocalAddress").innerHTML = package.content.ipv6.linkLocalAddress;
        document.getElementById("t-ipv6-localAddress").innerHTML = package.content.ipv6.localAddress;
        document.getElementById("t-ipv6-meshLocalAddress").innerHTML = package.content.ipv6.meshLocalAddress;
        document.getElementById("t-ipv6-meshLocalPrefix").innerHTML = package.content.ipv6.meshLocalPrefix;
        
        document.getElementById("t-network-Name").innerHTML = package.content.network.name;
        document.getElementById("t-network-PANID").innerHTML = package.content.network.PANID;
        document.getElementById("t-network-PartitionID").innerHTML = package.content.network.PartitionID;
        document.getElementById("t-network-XPANID").innerHTML = package.content.network.XPANID;

        document.getElementById("t-openThread-Version").innerHTML = package.content.ot_info.version;
        document.getElementById("t-openThread-Version_api").innerHTML = package.content.ot_info.version_api;
        document.getElementById("t-openThread-PSKc").innerHTML = package.content.ot_info.PSKc;

        document.getElementById("t-rcp-Channel").innerHTML = package.content.ot_rcp.channel;
        document.getElementById("t-rcp-State").innerHTML = package.content.ot_rcp.state;
        document.getElementById("t-rcp-EUI64").innerHTML = package.content.ot_rcp.EUI64;
        document.getElementById("t-rcp-txPower").innerHTML = package.content.ot_rcp.txPower;
        document.getElementById("t-rcp-Version").innerHTML = package.content.ot_rcp.version;
        
        document.getElementById("t-WPAN-Service").innerHTML = package.content.wpan.service;
    }
    
}
function get_threadStatus_httpServer(){                                 //请求服务器资源

    $.ajax({
        url: '/thread/api/status',                              //url
        async:true,                                             //异步接收
        contentType: 'application/json;charset=utf-8',          //请求头的数据类型为json
        type:'GET',                                             //get形式
        dataType: "json",                                       //服务器返回的数据类型
        data: "",                                               //传输的数据
        success:function (arg) {
            console.log(arg); 
            decode_thread_status_package(arg);
        },
        error:function (arg) {
            console.log(arg)
        }
    })
}

function delete_msg_http_server(){                              //删除服务器资源
    $.ajax({
        url: '/ajax_msg.html',                                  //url
        async:true,                                             //异步接收
        type:'GET',                                             //get形式
        dataType: "json",                                       //服务器返回的数据类型
        data: {'state':"connect"},                              //传输的数据
        complete:function(arg){

        },
        success:function (arg) {
            alert("response is ok")
    
        },
        error:function () {
            alert("fail!")
        }
    })
}

function put_msg_http_server(){                                 //更新服务器资源
    $.ajax({
        url: '/ajax_msg.html',                                  //url
        async:true,                                                 //异步接收
        type:'GET',                                             //get形式
        dataType: "json",                                       //服务器返回的数据类型
        data: {'state':"connect"},                              //传输的数据
        complete:function(arg){

        },
        success:function (arg) {
            alert("response is ok")
    
        },
        error:function () {
            alert("fail!")
        }
    })
}