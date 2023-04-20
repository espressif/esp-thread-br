var OT_SERVER_PACKAGE_VERSION = "v1.0.0";
/* --------------------------------------------------------------------
                            action
-------------------------------------------------------------------- */
function click_for_more_form_param() {
  elem = document.getElementById("form-more-param");
  if (elem.style.display == 'block') {
    elem.style.display = 'none';
    document.getElementById('form-more-tip').innerHTML = "for more &#x21B5;";
  } else {
    elem.style.display = 'block';
    document.getElementById('form-more-tip').innerHTML = "for less &#x21B5;";
  }
}

function click_copy_network_info_to_form(arg) {
  var row = $(arg).parent().parent().find("td");
  if (row.eq(0) == "")
    return;
  var data = {
    id : row.eq(0).text(),
    network_name : row.eq(1).text(),
    extended_panid : row.eq(2).text(),
    panid : row.eq(3).text(),
    mac_address : row.eq(4).text(),
    channel : row.eq(5).text(),
    dBm : row.eq(6).text(),
    LQI : row.eq(7).text(),
  };

  document.getElementsByName("networkName")[0].value = data.network_name;
  document.getElementsByName("extPanId")[0].value = data.extended_panid;
  document.getElementsByName("panId")[0].value = data.panid;
  document.getElementsByName("channel")[0].value = data.channel;

  item = document.getElementById("form_tip");
  item.style.color = "blue";
  item.style.display = "block";
  item.innerHTML = "Form update."
}

function parse_response_result(arg) {
  console.log(arg.error);
  console.log(arg.result);
  console.log(arg.message);
}
/* --------------------------------------------------------------------
                            discover
-------------------------------------------------------------------- */
$("document").ready(function() {
  $("div ul li a").click(function() {
    $("div ul li a").removeClass("active"); // firstly ,remove all actives
    $(this).addClass("active"); // choose 'li' to add option 'active'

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

function fill_avai_thread_network_table(data) {

  document.getElementById("table_available_networks").innerHTML =
      "<tr><td></td><td></td><td></td><td></td><td></td><td></td><td></td><td></td></tr>"; // clear table
  var rows = '';
  var row_id = 1;
  if (data.error)
    return;
  data.result.forEach(function(keys) {
    rows += '<tr>'
    for (var k in keys) {
      rows += '<td>' + keys[k] + '</td>'
    }
    rows += '<td>'
    rows +=
        "<button class=\"btn-submit\" onclick=\"click_copy_network_info_to_form(this)\">FILL<\/button>"
    rows += '</td>'
    rows += '</tr>'
    row_id++;
  });
  document.getElementById("table_available_networks").innerHTML = rows;
  console.log(data.message);
}
function scan_thread_network_httpServer() {

  $.ajax({
    url : '/available_network',
    async : true,
    contentType : 'application/json;charset=utf-8',
    type : 'GET',
    dataType : "json",
    data : "",
    success : function(arg) {
      console.log(arg);
      parse_response_result(arg);
      fill_avai_thread_network_table(arg);
    },
    error : function(arg) { console.log(arg) }
  })
}
/* --------------------------------------------------------------------
                            form
-------------------------------------------------------------------- */
function handle_form_response_message(arg, form_id) {
  item = document.getElementById(form_id);
  if (arg.hasOwnProperty("error") && !arg.error) {
    if (arg.result == "successful") {
      item.style.color = "green";
      item.innerHTML = arg.message;
    } else {
      item.style.color = "red";
      item.innerHTML = arg.message;
    }
  } else {
    item.style.color = "red";
    item.innerHTML = "Try against.";
  }
}

/* convert form's input to json type */
$.fn.serializeJson =
    function() {
  var serializeObj = {};
  var array = this.serializeArray();
  var str = this.serialize();
  $(array).each(function() {
    if (serializeObj[this.name]) {
      if ($.isArray(serializeObj[this.name])) {
        serializeObj[this.name].push(this.value);
      } else {
        serializeObj[this.name] = [ serializeObj[this.name], this.value ];
      }
    } else {
      serializeObj[this.name] = this.value;
    }
  });
  return serializeObj;
}

function upload_network_form_httpServer() {
  item = document.getElementById("form_tip");
  item.style.color = "green";
  item.style.display = 'block';

  var root = $("#network_form").serializeJson();

  $.ajax({
    url : '/form_network',
    async : true,
    contentType : 'application/json;charset=utf-8',
    type : 'POST',
    dataType : "json",
    data : JSON.stringify(root),
    success : function(arg) {
      console.log(arg);
      parse_response_result(arg);
      if (arg != {})
        handle_form_response_message(arg, "form_tip");
    },
    error : function(arg) { console.log(arg) }
  })
}

/* --------------------------------------------------------------------
                            Status
-------------------------------------------------------------------- */
function decode_thread_status_package(package) {
  if (package.error)
    return;

  document.getElementById("ipv6-link_local_address").innerHTML =
      package.result["IPv6:LinkLocalAddress"];
  document.getElementById("ipv6-routing_local_address").innerHTML =
      package.result["IPv6:RoutingLocalAddress"];
  document.getElementById("ipv6-mesh_local_address").innerHTML =
      package.result["IPv6:MeshLocalAddress"];
  document.getElementById("ipv6-mesh_local_prefix").innerHTML =
      package.result["IPv6:MeshLocalPrefix"];

  document.getElementById("network-name").innerHTML =
      package.result["Network:Name"];
  document.getElementById("network-panid").innerHTML =
      package.result["Network:PANID"];
  document.getElementById("network-partition_id").innerHTML =
      package.result["Network:PartitionID"];
  document.getElementById("network-xpanid").innerHTML =
      package.result["Network:XPANID"];

  document.getElementById("openThread-version").innerHTML =
      package.result["OpenThread:Version"];
  document.getElementById("openThread-version_api").innerHTML =
      package.result["OpenThread:Version API"];
  document.getElementById("openThread-role").innerHTML =
      package.result["RCP:Role"];
  document.getElementById("openThread-PSKc").innerHTML =
      package.result["OpenThread:PSKc"];

  document.getElementById("rcp-channel").innerHTML =
      package.result["RCP:Channel"];
  document.getElementById("rcp-EUI64").innerHTML = package.result["RCP:EUI64"];
  document.getElementById("rcp-txpower").innerHTML =
      package.result["RCP:TxPower"];
  document.getElementById("rcp-version").innerHTML =
      package.result["RCP:Version"];

  document.getElementById("WPAN-service").innerHTML =
      package.result["WPAN service"];

  document.getElementById("t-ipv6-link_local_address").innerHTML =
      package.result["IPv6:LinkLocalAddress"];
  document.getElementById("t-ipv6-routing_local_address").innerHTML =
      package.result["IPv6:RoutingLocalAddress"];
  document.getElementById("t-ipv6-mesh_local_address").innerHTML =
      package.result["IPv6:MeshLocalAddress"];
  document.getElementById("t-ipv6-mesh_local_prefix").innerHTML =
      package.result["IPv6:MeshLocalPrefix"];

  document.getElementById("t-network-name").innerHTML =
      package.result["Network:Name"];
  document.getElementById("t-network-panid").innerHTML =
      package.result["Network:PANID"];
  document.getElementById("t-network-partition_id").innerHTML =
      package.result["Network:PartitionID"];
  document.getElementById("t-network-xpanid").innerHTML =
      package.result["Network:XPANID"];

  document.getElementById("t-openThread-version").innerHTML =
      package.result["OpenThread:Version"];
  document.getElementById("t-openThread-version_api").innerHTML =
      package.result["OpenThread:Version API"];
  document.getElementById("t-openThread-role").innerHTML =
      package.result["RCP:Role"];
  document.getElementById("t-openThread-PSKc").innerHTML =
      package.result["OpenThread:PSKc"];

  document.getElementById("t-rcp-channel").innerHTML =
      package.result["RCP:Channel"];
  document.getElementById("t-rcp-EUI64").innerHTML = package.result["RCP:EUI64"]
  document.getElementById("t-rcp-txpower").innerHTML =
      package.result["RCP:TxPower"];
  document.getElementById("t-rcp-version").innerHTML =
      package.result["RCP:Version"];

  document.getElementById("t-WPAN-service").innerHTML =
      package.result["WPAN service"];
  console.log(package.message);
}

function get_thread_network_status_httpServer() {
  $.ajax({
    url : '/get_properties',
    async : true,
    contentType : 'application/json;charset=utf-8',
    type : 'GET',
    dataType : "json",
    data : "",
    success : function(arg) {
      console.log(arg);
      parse_response_result(arg);
      decode_thread_status_package(arg);
    },
    error : function(arg) { console.log(arg) }
  })
}

/* --------------------------------------------------------------------
                            join
-------------------------------------------------------------------- */
function join_thread_network_httpServer() {
  var root = {
    index : 4,
    CredentialType : "networkKeyType",
    networkKey : "00112233445566778899aabbccddeeff",
    prefix : "fd11:22::",
    pskd : "1234567890",
    defaultRoute : 1
  }

             $.ajax({
               url : '/join_network',
               async : true,
               contentType : 'application/json;charset=utf-8',
               type : 'POST',
               dataType : "json",
               data : JSON.stringify(root),
               success : function(arg) {
                 console.log(arg);
                 parse_response_result(arg);
               },
               error : function(arg) { console.log(arg) }
             })
}

/* --------------------------------------------------------------------
                            setting
-------------------------------------------------------------------- */
function add_prefix_to_thread_network_httpServer() {
  var root = {prefix : "fd11:22::", defaultRoute : 1}

             $.ajax({
               url : '/add_prefix',
               async : true,
               contentType : 'application/json;charset=utf-8',
               type : 'POST',
               dataType : "json",
               data : JSON.stringify(root),
               success : function(arg) {
                 console.log(arg);
                 parse_response_result(arg);
               },
               error : function(arg) { console.log(arg) }
             })
}

function delete_prefix_from_thread_network_httpServer() {
  var root = {
    prefix : "fd11:22::",
  }

             $.ajax({
               url : '/delete_prefix',
               async : true,
               contentType : 'application/json;charset=utf-8',
               type : 'POST',
               dataType : "json",
               data : JSON.stringify(root),
               success : function(arg) {
                 console.log(arg);
                 parse_response_result(arg);
               },
               error : function(arg) { console.log(arg) }
             })
}

/* --------------------------------------------------------------------
                            commission
-------------------------------------------------------------------- */
function thread_network_commissioner_httpServer() {
  var root = {
    pskd : "1234567890",
  }

             $.ajax({
               url : '/commission',
               async : true,
               contentType : 'application/json;charset=utf-8',
               type : 'POST',
               dataType : "json",
               data : JSON.stringify(root),
               success : function(arg) {
                 console.log(arg);
                 parse_response_result(arg);
               },
               error : function(arg) { console.log(arg) }
             })
}