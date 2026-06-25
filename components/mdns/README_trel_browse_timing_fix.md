# mDNS Browse Event Ordering Fix

## Problem

Two issues were observed in browse trigger timing:

1. Browse send could run before the queued PCB enable action completed.
2. Browse resend was coupled to `IP_EVENT_GOT_IP6`, so IPv4 updates did not trigger an immediate IPv4 browse resend.

## Fix

- Add a queued internal action: `ACTION_BROWSE_SEND_BY_IP_PROTOCOL`.
- Post this action from IP events instead of calling browse send directly in the event handler.
- Trigger browse resend by matching address family:
  - `IP_EVENT_STA_GOT_IP` / `IP_EVENT_ETH_GOT_IP` -> send browse on IPv4
  - `IP_EVENT_GOT_IP6` -> send browse on IPv6

## Result

Browse send now executes in-order with other mDNS service actions, avoiding the enable/send race.
It also resends queries on the corresponding protocol as soon as that protocol's IP event arrives.
