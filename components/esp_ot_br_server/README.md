| Supported Targets | ESP32 | ESP32-S2 | ESP32-S3 | ESP32-C3 |
| ----------------- | ----- | -------- | -------- | -------- |

# OpenThread Border Router Web Server
## Overview

ESP opentrhead border router web provides practical functions including Thread network dicovery, Network formation and Thread's status query.
Besides, the Thread topology function will be supported in the future.

## Configuration

Enable `CONFIG_OPENTHREAD_BR_START_WEB` to build a web control panel into the border router.

## Web Server Functionalities

### Main Page
- A brief introduction of Espressif, AIoT and Openthread is shown on this page. 
Besides, you can click "Espressif IOT Development Framework" block to access ESP-IDF repository and click "ESP Thread Border Router SDK" to access ESP-OTBR SDK.
![thread_br](../../docs/images/thread-border-router-main-page.png)

### Discover
- By clicking the 'scan' button, you can scan for the available Thread networks.
The networks will be shown in the table with their network name, channel, extended panid, panid, hard address and txpower and so on.
![thread_br](../../docs/images/thread-border-router-discover.png)
Besides, The button "FILL" provides a quick way to form or join the network.
![thread_br](../../docs/images/thread-border-router-join.png)

### Form
- You can form a Thread network in this section. First, you need to fill network's parameters in the following table. Then click the 'Form' button to submit the message. The server will validate the network information and form the network on success.
![thread_br](../../docs/images/thread-border-router-form-less.png)
- The button 'for more' provides a way to form Thread network with some supplementary parameters.
![thread_br](../../docs/images/thread-border-router-form-more.png)

- Notes: The label marked "*" must be filled.

### Status
- Thread network's running status will been shown in this section.
![thread_br](../../docs/images/thread-border-router-status.png)

### Topology
- Thread network's topology will been shown in this section, Click the button "Start Topology" to get the Thread network's topology Regularly. and the button "Stop Topology" would close the function of topology.
- note: the Thread's node information can been obtained by move your mouse to the corresponding topology graph. 
![thread_br](../../docs/images/thread-border-router-topology.png)

### Contact
- If you some technical inquiries about our products, the access way is provide in the section.
![thread_br](../../docs/images/thread-border-router-contact.png)