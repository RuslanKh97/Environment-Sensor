# ATtiny85 hardware watchdog

One ATtiny85 sits next to each sensor node. The node pulls PB0 low once a second as a heartbeat. If no heartbeat arrives for 30 seconds, the ATtiny85 waits 7 more seconds, then pulls PB1 low for 100 ms to reset the node.

- **Board:** ATtiny85, internal clock at 1 MHz
- **Programmer:** USBasp (`-B 20` slows the programming clock to suit the 1 MHz chip)
- **Build and upload:** `pio run -t upload` from this folder
