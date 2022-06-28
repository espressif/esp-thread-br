{/* <script type="text/javascript"> */}
    
var host_info=document.getElementById("host_info").innerHTML;
var ws=new WebSocket('ws://'+host_info+'/ws');
console.log('ws://'+host_info+'/ws');
ws.onopen=function () {
    
    ws.send("hello world");  
}
ws.onmessage=function (arg) {
    console.log(arg.data);
}
function btn_start_test_ws()
{
    ws.send("hello xie!");
    console.log("send message to server!");

}
// </script>

