# Decision board wiring

![breadboard: backbone wires only](breadboard.svg)

The decision board has no circuit: five wires between its screw terminals put it on the backbone.

| Wire | Carries | Program |
| --- | --- | --- |
| Bus 11 to A0 | BPM from the heartbeat board | UART0 RX |
| Bus 12 to A2 | crying level from the crying board | UART1 RX |
| AR1 to Bus 13 | F region to the motor board | UART0 TX |
| AR3 to Bus 14 | A region to the motor board | UART1 TX |
| GND to Serial GND | one ground for the four boards | |

Each wire can go straight from one screw to the other; the drawing takes it through one breadboard
row so the drawing library can check it against the netlist (`tools/breadboard/decision.py`).
The outputs are on AR1 and AR3: the shield did not pass A1/A3 out on the bench (`submodules/communication/README.md`).
Before the first run, power off: each of Bus 11 to 14 open to GND, and continuous from slot to slot.
To test this board alone, SW0 up at the start runs it against the simulated baby (demo mode).
