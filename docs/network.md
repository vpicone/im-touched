# Network

Spec §6.

## Addressing

| Role    | IP                    |
|---------|-----------------------|
| Router  | 192.168.4.1           |
| PC      | 192.168.4.2 (wired)   |
| Devices | 192.168.4.101 .. 100+N|
| Broadcast | 192.168.4.255       |

## Ports

| Port | Direction    | Payload              |
|------|--------------|----------------------|
| 8888 | PC -> device | Data fragments (§4.1)|
| 8889 | PC broadcast | Sync packet (§4.2)   |
| 8890 | device -> PC | Heartbeat (§4.3)     |

## AP configuration

- Dedicated 2.4 GHz router; no internet uplink.
- Fixed channel (1, 6, or 11; pick cleanest per analyzer).
- 20 MHz HT20, 802.11n only.
- DTIM = 1. WMM on.
- PC wired to router via Ethernet; never WiFi.

## Scaling

| Screens | AP strategy                             | fps target |
|---------|-----------------------------------------|------------|
| 10-12   | Single AP                               | 20         |
| 13-15   | Single AP, JPEG Q=50 or drop to 15 fps  | 15-20      |
| 16-20   | Two APs on ch 1 & 11, PC on switch      | 20         |

See spec §6.3 for power, cabling, RF line-of-sight, and heat notes.
