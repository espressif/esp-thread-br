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
  console.log(data);
  document.getElementsByName("networkName")[0].value = data.network_name;
  document.getElementsByName("extPanId")[0].value = data.extended_panid;
  document.getElementsByName("panId")[0].value = data.panid;
  document.getElementsByName("channel")[0].value = data.channel;

  item = document.getElementById("form_tip");
  item.style.color = "blue";
  item.style.display = "block";
  item.innerHTML = "Form update."
}

function frontend_log_show(arg) {
  if (!arg.hasOwnProperty("error") || !arg.hasOwnProperty("content")) {
    document.getElementById("log_window").style.display = "flex";
    document.getElementById("log_content").innerText = "Unknown: ";
    return;
  }
  if (arg.error == 0)
    document.getElementById("log_content").style.color = "green";
  else
    document.getElementById("log_content").style.color = "red";

  document.getElementById("log_window").style.display = "flex";
  document.getElementById("log_content").innerText = arg.content;
  return;
}

function frontend_log_close() {
  document.getElementById("log_window").style.display = "none";
}

function parse_response_result(arg) {
  console.log(arg.error);
  console.log(arg.result);
  console.log(arg.message);
}
/* --------------------------------------------------------------------
                            Scan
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
  document.getElementById("available_networks_body").innerHTML =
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
        "<button class=\"btn-submit\" onclick=\"frontend_show_join_network_window(this)\">Join<\/button>"
    rows += '</td>'
    rows += '</tr>'
    row_id++;
  });

  document.getElementById("available_networks_table").caption.innerText =
      "Available Thread Networks: Scan Completed"
  document.getElementById("available_networks_body").innerHTML = rows;
}

function http_server_scan_thread_network() {
  document.getElementById("available_networks_table").caption.innerText =
      "Available Thread Networks: Waiting ..."

  var log = {error : 0, content : ""};
  log.content = "Waiting...";
  frontend_log_show(log);

  $.ajax({
    url : '/available_network',
    async : true,
    contentType : 'application/json;charset=utf-8',
    type : 'GET',
    dataType : "json",
    data : "",
    success : function(arg) {
      parse_response_result(arg);
      fill_avai_thread_network_table(arg);
      log.error = arg.error;
      log.content = arg.message;
      frontend_log_show(log);
    },
    error : function(arg) {
      log.error = "Error: ";
      log.content = "Unknown: ";
      frontend_log_show(log);
      console.log(arg);
    }
  })
}

/* --------------------------------------------------------------------
                            Join
-------------------------------------------------------------------- */
var g_available_networks_row;
function http_server_join_thread_network(root) {
  // Test Example
  //  var root = {
  //    index : 4,
  //    CredentialType : "networkKeyType",
  //    networkKey : "00112233445566778899aabbccddeeff",
  //    prefix : "fd11:22::",
  //    pskd : "1234567890",
  //    defaultRoute : 1
  //  }
  var log = {error : 0, content : ""};

  $.ajax({
    url : '/join_network',
    async : true,
    contentType : 'application/json;charset=utf-8',
    type : 'POST',
    dataType : "json",
    data : JSON.stringify(root),
    success : function(arg) {
      parse_response_result(arg);
      log.error = arg.error;
      log.content = arg.message;
      frontend_log_show(log);
    },
    error : function(arg) {
      log.error = "Error";
      log.content = "Unknown";
      frontend_log_show(log);
      console.log(arg)
    }
  })
}

function frontend_show_join_network_window(arg) {
  g_available_networks_row = $(arg).parent().parent().find("td");
  document.getElementById('join_window').style.display = 'block';
}

function frontend_submit_join_network(arg) {
  if (g_available_networks_row == "" || g_available_networks_row.eq(0) == "") {
    console.log("Invalid Network!");
    return;
  }
  var root = $("#join_network_form").serializeJson();
  root.index = parseInt(g_available_networks_row.eq(0).text());
  if (root.hasOwnProperty("defaultRoute") && root.defaultRoute == "on")
    root.defaultRoute = 1;
  else
    root.defaultRoute = 0;

  http_server_join_thread_network(root);
  document.getElementById('join_window').style.display = "none"
}

function frontend_cancel_join_network(data) {
  var item = document.getElementById('join_window');
  item.style.display = "none"
  return false;
}

function frontend_join_type_select(data) {
  if (data.options[data.selectedIndex].value == "network_key_type") {
    document.getElementById('join_network_key').style.display = 'block'
    document.getElementById('join_thread_pskd').style.display = 'none'
  } else if (data.options[data.selectedIndex].value == "thread_pskd_type") {
    document.getElementById('join_network_key').style.display = 'none'
    document.getElementById('join_thread_pskd').style.display = 'block'
  }
}

/* --------------------------------------------------------------------
                            Form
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

function http_server_upload_network_form() {
  item = document.getElementById("form_tip");
  item.style.color = "green";
  item.style.display = 'block';

  var root = $("#network_form").serializeJson();

  if (root.hasOwnProperty("defaultRoute") && root.defaultRoute == "on")
    root.defaultRoute = 1;
  else
    root.defaultRoute = 0;
  if (root.hasOwnProperty("defaultRoute") && root.defaultRoute != "")
    root.channel = parseInt(root.channel);

  var log = {error : 0, content : ""};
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
      log.error = arg.error;
      log.content = arg.message;
      frontend_log_show(log);
    },
    error : function(arg) {
      log.error = "Error: ";
      log.content = "Unknown: ";
      frontend_log_show(log);
      console.log(arg)
    }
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

  document.getElementById("openthread-version").innerHTML =
      package.result["OpenThread:Version"];
  document.getElementById("openthread-version_api").innerHTML =
      package.result["OpenThread:Version API"];
  document.getElementById("openthread-role").innerHTML =
      package.result["RCP:Role"];
  document.getElementById("openthread-PSKc").innerHTML =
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

  document.getElementById("t-openthread-version").innerHTML =
      package.result["OpenThread:Version"];
  document.getElementById("t-openthread-version_api").innerHTML =
      package.result["OpenThread:Version API"];
  document.getElementById("t-openthread-role").innerHTML =
      package.result["RCP:Role"];
  document.getElementById("t-openthread-PSKc").innerHTML =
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

function http_server_get_thread_network_status() {
  var log = {error : 0, content : ""};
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
      log.error = arg.error;
      log.content = arg.message;
      frontend_log_show(log);
    },
    error : function(arg) {
      log.error = "Error: ";
      log.content = "Unknown: ";
      frontend_log_show(log);
      console.log(arg)
    }
  })
}

/* --------------------------------------------------------------------
                            Setting
-------------------------------------------------------------------- */
function http_server_add_prefix_to_thread_network() {
  // Test example
  // var root = {prefix : "fd11:22::", defaultRoute : 1}
  var root = $("#network_setting").serializeJson();
  var log = {error : 0, content : ""};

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
      log.error = arg.error;
      log.content = arg.message;
      frontend_log_show(log);
    },
    error : function(arg) {
      log.error = "Error: ";
      log.content = "Unknown: ";
      frontend_log_show(log);
      console.log(arg)
    }
  })
}

function http_server_delete_prefix_from_thread_network() {
  // Test example
  //  var root = { prefix : "fd11:22::"};
  var root = $("#network_setting").serializeJson();
  var log = {error : 0, content : ""};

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
      log.error = arg.error;
      log.content = arg.message;
      frontend_log_show(log);
    },
    error : function(arg) {
      log.error = "Error: ";
      log.content = "Unknown: ";
      frontend_log_show(log);
      console.log(arg)
    }
  })
}

/* --------------------------------------------------------------------
                            commission
-------------------------------------------------------------------- */
function http_server_thread_network_commissioner() {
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