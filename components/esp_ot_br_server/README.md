| Supported Targets | ESP32 | ESP32-S2 | ESP32-S3 | ESP32-C3 |
| ----------------- | ----- | -------- | -------- | -------- |

# OpenThread Border Router Web Server

## Configuration

Enable `OPENTHREAD_BR_START_SERVER` to build a web control panel into the border router.

## Web Server Functionalities

### Main Page
- A brief introduction of Espressif, AIoT and Openthread is shown on this page.
![thread_br](../../docs/images/thread-border-router-main-page.png)

### Discover
- By clicking the 'scan' button, you can scan for the available Thread networks.
The networks will be shown in the table with their network name, channel, extended panid, panid, hard address and txpower and so on.
![thread_br](../../docs/images/thread-border-router-discover.png)

### Form
- You can form a Thread network in this section. First, you need to fill network's parameters in the following table. Then click the 'Form' button to submit the message. The server will validate the network information and form the network on success.
![thread_br](../../docs/images/thread-border-router-form.png)

### Status
- Thread network's running status will been shown in this section.
![thread_br](../../docs/images/thread-border-router-status.png)

### Topology
- Thread network's topology will been shown in this section, you can click the button "Reload" to reload the topology graph only once. you can click the button "Start" to update topology graph Continuously and stop it by click the button "stop".
![thread_br](../../docs/images/thread-border-router-topology-show.png)